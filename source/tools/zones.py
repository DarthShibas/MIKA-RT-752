#!/usr/bin/env python3
"""Zones: one for A and one for B, two for a channel, the start in the chosen ones, empty ones. Made-up channels.  zones.py EMULATOR FIRMWARE.bin"""
import os, re, subprocess, sys, tempfile
E, F = map(os.path.abspath, sys.argv[1:3]); H = os.path.dirname(os.path.abspath(__file__)); T = tempfile.mkdtemp(); os.chdir(T); bad = 0
subprocess.run([sys.executable, H + "/fixture.py", "m", "s", F], check=True); base = open("s", "rb").read()
bcd = lambda f: bytes(int(("%08d" % f)[k:k + 2], 16) for k in (6, 4, 2, 0)); LIST, NAMES = 0x3E0000, 0x3E8000
K = dict(zip("4560123789", [(0, 0), (0, 1), (0, 2), (0, 3), (1, 0), (1, 1), (1, 2), (4, 0), (4, 1), (4, 2)]))
keys = lambda s: "".join("mat %d %d 90 160\n" % K[c] for c in s); MENU, UP, DOWN, SHUT, AB, HOLD = "mat 3 0 90 250\n", "mat 2 2 90 300\n", "mat 2 1 90 300\n", "mat 3 3 900 1500\n", "mat 2 3 90 300\n", "mat 2 3 900 900\n"
def memory(zones, names=("LOCAL", "SHTF"), old=base):  # the byte for the zones of channel 1, 2, 3 ...
    s = bytearray(old); s[LIST:LIST + 0x8000] = b"\xff" * 0x8000
    for n, z in enumerate(zones): s[LIST + 32 * n:LIST + 32 * n + 32] = bcd(14500000 + 2500 * n) * 2 + b"\xff" * 4 + bytes([0x80, 0x30, 8, 0, 0, z, 0, 0xA0]) + (b"CHANNEL %d" % (n + 1)).ljust(12)
    s[NAMES:NAMES + 128] = b"MIKA999\0" + b"".join(n.encode().ljust(12) for n in names).ljust(120, b"\0"); return bytes(s)
def run(s, script):  # what the radio's memory and its settings are afterwards
    open("s", "wb").write(s); o = subprocess.run([E, "m", "s"], input="adc 8 3050\nbk 1\npins 2\nrun 3500\n" + script + "run 1500\nsave m2 s2\nstat\n", capture_output=True, text=True, timeout=300).stdout
    s = open("s2", "rb").read(); A, B = s[0x3F0000:0x3F0098], s[0x3F1000:0x3F1098]; seq = lambda x: x[4] | x[5] << 8 if x[:4] == b"97KM" else -1; v = A if seq(A) > seq(B) else B
    return dict(s=s, zone=[v[6 + 22], v[42]], ch=[v[32] | v[33] << 8, v[34] | v[35] << 8], rev=v[41], z=[s[LIST + 32 * n + 17] for n in range(8)], ok="FAULT" not in o and "WATCHDOG" not in o)
