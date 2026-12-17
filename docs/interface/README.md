# The Diptyx interface

These are the Diptyx's two screens as release `v1.2.0+keithp6` draws them, in the order a
session with the device meets them: starting up, the library, a book, the settings, and
the rest. Text is set in outline fonts and drawn antialiased, and pictures are dithered,
in the panels' four levels of gray. The screens were captured from the device by pressing
its buttons and reading back what the panels show, over USB, through commands the
firmware takes on its USB console for testing; the notices were drawn on request by the
same means, rather than by entering their modes. Select a spread to see it at full size.

<a href="../alice.png"><img src="../alice-photo.png" alt="Alice's Adventures in Wonderland on the Diptyx" width="100%"></a>

*A page of Alice as the release draws it, set into a photograph of the Diptyx from
[diptyx.dev](https://www.diptyx.dev/); select it for the screens alone, pixel for pixel.*

## Power on

### Starting up

<table>
<tr><td width="100%"><a href="keithp/splash.png"><img src="keithp/splash.png" alt="Starting up" width="100%"></a></td></tr>
</table>

Both pages clear as soon as the Diptyx starts, to show it is alive; when the library
takes a moment, the printing shop of Stradanus's *Impressio Librorum* fills them, with
"Loading library…", a progress bar, and the firmware version in a white band. The library
loads from an index in a few seconds.

### Connected to a computer

<table>
<tr><td width="100%"><a href="keithp/transfer.png"><img src="keithp/transfer.png" alt="Connected to a computer" width="100%"></a></td></tr>
</table>

USB power charges without asking, and a computer uses the card while the device
runs, over MTP (Windows, and Linux desktops) or 9P (Linux with the host package). Drive
mode, shown here, for a Mac, a phone, or a tablet, comes from the menu's "Transfer files
over USB": the card is the drive DIPTYX, over the composing room from Diderot and
d'Alembert's *Encyclopédie*, with the text on the right page, above the USB connector.

## The library

### Main menu

<table>
<tr><td width="100%"><a href="keithp/main-menu.png"><img src="keithp/main-menu.png" alt="Main menu" width="100%"></a></td></tr>
</table>

The interface is set in outline fonts through FreeType, here Vera Sans at 9 points,
unless another family is chosen in Device settings. Each item is a line for
its name and one for its description, with a rule between items. Notes, Settings, file transfer over
USB and Wi-Fi, Calibre, and the network libraries come after the library, and the rarely
needed manual and firmware version come last. The right page counts the menu's items and
shows the clock, the Wi-Fi signal, and the battery.

### Library

<table>
<tr><td width="100%"><a href="keithp/library.png"><img src="keithp/library.png" alt="Library" width="100%"></a></td></tr>
</table>

Menus spread across both pages: items fill the left page, then continue on the right
in the same rows, so twice as many show at once. A library longer than a spread is shown
as letter ranges, as many as the spread holds, each with its first and last entries, as a
dictionary's guide words; sorted by author, folder, or title, the ranges divide that
order. Above the right column, the spread's count of items, or in a longer list its
first and last entries and the spread's number.

### A folder of books

<table>
<tr><td width="100%"><a href="keithp/folder.png"><img src="keithp/folder.png" alt="A folder of books" width="100%"></a></td></tr>
</table>

A range opened lists its authors or folders, and a folder its books, by title,
ignoring a leading "The", "A", or "An" and case, or by the sort title the book gives. Each
range shows its first and last entries under its title. A book shows how far it has been
read.

## Opening a book

### Loading a book

<table>
<tr><td width="100%"><a href="keithp/loading-book.png"><img src="keithp/loading-book.png" alt="Loading a book" width="100%"></a></td></tr>
</table>

A book new to the device is read for its title and author, over the engraver's
workshop of Stradanus's *Sculptura in Aes*, with the book's whole title; at power on, the
splash's progress bar stands for these. Opening a book uses the same engraving.

### Indexing a book

<table>
<tr><td width="100%"><a href="keithp/indexing.png"><img src="keithp/indexing.png" alt="Indexing a book" width="100%"></a></td></tr>
</table>

A book is not indexed before it opens. Each chapter's page count is estimated
from its size, the reading position's chapter is laid out up to the position, and that
page is drawn: Periodic Tales, never opened before, shows its first page in 3 seconds.
The rest is counted a chapter at a time while the book is read, giving way to each press,
and page numbers resting on estimates are drawn in italics until the count ends, 30
seconds after opening. The opening screen's progress bar, here at 40%, counting each
chapter's size, appears only when finding the position takes over a second.

### Opening an indexed book

<table>
<tr><td width="100%"><a href="keithp/opening.png"><img src="keithp/opening.png" alt="Opening an indexed book" width="100%"></a></td></tr>
</table>

The same engraving, with its progress bar when finding the position is slow.

## Reading

### A book page

<table>
<tr><td width="100%"><a href="keithp/reading.png"><img src="keithp/reading.png" alt="A book page" width="100%"></a></td></tr>
</table>

Text is rendered by FreeType from the book font, with the font's own hints, placed by
its unhinted advances so words are spaced as designed, and laid out as the book's style
sheet asks. Headings are set at their real size in a scaled face. The status line,
with the page number and the battery, is set in the face of the book's text, a size
smaller, and the page leaves room for its height. Pictures are resized and dithered to the
panels' four levels of gray: here Hugh Thomson's "Cheerful prognostics", facing a page of
dialogue, in the 1894 *Pride and Prejudice* (from Project Gutenberg).

### The in-book menu

<table>
<tr><td width="100%"><a href="keithp/in-book-menu.png"><img src="keithp/in-book-menu.png" alt="The in-book menu" width="100%"></a></td></tr>
</table>

Up opens a bar of every action at once, each an icon and a word in the book's font
(the icons alone when the words do not fit): close, the contents, go to a page, a
bookmark (the page's dog-ear), and Book settings, which opens with the book's own right
page in place of the sample, laid out again with each change; leaving returns to the
book.

## Settings and file transfer

### Settings

<table>
<tr><td width="100%"><a href="keithp/settings.png"><img src="keithp/settings.png" alt="Settings" width="100%"></a></td></tr>
</table>

Book, device, and E-ink settings, Wi-Fi, and Bluetooth, laid out like every other
menu.

### Book settings

<table>
<tr><td width="100%"><a href="keithp/book-settings.png"><img src="keithp/book-settings.png" alt="Book settings" width="100%"></a></td></tr>
</table>

Book fonts are TrueType, OpenType, Type 1, and bitmap-only OpenType files in
`/sdcard/fonts`, grouped into families with their bold and italic faces; Vera Sans and
Vera Serif are built in, so there is always a scalable font of either kind. Outline fonts
are offered at every point size from 6 to 24 points, then every other size to 72, at the
panels' 138 dots per inch; bitmap fonts at their strikes. Text in scripts the font lacks
is set in a font of the card's that has them, chosen by the text's language and script.

Line height, paragraph spacing, and paragraph indent start at "As book", setting them as
the book's style sheet does; line height scales the book's line heights, while a chosen
spacing or indent replaces the book's. The margins are in points, the same at both sides and above and
below, since they keep text clear of the bezels, which do not change with the font.
Hyphenation breaks words at the ends of lines by the patterns for the book's language. The
right page is a sample set in the chosen settings, which lists them, and has a drop cap,
italic, bold, small capitals, a hyphenated word, fractions, superscripts and subscripts,
quotation marks, and a quotation, so each change shows.

### Choosing a font

<table>
<tr><td width="100%"><a href="keithp/font-picker.png"><img src="keithp/font-picker.png" alt="Choosing a font" width="100%"></a></td></tr>
</table>

Book settings' Font opens a list of the card's families grouped by kind (serif, sans
serif, and others), each name set in its own face, so a font can be judged before it is
chosen.

### Device settings

<table>
<tr><td width="100%"><a href="keithp/device-settings.png"><img src="keithp/device-settings.png" alt="Device settings" width="100%"></a></td></tr>
</table>

The menu font and its size are chosen here, from the same pickers as the book's font
and size. Held buttons repeat, after "Key repeat delay" and then every "Key repeat
interval"; while repeating through a long list, the display uses a faster partial update
and skips entries, so scrolling keeps up with the button. "Check card and library" checks
the card's file system, freeing the space a cut-short write lost, and reads every book's
details again; it also runs by itself after a crash.

### Waiting for a cable

<table>
<tr><td width="100%"><a href="keithp/transfer-uncabled.png"><img src="keithp/transfer-uncabled.png" alt="Waiting for a cable" width="100%"></a></td></tr>
</table>

"Transfer files" chosen from the menu without a cable asks for one, with Exit above
the Page Right button, which returns to the menu.

## Standby and power off

### Standby

<table>
<tr><td width="100%"><a href="keithp/standby.png"><img src="keithp/standby.png" alt="Standby" width="100%"></a></td></tr>
</table>

Standby leaves the page being read on the panels, here Ghalib's ghazals in Nastaliq,
with "Standby" in a white band at the foot of the right page and a Resume key drawn above
the power button, which wakes the device where it was.

### Powered off

<table>
<tr><td width="100%"><a href="keithp/power-off.png"><img src="keithp/power-off.png" alt="Powered off" width="100%"></a></td></tr>
</table>

Two more of Luyken's trades, the engraver and the bookbinder, with "Powered off" on
the right page and a button labeled Power drawn above the power button.

## Errors

### A book that cannot be read

<table>
<tr><td width="100%"><a href="keithp/error.png"><img src="keithp/error.png" alt="A book that cannot be read" width="100%"></a></td></tr>
</table>

Errors sit across the middle of the left page, over two of Jan Luyken's etchings of
trades, the papermaker and the printer.

### A card that cannot be read

<table>
<tr><td width="100%"><a href="keithp/sd-error.png"><img src="keithp/sd-error.png" alt="A card that cannot be read" width="100%"></a></td></tr>
</table>

## Networks, keyboards, and notes

### Wi-Fi

<table>
<tr><td width="100%"><a href="keithp/wifi.png"><img src="keithp/wifi.png" alt="Wi-Fi" width="100%"></a></td></tr>
</table>

Networks in range, with their signal, security, and whether they are saved; the
device's name on the network, and the password the web page and Calibre ask for. These are
the example networks shown for pictures (`wifi examples on` on the console), not real
ones.

### Bluetooth

<table>
<tr><td width="100%"><a href="keithp/bluetooth.png"><img src="keithp/bluetooth.png" alt="Bluetooth" width="100%"></a></td></tr>
</table>

Bluetooth keyboards and page-turn remotes, found, paired, and forgotten here. A
paired device reconnects when it wakes, and a keyboard drives the whole interface: arrows
and Enter for the buttons, Escape to go back, and typing in text boxes.

### Notes

<table>
<tr><td width="100%"><a href="keithp/notes.png"><img src="keithp/notes.png" alt="Notes" width="100%"></a></td></tr>
</table>

Notes are EPUBs in the card's `notes` folder, newest first, so they are also books
in the library.

### Writing a note

<table>
<tr><td width="100%"><a href="keithp/note.png"><img src="keithp/note.png" alt="Writing a note" width="100%"></a></td></tr>
</table>

Without a Bluetooth keyboard, the on-screen keyboard appears below the text.
Text is set in the book font and size; headings are sized in ems as books' are, and words
can be bold, italic, larger, smaller, or in another font.

### The note editor's menus

<table>
<tr><td width="100%"><a href="keithp/note-menu.png"><img src="keithp/note-menu.png" alt="The note editor's menus" width="100%"></a></td></tr>
</table>

Tapping Alt (or the soft keyboard's Menu key) opens File, Edit, and Format on the
right page, out of the way of the text, with underlined letters to choose items from the
keyboard and each item's shortcut. The line under the text names the paragraph's style and
the font, size, and alignment being typed.


## Making these

The firmware takes a few commands on its USB console for testing: `press NAME` presses a
button, `select NAME` chooses a menu item, `show NAME` draws a notice, `screen` describes
what is shown, and a 38400 bps line coding change dumps the screens as they were last sent
to the panels. `tools/ux-tour keithp` drives the device through these scenes and
`tools/ux-doc` writes this page.
