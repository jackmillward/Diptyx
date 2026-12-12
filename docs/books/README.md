# Books on the Diptyx, before and after

These are pages of books as the Diptyx's two screens showed them, before and after the
work on fonts and books' styles. **Before** is upstream's firmware 1.2.0, with only the
fixes for book metadata and the developer tooling needed to capture its screens, which sets
text in bitmap fonts and reads little of a book's CSS: bold, italic, headings, and
alignment. **After** is
release `v1.2.0+keithp4`, which lays books out by their style sheets, with selectors, the
cascade, and the properties a page of text needs, sets them in their own fonts or in fonts
of the same kinds, and hyphenates words at the ends of lines by the patterns for the book's
language (Book settings' "Hyphenation", here "Always"), so justified lines are spaced more
evenly, and draws text antialiased and pictures dithered in the panels' four levels of gray.

Before, the books are set in 1.2.0's default book font, Espy Sans, at 12 pixels (the
default 11 has no Espy Sans strike), with its other default book settings. After, they are
set in Bitstream Vera Serif at 9 points, built into the firmware, and line height,
paragraph spacing, and paragraph indent are "As book", the defaults, so lines,
paragraphs, and indents are as the book's style sheet sets them, and
"Use my font for" is "Body", the default, under which body text is in the
reader's font and the rest is in a font of the kind the book asks for (serif, sans serif,
or monospace). The books are *Eloquent JavaScript* (Marijn Haverbeke, CC BY-NC 3.0),
*Moby Dick* from Standard Ebooks, *Alice's Adventures in Wonderland* with Tenniel's cuts
placed as the first edition (Macmillan, 1866) places them, the 1894 George Allen *Pride and
Prejudice* illustrated by Hugh Thomson, from Project Gutenberg, and Akutagawa's 羅生門
(*Rashōmon*), also from Project Gutenberg, set in Noto Sans CJK JP, as Vera Serif has no
Japanese. Each scene opens a chapter through the firmware's `chapter` command, as the
firmwares paginate differently. Select a spread to see it at full size.

## Code and verse

### Eloquent JavaScript: a table in code

<table>
<tr><th>Before</th><th>After</th></tr>
<tr><td width="50%"><a href="upstream/values.png"><img src="upstream/values.png" alt="Eloquent JavaScript: a table in code, before" width="100%"></a></td><td width="50%"><a href="keithp/values.png"><img src="keithp/values.png" alt="Eloquent JavaScript: a table in code, after" width="100%"></a></td></tr>
</table>

The epigraph is a block quotation, indented 3 em and set at 85%, where before it was
body text. The chapter heading is bold, at the book's 130%, in serif, the kind of the
book's Cinzel. Code is set in Vera Sans Mono and keeps its line breaks and spaces, so the
table of bits lines up in columns; before, its lines ran together into one. The chapter's
picture is a progressive JPEG, of which JPEGDEC draws only the first scan, at an eighth
of its size, so before it was a few coarse blocks stretched across the page; stb_image now
decodes it whole, and it is drawn at the 75% of the column the book's CSS allows, centered.
Images are resized by a Lanczos filter and dithered, both in linear light, the dithering in
rows of alternating direction.

### Moby Dick: Midnight, Forecastle

<table>
<tr><th>Before</th><th>After</th></tr>
<tr><td width="50%"><a href="upstream/forecastle.png"><img src="upstream/forecastle.png" alt="Moby Dick: Midnight, Forecastle, before" width="100%"></a></td><td width="50%"><a href="keithp/forecastle.png"><img src="keithp/forecastle.png" alt="Moby Dick: Midnight, Forecastle, after" width="100%"></a></td></tr>
</table>

Speakers' names are centered small capitals and stage directions centered italics,
as the book's classes ask; before, the names were bold body text and the directions plain
paragraphs. Songs are set like the hymn.

## Structure

### Moby Dick: Etymology

<table>
<tr><th>Before</th><th>After</th></tr>
<tr><td width="50%"><a href="upstream/etymology.png"><img src="upstream/etymology.png" alt="Moby Dick: Etymology, before" width="100%"></a></td><td width="50%"><a href="keithp/etymology.png"><img src="keithp/etymology.png" alt="Moby Dick: Etymology, after" width="100%"></a></td></tr>
</table>

The table of the whale's names lines up in two columns, with the languages in italics.
Before, each cell was its own paragraph, alternating flush left and right. Citations are
italic and set flush right, and quotations are indented. Small capitals, from
`font-variant`, are capitals at four fifths of the size.

## Pictures, pages, and Japanese

### Alice: the Cheshire Cat