def ok(t, c, x=""): global bad; bad += not c; print("ok  " if c else "BAD ", t, "" if c else x, flush=True)
pick = lambda z: MENU + keys("16") + MENU + DOWN * z + MENU + SHUT; own = lambda n: MENU + keys("14") + MENU + DOWN * n + MENU + SHUT  # n lines down from where the list starts
Z = [0, 1, 0x12, 0x21, 2, 0x0B, 0x33, 0]; r = run(memory(Z), "")
ok("switched on: nothing is changed, and the CPS sees that each side has a zone", r["z"] == Z and r["rev"] == 11 and r["zone"] == [0, 0] and r["ok"], (r["z"], r["rev"], r["zone"]))
r = run(memory(Z), pick(2)); ok("zone 2 for A: only A goes there", r["zone"] == [2, 0] and r["ch"] == [2, 249] or r["ch"] == [2, 0] and r["zone"] == [2, 0], (r["zone"], r["ch"])); two = r["s"]; B0 = r["ch"][1]
r = run(two, AB + pick(1)); ok("zone 1 for B: A stays in zone 2", r["zone"] == [2, 1] and r["ch"] == [2, 1], (r["zone"], r["ch"])); both = r["s"]
seen = [run(two, UP * n)["ch"][0] for n in range(1, 4)]; ok("Up stays in the zone of A, also for channels with two", seen == [3, 4, 2], seen)
r = [run(both, UP * n)["ch"] for n in range(1, 5)]; ok("Up on B stays in the zone of B, and A doesn't move", r == [[2, 2], [2, 3], [2, 1], [2, 2]], r)
r = run(both, AB + UP); ok("back on A: the zone of A again", r["ch"] == [3, 1] and r["zone"] == [2, 1], (r["zone"], r["ch"]))
r = run(both, ""); ok("switched off and on: both zones and channels are kept", r["zone"] == [2, 1] and r["ch"] == [2, 1], (r["zone"], r["ch"]))
r = run(memory(Z), HOLD + DOWN * 2 + MENU + AB + HOLD + keys("1") + "run 1500\n"); ok("the same with yellow right held, by list and by number", r["zone"] == [2, 1] and r["ch"] == [2, 1], (r["zone"], r["ch"]))
r = run(memory(Z), HOLD + AB + DOWN + MENU); ok("yellow right in that list: the zone of the other side", r["zone"] == [0, 1] and r["ch"][1] == 1, (r["zone"], r["ch"]))
r = run(both, keys("007") + "run 500\n" + AB + HOLD + keys("2") + "run 500\n"); ok("a channel typed outside the zone stays when the other side changes", r["ch"] == [2, 6] and r["zone"] == [2, 1], (r["zone"], r["ch"]))
r = run(both, pick(3)); ok("an empty zone can't be chosen", r["zone"] == [2, 1], r["zone"])
r = run(memory([0, 0, 0, 0, 0, 2, 2, 1], old=both), ""); ok("the computer wrote other channels: each side starts on the first one of its zone", r["zone"] == [2, 1] and r["ch"] == [5, 7], (r["zone"], r["ch"]))
r = run(memory([1, 1, 0], old=both), ""); ok("the zone of A is empty now: All channels there, B stays", r["zone"] == [0, 1] and r["ch"][1] == 1, (r["zone"], r["ch"]))
# up to v2.7 both sides had one zone
def older(s, rev=9, b=0):
    s = bytearray(s)
    for a in (0x3F0000, 0x3F1000):
        if s[a:a + 4] != b"97KM": continue
        s[a + 41], s[a + 42] = rev, b; c = 0x5AA5
        for x in s[a:a + 148]: c = ((c << 1 | c >> 15) + x) & 0xFFFF
        s[a + 148:a + 150] = bytes([c & 255, c >> 8])
    return bytes(s)
r = run(older(two), ""); ok("updated from v2.7: both sides are in the zone it had", r["zone"] == [2, 2] and r["ch"] == [2, 2] and r["rev"] == 11, (r["zone"], r["ch"], r["rev"]))
r = run(older(both, 10, 77), UP); ok("a zone that can't be: All channels", r["zone"] == [2, 0], r["zone"])
# the zones of a channel
one = memory([0, 1, 0]); r = run(one, own(1)); ok("put in a zone", r["z"][0] == 2, r["z"])
r = run(one, MENU + keys("14") + MENU + MENU + DOWN + MENU + SHUT); ok("and in a second one, without leaving the list", sorted((r["z"][0] & 15, r["z"][0] >> 4)) == [1, 2], r["z"]); twice = r["s"]
r = run(twice, own(2)); ok("not in a third", sorted((r["z"][0] & 15, r["z"][0] >> 4)) == [1, 2], r["z"])
r = run(twice, own(1)); ok("taken out of one: the byte is as in older versions", r["z"][0] == 1, r["z"])
r = run(twice, MENU + keys("14") + MENU + DOWN + SHUT); ok("only looking changes nothing", r["z"][0] == run(twice, "")["z"][0], r["z"])
s = memory([1 + n % 3 if n % 2 else 0x21 for n in range(999)]); r = run(s, pick(2) + UP + AB + pick(3) + UP); ok("999 channels, zones on all of them", r["zone"] == [2, 3] and r["ch"][0] == 1 and r["ch"][1] % 2 == 1, (r["zone"], r["ch"]))
print("failed:", bad); sys.exit(bad > 0)
