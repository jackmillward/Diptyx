#include "frame.h"
#include <stdlib.h>
#include "epd5in83b_V2.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "device.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// The display task (beginJob): every update is recorded by the code that asks for it, then done
// here while that code goes on, so the panels' waits overlap with drawing the next pages.
static std::vector<uint8_t> jobOps;
static SemaphoreHandle_t jobReady, jobDone;
static bool jobInFlight = false;
static int jobDepth = 0;

static const char *TAG = "EPD";
// What partial updates must change before the interface cleans up as it goes idle: a
// quarter of a panel. Moving a menu's selection changes about 28,000 pixels, so a move or
// two leave the screen as it is, and a third cleans it up.
static const long IDLE_CLEANUP_PIXELS = 75000;
// A gray turn taking away inked pixels over more than this fraction of a panel (1/3) is a
// full update instead: an engraving's ink covers about 45% of a panel, a page of text's,
// gray edges and all, about 15%. Pictures, at 15 to 25%, are the reader's to judge, by
// their area (Reader::pictureRefresh).
static const int DENSE_INK = 3;

#define T1 20
#define T2 1
#define T3 0
#define T4 0

static const unsigned char lut_20_LUTC_partial[] = { 0x00, 0x14, 0x01, 0x00, 0x00, 0x01 };
static const unsigned char lut_21_LUTWW_partial[] = { 0x00, 0x14, 0x01, 0x00, 0x00, 0x01 };
static const unsigned char lut_22_LUTKW_partial[] = { 0x80, 0x14, 0x01, 0x00, 0x00, 0x01 };
static const unsigned char lut_23_LUTWK_partial[] = { 0x40, 0x14, 0x01, 0x00, 0x00, 0x01 };
static const unsigned char lut_24_LUTKK_partial[] = { 0x00, 0x14, 0x01, 0x00, 0x00, 0x01 };

static const unsigned char lut_20_LUTC_full[] = {0x00,	0x1E,	0x1E, 	0x1E,	0x01,	0x01};
static const unsigned char lut_21_LUTWW_full[] = {0x60,	0x1E,	0x1E,	0x1E,	0x01,	0x01};
static const unsigned char lut_22_LUTKW_full[] = {0x60,	0x1E,	0x1E,	0x1E,	0x01,	0x01};
static const unsigned char lut_23_LUTWK_full[] = {0x64,	0x1E,	0x1E,	0x1E,	0x01,	0x01};
static const unsigned char lut_24_LUTKK_full[] = {0x24,	0x1E,	0x1E,	0x1E,	0x01,	0x01};


Epd::~Epd() {}

Epd::Epd() {
    reset_pin_left = RST_PIN_LEFT;
    dc_pin_left  = DC_PIN_LEFT;
    cs_pin_left  = CS_PIN_LEFT;
    busy_pin_left  = BUSY_PIN_LEFT;

    reset_pin_right = RST_PIN_RIGHT;
    dc_pin_right  = DC_PIN_RIGHT;
    cs_pin_right  = CS_PIN_RIGHT;
    busy_pin_right  = BUSY_PIN_RIGHT;

    width = EPD_WIDTH / 8;
    height = EPD_HEIGHT;
    // A frame goes to a panel a chunk at a time through this, as a whole frame of DMA memory
    // (38 KB of internal RAM, which Wi-Fi needs) was held for good.
    tmpBuf = (uint8_t *)heap_caps_malloc(SEND_CHUNK, MALLOC_CAP_DMA);
}

// A busy wait, for one panel or both (second is GPIO_NUM_NC for one); after 100 s the
// panels are taken to be stuck, and the device restarts after blinking `blinks` times.
static void waitIdle(gpio_num_t first, gpio_num_t second, int blinks)
{
    ESP_LOGI(TAG, "%s", second == GPIO_NUM_NC ? "e-Paper busy..." : "e-Papers busy...");
    int idleTimer = 0;
    while (!(EpdIf::DigitalRead(first) == 1 && (second == GPIO_NUM_NC || EpdIf::DigitalRead(second) == 1))) {
        EpdIf::DelayMs(20);
        idleTimer += 20;
        if (idleTimer > 100000) {
            Device::getInstance().errorBlinkLED(blinks);
            esp_restart();
        }
    }
    if (second != GPIO_NUM_NC) EpdIf::DelayMs(20);
    ESP_LOGI(TAG, "%s", second == GPIO_NUM_NC ? "e-Paper ready." : "e-Papers ready.");
}

// Start recording a display job, after the one before has been done, so what the update
// decides from (what is shown, the panels' state) is settled. Jobs nest: the outermost
// beginJob and endJob bound the job.
void Epd::beginJob()
{
    if (xTaskGetCurrentTaskHandle() == EpdIf::displayTask) return;
    if (jobDepth++ > 0) return;
    waitJobs();
    jobOps.clear();
    EpdIf::job = &jobOps;
}

// Hand the job recorded to the display task, which does it while the caller goes on.
void Epd::endJob()
{
    if (xTaskGetCurrentTaskHandle() == EpdIf::displayTask) return;
    if (--jobDepth > 0) return;
    EpdIf::job = nullptr;
    if (jobOps.empty()) return;
    if (!jobReady) {
        EpdIf::waitHook = waitIdle;
        jobReady = xSemaphoreCreateBinary();
        jobDone = xSemaphoreCreateBinary();
        if (!jobReady || !jobDone ||
            xTaskCreate([](void *) {
                for (;;) {
                    xSemaphoreTake(jobReady, portMAX_DELAY);
                    EpdIf::runJob(jobOps);
                    xSemaphoreGive(jobDone);
                }
            }, "display", 4096, nullptr, uxTaskPriorityGet(nullptr), &EpdIf::displayTask) != pdPASS) {
            ESP_LOGE(TAG, "No display task; updating in place");
            if (jobReady) vSemaphoreDelete(jobReady);
            jobReady = nullptr;
            EpdIf::runJob(jobOps);
            return;
        }
    }
    jobInFlight = true;
    xSemaphoreGive(jobReady);
    if (synchronous) waitJobs();
}

// Wait until the display task has done the job it holds.
void Epd::waitJobs()
{
    if (!jobInFlight || xTaskGetCurrentTaskHandle() == EpdIf::displayTask) return;
    xSemaphoreTake(jobDone, portMAX_DELAY);
    jobInFlight = false;
}

bool Epd::updating() const
{
    return jobInFlight && uxSemaphoreGetCount(jobDone) == 0;
}

void Epd::activateDisplay(bool isLeft)
{
    if(isLeft)
    {
        reset_pin = reset_pin_left;
        dc_pin  = dc_pin_left;
        cs_pin  = cs_pin_left;
        busy_pin  = busy_pin_left; 
    }
    else
    {
        reset_pin = reset_pin_right;
        dc_pin  = dc_pin_right;
        cs_pin  = cs_pin_right;
        busy_pin  = busy_pin_right; 
    }
}

