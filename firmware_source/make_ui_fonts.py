#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
#
# Copyright © 2026 Keith Packard
#
# Permission is hereby granted, free of charge, to any person obtaining a copy of this
# software and associated documentation files (the "Software"), to deal in the Software
# without restriction, including without limitation the rights to use, copy, modify, merge,
# publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons
# to whom the Software is furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all copies or
# substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
# INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR
# PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE
# FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
# OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
# DEALINGS IN THE SOFTWARE.

"""Build and check the fonts embedded for the user interface.

The interface draws text in Bitstream Vera Sans, its icons from ui-icons.ttf, and any
character neither has (book titles in other scripts, for example) from a subset of
Unifont, which is also the fallback for book text. Unifont is built from its .hex
bitmap sources into bitmap-only OpenType (.otb) with one 16-pixel strike. ui-icons.ttf
is assembled here from the glyphs listed in ICONS, which may come from any fonts. To
replace an icon, change its line and regenerate, or substitute another ui-icons.ttf with
the same code points.

Generate the fonts in src/fonts:

    make_ui_fonts.py --vera DIR --unifont DIR --font dejavu-sans=DejaVuSans.ttf \
                     --font material=MaterialIcons-Regular.ttf

where each --font names a source font used in ICONS, and --unifont is a directory
holding unifont and unifont_upper .hex.gz files. Each font is built only when its sources
are given: --vera for the text fonts, --font for ui-icons.ttf, and --unifont for Unifont. To also build the complete Unifont for
the SD card's fonts directory (unifont.otb and unifont_upper.otb), add --card DIR.

Check that the fonts in src/fonts contain every character the firmware sources draw
(non-ASCII characters in string literals, and code points passed to drawCharacter).
PlatformIO runs this before each build through check_ui_fonts.py:

    make_ui_fonts.py --check
"""

import argparse
import glob
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.join(HERE, "src", "fonts")

TEXT_FONTS = ["Vera.ttf", "VeraBd.ttf"]
# These are Vera Sans's other faces, so the built-in copy serves as a complete book font.
BOOK_FONTS = ["VeraIt.ttf", "VeraBI.ttf"]
ICON_FONT = "ui-icons.ttf"
UNIFONT_BASE = "unifont-ui.otb"

# Each icon lists its code point in ui-icons.ttf, its source font, its code point in that
# font, and the degrees to rotate it counterclockwise; and, for a pictogram drawn in a box of
# its own, how much to enlarge it and the height in ems to center it at, which also trims its
# side bearings to a twentieth of an em. The arrows and chevrons come from DejaVu Sans, where
# they and the medium angle bracket ornaments have the same stroke weight. The pictograms
# come from Google's Material Icons, which draws them for small sizes (the USB trident is the
# one Android shows), centered on the middle of Vera's capitals.
ICONS = [
    (0x21A9, "dejavu-sans", 0x21A9, 0),  # ↩ back
    (0x276D, "dejavu-sans", 0x276D, 0),  # ❭ opens a submenu; more actions to the right
    (0x276C, "dejavu-sans", 0x276C, 0),  # ❬ more actions to the left
    (0x2303, "dejavu-sans", 0x276C, -90),  # ⌃ scroll up, ❬ turned up
    (0x2304, "dejavu-sans", 0x276C, 90),   # ⌄ scroll down
    (0x25BC, "dejavu-sans", 0x25BC, 0),     # ▼ dropdown
    (0x2764, "material", 0xE87D, 0, 1.1, 0.36),   # ❤ favorite
    (0x263C, "material", 0xE518, 0, 1.1, 0.36),   # ☼ sunlight mode
    (0x1F50C, "material", 0xE63C, 0, 1.1, 0.36),  # 🔌 on USB power
    (0xE1E0, "material", 0xE1E0, 0, 1.1, 0.36),   # the USB trident: a computer is using the card
    (0xE1A7, "material", 0xE1A7, 0, 1.1, 0.36),   # the Bluetooth rune: Bluetooth is running
    (0x2715, "material", 0xE5CD, 0, 1.1, 0.36),   # ✕ close: the in-book bar's return to the book
    (0xE000, "drawn", "dog_ear", 0),              # the dog-ear of a bookmarked page (draw_dog_ear)
    (0xE001, "drawn", "dog_ear_flap", 0),         # its flap alone, drawn on the page, whose edges are the bezel's
    (0x2212, "dejavu-sans", 0x2212, 0),           # − remove a bookmark (+ is ASCII)
    (0x2699, "material", 0xE8B8, 0, 1.1, 0.36),   # ⚙ settings: the in-book bar's, shortened
    (0xE8DE, "material", 0xE8DE, 0, 1.1, 0.36),   # the table of contents, shortened
    (0x2190, "dejavu-sans", 0x2190, 0),     # ← the keyboard's insertion point back
    (0x2191, "dejavu-sans", 0x2191, 0),     # ↑
    (0x2192, "dejavu-sans", 0x2192, 0),     # → the keyboard's insertion point forward
    (0x2193, "dejavu-sans", 0x2193, 0),     # ↓
    (0x21C5, "dejavu-sans", 0x21C5, 0),     # ⇅ files move over Wi-Fi
]
ICON_SOURCES = ("DejaVu Sans (Bitstream Vera license, DejaVu changes public domain); "
                "Material Icons (Apache License 2.0)")
