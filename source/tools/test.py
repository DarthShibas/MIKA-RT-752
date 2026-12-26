#!/usr/bin/env python3
"""Runs the firmware in the emulator. test.py emulator mcu128k.bin spi4m.bin"""
import subprocess, sys, re
E, M, S = sys.argv[1:4]
bad = 0
def run(name, script, check, motor=False):
    global bad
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
VFO = "mat 3 3 100 300\n"
def keys(s): return "".join("mat %d %d 90 160\n" % dict(zip("4560123789", [(0,0),(0,1),(0,2),(0,3),(1,0),(1,1),(1,2),(4,0),(4,1),(4,2)]))[c] for c in s)
off = lambda r: not r["tx"] and not r["pa"]
run("PTT transmits and stops", B + P % 500, lambda r: r["on"] == 1 and off(r) and 400 < r["dur"][0] < 800)
run("UHF uses its own power stage", B + "mat 2 2 90 300\n" + P % 400, lambda r: r["on"] == 1 and off(r) and "BKW 33=0136" in r["text"] and "PB7=1" not in r["text"])
run("VHF doesn't switch the UHF stage on", B + P % 400, lambda r: "BKW 33=0136" not in r["text"] and "PB7=1" in r["text"])
run("PTT held at power-on", "mat 5 2 5000 600\n", lambda r: r["on"] == 0 and off(r))
run("PTT held at power-on, then pressed again", "mat 5 2 5000 600\n" + P % 400, lambda r: r["on"] == 1 and off(r))
run("air band channel can't transmit", B + "mat 2 2 90 200\n" * 2 + P % 400, lambda r: r["on"] == 0)
run("weather channel can't transmit", B + "mat 2 3 90 200\n" + P % 400, lambda r: r["on"] == 0)
run("VFO in the amateur band", B + VFO + keys("145500") + P % 400, lambda r: r["on"] == 1 and off(r))
run("VFO outside it", B + VFO + keys("155500") + P % 400, lambda r: r["on"] == 0)
run("VFO 460 MHz", B + VFO + keys("460500") + P % 400, lambda r: r["on"] == 0)
run("VFO 300 MHz", B + VFO + keys("300000") + P % 400, lambda r: r["on"] == 0)
run("low battery", "adc 8 2300\n" + B + P % 400, lambda r: r["on"] == 0)
run("short taps on PTT", B + "mat 5 2 30 60\n" * 12 + "run 800\n", off)
run("time limit", B + "mat 3 0 90 200\n" + keys("21") + "mat 3 0 90 200\n" + "mat 2 1 90 200\n" * 3 + "mat 3 0 90 200\nmat 3 3 90 200\n" + P % 40000, lambda r: r["on"] == 1 and off(r) and 29000 < r["dur"][0] < 31500)
run("crash while transmitting", B + "matd 5 2 1\nrun 500\ncrash\nrun 300\n", lambda r: r["on"] == 1 and off(r) and r["reboots"] == 1)
run("hang while transmitting", B + "matd 5 2 1\nrun 500\nhang\nrun 4000\n", lambda r: r["on"] == 1 and off(r) and r["reboots"] == 1)
run("scan, then PTT", B + "mat 1 3 90 1500\n" + P % 400, lambda r: r["on"] == 1 and off(r))
run("PTT in the spectrum", B + "mat 1 1 900 900\n" + P % 400, lambda r: r["on"] == 1 and off(r))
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
SP = "settle 4\nalso 14694000 170\nalso 125200000 170\n" + B + "mat 1 1 900 900\n"
run("spectrum waits for the meter, finds the signal and gives the gain back", SP + "run 4000\nmat 2 2 90 1500\n", lambda r: r["on"] == 0 and "PC15=1" in r["text"].split("BKW 7e=b03e")[-1] and "BKW 7e=303e" in r["text"].split("BKW 7e=b03e")[-1])
run("23 cm spectrum, then PTT", SP + "mat 0 1 90 200\n" * 4 + "run 9000\nmat 3 0 90 500\n" + P % 400, lambda r: r["on"] == 0 and "BKW 39=0776" in r["text"])
run("GMRS in the VFO", B + VFO + keys("462550") + P % 400, lambda r: r["on"] == 1 and off(r))
run("GMRS repeater input in the VFO", B + VFO + keys("467675") + P % 400, lambda r: r["on"] == 1 and off(r))
run("next to a GMRS channel stays silent", B + VFO + keys("462570") + P % 400, lambda r: r["on"] == 0)
run("between ham and GMRS stays silent", B + VFO + keys("455000") + P % 400, lambda r: r["on"] == 0)
run("an empty battery stays silent", "adc 8 2300\n" + B + P % 400, lambda r: r["on"] == 0)
run("beeps wait for the amplifier", B + "mat 3 0 90 300\n", lambda r: re.search(r"PC15=1.*t=([\d.]+)[\s\S]*?TIM 12c34=[1-9a-f]\w*.*t=([\d.]+)", r["text"][r["text"].rfind("PC15=1", 0, r["text"].rfind("TIM 12c34")):] or "") is not None)
def buzz(r):  # on for about 0.3 s, once, and never together with the transmitter
    on, t0, tx, L = False, 0, False, []
    for l in r["text"].splitlines():
        m = re.match(r"BKW (30|33)=(\w+) t=([\d.]+)", l)
        if not m: continue
        v, t = int(m[2], 16), float(m[3])
        if m[1] == "30": tx = v & 2
        elif bool(v & 8) != on:
            on = not on
            if on: t0 = t
            else: L.append(t - t0)
        if on and tx: return False
    return not on and L and all(150 < x < 450 for x in L) and L
