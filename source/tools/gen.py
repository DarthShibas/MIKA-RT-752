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

# The MIKA fox, the same shape and coat as the icon, 80 x 86, 4 bits per pixel. 0 lets the background through, 1-6 are soft outer edges
O = [(11,9),(41,33),(59,33),(89,9),(89,56),(55,94),(45,94),(11,56)]
COAT, CREAM, SHADE, DARK = (224,140,70), (255,249,238), (176,94,46), (31,36,34)
S = 8
im, mask = Image.new("RGB", (80 * S, 86 * S), COAT), Image.new("L", (80 * S, 86 * S), 0)
k = lambda P: [((x - 10) * S, (y - 8) * S) for x, y in P]
d = ImageDraw.Draw(im)
ImageDraw.Draw(mask).polygon(k(O), fill=255)
d.polygon(k([(11,56),(45,94),(55,94),(89,56),(66,66),(50,88),(34,66)]), fill=CREAM)
for P, c in (([(17,20.5),(33,33),(17,41)], SHADE), ([(27,44.5),(36,41.5),(42,46.5),(40,52)], CREAM), ([(23,50),(40,58),(40,66),(23,59)], DARK)):
    d.polygon(k(P), fill=c); d.polygon(k([(100 - x, y) for x, y in P]), fill=c)
d.polygon(k([(45,86),(55,86),(52,94),(48,94)]), fill=DARK)
im, mask = im.resize((80, 86), Image.BOX), mask.resize((80, 86), Image.BOX)
mid = lambda a, b: tuple((x + y) // 2 for x, y in zip(a, b))
pal = [COAT, CREAM, SHADE, DARK, mid(COAT, CREAM), mid(COAT, SHADE), mid(COAT, DARK), mid(CREAM, DARK), (0, 0, 0)]
near = lambda c, L: min(range(len(L)), key=lambda i: sum((x - y) ** 2 for x, y in zip(c, L[i])))
q = []
for c, a in zip(im.getdata(), mask.getdata()):
    q.append(0 if a < 32 else 7 + near(c, pal[:8]) if a > 223 else 1 + 3 * near(c, [COAT, CREAM]) + min(2, (a - 32) // 64))
out.append("static const u16 foxPal[8]={%s};" % ",".join("0x%04X" % ((r >> 3) << 11 | (g >> 2) << 5 | b >> 3) for r, g, b in pal[:8]))
out.append("static const u8 fox[]={%s};" % ",".join(str(q[i] | q[i + 1] << 4) for i in range(0, len(q), 2)))
open("gen.h", "w").write("\n".join(out) + "\n")