int Epd::Init(void) {
    finishRefresh();
    if (initSPI() != 0) {
        return -1;
    }
    InitNormalBoth();
    displaysPoweredOn = true;
    DisplayPowerTimer = esp_timer_get_time();
    return 0;
}

void Epd::SendCommand(unsigned char command) {
    DigitalWrite(dc_pin, 0);
    SpiTransfer(command,cs_pin);
}

void Epd::SendData(unsigned char data) {
    DigitalWrite(dc_pin, 1);
    SpiTransfer(data,cs_pin);
}

void Epd::WaitUntilIdle(void) {
    if (EpdIf::recording()) { EpdIf::recordWait(busy_pin, GPIO_NUM_NC, 4); return; }
    waitIdle(busy_pin, GPIO_NUM_NC, 4);
}

void Epd::Reset(void) {
    DigitalWrite(reset_pin, 0);
    DelayMs(10);
    DigitalWrite(reset_pin, 1);
    DelayMs(10);
}

UBYTE reverseByte(UBYTE b) {
    b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
    b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
    b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
    return b;
}


void Epd::Clear(bool isLeft) {
    finishRefresh();
    Job job(*this);
    initSPI();
    DelayMs(10);
    InitNormal(isLeft);
    activateDisplay(isLeft);
    SendCommand(0x13);  // Write new image data (B/W)
    for (int j = 0; j < height; j++) {
        for (int i = 0; i < width; i++) {
            SendData(0x00);  // All white (each bit = 1)
        }
    }

    SendCommand(0x12);  // Trigger display refresh
    WaitUntilIdle();
}

void Epd::Sleep(bool isLeft) {
    finishRefresh();
    Job job(*this);
    activateDisplay(isLeft);
    SendCommand(0x02); // POWER_OFF
    WaitUntilIdle();
    displaysPoweredOn = false;
    shutDownSPI();
}

void Epd::SleepBoth() {
    finishRefresh();
    Job job(*this);
    powerOffBoth();
}

void Epd::powerOffBoth()
{
    ESP_LOGI("EPD", "Shutting down displays...");
    activateDisplay(true);
    SendCommand(0x02); // POWER_OFF
    activateDisplay(false);
    SendCommand(0x02); // POWER_OFF
    WaitUntilIdleBoth();
    displaysPoweredOn = false;
    shutDownSPI();
}



void Epd::DeepSleep(bool isLeft) {
    finishRefresh();
    {
    Job job(*this);
    initSPI();
    DelayMs(10);
    activateDisplay(isLeft);
    SendCommand(0x02); // POWER_OFF
    WaitUntilIdle();
    SendCommand(0x07); // DEEP_SLEEP
    SendData(0xA5);
    shutDownSPI();
    // Out of deep sleep only through a reset, which the next update's initialization does.
    displaysPoweredOn = false;
    }
    waitJobs(); // asleep before the chip is
}



// The partial tables drive each pixel for PARTIAL_FRAMES frames (byte 1 of each row) at
// the panels' normal 50 Hz frame rate (PLL 0x07). While a held button repeats through a
// long list in an open menu or picker, which defer full refreshes, they use a faster
// frame rate and fewer frames, so an update takes about as long as the key repeat
// interval. This scrolls faster at the cost of contrast and ghosting, which the normal
// redraw on release and the full refresh on closing the menu clear. Part of each update's
// time is a fixed number of frames, which the faster frame rate shortens.
static const int PARTIAL_FRAMES = 0x14;
static const int NORMAL_PLL = 0x07;      // 50 Hz
static const int FAST_PLL = 0x0C;        // 100 Hz
static const int FAST_FRAME_MS = 10;
static const int MIN_FAST_FRAMES = 8;    // 80 ms of drive, as 4 frames at 50 Hz
static const int MAX_FAST_FRAMES = 40;

bool Epd::wantFastPartial() const
{
    Device &device = Device::getInstance();
    if (cleanupPartial) return false; // cleanups drive at normal length
    return deferFullRefresh && (fastRepeat || (device.buttonRepeating() && device.longList));
}

int Epd::wantedPartialFrames() const
{
    if (!wantFastPartial()) return PARTIAL_FRAMES;
    // Drive for about 60% of the interval, leaving the rest for the update's fixed frames.
    int frames = Device::getInstance().deviceSettings.repeatInterval * 6 / 10 / FAST_FRAME_MS;
    return std::max(MIN_FAST_FRAMES, std::min(MAX_FAST_FRAMES, frames));
}

// The table and frame rate the next update wants, as one number to compare with
// loadedPartialFrames.
int Epd::wantedPartialMode() const
{
    return wantedPartialFrames() + (wantFastPartial() ? 1000 : 0) + (cleanupPartial ? 2000 : 0);
}

void Epd::SetPartialLUT(void) {
    // Send partial update LUTs, with the frame count and rate the current updates want.
    int frames = wantedPartialFrames();
    const unsigned char *tables[] = {lut_20_LUTC_partial, lut_21_LUTWW_partial, lut_22_LUTKW_partial, lut_23_LUTWK_partial, lut_24_LUTKK_partial};
    if (cleanupPartial) {
        // Drive pixels staying white as if turning white, and staying black as if turning black.
        tables[1] = lut_22_LUTKW_partial;
        tables[4] = lut_23_LUTWK_partial;
    }
    for (int t = 0; t < 5; t++) {
        SendCommand(0x20 + t);
        for (int i = 0; i < sizeof(lut_20_LUTC_partial); ++i) SendData(i == 1 ? frames : tables[t][i]);
        for (int i = 0; i < 42 - sizeof(lut_20_LUTC_partial); ++i) SendData(0x00);
    }
    SendCommand(0x30); // PLL: the frame rate
    SendData(wantFastPartial() ? FAST_PLL : NORMAL_PLL);
    loadedPartialFrames = wantedPartialMode();
}

void Epd::SetFullLUT(void) {
    // Send full update LUTs
    SendCommand(0x20);
    for (int i = 0; i < sizeof(lut_20_LUTC_partial); ++i) SendData(lut_20_LUTC_full[i]);
    for (int i = 0; i < 42 - sizeof(lut_20_LUTC_partial); ++i) SendData(0x00);

    SendCommand(0x21);
    for (int i = 0; i < sizeof(lut_21_LUTWW_partial); ++i) SendData(lut_21_LUTWW_full[i]);
    for (int i = 0; i < 42 - sizeof(lut_21_LUTWW_partial); ++i) SendData(0x00);

    SendCommand(0x22);
    for (int i = 0; i < sizeof(lut_22_LUTKW_partial); ++i) SendData(lut_22_LUTKW_full[i]);
    for (int i = 0; i < 42 - sizeof(lut_22_LUTKW_partial); ++i) SendData(0x00);

    SendCommand(0x23);
    for (int i = 0; i < sizeof(lut_23_LUTWK_partial); ++i) SendData(lut_23_LUTWK_full[i]);
    for (int i = 0; i < 42 - sizeof(lut_23_LUTWK_partial); ++i) SendData(0x00);

    SendCommand(0x24);
    for (int i = 0; i < sizeof(lut_24_LUTKK_partial); ++i) SendData(lut_24_LUTKK_full[i]);
    for (int i = 0; i < 42 - sizeof(lut_24_LUTKK_partial); ++i) SendData(0x00);
}

