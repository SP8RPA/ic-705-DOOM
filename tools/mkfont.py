# IC-705 DOOM -- Modified firmware by SP8RPA
# Copyright (C) 2026 SP8RPA
# SPDX-License-Identifier: GPL-3.0-or-later (with an additional term under section 7(b), see ADDITIONAL_TERMS.md)
"""Generuje font 8x16 (ASCII 32..126) z DejaVu Sans Mono Bold do font8x16.h.
DejaVu: licencja Bitstream Vera / public domain zmiany -- wolno osadzac."""
import sys
from PIL import Image, ImageDraw, ImageFont
f = ImageFont.truetype(sys.argv[1], 14)
out = ["/* wygenerowane przez tools/mkfont.py z DejaVu Sans Mono Bold 14 px */",
       "static const unsigned char font8x16[95][16] = {"]
for ch in range(32, 127):
    im = Image.new("L", (8, 16), 0)
    ImageDraw.Draw(im).text((0, -1), chr(ch), font=f, fill=255)
    rows = []
    for y in range(16):
        b = 0
        for x in range(8):
            if im.getpixel((x, y)) > 110: b |= 0x80 >> x
        rows.append(b)
    out.append("  {" + ",".join(f"0x{r:02X}" for r in rows) + "}, /* %r */" % chr(ch))
out.append("};")
open(sys.argv[2], "w").write("\n".join(out) + "\n")
