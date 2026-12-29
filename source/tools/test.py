#!/usr/bin/env python3
"""Runs the firmware in the emulator. test.py emulator mcu128k.bin spi4m.bin [which tests]"""
import math, os, re, subprocess, sys, tempfile
E, M, S = sys.argv[1:4]
bad = 0
def run(name, script, check, motor=False):
    global bad
    if len(sys.argv) > 4 and not re.search(sys.argv[4], name): return
    o = subprocess.run([E, M, S], input="adc 8 3050\nbk 1\npins 2\n" + script + "\nstat\n", capture_output=True, text=True, timeout=300).stdout
    ev = [l for l in o.splitlines() if re.match(r"BKW (30|33|36)=|P(B7|A13|C15)=|REBOOT|WATCHDOG|FAULT", l)]
    on, tx, t0, dur, pa = 0, False, 0, [], False
    for l in ev:
        t = float(re.search(r"t=([\d.]+)", l)[1])
        m = re.match(r"BKW 30=(\w+)", l)
        if m:
            v = int(m[1], 16)
            if v & 2 and not tx: tx, t0, on = True, t, on + 1
            elif not v & 2 and tx: tx = False; dur.append(t - t0)
        if l.startswith(("REBOOT", "WATCHDOG")): pa = False  # the pins go back to inputs
        if l.startswith("PB7="): pa = l[4] == "1"
    r = dict(on=on, tx=tx, dur=dur, pa=pa, faults=o.count("FAULT"), reboots=o.count("REBOOT") + o.count("WATCHDOG"), text=o)
    ok = check(r) and r["faults"] == 0 and "BUSCUT" not in o
    ok = ok and (motor or not any(int(x, 16) & 8 for x in re.findall(r"BKW 33=(\w+)", o)))  # the vibration motor
    bad += not ok
    print("ok  " if ok else "BAD ", name, "" if ok else {k: v for k, v in r.items() if k != "text"})
B = "run 3500\n"
P = "mat 5 2 %d 700\n"
SHUT = "mat 3 3 1600 300\n"  # EXIT held: the menu closes from anywhere
ONOFF = "09 13 18 19 20 21 24 29 30 31 32 35 43".split()  # these change at once with MENU, the others have a list of choices
def menu(n, down): return "mat 3 0 90 200\n" + keys(n) + "mat 3 0 90 200\n" + ("mat 3 0 90 200\n" * (down - 1) if n in ONOFF else "mat 2 1 90 150\n" * down + "mat 3 0 90 200\n") + SHUT
VFO = "mat 4 3 100 300\n"  # the # key
def keys(s): return "".join("mat %d %d 90 160\n" % dict(zip("4560123789", [(0,0),(0,1),(0,2),(0,3),(1,0),(1,1),(1,2),(4,0),(4,1),(4,2)]))[c] for c in s)
off = lambda r: not r["tx"] and not r["pa"]
run("PTT transmits and stops", B + P % 500, lambda r: r["on"] == 1 and off(r) and 400 < r["dur"][0] < 800)
run("UHF uses its own power stage", B + "mat 2 2 90 300\n" + P % 400, lambda r: r["on"] == 1 and off(r) and "BKW 33=0136" in r["text"] and "PB7=1" not in r["text"])
run("VHF doesn't switch the UHF stage on", B + P % 400, lambda r: "BKW 33=0136" not in r["text"] and "PB7=1" in r["text"])
run("PTT held at power-on: update mode", "mat 5 2 5000 600\n", lambda r: r["on"] == 0 and off(r))
run("PTT in the update mode does nothing", "mat 5 2 5000 600\n" + P % 400, lambda r: r["on"] == 0 and off(r))
run("EXIT leaves the update mode", "mat 5 2 3000 600\nmat 3 3 200 100\n" + B + P % 400, lambda r: r["on"] == 1 and off(r) and r["reboots"] == 1)
run("air band channel can't transmit", B + "mat 2 2 90 200\n" * 2 + P % 400, lambda r: r["on"] == 0)
run("weather channel can't transmit", B + "mat 2 3 90 200\n" + P % 400, lambda r: r["on"] == 0)
run("VFO in the amateur band", B + VFO + keys("145500") + P % 400, lambda r: r["on"] == 1 and off(r))
run("VFO outside it", B + VFO + keys("155500") + P % 400, lambda r: r["on"] == 0)
run("VFO 460 MHz", B + VFO + keys("460500") + P % 400, lambda r: r["on"] == 0)
run("VFO 300 MHz", B + VFO + keys("300000") + P % 400, lambda r: r["on"] == 0)
run("low battery", "adc 8 2300\n" + B + P % 400, lambda r: r["on"] == 0)
run("short taps on PTT", B + "mat 5 2 30 60\n" * 12 + "run 800\n", off)
run("time limit", B + menu("22", 4) + P % 40000, lambda r: r["on"] == 1 and off(r) and 29000 < r["dur"][0] < 31500)
run("crash while transmitting", B + "matd 5 2 1\nrun 500\ncrash\nrun 300\n", lambda r: r["on"] == 1 and off(r) and r["reboots"] == 1)
run("hang while transmitting", B + "matd 5 2 1\nrun 500\nhang\nrun 4000\n", lambda r: r["on"] == 1 and off(r) and r["reboots"] == 1)
run("scan, then PTT", B + "mat 1 3 90 1500\n" + P % 400, lambda r: r["on"] == 1 and off(r))
run("PTT in the spectrum", B + "mat 5 3 900 900\n" + P % 400, lambda r: r["on"] == 1 and off(r))
run("all keys, twice", B + "".join("mat %d %d 90 200\n" % (c, r) for _ in "ab" for c in range(5) for r in range(4)), lambda r: r["on"] == 0)
run("calibration is never touched", B + "mat 3 0 90 200\n" * 6 + "run 6000\nspeek 2200 4\nspeek 23e0 6\n", lambda r: "00 dc dc dc" in r["text"] and "13 10 27 24" in r["text"])
def heard(r):  # the chip's audio stage and its FM audio are on when the amplifier goes on, as in the factory's firmware
    a = f = 0; good = False
    for l in r["text"].splitlines():
        m = re.match(r"BKW (30|47)=(\w+)", l)
        if m and m[1] == "30": a = int(m[2], 16)
        if m and m[1] == "47": f = int(m[2], 16) >> 8 & 15
        if l.startswith("PC15=1") and a == 0xBFF1 and f == 1: good = True
    return good and r["on"] == 0
