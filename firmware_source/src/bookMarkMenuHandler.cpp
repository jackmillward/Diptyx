#include "bookMarkMenuHandler.h"
#include "esp_log.h"
#include "device.h"
#include <algorithm>

BookMarkMenuHandler::BookMarkMenuHandler(Book *book, Renderer *renderer,FileParser *fileParser,unsigned char* leftPageFrameBuffer,unsigned char* rightPageFrameBuffer)
{
    this->renderer = renderer;
    this->book = book;
    this->fileParser = fileParser;
    this->leftPageFrameBuffer = leftPageFrameBuffer;
    this->rightPageFrameBuffer = rightPageFrameBuffer;
    this->preservedFramebuffer = (unsigned char*)calloc(EPD_WIDTH * EPD_HEIGHT / 8,sizeof(unsigned char));
    memcpy(preservedFramebuffer, leftPageFrameBuffer, EPD_WIDTH * EPD_HEIGHT / 8);
}

BookMarkMenuHandler::~BookMarkMenuHandler()
{
    free(preservedFramebuffer);
}

// The menu is a bar of actions along the bottom of the left page, scrolled with the page
// buttons, with the chapter or bookmark list above it. It is drawn in the book font, since
// it appears over the book.
void BookMarkMenuHandler::moveVertical(int direction, gpio_num_t pin)
{
    Device &device = Device::getInstance();
    int steps = device.doubleTapDetected ? std::max(1, maxVerticalElements / 10)
                                         : device.listSteps(maxVerticalElements);
    if (maxVerticalElements <= 0)
        currentVerticalElementIndex = 0;
    else if (direction > 0) {
        // Past the end, up continues from the first item, skipping the menu row.
        currentVerticalElementIndex += steps;
        while (currentVerticalElementIndex > maxVerticalElements) currentVerticalElementIndex -= maxVerticalElements;
    } else {
        currentVerticalElementIndex -= steps;
        while (currentVerticalElementIndex < 0) currentVerticalElementIndex += maxVerticalElements + 1;
    }
    device.clearDoubleTap();
    device.monitorDoubleTap(pin);
}

// An action's label: its icon and word, or (brief) its icon alone, \uE000+ and \uE000− for adding
// and removing a bookmark.
std::string BookMarkMenuHandler::label(int index, bool brief) const
{
    const std::string &full = menuElements[index].text;
    if (!brief) return full;
    if (menuElements[index].ID == MenuElementID::AddMark) return bookMarkOnPage ? "\uE000−" : "\uE000+";
    return full.substr(0, full.find(' '));
}

