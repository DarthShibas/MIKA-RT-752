#!/usr/bin/env python3
"""The menu: every number leads to its setting and changes that one only, the lists of choices, typing a tone or a channel, EXIT.  menu.py EMULATOR FIRMWARE.bin"""
import os, subprocess, sys, tempfile
E, F = map(os.path.abspath, sys.argv[1:3]); H = os.path.dirname(os.path.abspath(__file__)); T = tempfile.mkdtemp(); os.chdir(T); bad = 0
subprocess.run([sys.executable, H + "/fixture.py", "m", "s", F], check=True); LIST = 0x3E0000
K = dict(zip("4560123789", [(0, 0), (0, 1), (0, 2), (0, 3), (1, 0), (1, 1), (1, 2), (4, 0), (4, 1), (4, 2)]))
keys = lambda s: "".join("mat %d %d 90 160\n" % K[c] for c in s)
MENU, UP, DOWN, EXIT, SHUT, AB, YL, HASH, PTT = "mat 3 0 90 250\n", "mat 2 2 90 200\n", "mat 2 1 90 200\n", "mat 3 3 90 250\n", "mat 3 3 900 1500\n", "mat 2 3 90 250\n", "mat 2 0 90 250\n", "mat 4 3 90 300\n", "mat 5 2 400 700\n"
def run(script, start="s"):
    o = subprocess.run([E, "m", start], input="adc 8 3050\nbk 0\npins 1\nrun 3500\n" + script + "run 1500\nsave m2 s2\nstat\n", capture_output=True, text=True, timeout=300).stdout
    s = open("s2", "rb").read(); A, B = s[0x3F0000:0x3F0098], s[0x3F1000:0x3F1098]; seq = lambda x: x[4] | x[5] << 8 if x[:4] == b"97KM" else -1; v = A if seq(A) > seq(B) else B
    return dict(v=v[6:148], c=s[LIST:LIST + 32], all=s[LIST:LIST + 32 * 999], ok="FAULT" not in o and "WATCHDOG" not in o, s=s, tx=o.count("BKW 30=C1FE") + o.count("BKW 30=c1fe"))
def ok(t, c, x=""): global bad; bad += not c; print("ok  " if c else "BAD ", t, "" if c else x, flush=True)
run(keys("001")); os.replace("s2", "start"); base = run("", "start")
ONOFF = [9, 18, 19, 20, 21, 24, 29, 31, 35]
# number in the menu: its place in the settings, as KITSUNE CPS has them
AT = {1: 0, 2: 1, 9: 25, 16: 22, 17: 23, 18: 2, 19: 18, 20: 7, 21: 11, 22: 6, 23: 12, 24: 13, 25: 3, 26: 15, 27: 4, 28: 16, 29: 17, 31: 5, 33: 24, 34: 19, 35: 14, 36: 10, 37: 8, 38: 9, 39: 20, 40: 21, 41: 116, 42: 117, 43: 118}
AT.update({45 + i: 96 + i for i in range(20)})
wrong = []
TOP = {1: 9, 2: 9, 17: 2, 22: 6, 23: 4, 25: 11, 26: 4, 27: 6, 28: 3, 33: 3, 34: 4, 36: 1, 39: 1, 40: 1, 41: 5, 42: 4, 45: 23, 64: 23}
for n, at in sorted(AT.items()):
    if n == 16: continue  # zones.py
    r = run(MENU + keys("%02d" % n) + MENU + ("" if n in ONOFF + [43] else DOWN + MENU) + SHUT, "start"); d = [i for i, (x, y) in enumerate(zip(base["v"], r["v"])) if x != y and i not in (26, 27, 28, 29, 34)]
    if d != [at] or not r["ok"]: wrong.append((n, at, d, r["ok"]))
ok("every number changes its own setting and nothing else", not wrong, wrong)
wrong = []
for n, top in TOP.items():  # up from the first choice comes the last one: none is missing
    r = run(MENU + keys("%02d" % n) + MENU + UP * (base["v"][AT[n]] - (n > 44 and base["v"][AT[n]] > 4) + 1) + MENU + SHUT, "start")
    if r["v"][AT[n]] != top: wrong.append((n, top, r["v"][AT[n]]))
ok("the lists have every choice, up to the last one", not wrong, wrong)
for n, bit in ((30, 1), (32, 2)): r = run(MENU + keys(str(n)) + MENU + SHUT, "start"); ok("%d is one of the two in one byte" % n, r["v"][119] == base["v"][119] ^ bit and [i for i in range(96, 119) if r["v"][i] != base["v"][i]] == [], (base["v"][119], r["v"][119]))
CH = {3: 13, 4: 13, 5: 19, 6: 8, 7: 10, 8: 4, 13: 14, 14: 17, 15: 19}; wrong = []
for n, at in CH.items():
    r = run(MENU + keys("%02d" % n) + MENU + ("" if n == 13 else MENU if n == 14 else DOWN + MENU) + SHUT, "start"); d = [i for i, (x, y) in enumerate(zip(base["c"], r["c"])) if x != y]
    if not d or not set(d) - {19} <= {at, at + 1, at + 2, at + 3} or r["all"][32:] != base["all"][32:]: wrong.append((n, at, d))