run("a signal is audible", B + "mat 2 2 90 200\nsig 44600000 150 0\nrun 1500\n", heard)
run("VFO 223.500", B + VFO + keys("223500") + P % 400, lambda r: r["on"] == 1 and off(r) and "PB7=1" in r["text"] and "BKW 33=0136" not in r["text"])
run("VFO 230 MHz", B + VFO + keys("230000") + P % 400, lambda r: r["on"] == 0)
run("33 cm only receives", B + VFO + keys("906500") + P % 400, lambda r: r["on"] == 0 and "BKW 39=0567" in r["text"])
SP = "settle 4\nalso 14694000 170\nalso 125200000 170\n" + B + "mat 5 3 900 900\n"
run("spectrum waits for the meter, finds the signal and gives the gain back", SP + "run 4000\nmat 2 2 90 1500\n", lambda r: r["on"] == 0 and "PC15=1" in r["text"].split("BKW 7e=b03e")[-1] and "BKW 7e=303e" in r["text"].split("BKW 7e=b03e")[-1])
WEAK = "settle 4\nalso 14700000 118\n" + B + "mat 5 3 900 7000\n%smat 2 2 90 2500\n"
plays = lambda r: "BKW 30=bff1" in r["text"].split("MARK")[-1]
run("a weak signal in the spectrum is played", WEAK % "echo MARK\n", plays)
run("6 raises the level at once: it isn't any more", WEAK % ("mat 0 2 90 300\n" * 6 + "echo MARK\n"), lambda r: not plays(r))
run("and 9 lowers it again", WEAK % ("mat 0 2 90 300\n" * 6 + "mat 4 2 90 300\n" * 6 + "echo MARK\n"), plays)
BAND = "settle 4\n%s" + B + "mat 5 3 900 5000\necho MARK\nmat 1 1 90 %d\n"	# the next band up: 150.8 to 156 MHz
def stops(r):  # where it listened, one after the other: the frequency that was set last before the sound came on
    L, lo, hi = [], 0, 0
    for l in r["text"].split("MARK")[-1].splitlines():
        m = re.match(r"BKW (38|39|30)=(\w+)", l)
        if m and m[1] == "38": lo = int(m[2], 16)
        elif m and m[1] == "39": hi = int(m[2], 16)
        elif m and m[2] == "bff1" and (not L or L[-1] != (hi << 16 | lo) // 1000): L.append((hi << 16 | lo) // 1000)
    return L
THREE = "also 15200000 150\nalso 15400000 150\nalso 15540000 150\n"; UP, DOWN, AGAIN = "mat 2 2 90 2000\n", "mat 2 1 90 2000\n", "mat 2 2 900 5500\n"
def steps(r):  # every frequency it was tuned to, in kHz
    L, lo = [], 0
    for l in r["text"].split("MARK")[-1].splitlines():
        m = re.match(r"BKW (38|39)=(\w+)", l)
        if m and m[1] == "38": lo = int(m[2], 16)
        elif m: L.append((int(m[2], 16) << 16 | lo) / 100)
    return L
run("another band is scanned to its end, and no signal stops it", BAND % (THREE, 6000), lambda r: not plays(r) and set(150800 + 12.5 * i for i in range(417)) <= set(steps(r)))
run("then it stops", BAND % (THREE, 6000) + "echo MARK\nrun 5000\n", lambda r: not steps(r))
run("UP: from peak to peak, and from the last to the first", BAND % (THREE, 6000) + UP * 4, lambda r: stops(r) == [15200, 15400, 15540, 15200])
run("DOWN: the other way round", BAND % (THREE, 6000) + DOWN * 3, lambda r: stops(r) == [15540, 15400, 15200])
run("UP during the scan: it goes on to the end first", BAND % (THREE, 1200) + "mat 2 2 90 6000\n", lambda r: stops(r) == [15200] and 156000 in steps(r))
run("UP or DOWN held: the whole band again, from the start, and no signal stops it", BAND % (THREE, 6000) + UP * 2 + "echo MARK\n" + AGAIN, lambda r: not plays(r) and {150800, 153500, 156000} <= set(steps(r)))
run("and the first peak is the first one again", BAND % (THREE, 6000) + UP * 2 + "echo MARK\n" + AGAIN + UP, lambda r: stops(r) == [15200])
run("a new signal needs a new scan", BAND % ("", 6000) + "also 15300000 150\n" + UP + "echo MARK\n" + AGAIN + UP, lambda r: stops(r) == [15300])
run("a peak that is gone: silent, until it comes back", BAND % (THREE, 6000) + "also\necho MARK\n" + UP + "echo WAS\nalso 15200000 150\nrun 1500\n", lambda r: "bff1" not in r["text"].split("MARK")[-1].split("WAS")[0] and stops(r) == [15200])
run("9 goes down to 0 dB, and then every little peak counts", BAND % ("", 6000) + "mat 4 2 90 200\n" * 6 + "echo MARK\n" + UP * 2, lambda r: len(stops(r)) == 2)
run("EXIT ends the scan and the spectrum", BAND % ("", 1000) + "mat 3 3 90 1500\n" + P % 400, lambda r: r["on"] == 1 and off(r))
run("23 cm spectrum, then PTT", SP + "mat 0 1 90 200\n" * 5 + "run 9000\nmat 2 2 90 1500\nmat 3 0 90 500\n" + P % 400, lambda r: r["on"] == 0 and "BKW 39=0776" in r["text"])
run("MENU in the spectrum takes nothing along before a peak is chosen", SP + "run 5000\nmat 3 0 90 500\nmat 3 3 90 800\n" + P % 400, lambda r: r["on"] == 1 and off(r))
run("GMRS in the VFO", B + VFO + keys("462550") + P % 400, lambda r: r["on"] == 1 and off(r))
run("GMRS repeater input in the VFO", B + VFO + keys("467675") + P % 400, lambda r: r["on"] == 1 and off(r))
run("next to a GMRS channel stays silent", B + VFO + keys("462570") + P % 400, lambda r: r["on"] == 0)
run("between ham and GMRS stays silent", B + VFO + keys("455000") + P % 400, lambda r: r["on"] == 0)
run("an empty battery stays silent", "adc 8 2300\n" + B + P % 400, lambda r: r["on"] == 0)
run("beeps wait for the amplifier", B + "mat 3 0 90 300\n", lambda r: re.search(r"PC15=1.*t=([\d.]+)[\s\S]*?TIM 12c34=[1-9a-f]\w*.*t=([\d.]+)", r["text"][r["text"].rfind("PC15=1", 0, r["text"].rfind("TIM 12c34")):] or "") is not None)
def buzz(r):  # how long the motor was on, each time since MARK. False: it is still on, or it was on together with the transmitter
    on, t0, tx, L = False, 0, False, []
    for l in r["text"].split("MARK")[-1].splitlines():
        m = re.match(r"BKW (30|33)=(\w+) t=([\d.]+)", l)
        if not m: continue
        v, t = int(m[2], 16), float(m[3])
        if m[1] == "30": tx = v & 2
        elif bool(v & 8) != on:
            on = not on
            if on: t0 = t
            else: L.append(round(t - t0))
        if on and tx: return False
    return not on and L
near = lambda L, *w: L is not False and len(L) == len(w) and all(-20 < a - b < 150 for a, b in zip(L, w))
VIB = lambda n: menu("33", n) + "run 6000\necho MARK\n"
UHF = B + "mat 2 2 90 200\n"; CALL_ON, CALL_OFF = "sig 44600000 150 0\n", "sig 0 0 0\n"
for n, t in ((1, 500), (2, 1000), (3, 2000)): run("vibrates when a signal comes, choice %d" % n, UHF + VIB(n) + CALL_ON + "run 3000\n", lambda r: near(buzz(r), t), True)
run("and when it is chosen, to feel it", UHF + "echo MARK\n" + menu("33", 2) + "run 3000\n", lambda r: near(buzz(r), 1000), True)
run("off: it doesn't", UHF + CALL_ON + "run 3000\n", lambda r: buzz(r) == [])
run("a signal that breaks up: once", UHF + VIB(1) + (CALL_ON + "run 900\n" + CALL_OFF + "run 1000\n") * 4 + "run 1000\n", lambda r: near(buzz(r), 500), True)
run("after five quiet seconds again", UHF + VIB(1) + (CALL_ON + "run 900\n" + CALL_OFF + "run 6000\n") * 2, lambda r: near(buzz(r), 500, 500), True)
run("transmitting stops the vibration", UHF + VIB(3) + CALL_ON + "run 900\n" + CALL_OFF + P % 600, lambda r: r["on"] == 1 and off(r) and buzz(r) is not False and len(buzz(r)) == 1 and buzz(r)[0] < 1200, True)
run("the spectrum stops it", UHF + VIB(3) + CALL_ON + "run 700\n" + CALL_OFF + "mat 5 3 900 3000\n", lambda r: buzz(r) is not False and len(buzz(r)) == 1 and buzz(r)[0] < 1700, True)
run("VOX doesn't take the motor for a voice", UHF + menu("41", 3) + VIB(3) + CALL_ON + "run 300\n" + CALL_OFF + "run 700\nvoice 1\nrun 800\nvoice 0\nrun 2000\n", lambda r: r["on"] == 0 and near(buzz(r), 2000), True)
run("automatic shift stays in the amateur bands", B + VFO + keys("146940") + P % 400, lambda r: r["on"] == 1 and off(r) and re.search(r"BKW 38=4c10", r["text"]) is not None)
FM = "fmst 903\nfmst 983\n" + B + "mat 0 3 1000 1500\n"
fm = lambda r: re.findall(r"^FM (\w\w=\w+)", r["text"], re.M)
def last(r, n): return re.findall(r"^%s=(\w+)" % n, r["text"], re.M)[-1]
SET = ["02=0002", "02=c069", "04=0400", "05=86ad", "06=8000", "07=5f1a"]  # what the factory's firmware sends
run("FM broadcast is set up like the factory does it", FM + keys("983") + "run 800\n", lambda r: fm(r)[:6] == SET and fm(r)[-1] == "03=1c50" and last(r, "PC15") == "1" and last(r, "BKW 33")[-1] == "0")
run("FM seek finds the next station", FM + keys("950") + "mat 1 3 90 2500\n", lambda r: fm(r)[-1] == "03=1c50" and r["on"] == 0)
run("holding UP finds the next station, holding DOWN the one before", FM + keys("950") + "mat 2 2 1200 2500\nmat 2 1 1200 2500\n", lambda r: fm(r)[-1] == "03=0850" and "03=1c50" in fm(r) and r["on"] == 0)
LIST = lambda r: re.findall(r"^sf 3e8080: (.*)", r["text"], re.M)
run("stations are saved, listed and removed", FM + keys("983") + "mat 3 0 90 1500\n" + keys("903") + "mat 3 0 90 1500\nspeek 3e8080 24\n" + keys("950") + "mat 4 3 90 900\nmat 2 2 90 900\nmat 3 0 90 1500\nspeek 3e8080 24\n",
    lambda r: LIST(r)[0].startswith("d7 03 53 74 61 74 69 6f 6e 20 31 20 87 03 53") and LIST(r)[1].startswith("d7 03 53") and LIST(r)[1].endswith("ff " * 11 + "ff") and fm(r)[-1] == "03=0850" and off(r))
run("the FM band of the spectrum plays a station", "fmst 983\nalso 9830000 150\n" + B + "mat 5 3 900 900\n" + "mat 1 1 90 300\n" * 0 + "mat 0 1 90 300\n" * 2 + "run 3000\nmat 2 2 90 1500\nmat 3 0 90 2000\n", lambda r: "03=1c50" in fm(r) and last(r, "PC15") == "1" and off(r))
run("a call stops FM, and it comes back", "fmst 983\n" + B + "mat 2 2 90 300\nmat 0 3 1000 1500\nsig 44600000 150 0\nrun 1500\nsig 0 0 0\nrun 2500\n", lambda r: fm(r).count("02=c069") == 2 and fm(r).count("02=0000") == 1 and heard(r) and last(r, "PC15") == "1")
run("FM with RDS goes on seeking and tuning", "rds 93ed ROCK_98 Example\n" + FM + "run 6000\nmat 1 3 90 2500\n" + keys("983") + "run 3000\n", lambda r: fm(r)[-1] == "03=1c50" and r["on"] == 0)
run("FM off before transmitting", FM + P % 500, lambda r: r["on"] <= 1 and off(r) and fm(r)[-1] == "02=0000" and last(r, "PC15") == "0")
run("FM on a radio without the chip", "fmchip 0\n" + FM + "run 1500\n", lambda r: last(r, "PC15") == "0" and not fm(r))
run("FM leaves nothing behind", FM + "mat 3 3 90 800\nmat 5 2 400 700\n", lambda r: r["on"] == 1 and off(r) and fm(r)[-1] == "02=0000")
# without RDS, or with a weak signal, nothing is made up: the lines for the name and the kind of program stay empty
T = tempfile.mkdtemp()
def empty(r):
    for i in range(40):
        d = open(T + "/%d.ppm" % i, "rb").read(); w, h = map(int, d.split(b"\n", 2)[1].split()); px = d[-w * h * 3:]; k = h // 128
        for y in range(72, 98):
            row = px[y * k * w * 3:(y * k + 1) * w * 3]
            if any(abs(row[a * k * 3 + c] - row[c + 12 * k]) > 24 for a in range(12, 150) for c in range(3)): return False
    return True
run("noise is not taken for RDS", "rdsnoise 100\n" + FM + "".join("run 1000\nshot %s/%d.ppm\n" % (T, i) for i in range(40)), empty)
# a theme chosen in the menu is there after the power was cut at once
MENU25 = B + "mat 3 0 90 200\n" + keys("25") + "mat 3 0 90 200\n" + "mat 2 1 90 150\n" * 4
kept = lambda r: any(l.split()[2:6] == ["39", "37", "4b", "4d"] and l.split()[11] == "04" for l in r["text"].splitlines() if l.startswith("sf 3f"))
run("a chosen theme is saved at once", MENU25 + "mat 3 0 90 200\nspeek 3f0000 12\nspeek 3f1000 12\n", kept)
run("PTT while choosing keeps it too", MENU25 + P % 300 + "run 900\nspeek 3f0000 12\nspeek 3f1000 12\n", kept)
# VOX and the recorder. Menu 41 VOX, 42 how long, 43 record calls, 44 recordings
VOX = B + menu("41", 3) + "run 1200\n"
run("VOX transmits while somebody speaks", VOX + "voice 1\nrun 1500\nvoice 0\nrun 3000\n", lambda r: r["on"] == 1 and off(r) and 2200 < r["dur"][0] < 3000)
run("VOX: a pause between words", VOX + "voice 1\nrun 700\nvoice 0\nrun 600\nvoice 1\nrun 700\nvoice 0\nrun 3000\n", lambda r: r["on"] == 1 and off(r))
run("VOX: nothing without a voice", VOX + "run 8000\n", lambda r: r["on"] == 0)
run("VOX off: a voice does nothing", B + "voice 1\nrun 5000\n", lambda r: r["on"] == 0)
run("VOX: not while receiving", VOX + "sig 14694000 150 1024\nrun 300\nvoice 1\nrun 3000\n", lambda r: r["on"] == 0)
run("VOX: not in the menu", VOX + "mat 3 0 90 300\nvoice 1\nrun 3000\n", lambda r: r["on"] == 0)
run("VOX: not on a channel that only receives", B + menu("41", 3) + "mat 2 3 90 300\nrun 1500\nvoice 1\nrun 3000\n", lambda r: r["on"] == 0)
run("VOX: noise that never ends is cut off", VOX + "voice 1\nrun 190000\n", lambda r: r["on"] == 1 and off(r) and 178000 < r["dur"][0] < 183000)
run("VOX: PTT takes over", VOX + "voice 1\nrun 500\nmatd 5 2 1\nrun 500\nvoice 0\nrun 2000\nmatd 5 2 0\nrun 800\n", lambda r: off(r) and r["dur"][-1] > 2000)
run("VOX: crash", VOX + "voice 1\nrun 500\ncrash\nrun 300\n", lambda r: r["on"] == 1 and off(r) and r["reboots"] == 1)
def sound(hz, secs):  # what comes out of the loudspeaker is what was received
    def f(r):
        a = [tuple(map(float, l.split())) for l in open(T + "/pwm")]; a = a[20:]
        while a and a[-1][1] == 0: a.pop()
        if not a or abs((a[-1][0] - a[0][0]) / 1000 - secs) > 0.4: return False
        m = a[len(a) // 3:len(a) // 3 + 8000]; q = [0, 0, 0, 0, 0]
        for t, v in m:
            for k, z in enumerate((hz, hz * 1.13)): q[2 * k] += (v - 128) * math.sin(6.283185307 * z * t / 1000); q[2 * k + 1] += (v - 128) * math.cos(6.283185307 * z * t / 1000)
            q[4] += (v - 128) ** 2
        p = [2 * (q[2 * k] ** 2 + q[2 * k + 1] ** 2) / len(m) / max(q[4], 1) for k in (0, 1)]
        return r["on"] == 0 and p[0] > 0.95 and p[1] < 0.05
    return f
REC = "sfslow 250\n" + B + "run 2000\n" + menu("43", 1) + "mat 2 2 90 200\n"  # channel 2, 446.000
PLAY = "mat 3 0 90 200\n" + keys("44") + "mat 3 0 90 500\npwm " + T + "/pwm\nmat 3 0 90 %d\npwm\n"
CALL = "tone %d %d\nsig 44600000 150 0\nrun %d\nsig 0 0 0\nrun 3500\n"
run("a call is recorded and played", REC + CALL % (700, 300, 3000) + PLAY % 4500, sound(700, 3))
run("a soft one is raised", REC + CALL % (1000, 40, 3000) + PLAY % 4500, sound(1000, 3))
run("a long one, with a slow memory chip", REC.replace("250", "400") + "run 2500\n" + CALL % (900, 800, 20000) + PLAY % 22000, sound(900, 20))
run("a crackle isn't kept", REC + CALL % (700, 300, 100) + "speek 2c0000 18\n", lambda r: r["text"].split("sf 2c0000: ")[1].split()[17] in ("00", "ff") and "4d 4b" not in r["text"].split("sf 2c0000: ")[1][:5] or r["text"].split("sf 2c0000: ")[1].split()[17] == "00")
run("PTT while recording", REC + "tone 700 300\nsig 44600000 150 0\nrun 2000\nsig 0 0 0\n" + P % 400, lambda r: r["on"] == 1 and off(r))
run("PTT while playing", REC + CALL % (700, 300, 3000) + PLAY % 1000 + P % 400, lambda r: r["on"] == 1 and off(r))
run("recording and the spectrum don't meet", REC + "tone 700 300\nsig 44600000 150 0\nrun 2000\nmat 5 3 900 3000\nmat 3 3 90 1500\n", lambda r: r["on"] == 0)
run("the radio is audible while it records", REC + CALL % (700, 300, 2000), heard)
# power: what goes to the transmitter's level. Held 6: the next power
def level(v, narrow=None): return lambda r: r["on"] == 1 and off(r) and [x for x in re.findall(r"BKW 36=(\w+)", r["text"]) if x != "00ff"] == [v] and (narrow is None or (r["text"].split("BKW 30=0200")[0].rsplit("BKW 43=", 1)[1][:4] == "3048") == narrow)
PW = lambda f, n: B + VFO + keys(f) + "mat 0 2 900 300\n" * n + P % 400
run("146.520 at high power", PW("146520", 2), level("dcff"))
run("GMRS 462.550 at high power", PW("462550", 2), level("dcff"))
run("GMRS 462.5625: never more than medium", PW("462562", 2), level("9aff"))
run("GMRS 467.5625: half a watt and narrow", PW("467562", 2), level("32ff", True))
run("GMRS 467.5500, a repeater's input, at high power", PW("467550", 2), level("dcff", False))
run("GMRS 467.5625 on low: the same half a watt, not more", PW("467562", 0), level("32ff", True))
run("GMRS 462.550 at low power", PW("462550", 0), level("4aff"))
run("446.000 at medium power", PW("446000", 1), level("9aff"))
run("446.000 at low power", PW("446000", 0), level("4aff"))
run("146.520 at medium power", PW("146520", 1), level("a5ff"))
run("146.520 at low power", PW("146520", 0), level("55ff"))
run("223.500, where it hasn't got a watt: as the factory set it", PW("223500", 1), level("a0ff"))
# mistakes found when the whole program was read again, for v2.4
def onair(r, tx=True):  # what it transmitted on first, or what it listens to in the end; only changed registers are in the text
    hi = lo = 0
    for k, v in re.findall(r"BKW (30|38|39)=(\w+)", r["text"]):
        v = int(v, 16)
        if k == "38": lo = v
        elif k == "39": hi = v
        elif tx and v == 0x0200: return hi << 16 | lo
    return None if tx else hi << 16 | lo
tunedTo = lambda r: onair(r, False)
DEL = "mat 3 0 90 200\n" + keys("12") + "mat 3 0 90 200\nmat 2 1 90 200\nmat 3 0 90 1500\n"
run("# goes to the next channel when this one was deleted", B + DEL + VFO + P % 400, lambda r: onair(r) == 44600000)
run("and the VFO stays where it was", B + DEL + VFO * 2 + P % 400, lambda r: onair(r) == 14652000)
for q in range(0, 120, 30): run("monitor opens the side that is chosen, %d" % q, B + "run %d\nmat 5 1 900 600\n" % q, lambda r: tunedTo(r) == 14694000 and last(r, "PC15") == "1")
for q in range(0, 120, 30): run("dual watch off: back to the side that is chosen, %d" % q, B + menu("35", 1) + "run %d\n" % q + menu("18", 1) + "run 6000\n", lambda r: tunedTo(r) == 14694000)
run("PTT while the spectrum plays FM: the supply line is on", "fmst 983\nalso 9830000 150\n" + B + "mat 5 3 900 900\n" + "mat 0 1 90 300\n" * 2 + "run 3000\nmat 2 2 90 1500\n" + P % 400, lambda r: r["on"] == 1 and off(r) and all(int(x, 16) & 2 for x in re.findall(r"BKW 33=(\w+)", r["text"].split("BKW 30=0200")[1])) and int(re.findall(r"BKW 33=(\w+)", r["text"].split("BKW 30=0200")[0])[-1], 16) & 2)
run("1.25 m: the shift is 1.6 MHz", B + VFO + keys("223940") + P % 400, lambda r: onair(r) == 22234000)
run("simplex on 1.25 m stays simplex", B + VFO + keys("223500") + P % 400, lambda r: onair(r) == 22350000)
def odd(): b = bytearray(open(S, "rb").read()); b[0x8004:0x8008] = bytes([0, 0x40, 0x59, 0x14]); f = open(T + "/odd.bin", "wb"); f.write(b); f.close(); return T + "/odd.bin"
S0, S = S, odd()
run("looking at an unusual shift doesn't change it", B + menu("08", 0) + P % 400, lambda r: onair(r) == 14594000)
S = S0
# receive only or not, for each channel. Channels nobody has chosen for: only the amateur bands and GMRS transmit
def chan(name, f, mark=None):
    global S
    b = bytearray(open(S0, "rb").read()); b[0x8000:0x8008] = bytes(int(("%08d" % f)[k:k + 2], 16) for k in (6, 4, 2, 0)) * 2
    if mark is not None: b[0x8013] = mark
    S = T + "/" + name; open(S, "wb").write(b)
ALLOW = lambda n: menu("15", n) + "run 1400\n"
for n, f, w in (("MURS", 15157000, 0), ("a business channel", 46100000, 0), ("marine", 15680000, 0), ("2 m", 14652000, 1), ("GMRS", 46255000, 1), ("70 cm", 44600000, 1), ("70 cm above 450", 47500000, 0)):
    chan("c.bin", f); run("%s, nobody has chosen: %s" % (n, "transmits" if w else "receive only"), B + P % 400, lambda r: r["on"] == w and off(r))
chan("c.bin", 15157000, 0xA0); run("MURS, transmit chosen in the CPS", B + P % 400, lambda r: onair(r) == 15157000 and off(r))
chan("c.bin", 14652000, 0xA1); run("2 m, receive only chosen in the CPS", B + P % 400, lambda r: r["on"] == 0)
chan("c.bin", 15157000)
run("MURS, transmit chosen in the menu", B + ALLOW(1) + P % 400, lambda r: onair(r) == 15157000 and off(r))
run("and back to receive only", B + ALLOW(1) + ALLOW(1) + P % 400, lambda r: r["on"] == 0)
run("the choice is in the memory", B + ALLOW(1) + "speek 3e0000 20\n", lambda r: re.search(r"sf 3e0000: (.*)", r["text"])[1].split()[19] == "a0")
chan("c.bin", 14652000); run("2 m, receive only chosen in the menu", B + ALLOW(1) + P % 400, lambda r: r["on"] == 0)
chan("c.bin", 30000000); run("where the radio can't, choosing doesn't help", B + ALLOW(1) + P % 400, lambda r: r["on"] == 0)
S = S0; run("VFO: only the amateur bands and GMRS, nothing to choose", B + VFO + keys("151570") + ALLOW(1) + P % 400, lambda r: r["on"] == 0)
# the scan's keys, with 40 channels from 150.000 in steps of 25 kHz and a signal on channel 10
b = bytearray(open(S, "rb").read()); bcd = lambda f: bytes(int(("%08d" % f)[k:k + 2], 16) for k in (6, 4, 2, 0))
for i in range(250): b[0x8000 + 32 * i:0x8020 + 32 * i] = bcd(15000000 + i * 2500) * 2 + b"\xff" * 4 + bytes([0x80, 0x20, 8, 0, 0, 0, 0, 0xA0]) + b"SCAN        " if i < 40 else b"\xff" * 32
t = tempfile.NamedTemporaryFile(suffix=".bin"); t.write(b); t.flush(); S = t.name
def tuned(r):  # the channels in the order the radio went through them, without repeats
    w = [((int(x, 16) - 57792) % 65536) // 2500 + 1 for x in re.findall(r"BKW 38=(\w+)", r["text"].split("MARK")[-1])]
    return [x for i, x in enumerate(w) if x <= 40 and (not i or w[i - 1] != x)]
def ended(w):  # 11, 12 ... and then only the last one, and side B by turns
    n = next(i for i, x in enumerate(w) if x != 11 + i)
    return n > 3 and set(w[n:]) <= {w[n - 1], 4}
SCAN = "sig 15022500 150 0\n" + B + "mat 1 0 900 1500\necho MARK\n"
CLICK = {1: "in C14 0\nrun 20\nin C13 0\nrun 20\nrun 60\n", -1: "in C13 0\nrun 20\nin C14 0\nrun 20\nrun 60\n"}
blink = lambda r: len(re.findall(r"^PA14=0", r["text"].split("MARK")[-1], re.M))
run("the lamp flashes while scanning", B + "mat 1 0 900 1500\necho MARK\nrun 2560\n", lambda r: r["on"] == 0 and blink(r) >= 9)
run("and not when it is switched off", B + menu("30", 1) + "mat 1 0 900 1500\necho MARK\nrun 2560\n", lambda r: r["on"] == 0 and blink(r) == 0)
SV = "echo A\n" + B + VIB(1).replace("run 6000\n", "run 1500\n") + "mat 1 3 90 %d\n"
on = lambda ch, t: "sig %d 150 0\nrun %d\n" % (15000000 + 2500 * (ch - 1), t)
run("vibrates at every stop of the scan, also soon after the last one", SV % 300 + on(6, 2500) + on(9, 4500) + on(14, 4500) + on(18, 4500), lambda r: near(buzz(r), 500, 500, 500, 500), True)
run("also when it comes back to the same channel", SV % 300 + on(6, 2500) + "sig 0 0 0\nrun 2600\n" + on(6, 7000), lambda r: near(buzz(r), 500, 500), True)
run("UP goes on to the next station: it vibrates there", "also 15012500 150\nalso 15020000 150\n" + SV % 3000 + "mat 2 2 90 3000\n", lambda r: near(buzz(r), 500, 500), True)
run("scan stays on the signal", SCAN + "run 2000\n", lambda r: tuned(r) in ([], [10]) and heard(r))
run("UP goes on from it", SCAN + "mat 2 2 90 600\n", lambda r: tuned(r)[:5] == [11, 12, 13, 14, 15])
run("DOWN goes on the other way", SCAN + "mat 3 1 90 600\n", lambda r: tuned(r)[:5] == [9, 8, 7, 6, 5])
run("the knob goes on, one way", SCAN + CLICK[1] + "run 500\n", lambda r: tuned(r)[:4] in ([11, 12, 13, 14], [9, 8, 7, 6]))
run("the knob goes on, the other way", SCAN + CLICK[-1] + "run 500\n", lambda r: tuned(r)[:4] in ([11, 12, 13, 14], [9, 8, 7, 6]))
run("EXIT ends it on the signal", SCAN + "mat 3 3 90 3000\n" + P % 300, lambda r: set(tuned(r)) <= {10} and r["on"] == 1)
run("EXIT ends it where it is", SCAN + "mat 2 2 90 600\nmat 3 3 90 3000\n" + P % 300, lambda r: ended(tuned(r)) and r["on"] == 1)
print("failed:", bad)
sys.exit(bad > 0)
