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

# The MIKA Shiba Inu, from images/icon.png, 80 x 74, 4 bits per pixel. 0 lets the background through, 1-6 are soft outer edges
COAT, CREAM, SHADE, DARK = (224,140,70), (255,249,238), (176,94,46), (31,36,34)
S = 8
im = Image.open("../images/icon.png").convert("RGB").crop((52, 59, 204, 199)).resize((80 * S, 74 * S), Image.BICUBIC)
flat = im.copy(); ImageDraw.floodfill(flat, (0, 0), (255, 0, 255), thresh=190)
mask = Image.new("L", im.size); mask.putdata([0 if p == (255, 0, 255) else 255 for p in flat.getdata()])
im, mask = im.resize((80, 74), Image.BOX), mask.resize((80, 74), Image.BOX)
mid = lambda a, b: tuple((x + y) // 2 for x, y in zip(a, b))
pal = [COAT, CREAM, SHADE, DARK, mid(COAT, CREAM), mid(COAT, SHADE), mid(COAT, DARK), mid(CREAM, DARK), (0, 0, 0)]
near = lambda c, L: min(range(len(L)), key=lambda i: sum((x - y) ** 2 for x, y in zip(c, L[i])))
q = []
for c, a in zip(im.getdata(), mask.getdata()):
    q.append(0 if a < 32 else 7 + near(c, pal[:8]) if a > 223 else 1 + 3 * near(c, [COAT, CREAM]) + min(2, (a - 32) // 64))
out.append("static const u16 shibaPal[8]={%s};" % ",".join("0x%04X" % ((r >> 3) << 11 | (g >> 2) << 5 | b >> 3) for r, g, b in pal[:8]))
out.append("static const u8 shiba[]={%s};" % ",".join(str(q[i] | q[i + 1] << 4) for i in range(0, len(q), 2)))
open("gen.h", "w").write("\n".join(out) + "\n")