ok("and the ones of the channel change this channel only", not wrong, wrong)
r = run(MENU + "".join(DOWN * 1 for _ in range(4)) + MENU + DOWN * 2 + MENU + DOWN + MENU + SHUT, "start"); d = [i for i in range(96) if r["v"][i] != base["v"][i] and i not in (26, 27, 28, 29, 34)]; ok("the same without a number: Screen, third line", d == [4], d)
r = run(MENU + keys("4") + EXIT * 3 + "run 2500\n" + MENU + keys("18") + MENU + SHUT, "start"); ok("a number typed earlier doesn't mix with the next one", r["v"][2] != base["v"][2] and r["v"][7] == base["v"][7])
r = run(MENU + keys("25") + MENU + DOWN * 3 + EXIT + SHUT, "start"); ok("EXIT leaves the theme as it was", r["v"] == base["v"], [i for i in range(142) if r["v"][i] != base["v"][i]])
r = run(MENU + keys("25") + MENU + DOWN * 3 + SHUT, "start"); ok("held EXIT too", r["v"][3] == base["v"][3])
r = run(MENU + keys("45") + MENU + UP + MENU + SHUT, "start"); a = r["v"][96]; r = run(MENU + keys("45") + MENU + DOWN * 3 + MENU + DOWN * 0 + SHUT, "start"); ok("the choices for a button go round", a == 19 and r["v"][96] == 23, (a, r["v"][96]))
r = run(MENU + keys("48") + MENU + UP * 13 + MENU + SHUT, "start"); q = run(MENU + keys("48") + MENU + UP * 12 + MENU + SHUT, "start"); ok("PTT on side B isn't there for a held button", (q["v"][99], r["v"][99]) == (3, 2), (base["v"][99], q["v"][99], r["v"][99]))
tone = lambda r, at: r["c"][at] | r["c"][at + 1] << 8
for t, w in (("885", 885), ("1000", 1000), ("2035", 2035), ("023", 0x2800 | 0o023), ("754", 0x2800 | 0o754)): r = run(MENU + keys("07") + MENU + keys(t) + MENU + SHUT, "start"); ok("TX tone, typed %s" % t, tone(r, 10) == w, hex(tone(r, 10)))
r = run(MENU + keys("06") + MENU + AB * 2 + YL + DOWN + MENU + SHUT, "start"); ok("yellow right and left: six choices further and back", tone(r, 8) == 825 or tone(r, 8) == 854, tone(r, 8))
r = run(MENU + keys("10") + MENU + keys("123") + MENU, "start"); ok("save to a channel by its number", r["all"][32 * 122 + 20:32 * 122 + 32] == r["c"][20:32] and r["all"][32 * 122:32 * 122 + 8] == r["c"][:8])
r = run(HASH + MENU + keys("13") + MENU + keys("12") + MENU + DOWN + MENU + keys("11") + MENU + SHUT, "start"); ok("VFO: nothing of a channel can be changed", r["all"] == base["all"] and r["ok"])
r = run(MENU + AB + keys("06") + MENU + DOWN + MENU + SHUT, "start"); n = [i for i in range(999) if r["all"][32 * i:32 * i + 32] != base["all"][32 * i:32 * i + 32]]; ok("yellow right in the menu: now it is the channel of side B", n == [base["v"][28] | base["v"][29] << 8], n)
r = run(MENU + keys("12") + MENU + MENU + SHUT, "start"); ok("delete, but No", r["all"] == base["all"])
r = run("".join((MENU, DOWN, UP, AB, YL, EXIT)[(i * i + i // 5) % 6] for i in range(150)), "start"); ok("keys in a mixed order: no crash", r["ok"])
# up to v2.8 the vibration was on or off
def v28(vib):
    s = bytearray(open("start", "rb").read())
    for a in (0x3F0000, 0x3F1000):
        if s[a:a + 4] != b"97KM": continue
        s[a + 41], s[a + 30] = 10, vib; c = 0x5AA5
        for x in s[a:a + 148]: c = ((c << 1 | c >> 15) + x) & 0xFFFF
        s[a + 148:a + 150] = bytes([c & 255, c >> 8])
    open("old", "wb").write(s); return run("", "old")["v"]
ok("updated from v2.8: vibration on is one second, off stays off", (v28(1)[24], v28(1)[35], v28(0)[24], v28(0)[35]) == (2, 11, 0, 11), (v28(1)[24], v28(0)[24]))
print("failed:", bad); sys.exit(bad > 0)