UNITS_PER_EM = 2048

# These Unifont ranges are kept for book titles and other text in scripts Vera lacks.
UNIFONT_RANGES = ("U+0020-024F,U+02B0-036F,U+0370-03FF,U+0400-04FF,U+2000-206F,U+2070-209F,"
                  "U+20A0-20CF,U+2100-218F,U+2190-21FF,U+2200-22FF,U+2300-23FF,U+2500-25FF,"
                  "U+2600-26FF,U+2700-27BF,U+FFFD")


def used_codepoints():
    """Map each non-ASCII code point the interface draws to where it is used."""
    found = {}
    for path in sorted(glob.glob(os.path.join(HERE, "src", "*.cpp")) + glob.glob(os.path.join(HERE, "include", "*.h"))):
        for number, line in enumerate(open(path, encoding="utf-8", errors="replace"), 1):
            code = line.split("//")[0]
            where = f"{os.path.relpath(path, HERE)}:{number}"
            for literal in re.findall(r'"((?:[^"\\]|\\.)*)"', code):
                # \uXXXX and \UXXXXXXXX escapes name characters too
                literal = re.sub(r"\\u([0-9a-fA-F]{4})|\\U([0-9a-fA-F]{8})",
                                 lambda m: chr(int(m.group(1) or m.group(2), 16)), literal)
                for ch in literal:
                    if ord(ch) > 0x7E:
                        found.setdefault(ord(ch), where)
            for call in re.findall(r"drawCharacter\s*\(([^;]*)", code):
                arguments = [a.strip() for a in call.split(",")]
                # The code point is the third argument, which may carry the call's closing
                # parenthesis.
                number = re.fullmatch(r"(0x[0-9a-fA-F]+|\d+)\s*\)*\s*", arguments[2]) if len(arguments) >= 3 else None
                if number and int(number.group(1), 0) > 0x7E:
                    found.setdefault(int(number.group(1), 0), where)
    return found


def cmap(path):
    from fontTools.ttLib import TTFont
    return set(TTFont(path, lazy=True).getBestCmap())


# The dog-ear: a page's top right corner folded down. The page's top and right edges run
# into the fold; the corner beyond it is gone, left empty; and the flap lies on the page, a
# triangle with a white center, its right angle pointing into the page. Drawn here, as no
# source font has one, in a square as tall as the other icons, centered at their height.
# On the page the firmware draws the flap alone (U+E001, the bezel standing in for the
# edges), larger, matching DOG_EAR_* in renderer.cpp. Its lines are hinted: the outer
# points rounded to the pixel grid, and each inner point a stroke (DOG_EAR_CVT[0]) from its
# edge, or 1 + sqrt(2) strokes (DOG_EAR_CVT[1]) along the diagonal, never under a pixel, so
# the lines stay one pixel wide at the smallest menu sizes.
DOG_EAR_SIDE = 0.72    # the square's side, in ems
DOG_EAR_CENTER = 0.36  # its center's height above the baseline, in ems
DOG_EAR_FOLD = 0.6     # the fold's legs, as a fraction of the side
DOG_EAR_STROKE = 0.04  # the lines, as a fraction of the side

