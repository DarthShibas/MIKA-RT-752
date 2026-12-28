#!/usr/bin/env python3
"""Zones: two for a channel, the start in the chosen one, an empty one. Made-up channels.  zones.py EMULATOR FIRMWARE.bin"""
import os, re, subprocess, sys, tempfile
E, F = map(os.path.abspath, sys.argv[1:3]); H = os.path.dirname(os.path.abspath(__file__)); T = tempfile.mkdtemp(); os.chdir(T); bad = 0
subprocess.run([sys.executable, H + "/fixture.py", "m", "s", F], check=True); base = open("s", "rb").read()
bcd = lambda f: bytes(int(("%08d" % f)[k:k + 2], 16) for k in (6, 4, 2, 0)); LIST, NAMES = 0x3E0000, 0x3E8000
K = dict(zip("4560123789", [(0, 0), (0, 1), (0, 2), (0, 3), (1, 0), (1, 1), (1, 2), (4, 0), (4, 1), (4, 2)]))
keys = lambda s: "".join("mat %d %d 90 160\n" % K[c] for c in s); MENU, UP, EXIT = "mat 3 0 90 250\n", "mat 2 2 90 300\n", "mat 3 3 90 1500\n"
def memory(zones, names=("LOCAL", "SHTF"), old=base):  # the byte for the zones of channel 1, 2, 3 ...
    s = bytearray(old); s[LIST:LIST + 0x8000] = b"\xff" * 0x8000
    for n, z in enumerate(zones): s[LIST + 32 * n:LIST + 32 * n + 32] = bcd(14500000 + 2500 * n) * 2 + b"\xff" * 4 + bytes([0x80, 0x30, 8, 0, 0, z, 0, 0xA0]) + (b"CHANNEL %d" % (n + 1)).ljust(12)
    s[NAMES:NAMES + 128] = b"MIKA999\0" + b"".join(n.encode().ljust(12) for n in names).ljust(120, b"\0"); return bytes(s)
def run(s, script):  # what the radio's memory and its settings are afterwards
    open("s", "wb").write(s); o = subprocess.run([E, "m", "s"], input="adc 8 3050\nbk 1\npins 2\nrun 3500\n" + script + "run 1500\nsave m2 s2\nstat\n", capture_output=True, text=True, timeout=300).stdout
    s = open("s2", "rb").read(); A, B = s[0x3F0000:0x3F0098], s[0x3F1000:0x3F1098]; seq = lambda x: x[4] | x[5] << 8 if x[:4] == b"97KM" else -1; v = A if seq(A) > seq(B) else B
    return dict(s=s, zone=v[6 + 22], ch=[v[32] | v[33] << 8, v[34] | v[35] << 8], rev=v[41], z=[s[LIST + 32 * n + 17] for n in range(8)], ok="FAULT" not in o and "WATCHDOG" not in o)
def ok(t, c, x=""): global bad; bad += not c; print("ok  " if c else "BAD ", t, "" if c else x, flush=True)
pick = lambda z: MENU + keys("16") + MENU + UP * z + MENU + EXIT; own = lambda n: MENU + keys("14") + MENU + UP * n + MENU + EXIT
Z = [0, 1, 0x12, 0x21, 2, 0x0B, 0x33, 0]; r = run(memory(Z), "")
ok("switched on: nothing is changed, and the CPS sees that two zones are possible", r["z"] == Z and r["rev"] == 9 and r["ok"], r["z"])
r = run(memory(Z), pick(2)); ok("zone 2 chosen: both sides go to its first channel", r["zone"] == 2 and r["ch"] == [2, 2], (r["zone"], r["ch"])); two = r["s"]
seen = [run(two, UP * n)["ch"][0] for n in range(1, 4)]; ok("Up stays in the zone, also for channels with two", seen == [3, 4, 2], seen)
r = run(two, ""); ok("switched off and on: still in zone 2", r["zone"] == 2 and r["ch"] == [2, 2], (r["zone"], r["ch"]))
r = run(memory([0, 0, 0, 0, 0, 2, 2], old=two), ""); ok("the computer wrote other channels: it starts on the first one of the zone", r["zone"] == 2 and r["ch"] == [5, 5], (r["zone"], r["ch"]))
r = run(memory([1, 1, 0], old=two), ""); ok("the zone is empty now: All channels", r["zone"] == 0, r["zone"])
one = memory([0, 1, 0]); r = run(one, own(2)); ok("put in a zone", r["z"][0] == 2, r["z"])
r = run(r["s"], own(1)); ok("and in a second one", sorted((r["z"][0] & 15, r["z"][0] >> 4)) == [1, 2], r["z"]); both = r["s"]
r = run(both, own(3)); ok("not in a third", sorted((r["z"][0] & 15, r["z"][0] >> 4)) == [1, 2], r["z"])
r = run(both, own(2)); ok("taken out of one: the byte is as in older versions", r["z"][0] == 1, r["z"])
r = run(both, MENU + keys("14") + MENU + MENU + EXIT); ok("No change changes nothing", r["z"][0] == run(both, "")["z"][0], r["z"])
s = memory([1 + n % 3 if n % 2 else 0x21 for n in range(999)]); r = run(s, pick(2) + UP); ok("999 channels, zones on all of them", r["zone"] == 2 and r["ch"] == [1, 250], (r["zone"], r["ch"]))
print("failed:", bad); sys.exit(bad > 0)