void BookMarkMenuHandler::drawMenu()
{
    memcpy(leftPageFrameBuffer, preservedFramebuffer, EPD_WIDTH * EPD_HEIGHT / 8);

    renderer->framebuffer = leftPageFrameBuffer;
    int ascender, descender, lineHeight;
    renderer->bookTextMetrics(ascender, descender, lineHeight);
    int pad = std::max(3, renderer->bookPixels() / 3);

    for(auto &element : menuElements)
        if(element.ID==MenuElementID::AddMark) element.text = bookMarkOnPage ? "\uE000 Remove" : "\uE000 Add";
    int menuElementWidth = 0; // the widest action, which sizes the lists
    for(const auto &element : menuElements) menuElementWidth = std::max(menuElementWidth, renderer->bookTextWidth(element.text, true) + 2 * pad);
    menuElementWidth = std::min(menuElementWidth, EPD_HEIGHT * 2 / 3);
    int menuElementHeight = lineHeight + 2 * pad;

    // A rule runs above the bar, and the selected action is inverted. The bar holds every
    // action, spread across the page, with bars between: each an icon and a word, in the
    // book font, when they all fit; else the icons alone (\uE000+ and \uE000− for adding and removing
    // a bookmark), at the book's size or, with a font too large even for them, the largest
    // size of the interface font at which they fit.
    renderer->drawRectangle(0,0,EPD_HEIGHT,menuElementHeight+2,false);
    renderer->drawRectangle(0,menuElementHeight+1,EPD_HEIGHT,1,true);
    int n = static_cast<int>(menuElements.size());
    int pixels = renderer->bookPixels();
    // The words are measured with the wider of Add and Remove, so a page's bookmark never
    // changes which form the bar takes. When they do not fit at the book's size, they are set
    // a little smaller, to 85% of it, before the bar gives them up for icons.
    auto wordsWidth = [&]() {
        int full = n - 1; // the bars between
        for (int i = 0; i < n; i++)
            full += (menuElements[i].ID == MenuElementID::AddMark
                         ? std::max(renderer->bookTextWidth("\uE000 Add", true), renderer->bookTextWidth("\uE000 Remove", true))
                         : renderer->bookTextWidth(label(i, false), true)) + 2 * pad;
        return full;
    };
    bool brief = wordsWidth() > EPD_HEIGHT;
    for (int size = pixels - 1; brief && renderer->bookTextInBookFont() && size * 100 >= pixels * 85; size--) {
        renderer->bookTextSize = size;
        brief = wordsWidth() > EPD_HEIGHT;
    }
    if (brief) renderer->bookTextSize = 0;
    int iconPixels = pixels;
    auto width = [&](int i) {
        return (brief ? renderer->uiTextWidth(label(i, true), true, iconPixels) : renderer->bookTextWidth(label(i, false), true)) + 2 * pad;
    };
    auto total = [&]() { int sum = n - 1; for (int i = 0; i < n; i++) sum += width(i); return sum; };
    if (brief)
        while (iconPixels > 8 && total() > EPD_HEIGHT) iconPixels--;
    // The width left over is shared among the actions.
    int spare = std::max(0, EPD_HEIGHT - total()), left = 0;
    for (int i = 0; i < n; i++) {
        int textWidth = width(i) - 2 * pad;
        int cell = width(i) + spare / n + (i < spare % n ? 1 : 0);
        if (i == n - 1) cell = EPD_HEIGHT - left;
        bool selected = i == currentMenuElementIndex;
        if (i > 0) renderer->drawRectangle(left - 1, pad, 1, menuElementHeight - 2 * pad, true);
        if (selected) renderer->drawRectangle(left, 0, cell, menuElementHeight + 1, true);
        int x = left + (cell - textWidth) / 2;
        if (brief) renderer->drawUiText(x, pad - descender, label(i, true), iconPixels, true, !selected);
        else renderer->drawBookText(x, pad - descender, label(i, false), true, !selected);
        left += cell + 1;
    }
    renderer->bookTextSize = 0;   // the lists above in the book's size

    int subElementHeight = 0;
    int listWidth = std::max(menuElementWidth, EPD_HEIGHT * 3 / 4);
    int scrollOffset = 0;
    if(menuElements[currentMenuElementIndex].ID==MenuElementID::GotoChapter || menuElements[currentMenuElementIndex].ID==MenuElementID::GotoMark)
    {
        // Show as many rows as fit above the bar, less one for the arrows.
        const int MAX_VISIBLE_ITEMS = std::max(3, (EPD_WIDTH - menuElementHeight - 2 * lineHeight) / lineHeight - 1);

        int chapterCount = fileParser->getTOCLength();
        if(menuElements[currentMenuElementIndex].ID==MenuElementID::GotoChapter) maxVerticalElements = chapterCount;
        if(menuElements[currentMenuElementIndex].ID==MenuElementID::GotoMark) maxVerticalElements = book->bookMarks.size();

        // Calculate scroll offset based on current selection
        scrollOffset = 0;
        if (maxVerticalElements > MAX_VISIBLE_ITEMS) {
            // ensure the selected item is visible
            if (currentVerticalElementIndex > MAX_VISIBLE_ITEMS-1)
                scrollOffset = currentVerticalElementIndex - MAX_VISIBLE_ITEMS+1;
        }
        if(currentVerticalElementIndex==maxVerticalElements && scrollOffset!=0) scrollOffset -= 1;

        // Determine how many items to display in this window
        int visibleCount = std::min(maxVerticalElements - scrollOffset, MAX_VISIBLE_ITEMS);

        subElementHeight = (visibleCount + 1) * lineHeight;
        int listLeft = EPD_HEIGHT / 2 - listWidth / 2;

        renderer->drawRectangle(listLeft - 4, menuElementHeight, listWidth + 8, subElementHeight - 2, false);
        renderer->drawPaddedBox(listLeft - 2, menuElementHeight + 1, listWidth + 4, subElementHeight - 3, 1, true);

        int arrowX = EPD_HEIGHT / 2 - renderer->uiTextWidth("⌃", false, pixels) / 2;
        // Draw ⌃ if there are items above.
        if (scrollOffset+MAX_VISIBLE_ITEMS < maxVerticalElements)
            renderer->drawUiCharacter(arrowX, menuElementHeight + (MAX_VISIBLE_ITEMS-1) * lineHeight + 6 - descender, 0x2303, pixels, false);

        // Draw visible chapters
        for (int i = 0; i < visibleCount - (scrollOffset+MAX_VISIBLE_ITEMS < maxVerticalElements); i++) {
            int chapterIndex = i + scrollOffset;
            if(scrollOffset!=0 && i==0) continue;
            bool selected = (chapterIndex == currentVerticalElementIndex - 1);

            std::string itemString;
            if(menuElements[currentMenuElementIndex].ID==MenuElementID::GotoChapter) itemString = fileParser->getTOCItemTitle(chapterIndex);
            if(menuElements[currentMenuElementIndex].ID==MenuElementID::GotoMark) itemString = "Page: " + std::to_string(book->bookMarks[chapterIndex].pageIndex+1) + "-" + std::to_string(book->bookMarks[chapterIndex].pageIndex+2);
            itemString = renderer->fitBookText(itemString, false, listWidth - 2 * pad);

            // Items are left-aligned, with the selection across the list.
            int y = menuElementHeight + i * lineHeight + 6;
            if (selected) renderer->drawRectangle(listLeft + 1, y, listWidth - 2, lineHeight, true);
            renderer->drawBookText(listLeft + pad, y - descender, itemString, false, !selected);
        }

        // Draw ⌄ if there are items below.
        if (scrollOffset!=0)
            renderer->drawUiCharacter(arrowX, menuElementHeight + 6 - descender, 0x2304, pixels, false);
    }

    // Refresh only what the menu covers now or covered before, partially however often.
    // Returning to the book refreshes fully.
    int top = std::max(menuElementHeight + 2, menuElementHeight + subElementHeight);
    renderer->epd.deferFullRefresh = true;
    renderer->epd.DisplayPicturePartial(true, leftPageFrameBuffer, 0, 0, EPD_HEIGHT, std::max(top, drawnTop));
    renderer->epd.deferFullRefresh = false;
    drawnTop = top;
}
