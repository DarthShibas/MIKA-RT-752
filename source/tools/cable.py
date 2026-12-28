#!/usr/bin/env python3
"""Reading and writing over the cable with MIKA itself, in the emulator. cable.py emulator mcu128k.bin spi4m.bin   (from fixture.py)"""
import os, re, select, subprocess, sys, tempfile, time
E, M, S = [os.path.abspath(x) for x in sys.argv[1:4]]; H = os.path.dirname(os.path.abspath(__file__)); bad = 0
RND, CODE = (eval("[" + re.search(n + r"\[256\]=\{([\d,]+)\}", open(H + "/../link.h").read())[1] + "]") for n in ("kRandom", "kCode"))
rd = lambda p: open(p, "rb").read()
def ok(t, c, x=""):
    global bad; bad += not c; print("ok  " if c else "BAD ", t, "" if c else x)
class Radio:
    def __init__(s, before):
        s.p = subprocess.Popen([E, M, S], stdin=subprocess.PIPE, stdout=open("out.txt", "w"), text=True)
        if os.path.exists("pty.name"): os.remove("pty.name")
        s.p.stdin.write("adc 8 3050\n" + before + "idle 60\npty\nrun 4000\nsave o.mcu o.spi\nstat\n"); s.p.stdin.close()
        while not os.path.exists("pty.name") or not rd("pty.name"): time.sleep(.05)
        s.fd = os.open(rd("pty.name").decode().strip(), os.O_RDWR | os.O_NOCTTY); time.sleep(.2)
    def send(s, b, seed=77): os.write(s.fd, bytes([seed]) + bytes((x + RND[(seed + i) & 255]) & 255 for i, x in enumerate(b)))
    def get(s, n, wait=20):
        b = b""; t = time.time()
        while len(b) < n and time.time() - t < wait:
            if select.select([s.fd], [], [], .5)[0]: b += os.read(s.fd, 4096)
        return bytes((x - RND[(b[0] + i) & 255]) & 255 for i, x in enumerate(b[1:])) if b else b""
    def hello(s): s.send(b"\x5a\x33\x57\x96\xac\xbb"); return s.get(7) == b"\x5a\x33\x75\x69\xca\xbb"
    def read(s, a, n):
        q = a.to_bytes(4, "big") + n.to_bytes(2, "big"); s.send(b"\x5a\x46\x99\x8a\x6b\xa7" + q + (0x5AA5 + sum(q)).to_bytes(4, "big")); r = s.get(18 + n)
        if len(r) != 17 + n or r[:6] != b"\x5a\x64\x99\xa8\xb6\x7a" or r[6:12] != q or (0x5AA5 + sum(r[6:13 + n])) != int.from_bytes(r[13 + n:], "big"): return None
        k = r[12 + n]; return bytes(CODE[(x - RND[i & 255] + CODE[k]) & 255] for i, x in enumerate(r[12:12 + n]))
    def write(s, a, d, k=9, spoil=0, wait=20):
        inv = [CODE.index(i) for i in range(256)]; e = bytes((inv[x] + RND[i & 255] - CODE[k]) & 255 for i, x in enumerate(d))
        q = a.to_bytes(4, "big") + len(d).to_bytes(2, "big") + e + bytes([k]); s.send(b"\x5a\x45\x88\x79\x52\x96" + q + (0x5AA5 + sum(q) + spoil).to_bytes(4, "big"))
        s.no = s.get(11, wait)[:6]; return s.no == b"\x5a\x54\x88\x97\x25\x69"
    def bye(s, ask=1): s.send(b"\x5a\x13\x22\x43\x25\x57") if ask else 0; time.sleep(.3); s.p.kill() if s.p.poll() is None and s.p.wait(120) is None else 0; os.close(s.fd); return rd("o.spi")
os.chdir(tempfile.mkdtemp()); F = 0x40000; was = rd(S)
r = Radio("run 5000\n"); ok("hello", r.hello())
ok("channels are read as they are", r.read(F + 0x8000, 1024) == was[0x8000:0x8400]); ok("the program too", r.read(0x2000, 512) == rd(M)[0x2000:0x2200])
new = bytes(range(256)) * 4; ok("a block is written", r.write(F + 0x3C0000, new)); ok("and read back", r.read(F + 0x3C0000, 1024) == new)
ok("the next block too", r.write(F + 0x3C0400, new[::-1])); s = r.bye()
ok("both are there after the restart", s[0x3C0000:0x3C0800] == new + new[::-1]); ok("the calibration is as it was", s[0x1000:0x4000] == was[0x1000:0x4000])
r = Radio("run 5000\n"); r.hello(); p = [r.write(a, new) for a in (0x1FC00, 0x2000, 0)]; q = r.no; ok("switched on normally: the program can't be written, and the radio says why", p == [False] * 3 and q == b"\x5a\x50\x54\x54\x3f\x3f", (p, q))
ok("reading goes on", r.read(0x2000, 512) == rd(M)[0x2000:0x2200]); ok("and writing channels", r.write(F + 0x3C0000, new)); s = r.bye(); ok("nothing asked for the loader, the program is as it was", s[:2] == was[:2] and rd("o.mcu") == rd(M))
r = Radio("matd 5 2 1\nrun 1500\nmatd 5 2 0\nrun 300\n"); ok("PTT held while switching on: hello", r.hello()); r.write(0x1FC00, new, wait=2); s = r.bye(0); ok("there the loader takes over", s[:2] == b"\xa4\x49", s[:2])
r = Radio("run 5000\n"); r.hello(); r.write(F + 0x2000, new); s = r.bye(); ok("the calibration can't be written", s[0x1000:0x4000] == was[0x1000:0x4000])
D = dict(zip("4560123789", [(0,0),(0,1),(0,2),(0,3),(1,0),(1,1),(1,2),(4,0),(4,1),(4,2)])); ME = "mat 3 0 90 200\n"
r = Radio("run 3500\n" + ME + "".join("mat %d %d 90 160\n" % D[c] for c in "43") + ME + "mat 2 2 90 150\n" + ME + "mat 3 3 90 300\nmat 2 2 90 200\ntone 700 300\nsig 44600000 150 0\nrun 3000\n")
ok("hello while a call is recorded", r.hello()); s = r.bye(); L = []  # the first call only: another one begins after the restart
for q in range(288):
    h = s[0x2C0000 + q * 4096:][:32]
    if h[:2] == b"\x4d\x4b" and h[4:8] == b"\x01\0\0\0": L.append(int.from_bytes(h[12:14], "little"))
ok("the call is kept, up to its end", len(L) >= 2 and 0xFFFF not in L, L)
print("failed:", bad); sys.exit(bad > 0)
