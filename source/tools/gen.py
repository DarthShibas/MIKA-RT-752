#!/usr/bin/env python3
"""Makes gen.h: fonts (from DejaVu Sans, 2 bits per pixel) and the shared color themes."""
from PIL import Image, ImageDraw, ImageFont
D = "/usr/share/fonts/truetype/dejavu/"
out = ["/* Made by tools/gen.py. Do not edit. */"]

def font(name, path, size, chars, top, h, digits_same=True):
    f = ImageFont.truetype(D + path, size)
    dw = max(round(f.getlength(c)) for c in "0123456789")
    w, off, data = [], [], []
    for c in chars:
        n = dw if (c in "0123456789-" and digits_same) else max(2, round(f.getlength(c)))
        im = Image.new("L", (n, h), 0)
        ImageDraw.Draw(im).text(((n - f.getlength(c)) / 2, -top), c, font=f, fill=255)
        off.append(len(data)); w.append(n)
        bits = [min(3, (p + 42) // 85) for p in im.getdata()]
        for i in range(0, len(bits), 4):
            data.append(sum(b << (2 * k) for k, b in enumerate(bits[i:i + 4])))
    out.append("static const u8 %s_w[]={%s};" % (name, ",".join(map(str, w))))
    out.append("static const u16 %s_o[]={%s};" % (name, ",".join(map(str, off))))
    out.append("static const u8 %s_d[]={%s};" % (name, ",".join(map(str, data))))
    return len(data)

A = "".join(chr(c) for c in range(32, 127))
font("fs", "DejaVuSansCondensed-Bold.ttf", 9, A, 1, 11)
font("fm", "DejaVuSansCondensed-Bold.ttf", 12, A, 1, 15)
font("fb", "DejaVuSansCondensed-Bold.ttf", 24, "0123456789.- ", 5, 19)

names, rows = [], []
import os
for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "themes.txt")):
    p = l.split("|")
    names.append(p[0].strip())
    c = []
    for x in p[1].split():
        a = x.split("-")
        for h in (a if len(a) == 2 else a):
            v = int(h, 16)
            c.append("0x%04X" % ((v >> 19) << 11 | (v >> 10 & 63) << 5 | (v >> 3 & 31)))
    assert len(c) == 13, l
    rows.append("{" + ",".join(c) + "}")
out.append("static const char themeNames[12][12]={%s};" % ",".join('"%s"' % n for n in names))
out.append("static const u16 themes[12][13]={%s};" % ",\n".join(rows))
open("gen.h", "w").write("\n".join(out) + "\n")