def dog_ear_cvt(units):
    import math
    w = DOG_EAR_STROKE * DOG_EAR_SIDE * units
    return [round(w), round(w * (1 + math.sqrt(2)))]

def draw_dog_ear_flap(pen, units):
    return draw_dog_ear(pen, units, edges=False)

def draw_dog_ear(pen, units, edges=True):
    """Draw the glyph; returns its advance and its hinting instructions."""
    import math
    s = DOG_EAR_SIDE * units
    x0 = units / 20
    y0 = DOG_EAR_CENTER * units - s / 2
    x1, y1 = x0 + s, y0 + s
    w = DOG_EAR_STROKE * s
    f = DOG_EAR_FOLD * s
    count = [0]
    def polygon(points):
        first = count[0]
        pen.moveTo(points[0])
        for point in points[1:]:
            pen.lineTo(point)
        pen.closePath()
        count[0] += len(points)
        return list(range(first, first + len(points)))
    # Each axis: points rounded to the grid, then (point, from, cvt) placed from another.
    rounded = {"x": [], "y": []}
    placed = {"x": [], "y": []}
    # TrueType fills clockwise contours; a counter runs the other way.
    if edges:
        t = polygon([(x0, y1), (x1 - f, y1), (x1 - f, y1 - w), (x0, y1 - w)])    # the top edge
        r = polygon([(x1 - w, y1 - f), (x1, y1 - f), (x1, y0), (x1 - w, y0)])    # the right edge
        rounded["x"] += [t[0], t[3], t[1], t[2], r[1], r[2]]
        rounded["y"] += [t[0], t[1], r[0], r[1], r[2], r[3]]
        placed["x"] += [(r[0], r[1], 0), (r[3], r[2], 0)]
        placed["y"] += [(t[3], t[0], 0), (t[2], t[1], 0)]
    a, b, c = (x1 - f, y1), (x1, y1 - f), (x1 - f, y1 - f)               # the flap
    o = polygon([a, b, c])
    inner = f - w * math.sqrt(2) - 2 * w  # each side set in by w
    cx, cy = c[0] + w, c[1] + w
    i = polygon([(cx, cy), (cx + inner, cy), (cx, cy + inner)])
    rounded["x"] += o
    rounded["y"] += o
    placed["x"] += [(i[0], o[2], 0), (i[2], o[2], 0), (i[1], o[1], 1)]
    placed["y"] += [(i[0], o[2], 0), (i[1], o[2], 0), (i[2], o[0], 1)]
    program = []
    for axis, vector in (("x", 1), ("y", 0)):
        program.append(f"SVTCA[{vector}]")
        for point in rounded[axis]:
            program += [f"PUSHB[ ] {point}", "MDAP[1]"]
        for point, origin, cvt in placed[axis]:
            # MIRP[01100]: keep the minimum distance (a pixel), round, gray distance
            program += [f"PUSHB[ ] {origin}", "SRP0[ ]", f"PUSHB[ ] {point} {cvt}", "MIRP[01100]"]
    return x1 + x0, program                                              # the advance