void Epd::InitPartial(bool isLeft) {
    finishRefresh();
    activateDisplay(isLeft);
    Reset();

    initPhase1();
    DelayMs(10);
    WaitUntilIdle();
    initPhase2();  
    SetPartialLUT(); 

    //SetFullLUT();
    displaysPoweredOn = true;
    DisplayPowerTimer = esp_timer_get_time();
}

void Epd::InitPartialBoth() {
    finishRefresh();
    activateDisplay(true);
    
    Reset();
    initPhase1();
   

    activateDisplay(false);
    Reset();
    initPhase1();


    WaitUntilIdleBoth();

    activateDisplay(true);
    initPhase2();
    SetPartialLUT();
    activateDisplay(false);
    initPhase2();
    SetPartialLUT();
    displaysPoweredOn = true;
    DisplayPowerTimer = esp_timer_get_time();
}

void Epd::InitNormal(bool isLeft) {
    finishRefresh();
    activateDisplay(isLeft);
    Reset();

    initPhase1();
    DelayMs(10);
    WaitUntilIdle();
    initPhase2();  
    SetFullLUT(); 
    displaysPoweredOn = true;
    DisplayPowerTimer = esp_timer_get_time();
}

void Epd::initPhase1()
{
   SendCommand(0x01); // POWER SETTING
   SendData(0x03);
   SendData(0x17); // VGH=20V,VGL=-20V
   SendData(0x3f); // VDH=15V
   SendData(0x3f); // VDL=-15V
    SendData(0x03);
	

    if(reset_pin == reset_pin_left)
    {
        SendCommand(0x82); // vcom_DC setting
        SendData(Device::getInstance().deviceSettings.vcomLeft);
    }
    else
    {    
        SendCommand(0x82); // vcom_DC setting
        SendData(Device::getInstance().deviceSettings.vcomRight);
    }

    SendCommand(0x06);
    SendData(0x17);
    SendData(0x17);
    SendData(0x3D);
    SendData(0x3C);

    SendCommand(0x30); // PLL: the frame rate; SetPartialLUT may change it
    SendData(NORMAL_PLL);

    SendCommand(0x52); //changed, added 
    SendData(0x02);//CONSIDER CHANGING

    SendCommand(0xE3); //changed, added 
    SendData(0x88);//CONSIDER CHANGING

    SendCommand(0x41); //set temperature offset so it doesn't slow down to a crawl when it's a bit cold
    SendData(0x07);

    SendCommand(0x04); // POWER ON
    DelayMs(10);
}

void Epd::initPhase2()
{
    SendCommand(0x00); // PANEL SETTING
    SendData(0x3F);
    SendData(0x09);

    SendCommand(0x61); // TRES
    SendData(0x02);    // source 648
    SendData(0x88);
    SendData(0x01);    // gate 480
    SendData(0xE0);

    SendCommand(0x15);
    SendData(0x00);

    SendCommand(0x50); // VCOM AND DATA INTERVAL SETTING
    if(Device::getInstance().deviceSettings.nightMode) SendData(0x38);
    else SendData(0x18);
    SendData(0x07);

    SendCommand(0x60); // TCON SETTING
    SendData(0x22);
}

void Epd::InitNormalBoth() {
    finishRefresh();
    loadedPartialFrames = 0;
    activateDisplay(true);
    
    Reset();
    initPhase1();
   

    activateDisplay(false);
    Reset();
    initPhase1();


    WaitUntilIdleBoth();

    activateDisplay(true);
    initPhase2();
    SetFullLUT();
    activateDisplay(false);
    initPhase2();
    SetFullLUT();

    displaysPoweredOn = true;
    DisplayPowerTimer = esp_timer_get_time();
}

void Epd::recordShown(bool isLeft, const unsigned char *image)
{
    unsigned char *&copy = shown[isLeft];
    if (!copy) copy = (unsigned char *)heap_caps_calloc(1, EPD_WIDTH * EPD_HEIGHT / 8, MALLOC_CAP_SPIRAM);
    if (copy && image) {
        for (size_t i = 0; i < EPD_WIDTH * EPD_HEIGHT / 8; i++) changedSinceCleanup += __builtin_popcount(copy[i] ^ image[i]);
        memcpy(copy, image, EPD_WIDTH * EPD_HEIGHT / 8);
    }
    updates++;
}

void Epd::DisplayPicture(bool isLeft, const UBYTE *blackimage) {
    finishRefresh();
    Job job(*this);
    (isLeft ? lastLeftBuffer : lastRightBuffer) = blackimage;
    recordShown(isLeft, blackimage);
    if (grayActive()) {
        // In gray, a panel's update is a gray turn of that panel: only the pixels that change
        // are driven, so a window needs no special handling.
        displayGray(isLeft ? blackimage : nullptr, isLeft ? nullptr : blackimage, false);
        return;
    }
    initSPI();
    DelayMs(10);

    activateDisplay(isLeft);
    bool isFlipped = isLeft;

    if(partialUpdatesRemaining[isLeft]==0)
    {
        InitNormal(isLeft);
        partialUpdatesRemaining[isLeft] = 5;
    }
    else
    {
        InitPartial(isLeft);
        partialUpdatesRemaining[isLeft]--;
    }

    SendCommand(0x13);  // New image data for B/W panel
    sendScreenBuffer(blackimage,isFlipped);
    SendCommand(0x12);  // Display refresh
    startedRefresh(isLeft, !isLeft, false, After::SleepOne);
}

// Send a frame, rotated half a turn for a flipped panel and inverted in dark mode, a chunk of
// rows at a time through tmpBuf.
void Epd::sendScreenBuffer(const unsigned char *screenBuffer, bool isFlipped)
{
    sendScreenBuffer(screenBuffer, isFlipped, Device::getInstance().deviceSettings.nightMode);
}

void Epd::sendScreenBuffer(const unsigned char *screenBuffer, bool isFlipped, bool invert)
{
    const int rowBytes = (int)width, rowCount = (int)height;
    const int chunkRows = std::max(1, (int)SEND_CHUNK / rowBytes);
    DigitalWrite(dc_pin, 1);
    for (int first = 0; first < rowCount; first += chunkRows) {
        int rows = std::min(chunkRows, rowCount - first);
        for (int r = 0; r < rows; r++) {
            int j = first + r;
            uint8_t *out = tmpBuf + r * rowBytes;
            if (isFlipped) {
                const unsigned char *in = screenBuffer + (rowCount - 1 - j) * rowBytes;
                for (int i = 0; i < rowBytes; i++) out[i] = reverseByte(in[rowBytes - 1 - i]);
            }
            else memcpy(out, screenBuffer + j * rowBytes, rowBytes);
            if (invert)
                for (int i = 0; i < rowBytes; i++) out[i] = ~out[i];
        }
        SpiTransfer(tmpBuf, cs_pin, rows * rowBytes * 8); // length in bits
    }
}