<table>
<tr><th>Before</th><th>After</th></tr>
<tr><td width="50%"><a href="upstream/cheshire.png"><img src="upstream/cheshire.png" alt="Alice: the Cheshire Cat, before" width="100%"></a></td><td width="50%"><a href="keithp/cheshire.png"><img src="keithp/cheshire.png" alt="Alice: the Cheshire Cat, after" width="100%"></a></td></tr>
</table>

The Cheshire Cat heads a left-hand page, as the first edition places it: the cut floats
to the top of the page (`float-reference: page`, from CSS Page Floats), and the book's
`shape-outside` polygon lets the text run in under the branch, beside Alice, half an em
clear of the drawing (`shape-margin`). The next cut, the Cat vanishing, floats beside its
paragraph. Tenniel's engravings are dithered to the panels' four levels of gray. Before,
each cut was drawn as a negative, its transparent background black, with the text above or
below it, never beside.

### Pride and Prejudice: Chapter I

<table>
<tr><th>Before</th><th>After</th></tr>
<tr><td width="50%"><a href="upstream/pride.png"><img src="upstream/pride.png" alt="Pride and Prejudice: Chapter I, before" width="100%"></a></td><td width="50%"><a href="keithp/pride.png"><img src="keithp/pride.png" alt="Pride and Prejudice: Chapter I, after" width="100%"></a></td></tr>
</table>

Chapter I begins on a right-hand page, as the 1894 edition prints it (`break-before:
recto`), facing the end of the List of Illustrations; a book's request for a left- or
right-hand page is honored, a blank page left before it when needed. Thomson's heading
and the decorated initial float to the left of the opening sentence. Before, the heading
and the peacock filled a page of their own, and the text began on the next spread.

### Rashōmon

<table>
<tr><th>Before</th><th>After</th></tr>
<tr><td width="50%"><a href="upstream/rashomon.png"><img src="upstream/rashomon.png" alt="Rashōmon, before" width="100%"></a></td><td width="50%"><a href="keithp/rashomon.png"><img src="keithp/rashomon.png" alt="Rashōmon, after" width="100%"></a></td></tr>
</table>

Gutenberg's transcription keeps the source's line breaks. A break between two Japanese
characters is removed rather than set as a space (CSS Text 3's segment break rule), and
lines break between any two characters except where kinsoku forbids: no closing bracket,
comma, or full stop begins a line, and no opening bracket ends one. Readings stay in
parentheses, as the transcription gives them. The face is Gothic (sans serif), as
horizontal Japanese usually is, chosen in Book settings. Before, Japanese came from Unifont,
the fallback for characters Espy Sans lacks, and every source line ended a line, leaving a
short line after each.

## The book's own fonts

The same pages with "Use my font for" set to "None": everything in the
book's own fonts, from the book or from `/sdcard/fonts`, then in fonts of their kinds. A
book's `@font-face` fonts are read from the book, de-obfuscated when the book obscures
them (the IDPF and Adobe schemes), and cached on the card, from which FreeType reads
glyphs as pages need them. A family the card
lacks is replaced by a metric-compatible one when the card has it: Arial and Helvetica by
Arimo, Times New Roman and Times by Tinos, Courier New and Courier by Cousine, Palatino by
P052, and so on, the fonts page's book fonts, hinted for the panel. The card's fonts are indexed once, in
`fonts.idx`, and the index is read again at each boot while the fonts are unchanged.
Of these books only *Eloquent JavaScript* embeds fonts; the others name none, or only
families of the kinds the reader's font already stands for, so their pages are the same in
either setting, and only its page is shown.

### Eloquent JavaScript

<table>
<tr><th>"Body"</th><th>"None"</th></tr>
<tr><td width="50%"><a href="keithp/values.png"><img src="keithp/values.png" alt="Eloquent JavaScript, "body"" width="100%"></a></td><td width="50%"><a href="keithp-own-fonts/values.png"><img src="keithp-own-fonts/values.png" alt="Eloquent JavaScript, "none"" width="100%"></a></td></tr>
</table>

The book embeds Cinzel for its headings and PT Mono for code, and asks for Georgia,
then Nimbus Roman No9 L, for body text; the card has Microsoft's Georgia, installed from
the fonts page, so body text is in Georgia.


## Making these

The firmware takes a few commands on its USB console for testing: `press NAME` presses a
button, `chapter N` opens a chapter by its place in the book's spine, and a 38400 bps line
coding change dumps the screens as they were last sent to the panels. Before is upstream's
1.2.0 with the commit that added them, "tools: Drive and inspect the device over the USB
console", and the metadata fixes and build pin beneath it; after is release
`v1.2.0+keithp4`.
