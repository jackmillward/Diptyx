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

"""Make the engravings shown across both pages, or on one, in src/images, from their artwork.

  conspicilla  Conspicilla, spectacle sellers and readers, plate 15 of Stradanus's Nova
      Reperta (Jan Collaert after Jan van der Straet, c. 1590; Rijksmuseum
      RP-P-2004-74-115, CC0), in art/conspicilla.png
  casse  a composing room, "L'Opération de la casse", the vignette of Imprimerie en
      Lettres, plate 1, from the plates of Diderot and d'Alembert's Encyclopédie (Robert
      Bénard after Louis-Jacques Goussier, 1760s; Paris Musées, Musée Carnavalet G.33153,
      CC0), in art/casse.png
  impressio  Impressio Librorum, a printing shop, plate 4 of the Nova Reperta, the
      standby artwork in sd-card_files/idle_screen_left.jpg and idle_screen_right.jpg
  sculptura  Sculptura in Aes, an engraver's workshop, plate 19 of the Nova Reperta
      (Metropolitan Museum of Art MM28911, CC0), in art/sculptura.png
  luyken_binder  two etchings from Jan Luyken's Het Menselyk Bedryf (1694), one to a
      page: De Plaatsnyder, the copperplate engraver, and De Boeckbinder, the
      bookbinder (Rijksmuseum RP-P-OB-44.541 and RP-P-OB-44.519, CC0), in
      art/luyken-binder.png
  luyken_paper  De Papiermaaker and De Boeckdrucker, the papermaker and the printer,
      from the same series (Rijksmuseum RP-P-OB-44.516 and RP-P-OB-44.517, CC0), in
      art/luyken-paper.png
  schlosser  Der Schlosser, the locksmith, plate 110 of Christoph Weigel's Abbildung der
      gemein-nützlichen Haupt-Stände (Regensburg, 1698; Bibliothèque nationale de France,
      Gallica btv1b8553025f, view 121, public domain), one page, in art/schlosser.png:
      the plate's title and picture, without its verse, taken from the scan's red channel,
      in which the library's red stamp all but disappears, with the paper made white;
      made for the keyboard, but not shown, so not built into the firmware
  readers  two readers in spectacles at a bookseller's counter, from Conspicilla, an inset
      160 by 216 pixels, a third of a page each way, in art/readers.png: cropped from the
      Rijksmuseum's scan, reduced, then sharpened and its paper made white, so its lines
      survive dithering at this size
  compositor  the compositor of Fig. 2 setting type at his case, from the casse print above,
      an inset like readers, in art/compositor.png: 735 by 992 pixels at (1310, 790) of
      the 3189 by 4961 scan
  pressman  the pressman pulling the bar of his press, from De Boeckdrucker in the
      luyken_paper print above, an inset, in art/pressman.png: 1380 by 1863 pixels at
      (262, 1600) of the 2804 by 4930 scan
  apprentice  a boy drawing at a sloping board, at the bottom left of the sculptura print
      above, an inset, in art/apprentice.png: 720 by 972 pixels at (700, 1780) of the 4000
      by 3041 scan

Those three insets are reduced with Lanczos, sharpened (UnsharpMask, radius 2, 100
percent), and their tones stretched so that the darkest 15 percent of pixels are black and
the lightest 45 percent (the paper and its faint hatching) white, which leaves the dithering
to the shading between.

include/engravings.h says where the firmware shows each.

Each file in art/ holds both pages side by side (960 by 648), except those in PAGES, which
hold one page (480 by 648), and those in INSETS, which hold a smaller image at its size. Each print is cropped to its
scene, without the plate border, caption, or verse, and its tones are mapped to the printing
shop's so that all of them dither alike. Each image is dithered (Floyd-Steinberg), which on
the panel keeps more of its shading than thresholding, though thresholding keeps its lines
crisper. --threshold NAME thresholds that image instead, for comparison. Each page is
written as NAME_left.png and NAME_right.png, 1-bit grayscale PNGs (480 by 648 pixels),
1 for white, which Renderer::drawBitmap draws; dithered as they are, they are about a tenth
smaller than the bare bits.

    make_splash.py [--threshold NAME]...

It needs Pillow.
"""

import argparse
import os
import struct
import zlib

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
CARD = os.path.join(HERE, "..", "sd-card_files")
ART = os.path.join(HERE, "art")
OUTPUT = os.path.join(HERE, "src", "images")
WIDTH, HEIGHT = 480, 648
THRESHOLD = 128
IMAGES = {"conspicilla": "conspicilla.png", "casse": "casse.png", "impressio": None, "sculptura": "sculptura.png",
          "luyken_binder": "luyken-binder.png", "luyken_paper": "luyken-paper.png"}
PAGES = {"schlosser": "schlosser.png"}
INSETS = {"readers": "readers.png", "compositor": "compositor.png", "pressman": "pressman.png",
          "apprentice": "apprentice.png"}


def pages(name):
    """Return the left and right pages of an image, in grayscale."""
    if IMAGES[name]:
        both = Image.open(os.path.join(ART, IMAGES[name])).convert("L")
        both = both.resize((2 * WIDTH, HEIGHT), Image.LANCZOS)
        return both.crop((0, 0, WIDTH, HEIGHT)), both.crop((WIDTH, 0, 2 * WIDTH, HEIGHT))
    return tuple(Image.open(os.path.join(CARD, f"idle_screen_{side}.jpg")).convert("L")
                 for side in ("left", "right"))


def write_png(output, width, height, depth, rows):
    """Write a grayscale PNG of the given bit depth from its packed rows. Every row is
    unfiltered: dithering leaves nothing for PNG's predictors, and with them the files are
    larger (Pillow's choice made the apprentice half again the size of its bare bits)."""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    raw = b"".join(b"\0" + row for row in rows)
    with open(output, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, depth, 0, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
    print(f"{os.path.basename(output)}: {os.path.getsize(output)} bytes")


def convert(image, output, threshold, size=(WIDTH, HEIGHT)):
    width, height = size
    if image.size != size:
        image = image.resize(size, Image.LANCZOS)
    if threshold:
        image = image.point(lambda v: 255 if v >= THRESHOLD else 0)
    bits = image.convert("1", dither=Image.Dither.NONE if threshold else Image.Dither.FLOYDSTEINBERG).tobytes()
    write_png(output, width, height, 1, [bits[y * width // 8:(y + 1) * width // 8] for y in range(height)])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--threshold", action="append", choices=list(IMAGES) + list(PAGES) + list(INSETS), default=[],
                        help="threshold this image rather than dither it")
    args = parser.parse_args()
    os.makedirs(OUTPUT, exist_ok=True)
    for name in IMAGES:
        for side, page in zip(("left", "right"), pages(name)):
            convert(page, os.path.join(OUTPUT, f"{name}_{side}.png"), name in args.threshold)
    for name, file in PAGES.items():
        page = Image.open(os.path.join(ART, file)).convert("L")
        convert(page, os.path.join(OUTPUT, f"{name}.png"), name in args.threshold)
    for name, file in INSETS.items():
        inset = Image.open(os.path.join(ART, file)).convert("L")
        convert(inset, os.path.join(OUTPUT, f"{name}.png"), name in args.threshold, inset.size)


if __name__ == "__main__":
    main()
