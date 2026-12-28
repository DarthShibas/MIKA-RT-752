#!/usr/bin/env python3
"""Startup beep and key beep, each on its own, and the update from v2.1. sounds.py emulator new.bin old.bin   (firmware files; the memory is made up)"""
import os, re, subprocess, sys
E, NEW, OLD = [os.path.abspath(x) for x in sys.argv[1:4]]; H = os.path.dirname(os.path.abspath(__file__)); bad = 0
rd = lambda p: open(p, "rb").read()
def ok(t, c, x=""):
    global bad; bad += not c; print("ok  " if c else "BAD ", t, "" if c else x)
def fix(fw, m): subprocess.run([sys.executable, H + "/fixture.py", m, "sp.bin", fw], check=True)
fix(OLD, "old.bin"); fix(NEW, "new.bin")
def run(m, s, script):
    o = subprocess.run([E, m, s], input="adc 8 3050\nbk 0\npins 1\n" + script + "stat\n", capture_output=True, text=True).stdout
    assert "faults=0" in o, o[-300:]
    t = [float(x) for x in re.findall(r"PC15=1.*?t=([\d.]+)", o)]
    return t, o
def total(b):
    s = 0x5AA5
    for x in b: s = ((s << 1 | s >> 15) & 0xffff) + x & 0xffff
    return s
def block(sf):  # the newest one of two
    L = [a for a in (0x3F0000, 0x3F1000) if sf[a:a + 4] == b"\x39\x37\x4b\x4d"]; assert L
    return max(L, key=lambda a: int.from_bytes(sf[a + 4:a + 6], "little"))
N = None
def edit(src, dst, **k):
    global N; f = bytearray(rd(src)); a = block(f)
    if N is None: N = next(n for n in range(100, 200, 2) if total(f[a:a + n]) == int.from_bytes(f[a + n:a + n + 2], "little"))
    for o, v in k.items(): f[a + {"beep": 11, "dark": 125, "rev": 41}[o]] = v
    f[a + N:a + N + 2] = total(f[a:a + N]).to_bytes(2, "little"); open(dst, "wb").write(f)
get = lambda f: (lambda b, a: (b[a + 11], b[a + 125], b[a + 41]))(rd(f), block(rd(f)))
KEY = "mat 3 0 90 200\nmat 3 3 90 200\n"  # MENU, EXIT
def sounds(m, s, out="o.bin"):
    t, o = run(m, s, "run 5000\n" + KEY + "run 4000\nsave x.bin " + out + "\n"); return sum(x < 5000 for x in t), sum(x >= 5000 for x in t)
r = sounds("old.bin", "sp.bin", "v21.bin"); ok("v2.1: sounds at the start and with the keys", r[0] == 2 and r[1] >= 2, r)
edit("v21.bin", "v21off.bin", beep=0); r = sounds("old.bin", "v21off.bin"); ok("v2.1 with key beep off: silent", r == (0, 0), r)
r = sounds("new.bin", "v21.bin", "a.bin"); ok("update, key beep on: as before", r[0] == 2 and r[1] >= 2 and get("a.bin") == (1, 0, 9), (r, get("a.bin")))
r = sounds("new.bin", "v21off.bin", "b.bin"); ok("update, key beep off: still silent, startup beep off", r == (0, 0) and get("b.bin") == (0, 2, 9), (r, get("b.bin")))
edit("v21.bin", "d.bin", dark=1); r = sounds("new.bin", "d.bin", "d2.bin"); ok("update keeps the scan lamp off", get("d2.bin") == (1, 1, 9), get("d2.bin"))
r = sounds("new.bin", "sp.bin", "e.bin"); ok("first start: both on", r[0] == 2 and r[1] >= 2 and get("e.bin") == (1, 0, 9), (r, get("e.bin")))
edit("a.bin", "f.bin", dark=2); r = sounds("new.bin", "f.bin"); ok("startup beep off alone: keys still beep", r[0] == 0 and r[1] >= 2, r)
edit("a.bin", "f.bin", beep=0); r = sounds("new.bin", "f.bin"); ok("key beep off alone: still sounds at the start", r == (2, 0), r)
edit("a.bin", "f.bin", dark=3); r = sounds("new.bin", "f.bin"); ok("scan lamp and startup beep off together", r[0] == 0 and get("o.bin")[1] == 3, r)
D = dict(zip("4560123789", [(0,0),(0,1),(0,2),(0,3),(1,0),(1,1),(1,2),(4,0),(4,1),(4,2)])); dig = lambda s: "".join("mat %d %d 90 160\n" % D[c] for c in s)
M = "mat 3 0 90 250\n"
t, o = run("new.bin", "a.bin", "run 5000\n" + M + dig("32") + "run 900\nshot m1.ppm\n" + M + "mat 2 1 90 250\nshot m2.ppm\n" + M + "run 4000\nsave x.bin g.bin\n"); ok("menu 32 switches it", get("g.bin") == (1, 2, 9), get("g.bin"))
print("failed:", bad); sys.exit(bad > 0)