def build_icons(sources, output):
    """Assemble ICONS into one TrueType font, scaled to UNITS_PER_EM."""
    from fontTools.fontBuilder import FontBuilder
    from fontTools.misc.transform import Transform
    from fontTools.pens.boundsPen import BoundsPen
    from fontTools.pens.cu2quPen import Cu2QuPen
    from fontTools.pens.recordingPen import DecomposingRecordingPen
    from fontTools.pens.transformPen import TransformPen
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    from fontTools.ttLib import TTFont

    fonts = {key: TTFont(path) for key, path in sources.items()}
    order, glyphs, metrics, mapping = [".notdef"], {}, {}, {}
    glyphs[".notdef"] = TTGlyphPen(None).glyph()
    metrics[".notdef"] = (UNITS_PER_EM // 2, 0)
    reference = fonts["dejavu-sans"]["hhea"]
    for target, key, source, degrees, *fit in ICONS:
        if key == "drawn":
            from fontTools.ttLib.tables import ttProgram
            pen = TTGlyphPen(None)
            advance, instructions = globals()["draw_" + source](pen, UNITS_PER_EM)
            name = f"u{target:04X}"
            order.append(name)
            glyph = pen.glyph()
            glyph.recalcBounds(None)
            glyph.program = ttProgram.Program()
            glyph.program.fromAssembly(instructions)
            glyphs[name] = glyph
            # FreeType puts a glyph's leftmost point at its left side bearing.
            metrics[name] = (round(advance), glyph.xMin)
            mapping[target] = name
            continue
        zoom, center = fit or (1, None)
        font = fonts[key]
        glyph_set = font.getGlyphSet()
        name = font.getBestCmap()[source]
        scale = UNITS_PER_EM / font["head"].unitsPerEm
        advance, lsb = font["hmtx"][name]
        outline = DecomposingRecordingPen(glyph_set)  # composites, such as ⇅, as outlines
        glyph_set[name].draw(outline)
        bounds = BoundsPen(glyph_set)
        glyph_set[name].draw(bounds)
        x0, y0, x1, y1 = bounds.bounds
        # Rotate about the glyph's center, then keep its left side bearing and its height
        # above the baseline, so a rotated chevron sits where the original did.
        cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
        turn = Transform().translate(cx, cy).rotate(degrees * 3.141592653589793 / 180).translate(-cx, -cy)
        moved = BoundsPen(None)
        outline.replay(TransformPen(moved, turn))
        mx0, my0, mx1, my1 = moved.bounds
        if center is None:
            place = Transform().scale(scale).translate(lsb - mx0, cy - (my0 + my1) / 2).transform(turn)
        else:
            # Enlarged, centered at that height, with a twentieth of an em on each side
            units = font["head"].unitsPerEm
            lsb = units / 20 / zoom
            place = (Transform().scale(scale * zoom)
                     .translate(lsb - mx0, center * units / zoom - (my0 + my1) / 2).transform(turn))
        pen = TTGlyphPen(None)
        outline.replay(TransformPen(Cu2QuPen(pen, max_err=1, reverse_direction=False), place))
        glyph_name = f"u{target:04X}"
        order.append(glyph_name)
        glyphs[glyph_name] = pen.glyph()
        if center is not None:
            width = (mx1 - mx0) + 2 * lsb
            metrics[glyph_name] = (round(width * scale * zoom), round(lsb * scale * zoom))
        else:
            width = advance if degrees == 0 else (mx1 - mx0) + 2 * lsb
            metrics[glyph_name] = (round(width * scale), round(lsb * scale))
        mapping[target] = glyph_name
    builder = FontBuilder(UNITS_PER_EM, isTTF=True)
    builder.setupGlyphOrder(order)
    builder.setupCharacterMap(mapping)
    builder.setupGlyf(glyphs)
    builder.setupHorizontalMetrics(metrics)
    ascent = round(reference.ascent * UNITS_PER_EM / fonts["dejavu-sans"]["head"].unitsPerEm)
    descent = round(reference.descent * UNITS_PER_EM / fonts["dejavu-sans"]["head"].unitsPerEm)
    builder.setupHorizontalHeader(ascent=ascent, descent=descent)
    builder.setupNameTable({"familyName": "Diptyx Icons", "styleName": "Regular",
                            "copyright": "Glyphs from " + ICON_SOURCES})
    builder.setupOS2(sTypoAscender=ascent, sTypoDescender=descent, usWinAscent=ascent, usWinDescent=-descent)
    builder.setupPost()
    # The drawn glyphs' hints: their control values and what their instructions need.
    from fontTools.ttLib import newTable
    font = builder.font
    cvt = newTable("cvt ")
    from array import array
    cvt.values = array("h", dog_ear_cvt(UNITS_PER_EM))
    font["cvt "] = cvt
    maxp = font["maxp"]
    maxp.maxStackElements = max(maxp.maxStackElements, 16)
    maxp.maxSizeOfInstructions = max(len(g.program.getBytecode()) for g in glyphs.values()
                                     if hasattr(g, "program") and g.program)
    maxp.maxZones = 1
    font["head"].flags |= 1 << 3  # integer pixel sizes, as hinting expects
    builder.save(output)
    print(f"{os.path.basename(output)}: {len(ICONS)} icons")


def read_hex(path):
    """Read a Unifont .hex file: one glyph per line, CODEPOINT:BITMAP, 16 rows of 1 or 2 bytes."""
    import gzip
    glyphs = {}
    with (gzip.open if path.endswith(".gz") else open)(path, "rt") as source:
        for line in source:
            codepoint, _, bits = line.strip().partition(":")
            if bits:
                glyphs[int(codepoint, 16)] = bytes.fromhex(bits)
    return glyphs


def build_unifont(glyphs, output, family):
    """Build a bitmap-only OpenType font with one 16-pixel strike, laid out on Unifont's
    cell: an advance of 8 or 16 pixels, and the baseline 2 pixels above the bottom. Each
    bitmap keeps the hex rows, trimmed to the inked ones. A blank glyph gets a 1-pixel empty
    bitmap, since an empty one would mark it missing."""
    from fontTools.fontBuilder import FontBuilder
    from fontTools.ttLib import newTable
    from fontTools.ttLib.tables import E_B_D_T_, E_B_L_C_
    from fontTools.ttLib.tables.BitmapGlyphMetrics import SmallGlyphMetrics

    upem, ascent, descent = 1024, 14, 2
    unit = upem // 16
    codepoints = sorted(glyphs)
    order = [".notdef"] + [glyph_name(c) for c in codepoints]
    builder = FontBuilder(upem, isTTF=True)
    builder.setupGlyphOrder(order)
    builder.setupCharacterMap({c: glyph_name(c) for c in codepoints})
    widths = {".notdef": 8, **{glyph_name(c): len(glyphs[c]) // 2 for c in codepoints}}
    builder.setupHorizontalMetrics({name: (width * unit, 0) for name, width in widths.items()})
    builder.setupHorizontalHeader(ascent=ascent * unit, descent=-descent * unit)
    builder.setupNameTable({"familyName": family, "styleName": "Regular",
                            "copyright": "GNU Unifont: SIL Open Font License 1.1, or GNU GPL 2 or later with the font embedding exception"})
    builder.setupOS2(sTypoAscender=ascent * unit, sTypoDescender=-descent * unit,
                     usWinAscent=ascent * unit, usWinDescent=descent * unit, fsSelection=1 << 6)
    builder.setupPost()
    builder.setupMaxp()
    font = builder.font
    font["maxp"].tableVersion = 0x00005000  # no outlines

    bitmaps = {}
    for name in order:
        bits = glyphs[int(name[3:] if name.startswith("uni") else name[1:], 16)] if name != ".notdef" else bytes(16)
        width = len(bits) // 2
        stride = width // 8
        rows = [bits[r * stride:(r + 1) * stride] for r in range(16)]
        inked = [r for r, row in enumerate(rows) if any(row)]
        bitmap = E_B_D_T_.ebdt_bitmap_format_1(None, None)
        del bitmap.data
        metrics = SmallGlyphMetrics()
        metrics.Advance = width
        metrics.BearingX = 0
        if inked:
            metrics.height, metrics.width, metrics.BearingY = inked[-1] - inked[0] + 1, width, ascent - inked[0]
            bitmap.imageData = b"".join(rows[inked[0]:inked[-1] + 1])
        else:
            metrics.height, metrics.width, metrics.BearingY = 1, 1, 0
            bitmap.imageData = b"\0"
        bitmap.metrics = metrics
        bitmaps[name] = bitmap
    ebdt = newTable("EBDT")
    ebdt.version = 2.0
    ebdt.strikeData = [bitmaps]
    font["EBDT"] = ebdt

    line = E_B_L_C_.SbitLineMetrics()
    for field, value in (("ascender", ascent), ("descender", -descent), ("widthMax", 16), ("caretSlopeNumerator", 0),
                         ("caretSlopeDenominator", 0), ("caretOffset", 0), ("minOriginSB", 0), ("minAdvanceSB", 0),
                         ("maxBeforeBL", ascent), ("minAfterBL", -descent), ("pad1", 0), ("pad2", 0)):
        setattr(line, field, value)
    strike = E_B_L_C_.Strike()
    size = strike.bitmapSizeTable
    size.hori = size.vert = line
    size.colorRef, size.ppemX, size.ppemY, size.bitDepth, size.flags = 0, 16, 16, 1, 1
    index = E_B_L_C_.eblc_index_sub_table_1(None, None)
    index.indexFormat, index.imageFormat, index.names = 1, 1, order
    strike.indexSubTables = [index]
    eblc = newTable("EBLC")
    eblc.version = 2.0
    eblc.strikes = [strike]
    font["EBLC"] = eblc
    font.save(output)
    print(f"{os.path.basename(output)}: {len(codepoints)} glyphs, {os.path.getsize(output)} bytes")


def glyph_name(codepoint):
    return f"uni{codepoint:04X}" if codepoint <= 0xFFFF else f"u{codepoint:05X}"


def parse_ranges(text):
    codepoints = set()
    for part in text.split(","):
        low, _, high = part.replace("U+", "").partition("-")
        codepoints.update(range(int(low, 16), int(high or low, 16) + 1))
    return codepoints


def generate(args):
    # Each font is built from the sources given for it, and the others are left as they are.
    if args.vera:
        for name in TEXT_FONTS + BOOK_FONTS:
            shutil.copyfile(os.path.join(args.vera, name), os.path.join(FONTS, name))
    if args.font:
        build_icons(dict(font.split("=", 1) for font in args.font), os.path.join(FONTS, ICON_FONT))
    if not args.unifont:
        return check()
    # The Unifont subset covers what the text and icon fonts do not.
    covered = cmap(os.path.join(FONTS, TEXT_FONTS[0])) | cmap(os.path.join(FONTS, ICON_FONT))
    missing = set(used_codepoints()) - covered
    base = read_hex(sorted(glob.glob(os.path.join(args.unifont, "unifont-[0-9]*.hex.gz")))[-1])
    upper = read_hex(sorted(glob.glob(os.path.join(args.unifont, "unifont_upper-[0-9]*.hex.gz")))[-1])
    everything = {**base, **upper}
    wanted = parse_ranges(UNIFONT_RANGES) | missing
    build_unifont({c: bits for c, bits in everything.items() if c in wanted}, os.path.join(FONTS, UNIFONT_BASE), "Unifont")
    if args.card:
        build_unifont(base, os.path.join(args.card, "unifont.otb"), "Unifont")
        build_unifont(upper, os.path.join(args.card, "unifont_upper.otb"), "Unifont Upper")
    return check()


def check():
    try:
        # Unifont's bitmaps are the fallback for book text; what the interface draws itself
        # should be in the outline text and icon fonts.
        covered = set()
        for name in TEXT_FONTS + [ICON_FONT]:
            path = os.path.join(FONTS, name)
            if os.path.exists(path):
                covered |= cmap(path)
    except ImportError:
        print("make_ui_fonts.py: fontTools is not installed; not checking interface glyphs")
        return 0
    missing = {u: where for u, where in used_codepoints().items() if u not in covered}
    for u, where in sorted(missing.items()):
        print(f"{where}: U+{u:04X} ({chr(u)}) is in no interface text or icon font; add it to ICONS and run make_ui_fonts.py")
    return 1 if missing else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="check coverage instead of generating")
    parser.add_argument("--vera", help="directory holding Vera.ttf, VeraBd.ttf, VeraIt.ttf, and VeraBI.ttf")
    parser.add_argument("--font", action="append", default=[], metavar="NAME=PATH",
                        help="a source font for ICONS")
    parser.add_argument("--unifont", help="directory holding unifont and unifont_upper .hex.gz files")
    parser.add_argument("--card", help="also build the complete Unifont .otb files into this directory")
    args = parser.parse_args()
    if args.check:
        return check()
    needed = {icon[1] for icon in ICONS} - {font.split("=", 1)[0] for font in args.font} - {"drawn"}
    if args.font and needed:
        parser.error("building ui-icons.ttf needs --font for " + ", ".join(sorted(needed)))
    if not (args.vera or args.font or args.unifont):
        parser.error("give --vera, --font, or --unifont for the fonts to build")
    return generate(args)


if __name__ == "__main__":
    sys.exit(main())
