# Books on the Diptyx

These are pages of books as release `v1.2.0+keithp6` lays them out: by their style sheets,
with selectors, the cascade, and the properties a page of text needs; in their own fonts or
fonts of the same kinds; in any script, shaped and ordered as it is written; hyphenated at
the ends of lines by the patterns for the book's language; and drawn antialiased, with
pictures dithered, in the panels' four levels of gray.

The books are set in Bitstream Vera Serif at 9 points, built into the firmware, with Book
settings' defaults: line height, paragraph spacing, and paragraph indent "As book", so the
book's style sheet sets them; "Use my font for" "Body", under which body text is in the
reader's font and the rest in a font of the kind the book asks for (serif, sans serif, or
monospace); and Hyphenation "Always". Text in a script Vera Serif lacks is set in a font of
the card's found for that script and the text's language. Each scene opens a chapter through
the firmware's `chapter` command. Select a spread to see it at full size.

## Pages laid out by their style sheets

### Eloquent JavaScript: a table in code

<table>
<tr><td width="100%"><a href="keithp/values.png"><img src="keithp/values.png" alt="Eloquent JavaScript: a table in code" width="100%"></a></td></tr>
</table>

*Eloquent JavaScript* (Marijn Haverbeke, CC BY-NC 3.0). The epigraph is a block
quotation, indented 3 em and set at 85%. The chapter heading is bold, at the book's 130%,
in serif, the kind of the book's Cinzel. Code is set in Vera Sans Mono and keeps its line
breaks and spaces, so the table of bits lines up in columns. The chapter's picture, a
progressive JPEG, is drawn at the 75% of the column the book's CSS allows, centered,
resized by a Lanczos filter and dithered, both in linear light.

## Pictures and pages

### Alice: the Cheshire Cat

<table>
<tr><td width="100%"><a href="keithp/cheshire.png"><img src="keithp/cheshire.png" alt="Alice: the Cheshire Cat" width="100%"></a></td></tr>
</table>

*Alice's Adventures in Wonderland* with Tenniel's cuts placed as the first edition
(Macmillan, 1866) places them. The Cheshire Cat heads a page: the cut, too tall for the
page its passage begins on, floats to the top of the next (`float-reference: page`, from
CSS Page Floats), and the book's `shape-outside` polygon lets the text run in under the
branch, beside Alice, half an em clear of the drawing (`shape-margin`).

### Pride and Prejudice: Chapter I

<table>
<tr><td width="100%"><a href="keithp/pride.png"><img src="keithp/pride.png" alt="Pride and Prejudice: Chapter I" width="100%"></a></td></tr>
</table>

The 1894 George Allen *Pride and Prejudice*, illustrated by Hugh Thomson, from Project
Gutenberg. Chapter I begins on a right-hand page, as the edition prints it (`break-before:
recto`); a book's request for a left- or right-hand page is honored, a blank page left
before it when needed, and otherwise a chapter begins on the next page. Thomson's heading
and the decorated initial float to the left of the opening sentence.

## Scripts and directions

Scripts that are shaped have their letters joined and positioned by HarfBuzz, and text
that runs right to left is ordered by the Unicode bidirectional algorithm, each character
in a font of the card's found for its script and the text's language. The books are from
Project Gutenberg, Wikisource, and Sefaria.

### Japanese: Rashōmon

<table>
<tr><td width="100%"><a href="keithp/rashomon.png"><img src="keithp/rashomon.png" alt="Japanese: Rashōmon" width="100%"></a></td></tr>
</table>

Akutagawa's 羅生門, set in Noto Sans CJK JP, chosen in Book settings. Gutenberg's
transcription keeps the source's line breaks; a break between two Japanese characters is
removed rather than set as a space (CSS Text 3's segment break rule), and lines break
between any two characters except where kinsoku forbids: no closing bracket, comma, or full
stop begins a line, and no opening bracket ends one.

### Arabic: Kalīla wa-Dimna

<table>
<tr><td width="100%"><a href="keithp/arabic.png"><img src="keithp/arabic.png" alt="Arabic: Kalīla wa-Dimna" width="100%"></a></td></tr>
</table>

Arabic letters join as they are written, each in the form its place in the word asks
for, in a card face found for Arabic text; lines read right to left, justified to both
edges, and the chapter's heading is centered.

### Urdu in Nastaliq: Ghalib's ghazals

<table>
<tr><td width="100%"><a href="keithp/urdu.png"><img src="keithp/urdu.png" alt="Urdu in Nastaliq: Ghalib's ghazals" width="100%"></a></td></tr>
</table>

Urdu is set in Noto Nastaliq Urdu, chosen for Urdu text by its language: Nastaliq's
words slope down toward the baseline, each letter's position set by the font. The couplets
are centered, as the edition sets them, beside the list of the ghazals.

### Hebrew with vowels and cantillation: the Book of Esther

<table>
<tr><td width="100%"><a href="keithp/hebrew.png"><img src="keithp/hebrew.png" alt="Hebrew with vowels and cantillation: the Book of Esther" width="100%"></a></td></tr>
</table>

The marks above and below the letters, vowel points and cantillation, are placed by
the font over the letters they belong to; lines read right to left.

### Hindi: Kāmāyanī

<table>
<tr><td width="100%"><a href="keithp/hindi.png"><img src="keithp/hindi.png" alt="Hindi: Kāmāyanī" width="100%"></a></td></tr>
</table>

Devanagari's conjuncts and vowel signs, some written before the consonant they follow
in speech, are formed and reordered by HarfBuzz, in the poem's first canto, Chintā.

### Thai: Nirat Phu Khao Thong

<table>
<tr><td width="100%"><a href="keithp/thai.png"><img src="keithp/thai.png" alt="Thai: Nirat Phu Khao Thong" width="100%"></a></td></tr>
</table>

Sunthorn Phu's poem, its vowels and tone marks stacked above and below their consonants,
each verse's halves set as Wikisource lays them out. Thai is written without spaces between
words, so a line too long for the page breaks at the zero-width spaces and clusters the text
gives, never inside a syllable.

### Mixed directions: Lane's Arabic-English Lexicon

<table>
<tr><td width="100%"><a href="keithp/lexicon.png"><img src="keithp/lexicon.png" alt="Mixed directions: Lane's Arabic-English Lexicon" width="100%"></a></td></tr>
</table>

English running left to right with Arabic headwords and quotations running right to
left in the same lines, each run in its own direction and the line in the order the Unicode
bidirectional algorithm gives them; each paragraph takes its direction from its block.

## The book's own fonts

The same page with "Use my font for" set to "None": everything in the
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
button, `chapter N` opens a chapter by its place in the book's spine, `screen` describes
what is shown, and a 38400 bps line coding change dumps the screens as they were last sent
to the panels. `tools/ux-tour books-keithp` and `books-keithp-own-fonts` drive the device
through these scenes and `tools/ux-doc --books` writes this page.