bool Epd::uiActive() const
{
    Device &device = Device::getInstance();
    return device.state == Device::State::Menu || device.reader->state == Reader::State::BookMarkMenu;
}

// Whether this update refreshes fully. It does when the count of partial updates runs out
// or a full refresh was forced, unless full refreshes are deferred, and in sunlight mode
// outside books when its setting asks. While the interface is active, a full refresh that
// comes due is done as a cleanup partial update instead.
bool Epd::chooseFullRefresh(bool sunlightApplies)
{
    if (autoCleanup) { cleanupPartial = false; autoCleanup = false; }
    bool full = chooseFullOrCleanup(sunlightApplies);
    if (full || cleanupPartial) changedSinceCleanup = 0;
    return full;
}

// The choice itself; chooseFullRefresh also notes when every pixel is driven.
bool Epd::chooseFullOrCleanup(bool sunlightApplies)
{
    Device &device = Device::getInstance();
    if (idleFullRefresh) return true;
    if (fullRefreshNext) {
        fullRefreshNext = false;
        idleRefreshPending = false;
        return true;
    }
    if (sunlightApplies && device.state != Device::State::Reading && device.deviceSettings.sunlightMode && device.deviceSettings.sunlightFullRefresh) return true;
    bool due = partialUpdatesRemaining[true] == 0 && !(deferFullRefresh && !forcedFullRefresh);
    if (!uiActive()) {
        // The first update after the interface, such as a book page, takes the full refresh
        // the interface owes.
        due = due || idleRefreshPending;
        if (due) idleRefreshPending = false;
        return due;
    }
    idleRefreshPending = true;
    if (due) {
        cleanupPartial = autoCleanup = true;
        partialUpdatesRemaining[true] = device.deviceSettings.displayRefresh;
        forcedFullRefresh = forcedDoubleRefresh = false;
    }
    return false;
}

// Before the displays power down, clean up what partial updates in the interface left, with
// a cleanup update rather than a full refresh's flash. A few small changes, such as moving
// the selection once, leave too little to be worth it.
void Epd::refreshIdle()
{
    if (!idleRefreshPending || !uiActive() || !lastLeftBuffer || !lastRightBuffer) return;
    bool clean = changedSinceCleanup >= IDLE_CLEANUP_PIXELS;
    ESP_LOGI(TAG, "Idle: %ld pixels changed since the last cleanup%s", changedSinceCleanup, clean ? "; cleaning up" : "");
    if (!clean) return;
    cleanupPartial = true;
    DisplayPictureBoth(lastLeftBuffer, lastRightBuffer);
    cleanupPartial = false;
    idleRefreshPending = false;
}

// Record a refresh started on the left panel, the right, or both, and what is to follow it.
void Epd::startedRefresh(bool left, bool right, bool partial, After after)
{
    refreshInFlight = true;
    inFlightLeft = left;
    inFlightRight = right;
    inFlightPartial = partial;
    afterRefresh = after;
    // A job records the wait and what follows at once; the display task does them.
    if (synchronous || EpdIf::recording()) finishInFlight();
}

// Wait for the refresh in flight to finish, then do what was to follow it.
void Epd::finishRefresh()
{
    // Within a job, what it records is done in order anyway.
    if (EpdIf::recording()) return;
    waitJobs();
    finishInFlight();
}

// Wait for a refresh started and do what was to follow it: recorded, within a job.
void Epd::finishInFlight()
{
    if (!refreshInFlight) return;
    refreshInFlight = false;
    if (inFlightLeft && inFlightRight) WaitUntilIdleBoth();
    else {
        activateDisplay(inFlightLeft);
        WaitUntilIdle();
    }
    if (inFlightPartial) SendCommand(0x92); // PARTIAL OUT
    After after = afterRefresh;
    afterRefresh = After::Nothing;
    if (after == After::SleepBoth) SleepBoth();
    else if (after == After::SleepOne) Sleep(inFlightLeft);
}

void Epd::forceRefresh(void)
{
    this->forcedFullRefresh = true;
    this->partialUpdatesRemaining[0] = 0;
    this->partialUpdatesRemaining[1] = 0;
}

void Epd::forceDoubleRefresh()
{
    this->forcedDoubleRefresh = true;
    this->forcedFullRefresh = true;
    this->partialUpdatesRemaining[0] = 0;
    this->partialUpdatesRemaining[1] = 0;
}

void Epd::DisplayPictureBoth(const unsigned char *leftScreenBuffer, const unsigned char *rightScreenBuffer)
{
    finishRefresh();
    Job job(*this);
    if (grayActive()) {
        lastLeftBuffer = leftScreenBuffer;
        lastRightBuffer = rightScreenBuffer;
        recordShown(true, leftScreenBuffer);
        recordShown(false, rightScreenBuffer);
        bool full = chooseFullRefresh(true);
        if (full) {
            if(!forcedDoubleRefresh) partialUpdatesRemaining[true] = Device::getInstance().deviceSettings.displayRefresh;
            forcedDoubleRefresh = forcedFullRefresh = quickMode = false;
        } else if (partialUpdatesRemaining[true] > 0) partialUpdatesRemaining[true]--;
        displayGray(leftScreenBuffer, rightScreenBuffer, full);
        return;
    }
    lastLeftBuffer = leftScreenBuffer;
    lastRightBuffer = rightScreenBuffer;
    recordShown(true, leftScreenBuffer);
    recordShown(false, rightScreenBuffer);
    initSPI();
    DelayMs(10);

    DisplayPowerTimer = esp_timer_get_time();
    if(Device::getInstance().state!=Device::State::Menu && Device::getInstance().reader->state!=Reader::State::BookMarkMenu) quickMode = false;
    if(chooseFullRefresh(true))
    {
        InitNormalBoth();
        if(!forcedDoubleRefresh) partialUpdatesRemaining[true] = Device::getInstance().deviceSettings.displayRefresh;
        forcedDoubleRefresh = false;
        forcedFullRefresh = false;
        quickMode = false;
    }
    else if(quickMode==false || displaysPoweredOn == false || loadedPartialFrames != wantedPartialMode())
    {
        InitPartialBoth();
        if(partialUpdatesRemaining[true]>0) partialUpdatesRemaining[true]--;
        if(Device::getInstance().state==Device::State::Menu || Device::getInstance().reader->state==Reader::State::BookMarkMenu) quickMode = true;
    }
    else if(quickMode==true)
    {
        if(partialUpdatesRemaining[true]>0) partialUpdatesRemaining[true]--;
        if(Device::getInstance().state==Device::State::Menu || Device::getInstance().reader->state==Reader::State::BookMarkMenu) quickMode = true;
    }
    
    activateDisplay(true);
    SendCommand(0x13);  // New image data for B/W panel
    sendScreenBuffer(leftScreenBuffer,true);
    SendCommand(0x12);  // Display refresh

    activateDisplay(false);
    SendCommand(0x13);  // New image data for B/W panel
    sendScreenBuffer(rightScreenBuffer,false);
    SendCommand(0x12);  // Display refresh
    bool sleep = (Device::getInstance().state!=Device::State::Menu && Device::getInstance().reader->state!=Reader::State::BookMarkMenu) || Device::getInstance().deviceSettings.sunlightMode;
    startedRefresh(true, true, false, sleep ? After::SleepBoth : After::Nothing);
}