ME = "mat 3 0 90 200\n"
VIB = ME + keys("30") + ME + "mat 2 2 90 200\n" + ME + "mat 3 3 90 6000\n"
run("vibrates once when a signal comes", B + "mat 2 2 90 200\n" + VIB + "sig 44600000 150 0\nrun 3000\nsig 0 0 0\nrun 1000\nsig 44600000 150 0\nrun 1500\n", lambda r: buzz(r) and len(buzz(r)) == 1, True)
run("transmitting stops the vibration", B + "mat 2 2 90 200\n" + VIB + "sig 44600000 150 0\nrun 60\n" + P % 600, lambda r: r["on"] == 1 and off(r) and (buzz(r) is not False or not re.search("BKW 33=\\w*[89a-f] ", r["text"])), True)
run("automatic shift stays in the amateur bands", B + VFO + keys("146940") + P % 400, lambda r: r["on"] == 1 and off(r) and re.search(r"BKW 38=4c10", r["text"]) is not None)
FM = "fmst 903\nfmst 983\n" + B + "mat 0 3 1000 1500\n"
fm = lambda r: re.findall(r"^FM (\w\w=\w+)", r["text"], re.M)
def last(r, n): return re.findall(r"^%s=(\w+)" % n, r["text"], re.M)[-1]
SET = ["02=0002", "02=c069", "04=0400", "05=86ad", "06=8000", "07=5f1a"]  # what the factory's firmware sends
run("FM broadcast is set up like the factory does it", FM + keys("983") + "run 800\n", lambda r: fm(r)[:6] == SET and fm(r)[-1] == "03=1c50" and last(r, "PC15") == "1" and last(r, "BKW 33")[-1] == "0")
run("FM seek finds the next station", FM + keys("950") + "mat 4 3 90 2500\n", lambda r: fm(r)[-1] == "03=1c50" and r["on"] == 0)
run("a call stops FM, and it comes back", "fmst 983\n" + B + "mat 2 2 90 300\nmat 0 3 1000 1500\nsig 44600000 150 0\nrun 1500\nsig 0 0 0\nrun 2500\n", lambda r: fm(r).count("02=c069") == 2 and fm(r).count("02=0000") == 1 and heard(r) and last(r, "PC15") == "1")
run("FM with RDS goes on seeking and tuning", "rds 93ed ROCK_98 Example\n" + FM + "run 6000\nmat 4 3 90 2500\n" + keys("983") + "run 3000\n", lambda r: fm(r)[-1] == "03=1c50" and r["on"] == 0)
run("FM off before transmitting", FM + P % 500, lambda r: r["on"] <= 1 and off(r) and fm(r)[-1] == "02=0000" and last(r, "PC15") == "0")
run("FM on a radio without the chip", "fmchip 0\n" + FM + "run 1500\n", lambda r: last(r, "PC15") == "0" and not fm(r))
run("FM leaves nothing behind", FM + "mat 3 3 90 800\nmat 5 2 400 700\n", lambda r: r["on"] == 1 and off(r) and fm(r)[-1] == "02=0000")
print("failed:", bad)
sys.exit(bad > 0)
