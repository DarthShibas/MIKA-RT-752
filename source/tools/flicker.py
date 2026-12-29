#!/usr/bin/env python3
"""Flicker on every screen: pixels that showed something else for a moment before they were as they should be.  flicker.py EMULATOR FIRMWARE.bin
The emulator counts a pixel when it got a new color less than 120 ms after the last one. Made-up channels."""
import os, re, subprocess, sys, tempfile
E, F = map(os.path.abspath, sys.argv[1:3]); H = os.path.dirname(os.path.abspath(__file__)); T = tempfile.mkdtemp(); os.chdir(T); bad = 0
subprocess.run([sys.executable, H + "/fixture.py", "m", "s", F], check=True); LIST, NAMES = 0x3E0000, 0x3E8000
bcd = lambda f: bytes(int(("%08d" % f)[k:k + 2], 16) for k in (6, 4, 2, 0)); s = bytearray(open("s", "rb").read()); s[LIST:LIST + 0x8000] = b"\xff" * 0x8000
for n in range(40): s[LIST + 32 * n:LIST + 32 * n + 32] = bcd(14500000 + 2500 * n) * 2 + b"\xff" * 4 + bytes([0x80, 0x30, 8, 0, 0, 1 + n % 2, 0, 0xA0]) + (b"CHANNEL %d" % (n + 1)).ljust(12)
s[NAMES:NAMES + 128] = b"MIKA999\0" + b"".join(n.ljust(12) for n in (b"LOCAL", b"SHTF")).ljust(120, b"\0"); open("s", "wb").write(s)
K = dict(zip("4560123789", [(0, 0), (0, 1), (0, 2), (0, 3), (1, 0), (1, 1), (1, 2), (4, 0), (4, 1), (4, 2)]))
keys = lambda s: "".join("mat %d %d 90 160\n" % K[c] for c in s); hold = lambda c: "mat %d %d 900 900\n" % K[c]
MENU, UP, DOWN, EXIT, AB, YL, HASH, STAR, SIDE2 = "mat 3 0 90 300\n", "mat 2 2 90 350\n", "mat 2 1 90 350\n", "mat 3 3 90 400\n", "mat 2 3 90 400\n", "mat 2 0 90 400\n", "mat 4 3 90 400\n", "mat 1 3 90 400\n", "mat 5 1 90 900\n"
SIG = "sig 14500000 %d 0\n"; WAIT = "run 4000\n"; REC = MENU + keys("43") + MENU + "mat 3 3 1500 400\n" + "tone 700 300\n" + SIG % 150 + "run 6000\nsig 0 0 0\nrun 3500\n" + SIG % 150 + "run 2500\nsig 0 0 0\nrun 3500\n"
# name: how to get there, what is watched, how many pixels are all right: the S meter and the spectrum move by themselves
SCENES = {
    "main screen, nothing on the air": ("", WAIT, 0), "main screen, going through the channels": ("", UP * 5 + DOWN * 3 + AB + UP * 3, 0), "a steady signal comes and goes": ("", (SIG % 120 + "run 1500\nsig 0 0 0\nrun 1500\n") * 2, 60),
    "VFO, typing a frequency": (HASH, keys("145500") + UP * 3, 0), "scan, ten channels a second": ("", "mat 1 3 90 5000\n", 20000), "transmitting": ("", "mat 5 2 3500 900\n", 60), "battery going down": ("", "adc 8 3000\nrun 1500\nadc 8 2900\nrun 1500\n", 0),
    "power, squelch and other notes": ("", hold("6") * 2 + "run 2000\n", 0),
    "menu: groups": (MENU, WAIT + DOWN * 6, 0), "menu: settings": (MENU + MENU, WAIT + DOWN * 12, 0), "menu: choices": (MENU + keys("07") + MENU, WAIT + DOWN * 8, 0), "menu: zones of a channel": (MENU + keys("14") + MENU, MENU + DOWN + MENU + "run 1500\n", 0),
    "zone of a side": ("mat 2 3 900 900\n", WAIT + DOWN * 3 + AB, 0), "channel list": (YL, WAIT + DOWN * 8 + UP * 3 + STAR, 0), "typing in the channel list": (YL, keys("012") + "run 500\n", 0), "what the keys do when held": ("mat 3 0 900 900\n", WAIT + DOWN * 8, 0),
    "last heard, counting seconds": (SIG % 150 + "run 1500\nsig 0 0 0\nrun 2500\n" + UP + "sig 14502500 150 0\nrun 1500\nsig 0 0 0\nrun 2500\n" + hold("9"), WAIT * 2 + DOWN, 0),
    "recordings": (REC + MENU + keys("44") + MENU, WAIT + DOWN + UP, 0), "listening to a recording": (REC + MENU + keys("44") + MENU + DOWN, MENU + "run 5500\n", 0),
    "weather": (SIDE2, WAIT + UP * 2, 0), "weather with a signal": ("sig 16255000 150 0\n" + SIDE2, "sig 0 0 0\nrun 1500\nsig 16255000 150 0\nrun 1500\n", 0), "alert only": (SIDE2, STAR + "run 1500\n", 0),
    "copy frequency, waiting": (hold("4"), WAIT, 0), "copy frequency, found": (hold("4"), "copy 14652000 1000\nrun 4000\n", 0), "DTMF code": ("mat 3 3 900 900\n", keys("123") + DOWN, 0), "channel name": (MENU + keys("11") + MENU, keys("223") + UP + DOWN, 0),
    "FM radio with RDS": ("fmst 983\nrds 93ed ROCK_98 A_song_with_a_long_title_by_somebody\n" + hold("0") + keys("983"), "run 9000\n", 60), "FM radio, going through stations": ("fmst 983\nfmst 1011\n" + hold("0") + keys("983"), UP * 3 + HASH + "run 1500\n", 0),
    "spectrum after the scan": ("settle 4\nalso 14652000 170\nmat 5 3 900 9000\n", "run 6000\n", 0), "spectrum, listening": ("settle 4\nalso 14652000 170\nmat 5 3 900 9000\n" + UP, "run 4000\n", 300), "spectrum, scanning another band": ("settle 4\nmat 5 3 900 9000\n", "mat 0 1 90 6000\n", 15000), "spectrum, the level": ("settle 4\nalso 14652000 170\nmat 5 3 900 9000\n", "mat 0 2 90 250\n" * 3 + "mat 4 2 90 250\n" * 3 + "run 2500\n", 0),
    "light off and on": (MENU + keys("27") + MENU + UP * 3 + MENU + "mat 3 3 1500 300\n", "run 7000\n" + UP + "run 1000\n", 0), "another theme": ("", MENU + keys("25") + MENU + DOWN * 4 + EXIT, 0)}
for name, (there, watch, fine) in SCENES.items():
    if len(sys.argv) > 3 and not re.search(sys.argv[3], name): continue
    o = subprocess.run([E, "m", "s"], input="adc 8 3050\nbk 0\npins 1\nrun 4500\n" + there + "run 1000\nshot a.ppm\nflick\n" + watch + "flick n\nshot b.ppm\nstat\n", capture_output=True, text=True, timeout=300).stdout
    m = re.search(r"flick n=(\d+) back=(\d+) y=(-?\d+)-(-?\d+)", o); n, back = int(m[1]), int(m[2]); good = back <= fine and "FAULT" not in o and "WATCHDOG" not in o; bad += not good
    print("ok  " if good else "BAD ", name.ljust(40), "" if not n else "%6d pixels, %6d of them back as before, lines %s to %s" % (n, back, m[3], m[4]), flush=True)
    if len(sys.argv) > 4: os.replace("a.ppm", "%s/%s a.ppm" % (sys.argv[4], name)); os.replace("b.ppm", "%s/%s b.ppm" % (sys.argv[4], name))
print("failed:", bad); sys.exit(bad > 0)