void Epd::DisplayPictureBoth(const unsigned char *leftScreenBuffer, const unsigned char *rightScreenBuffer,std::function<void()> callback )
{
    finishRefresh();
    if (grayActive()) {
        DisplayPictureBoth(leftScreenBuffer, rightScreenBuffer);
        callback();
        return;
    }
    beginJob();
    lastLeftBuffer = leftScreenBuffer;
    lastRightBuffer = rightScreenBuffer;
    recordShown(true, leftScreenBuffer);
    recordShown(false, rightScreenBuffer);
    initSPI();
    DelayMs(10);

    if(chooseFullRefresh(true))
    {
        InitNormalBoth();
        if(!forcedDoubleRefresh) partialUpdatesRemaining[true] = Device::getInstance().deviceSettings.displayRefresh;
        forcedDoubleRefresh = false;
        forcedFullRefresh = false;
    }
    else
    {
        InitPartialBoth();
        if(partialUpdatesRemaining[true]>0) partialUpdatesRemaining[true]--;
    }
    activateDisplay(true);
    SendCommand(0x13);  // New image data for B/W panel
    sendScreenBuffer(leftScreenBuffer,true);
    SendCommand(0x12);  // Display refresh

    activateDisplay(false);
    SendCommand(0x13);  // New image data for B/W panel
    sendScreenBuffer(rightScreenBuffer,false);
    SendCommand(0x12);  // Display refresh
    startedRefresh(true, true, false, After::SleepBoth);
    endJob();
    callback(); // while the panels refresh
}




void Epd::WaitUntilIdleBoth(std::function<void()> callback)
{
    callback();
    WaitUntilIdleBoth();
}



void Epd::WaitUntilIdleBoth(void)
{
    if (EpdIf::recording()) { EpdIf::recordWait(BUSY_PIN_LEFT, BUSY_PIN_RIGHT, 3); return; }
    waitIdle(BUSY_PIN_LEFT, BUSY_PIN_RIGHT, 3);
}


void Epd::DisplayPicturePartial(bool isLeft, const UBYTE *blackimage,
                                int partialMinX, int partialMinY,
                                int partialMaxX, int partialMaxY) {
    finishRefresh();
    Job job(*this);
    (isLeft ? lastLeftBuffer : lastRightBuffer) = blackimage;
    recordShown(isLeft, blackimage);
    if (grayActive()) {
        // In gray, a panel's update is a gray turn of that panel: only the pixels that change
        // are driven, so a window needs no special handling.
        displayGray(isLeft ? blackimage : nullptr, isLeft ? nullptr : blackimage, false);
        return;
    }
    initSPI();
    DelayMs(10);

        DisplayPowerTimer = esp_timer_get_time();
         ESP_LOGI("display", "partial updates remaining: %d",partialUpdatesRemaining[true]);
    if(Device::getInstance().state!=Device::State::Menu && Device::getInstance().reader->state!=Reader::State::BookMarkMenu) quickMode = false;
    if(chooseFullRefresh(false))
    {
        InitNormalBoth();
        if(!forcedDoubleRefresh) partialUpdatesRemaining[true] = Device::getInstance().deviceSettings.displayRefresh;
        forcedDoubleRefresh = false;
        forcedFullRefresh = false;
        quickMode = false;
    }
    else if(quickMode==false || displaysPoweredOn == false || loadedPartialFrames != wantedPartialMode())
    {
        InitPartialBoth();
        if(partialUpdatesRemaining[true]>0) partialUpdatesRemaining[true]--;
        if(Device::getInstance().state==Device::State::Menu || Device::getInstance().reader->state==Reader::State::BookMarkMenu) quickMode = true;
    }
    else if(quickMode==true)
    {
        if(partialUpdatesRemaining[true]>0) partialUpdatesRemaining[true]--;
        if(Device::getInstance().state==Device::State::Menu || Device::getInstance().reader->state==Reader::State::BookMarkMenu) quickMode = true;
    }
    
    
    activateDisplay(isLeft);
    const bool isFlipped = isLeft;      // same rule as DisplayPicture
    const int pixelWidth  = width * 8;  // width = bytes/line
    const int pixelHeight = height;

    // ---- transform coordinates for 180° flip ----
    int partialMinY_new = EPD_HEIGHT - partialMaxX;
    int partialMaxY_new = EPD_HEIGHT - partialMinX;
    partialMinX = EPD_WIDTH - partialMaxY;
    partialMaxX = EPD_WIDTH - partialMinY;
    partialMinY = partialMinY_new;
    partialMaxY = partialMaxY_new;

    // ---- clamp to valid bounds ----
    if (partialMinX < 0) partialMinX = 0;
    if (partialMinY < 0) partialMinY = 0;
    if (partialMaxX >= pixelWidth)  partialMaxX = pixelWidth  - 1;
    if (partialMaxY >= pixelHeight) partialMaxY = pixelHeight - 1;
    if (partialMinX > partialMaxX || partialMinY > partialMaxY) return;

    // ---- align X to byte boundaries ----
    int x0 = partialMinX & ~7;
    int x1 = partialMaxX | 7;
    if (x1 >= pixelWidth) x1 = pixelWidth - 1;

    // ---- map to physical coords ----
    int physX0, physX1, physY0, physY1;
    if (!isFlipped) {
        physX0 = x0;                         physX1 = x1;
        physY0 = partialMinY;                physY1 = partialMaxY;
    } else {
        physX0 = (pixelWidth  - 1) - x1;     physX1 = (pixelWidth  - 1) - x0;
        physY0 = (pixelHeight - 1) - partialMaxY;
        physY1 = (pixelHeight - 1) - partialMinY;
    }

    // ---- enter partial mode & set window ----
    SendCommand(0x91); // PARTIAL IN
    SendCommand(0x90); // PARTIAL WINDOW
    SendData(physX0 >> 8); SendData(physX0 & 0xFF);
    SendData(physX1 >> 8); SendData(physX1 & 0xFF);
    SendData(physY0 >> 8); SendData(physY0 & 0xFF);
    SendData(physY1 >> 8); SendData(physY1 & 0xFF);
    SendData(0x01);

    // ---- Send the window a few kilobytes at a time, since DMA memory for a whole page
    // is often unavailable. ----
    const int nBytesPerLine = (physX1 - physX0 + 1) / 8;
    const int nLines        = (physY1 - physY0 + 1);
    const int chunkLines    = std::max(1, std::min(nLines, 4096 / nBytesPerLine));

    uint8_t *tmpBuf = (uint8_t *)heap_caps_malloc(chunkLines * nBytesPerLine, MALLOC_CAP_DMA);
    if (!tmpBuf) {
        ESP_LOGE("epd", "Out of memory in DisplayPicturePartial");
        SendCommand(0x92); // PARTIAL OUT
        return;
    }

    SendCommand(0x13); // write B/W RAM
    DigitalWrite(dc_pin, 1);
    for (int first = 0; first < nLines; first += chunkLines) {
        int lines = std::min(chunkLines, nLines - first);
        // ---- copy + flip into tmpBuf ----
        for (int line = 0; line < lines; ++line) {
            int yPhys = physY0 + first + line;
            if (!isFlipped) {
                int ySrc = yPhys;
                int xByteSrc0 = x0 / 8;
                memcpy(&tmpBuf[line * nBytesPerLine],
                       &blackimage[ySrc * width + xByteSrc0],
                       nBytesPerLine);
            } else {
                int ySrc = (pixelHeight - 1) - yPhys;
                int xByteSrcStart = x1 / 8;
                for (int k = 0; k < nBytesPerLine; ++k) {
                    UBYTE b = blackimage[ySrc * width + (xByteSrcStart - k)];
                    tmpBuf[line * nBytesPerLine + k] = reverseByte(b);
                }
            }
        }
        SpiTransfer(tmpBuf, cs_pin, lines * nBytesPerLine * 8); // length in bits
    }
    free(tmpBuf);

    // ---- refresh ----
    SendCommand(0x12); // REFRESH
    bool sleep = Device::getInstance().state!=Device::State::Menu && Device::getInstance().reader->state!=Reader::State::BookMarkMenu;
    startedRefresh(isLeft, !isLeft, true, sleep ? After::SleepBoth : After::Nothing);
}

