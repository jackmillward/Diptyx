#ifndef EPD5IN83B_V2_H
#define EPD5IN83B_V2_H

#include "epdif.h"
#include <functional>

#ifdef __cplusplus
extern "C" {
#endif

// Display resolution
#define EPD_WIDTH       648
#define EPD_HEIGHT      480

typedef unsigned int    UWORD;
typedef unsigned char   UBYTE;
typedef unsigned long   UDOUBLE;

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus

class Epd : public EpdIf {
public:
    Epd();
    ~Epd();

    int  Init(void);
    void WaitUntilIdle(void);
    void WaitUntilIdleBoth(void);
    void WaitUntilIdleBoth(std::function<void()> callback);
    void Reset(void);
    void activateDisplay(bool isLeft);
    void DisplayPicture(bool isLeft, const UBYTE *blackimage);
    void DisplayPictureBoth(const unsigned char *leftScreenBuffer, const unsigned char *rightScreenBuffer);
    void DisplayPictureBoth(const unsigned char *leftScreenBuffer, const unsigned char *rightScreenBuffer,std::function<void()> callback);
    // Inverted in dark mode unless told otherwise (invert false: a gray pass's masks).
    void sendScreenBuffer(const unsigned char *screenBuffer, bool isFlipped, bool invert);
    void sendScreenBuffer(const unsigned char *screenBuffer, bool isFlipped);
    void SendCommand(unsigned char command);
    void SendData(unsigned char data);
    void InitPartial(bool isLeft);
    void InitNormal(bool isLeft);

    void initPhase1(void);
    void initPhase2(void);

    void InitPartialBoth();
    void InitNormalBoth();
    void SetPartialLUT(void);
    void SetFullLUT(void);
    void Sleep(bool isLeft);
    void SleepBoth();
    void powerOffBoth();   // SleepBoth's commands, within a job
    void DeepSleep(bool isLeft);
    void Clear(bool isLeft);
    void forceRefresh(void);
    // Four gray levels (frame.h): pages are shown in gray while either gray preference is on.
    // A full update draws the black pixels with the full waveform, as a black-and-white page
    // is drawn, the rest white; then a pass drives the gray pixels alone, KW toward black for
    // light frames and WK for dark (whiten is unused there).
    // A turn is two partial passes over the pixels that change: toward white for clear frames,
    // then from white to their levels. The frame counts are set from the console (graytiming).
    // Black takes 30 frames, as the full waveform's last phase does: at 20, a partial update's,
    // thin strokes came out faint in patches across the panel.
    // mode chooses a full update's waveform (console "graymode"): ours, or Good Display's
    // 4-gray tables at 100 Hz, as they were made, or at 50 Hz, twice the drive.
    struct GrayTiming {
        int light = 6, dark = 12, black = 30, whiten = 10, clear = 35;
        enum Mode { Ours, GoodDisplay, GoodDisplay50 } mode = GoodDisplay;
        // Good Display's grays: the last group's white, black, white, and black frames, and
        // black's last pulse (console "gdtiming").
        int gdLight[4] = {7, 4, 4, 1}, gdDark[4] = {8, 1, 3, 4}, gdBlack = 19;
        // Turns at 100 Hz, or 50 for twice the drive (console "grayturn 50|100").
        bool fastTurns = true;
        // A turn's clearing of the old grays (console "grayclear LIGHT DARK BLACK", black
        // being clear above).
        int clearLight = 10, clearDark = 20;
    } grayTiming;
    bool grayActive() const;
    void displayGray(const unsigned char *left, const unsigned char *right, bool full);
    void runGray(const unsigned char *left, const unsigned char *right, bool full);
    // The frame a panel shows in gray (frame.h), or null when none has been drawn.
    const unsigned char *grayFrame(bool isLeft) const;
    void DisplayPicturePartial(bool isLeft, const UBYTE *blackimage,int partialMinX,int partialMinY,int partialMaxX,int partialMaxY);
    void DisplayPicturePartialFast(bool isLeft, const UBYTE *blackimage,int partialMinX,int partialMinY,int partialMaxX,int partialMaxY);
    int partialUpdatesRemaining[2] = {0,0};
    // The buffers last sent to each panel.
    const unsigned char *lastLeftBuffer = nullptr;
    const unsigned char *lastRightBuffer = nullptr;
    // Copies of what was sent to each panel, for dumping what is displayed. The reader
    // goes on to render other pages into the buffers it sent.
    unsigned char *shown[2] = {nullptr, nullptr};
    void recordShown(bool isLeft, const unsigned char *image);
    // Pixels changed by partial updates since every pixel was last driven, by a full refresh
    // or a cleanup update; what ghosting partial updates leave grows with it.
    long changedSinceCleanup = 0;
    unsigned updates = 0; // display updates sent, so a caller can tell whether its screen is still shown
    // While this is set, updates stay partial rather than refreshing fully when the count
    // above runs out. forceRefresh still refreshes fully.
    bool deferFullRefresh = false;
    bool forcedFullRefresh = false; // forceRefresh was called since the last full refresh
    int loadedPartialFrames = 0;    // the partial table and frame rate the panels hold (wantedPartialMode), 0 for none
    bool wantFastPartial() const;
    // Display updates start the panels refreshing and return without waiting. Every panel
    // operation first waits for a refresh in flight and does what was to follow it
    // (leaving partial mode, powering the panels down). Set synchronous to have updates
    // wait as they finish, or call waitForRefresh to wait for the one in flight.
    bool synchronous = false;
    void waitForRefresh() { finishRefresh(); }
    void finishRefresh();
    void finishInFlight();
    // Every update is a job for the display task: recorded, with copies of what it sends,
    // by the code asking for it, then done while that code goes on (EpdIf::job). Job
    // brackets one; waitJobs waits until the task is done.
    void beginJob();
    void endJob();
    void waitJobs();
    // Whether the display task is still doing the last job: the panels do not yet show it.
    bool updating() const;
    struct Job {
        Epd &epd;
        Job(Epd &epd) : epd(epd) { epd.beginJob(); }
        ~Job() { epd.endJob(); }
    };
    enum class After { Nothing, SleepOne, SleepBoth };
    void startedRefresh(bool left, bool right, bool partial, After after);
    bool refreshInFlight = false;
    bool inFlightLeft = false, inFlightRight = false;
    bool inFlightPartial = false; // the panel in flight is in partial mode
    After afterRefresh = After::Nothing;
    // Set for one update to re-drive every pixel in the window, not just those that change,
    // restoring what fast updates left faint.
    bool cleanupPartial = false;
    // A held key repeating in something other than a long list, such as the note editor's typing,
    // which wants the fast waveform as long lists do.
    bool fastRepeat = false;
    // While the interface is active (a menu, the in-book menu), full refreshes are done as
    // cleanup partial updates instead, without the flash. The full refresh is owed until the
    // first update after the interface takes it, or refreshIdle cleans up when the interface
    // goes idle.
    bool uiActive() const;
    bool chooseFullRefresh(bool sunlightApplies);
    bool chooseFullOrCleanup(bool sunlightApplies);
    bool idleRefreshPending = false;
    bool idleFullRefresh = false; // set while refreshIdle redraws
    bool fullRefreshNext = false; // the next update takes the owed full refresh
    // For a press after which the screen is likely to be looked at for a while. The next
    // update refreshes fully if the interface owes a full refresh.
    void takeOwedRefresh() { if (idleRefreshPending) fullRefreshNext = true; }
    bool autoCleanup = false;     // cleanupPartial was set by chooseFullRefresh for one update
    void refreshIdle();
    int wantedPartialFrames() const;
    int wantedPartialMode() const;
    void forceDoubleRefresh();
    bool forcedDoubleRefresh = false;
    bool quickMode = false;
    bool displaysPoweredOn = false;
    int64_t DisplayPowerTimer = 0;

private:
    static const size_t SEND_CHUNK = 4096; // bytes of a frame sent to a panel at a time
    uint8_t *tmpBuf;     // DMA memory for them
    gpio_num_t reset_pin;
    gpio_num_t dc_pin;
    gpio_num_t cs_pin;
    gpio_num_t busy_pin;

    gpio_num_t reset_pin_left;
    gpio_num_t dc_pin_left;
    gpio_num_t cs_pin_left;
    gpio_num_t busy_pin_left;

    gpio_num_t reset_pin_right;
    gpio_num_t dc_pin_right;
    gpio_num_t cs_pin_right;
    gpio_num_t busy_pin_right;

    unsigned long width;
    unsigned long height;
};

#endif // __cplusplus

#endif /* EPD5IN83B_V2_H */