void Epd::DisplayPicturePartialFast(bool isLeft, const UBYTE *blackimage,
                                    int partialMinX, int partialMinY,
                                    int partialMaxX, int partialMaxY) {
    finishRefresh();
    Job job(*this);
    (isLeft ? lastLeftBuffer : lastRightBuffer) = blackimage;
    recordShown(isLeft, blackimage);
    if (grayActive()) {
        // In gray, a panel's update is a gray turn of that panel: only the pixels that change
        // are driven, so a window needs no special handling.
        displayGray(isLeft ? blackimage : nullptr, isLeft ? nullptr : blackimage, false);
        return;
    }
    initSPI();
    DelayMs(10);

    activateDisplay(isLeft);

    const bool isFlipped = isLeft;      // same rule as DisplayPicture
    const int pixelWidth  = width * 8;  // width = bytes/line
    const int pixelHeight = height;

    // ---- transform coordinates for 180° flip ----
    int partialMinY_new = EPD_HEIGHT - partialMaxX;
    int partialMaxY_new = EPD_HEIGHT - partialMinX;
    partialMinX = EPD_WIDTH - partialMaxY;
    partialMaxX = EPD_WIDTH - partialMinY;
    partialMinY = partialMinY_new;
    partialMaxY = partialMaxY_new;

    // ---- clamp to valid bounds ----
    if (partialMinX < 0) partialMinX = 0;
    if (partialMinY < 0) partialMinY = 0;
    if (partialMaxX >= pixelWidth)  partialMaxX = pixelWidth  - 1;
    if (partialMaxY >= pixelHeight) partialMaxY = pixelHeight - 1;
    if (partialMinX > partialMaxX || partialMinY > partialMaxY) return;

    // ---- align X to byte boundaries ----
    int x0 = partialMinX & ~7;
    int x1 = partialMaxX | 7;
    if (x1 >= pixelWidth) x1 = pixelWidth - 1;

    // ---- map to physical coords ----
    int physX0, physX1, physY0, physY1;
    if (!isFlipped) {
        physX0 = x0;                         physX1 = x1;
        physY0 = partialMinY;                physY1 = partialMaxY;
    } else {
        physX0 = (pixelWidth  - 1) - x1;     physX1 = (pixelWidth  - 1) - x0;
        physY0 = (pixelHeight - 1) - partialMaxY;
        physY1 = (pixelHeight - 1) - partialMinY;
    }

    // ---- enter partial mode & set window ----
    SendCommand(0x91); // PARTIAL IN
    SendCommand(0x90); // PARTIAL WINDOW
    SendData(physX0 >> 8); SendData(physX0 & 0xFF);
    SendData(physX1 >> 8); SendData(physX1 & 0xFF);
    SendData(physY0 >> 8); SendData(physY0 & 0xFF);
    SendData(physY1 >> 8); SendData(physY1 & 0xFF);
    SendData(0x01);

    // ---- Send the window a few kilobytes at a time, since DMA memory for a whole page
    // is often unavailable. ----
    const int nBytesPerLine = (physX1 - physX0 + 1) / 8;
    const int nLines        = (physY1 - physY0 + 1);
    const int chunkLines    = std::max(1, std::min(nLines, 4096 / nBytesPerLine));

    uint8_t *tmpBuf = (uint8_t *)heap_caps_malloc(chunkLines * nBytesPerLine, MALLOC_CAP_DMA);
    if (!tmpBuf) {
        ESP_LOGE("epd", "Out of memory in DisplayPicturePartial");
        SendCommand(0x92); // PARTIAL OUT
        return;
    }

    SendCommand(0x13); // write B/W RAM
    DigitalWrite(dc_pin, 1);
    for (int first = 0; first < nLines; first += chunkLines) {
        int lines = std::min(chunkLines, nLines - first);
        // ---- copy + flip into tmpBuf ----
        for (int line = 0; line < lines; ++line) {
            int yPhys = physY0 + first + line;
            if (!isFlipped) {
                int ySrc = yPhys;
                int xByteSrc0 = x0 / 8;
                memcpy(&tmpBuf[line * nBytesPerLine],
                       &blackimage[ySrc * width + xByteSrc0],
                       nBytesPerLine);
            } else {
                int ySrc = (pixelHeight - 1) - yPhys;
                int xByteSrcStart = x1 / 8;
                for (int k = 0; k < nBytesPerLine; ++k) {
                    UBYTE b = blackimage[ySrc * width + (xByteSrcStart - k)];
                    tmpBuf[line * nBytesPerLine + k] = reverseByte(b);
                }
            }
        }
        SpiTransfer(tmpBuf, cs_pin, lines * nBytesPerLine * 8); // length in bits
    }
    free(tmpBuf);

    // ---- refresh ----
    SendCommand(0x12); // REFRESH
    startedRefresh(isLeft, !isLeft, true, After::Nothing);
}

bool Epd::grayActive() const
{
    const Device &device = Device::getInstance();
    return device.renderSettings.grayText || device.deviceSettings.grayMenus;
}

// What the panels show in gray, a frame for each: the next turn's starting point. Null until
// a gray update has drawn the panel, whose next update is then full.
static unsigned char *grayShown[2] = {nullptr, nullptr};

const unsigned char *Epd::grayFrame(bool isLeft) const
{
    return grayActive() ? grayShown[isLeft] : nullptr;
}


void Epd::displayGray(const unsigned char *left, const unsigned char *right, bool full)
{
    Job job(*this);
    runGray(left, right, full);
    // As in black and white: the panels are powered off after each update but the
    // interface's, which follow each other quickly, and after those too in sunlight mode;
    // never while a held button repeats, whose updates follow each other more quickly still.
    Device &device = Device::getInstance();
    if (!device.buttonRepeating() && (!uiActive() || device.deviceSettings.sunlightMode)) powerOffBoth();
}

void Epd::runGray(const unsigned char *left, const unsigned char *right, bool full)
{
    initSPI();
    DelayMs(10);
    DisplayPowerTimer = esp_timer_get_time();
    static unsigned char *old = nullptr, *fresh = nullptr;
    if (!old) old = (unsigned char *)heap_caps_malloc(PLANE_BYTES, MALLOC_CAP_SPIRAM);
    if (!fresh) fresh = (unsigned char *)heap_caps_malloc(PLANE_BYTES, MALLOC_CAP_SPIRAM);
    for (int side = 0; side < 2; side++)
        if (!grayShown[side]) {
            grayShown[side] = (unsigned char *)heap_caps_calloc(1, FRAME_BYTES, MALLOC_CAP_SPIRAM);
            full = true;
        }
    if (!old || !fresh || !grayShown[0] || !grayShown[1]) return;
    // In dark mode each page's levels are inverted here, white for black and light gray for
    // dark: every pass below works from the levels the panels are to show, and sends its
    // planes as they are, since most are masks of the pixels to drive rather than pages.
    static unsigned char *inverted[2] = {nullptr, nullptr};
    if (Device::getInstance().deviceSettings.nightMode) {
        const unsigned char *given[2] = {right, left};
        for (int side = 0; side < 2; side++) {
            if (!given[side]) continue;
            if (!inverted[side]) inverted[side] = (unsigned char *)heap_caps_malloc(FRAME_BYTES, MALLOC_CAP_SPIRAM);
            if (!inverted[side]) return;
            for (size_t i = 0; i < FRAME_BYTES; i++) inverted[side][i] = ~given[side][i];
        }
        if (left) left = inverted[1];
        if (right) right = inverted[0];
    }
    const GrayTiming &t = grayTiming;
    // Each table: one phase at a level (0x40 toward black, 0x80 toward white) for frames,
    // then a frame at ground.
    auto table = [&](unsigned char command, int frames, unsigned char level) {
        SendCommand(command);
        unsigned char row[6] = {(unsigned char)(frames ? level : 0x00), (unsigned char)std::max(frames, 1), 0x01, 0x00, 0x00, 0x01};
        for (unsigned char b : row) SendData(b);
        for (int i = 0; i < 42 - 6; i++) SendData(0x00);
    };
    auto tables = [&](int ww, unsigned char wwLevel, int kw, int wk, int kk, unsigned char kkLevel) {
        table(0x20, 0, 0);          // VCOM at ground
        table(0x21, ww, wwLevel);
        table(0x22, kw, 0x40);
        table(0x23, wk, 0x40);
        table(0x24, kk, kkLevel);
    };
    auto pass = [&](bool isLeft, const unsigned char *oldPlane, const unsigned char *newPlane) {
        activateDisplay(isLeft);
        SendCommand(0x10);
        sendScreenBuffer(oldPlane, isLeft, false);
        SendCommand(0x13);
        sendScreenBuffer(newPlane, isLeft, false);
        SendCommand(0x12);
    };
    // Either page may be null, for a panel left as it is.
    const unsigned char *pages[2] = {right, left};   // indexed by isLeft
    std::vector<bool> sides;
    for (bool isLeft : {true, false})
        if (pages[isLeft]) sides.push_back(isLeft);
    if (sides.empty()) return;
    auto waitSides = [&]() {
        if (sides.size() == 2) WaitUntilIdleBoth();
        else { activateDisplay(sides[0]); WaitUntilIdle(); }
    };
    // A turn that would take away dense ink, such as leaving an engraving or a large picture,
    // is a full update: a turn leaves a ghost of it. Text's ink covers far less of a panel.
    if (!full)
        for (bool isLeft : sides) {
            const unsigned char *page = pages[isLeft], *shownPage = grayShown[isLeft];
            long leaving = 0;
            for (size_t i = 0; i < PLANE_BYTES; i++) {
                unsigned char changed = (page[i] ^ shownPage[i]) | (page[PLANE_BYTES + i] ^ shownPage[PLANE_BYTES + i]);
                leaving += __builtin_popcount(changed & (shownPage[i] | shownPage[PLANE_BYTES + i]));
            }
            if (leaving > (long)PLANE_BYTES * 8 / DENSE_INK) {
                ESP_LOGI(TAG, "gray turn leaves %ld inked pixels; updating fully", leaving);
                full = true;
            }
        }
    // A page with no grays, such as an engraving's splash or a black-and-white menu, takes the
    // black-and-white full waveform (our own full update, whose gray pass it then skips):
    // Good Display's tables leave black dither faint.
    bool pagesGray = false;
    for (bool isLeft : sides)
        for (size_t i = 0; i < PLANE_BYTES && !pagesGray; i++)
            pagesGray = pages[isLeft][i] != pages[isLeft][PLANE_BYTES + i];
    if (full && pagesGray && grayTiming.mode != GrayTiming::Ours) {
        // Good Display's 4-gray tables, as Waveshare's EPD_4in2.c (MIT) loads them for the
        // UC8176: every pixel shaken white and black, ending black; then black pixels driven
        // on and the rest toward white; then each level settled, the grays from black by short
        // alternating pulses. Each table is our order's: white, light, dark, black.
        static const unsigned char gdVcom[42] = {
            0x00, 0x0A, 0x00, 0x00, 0x00, 0x01, 0x60, 0x14, 0x14, 0x00, 0x00, 0x01,
            0x00, 0x14, 0x00, 0x00, 0x00, 0x01, 0x00, 0x13, 0x0A, 0x01, 0x00, 0x01};
        static const unsigned char gdWhite[42] = {
            0x40, 0x0A, 0x00, 0x00, 0x00, 0x01, 0x90, 0x14, 0x14, 0x00, 0x00, 0x01,
            0x10, 0x14, 0x0A, 0x00, 0x00, 0x01, 0xA0, 0x13, 0x01, 0x00, 0x00, 0x01};
        static const unsigned char gdLight[42] = {
            0x40, 0x0A, 0x00, 0x00, 0x00, 0x01, 0x90, 0x14, 0x14, 0x00, 0x00, 0x01,
            0x00, 0x14, 0x0A, 0x00, 0x00, 0x01, 0x99, 0x0B, 0x04, 0x04, 0x01, 0x01};
        static const unsigned char gdDark[42] = {
            0x40, 0x0A, 0x00, 0x00, 0x00, 0x01, 0x90, 0x14, 0x14, 0x00, 0x00, 0x01,
            0x00, 0x14, 0x0A, 0x00, 0x00, 0x01, 0x99, 0x0C, 0x01, 0x03, 0x04, 0x01};
        static const unsigned char gdBlack[42] = {
            0x80, 0x0A, 0x00, 0x00, 0x00, 0x01, 0x90, 0x14, 0x14, 0x00, 0x00, 0x01,
            0x20, 0x14, 0x0A, 0x00, 0x00, 0x01, 0x50, 0x13, 0x01, 0x00, 0x00, 0x01};
        // The grays' last group (white, black, white, black frames) and black's last pulse
        // come from grayTiming, for tuning on the panels.
        unsigned char light[42], dark[42], black[42];
        memcpy(light, gdLight, 42);
        memcpy(dark, gdDark, 42);
        memcpy(black, gdBlack, 42);
        for (int f = 0; f < 4; f++) {
            light[19 + f] = grayTiming.gdLight[f];
            dark[19 + f] = grayTiming.gdDark[f];
        }
        black[19] = grayTiming.gdBlack;
        const unsigned char *gd[5] = {gdVcom, gdWhite, light, dark, black};
        if (sides.size() == 2) InitNormalBoth();
        else InitNormal(sides[0]);
        for (bool isLeft : sides) {
            activateDisplay(isLeft);
            for (int n = 0; n < 5; n++) {
                SendCommand(0x20 + n);
                for (int b = 0; b < 42; b++) SendData(gd[n][b]);
            }
            SendCommand(0x30);
            SendData(grayTiming.mode == GrayTiming::GoodDisplay ? FAST_PLL : NORMAL_PLL);
            pass(isLeft, pages[isLeft] + PLANE_BYTES, pages[isLeft]);
        }
        waitSides();
    } else if (full) {
        // The black pixels with the full waveform, as a black-and-white page is drawn (a
        // single pulse toward black leaves fine detail faint), the rest white; then the gray
        // pixels alone from white to their levels.
        if (sides.size() == 2) InitNormalBoth();
        else InitNormal(sides[0]);
        for (bool isLeft : sides) {
            const unsigned char *page = pages[isLeft];
            for (size_t i = 0; i < PLANE_BYTES; i++) fresh[i] = page[i] & page[PLANE_BYTES + i];
            activateDisplay(isLeft);
            SendCommand(0x13);
            sendScreenBuffer(fresh, isLeft, false);
            SendCommand(0x12);
        }
        waitSides();
        bool anyGray = false;
        for (bool isLeft : sides) {
            const unsigned char *page = pages[isLeft];
            for (size_t i = 0; i < PLANE_BYTES; i++) {
                old[i] = page[PLANE_BYTES + i] & ~page[i];   // light: KW
                fresh[i] = page[i] & ~page[PLANE_BYTES + i]; // dark: WK
                anyGray = anyGray || old[i] || fresh[i];
            }
            if (!anyGray) continue;
            activateDisplay(isLeft);
            initPhase2();
            tables(0, 0, t.light, t.dark, 0, 0);
            pass(isLeft, old, fresh);
        }
        waitSides();
    } else {
        if (sides.size() == 2) InitPartialBoth();
        else InitPartial(sides[0]);
        // The turns' frame rate: 50 Hz, or 100 Hz for turns in half the time, half as strong.
        for (bool isLeft : sides) {
            activateDisplay(isLeft);
            SendCommand(0x30);
            SendData(grayTiming.fastTurns ? FAST_PLL : NORMAL_PLL);
        }
        // When no changed pixel goes to a gray, as with a progress bar or a black-and-white
        // menu, one pass does: those going white driven toward white (KW), those going black
        // toward black (WK), from whatever level they were at.
        bool toGray = false;
        for (bool isLeft : sides) {
            const unsigned char *page = pages[isLeft], *shownPage = grayShown[isLeft];
            for (size_t i = 0; i < PLANE_BYTES && !toGray; i++) {
                unsigned char changed = (page[i] ^ shownPage[i]) | (page[PLANE_BYTES + i] ^ shownPage[PLANE_BYTES + i]);
                toGray = (page[i] ^ page[PLANE_BYTES + i]) & changed;
            }
        }
        if (!toGray) {
            for (bool isLeft : sides) {
                const unsigned char *page = pages[isLeft], *shownPage = grayShown[isLeft];
                for (size_t i = 0; i < PLANE_BYTES; i++) {
                    unsigned char changed = (page[i] ^ shownPage[i]) | (page[PLANE_BYTES + i] ^ shownPage[PLANE_BYTES + i]);
                    old[i] = ~page[i] & changed;      // to white
                    fresh[i] = page[i] & changed;     // to black
                }
                activateDisplay(isLeft);
                table(0x20, 0, 0);
                table(0x21, 0, 0);
                table(0x22, t.clear, 0x80);
                table(0x23, t.black, 0x40);
                table(0x24, 0, 0);
                pass(isLeft, old, fresh);
            }
            waitSides();
        } else {
        // Pass 1: the pixels whose level changes toward white, each by as much as its old
        // level needs, the old level choosing the table (its high bit as old data, its low as
        // new): black for clear frames, the grays for clearLight and clearDark, white not at
        // all. Driven alike, grays came out whiter than white, and white pixels, driven at
        // all, fell short of black in the next pass: either way the old page showed through.
        for (bool isLeft : sides) {
            const unsigned char *page = pages[isLeft], *shownPage = grayShown[isLeft];
            for (size_t i = 0; i < PLANE_BYTES; i++) {
                unsigned char changed = (page[i] ^ shownPage[i]) | (page[PLANE_BYTES + i] ^ shownPage[PLANE_BYTES + i]);
                old[i] = shownPage[PLANE_BYTES + i] & changed;
                fresh[i] = shownPage[i] & changed;
            }
            activateDisplay(isLeft);
            table(0x20, 0, 0);
            table(0x21, 0, 0);
            table(0x22, t.clearLight, 0x80);
            table(0x23, t.clearDark, 0x80);
            table(0x24, t.clear, 0x80);
            pass(isLeft, old, fresh);
        }
        waitSides();
        // Pass 2: those pixels from white to their levels; the others not driven at all.
        for (bool isLeft : sides) {
            const unsigned char *page = pages[isLeft], *shownPage = grayShown[isLeft];
            for (size_t i = 0; i < PLANE_BYTES; i++) {
                unsigned char changed = (page[i] ^ shownPage[i]) | (page[PLANE_BYTES + i] ^ shownPage[PLANE_BYTES + i]);
                old[i] = page[PLANE_BYTES + i] & changed;
                fresh[i] = page[i] & changed;
            }
            activateDisplay(isLeft);
            tables(0, 0, t.light, t.dark, t.black, 0x40);
            pass(isLeft, old, fresh);
        }
        waitSides();
        }
    }
    if (left) memcpy(grayShown[1], left, FRAME_BYTES);
    if (right) memcpy(grayShown[0], right, FRAME_BYTES);
    loadedPartialFrames = 0;   // the partial tables are to be loaded again
    ESP_LOGI(TAG, "gray %s update", full ? "full" : "turn");
}
