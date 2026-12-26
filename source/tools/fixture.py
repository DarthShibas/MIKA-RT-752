#!/usr/bin/env python3
"""Memory for test.py without anybody's data: fixture.py mcu128k.bin spi4m.bin firmware.bin. Channel 1 is on 2 m, 2 on 70 cm, 3 in the
air band; side B is on a weather channel. Power levels: 100, 160 and 220 on every frequency"""
import struct, sys
s = bytearray(b"\xff" * 0x400000); bcd = lambda f: bytes(int(("%08d" % f)[k:k + 2], 16) for k in (6, 4, 2, 0))
def ch(n, f, name): a = (0x8000 if n < 251 else 0xA000) + 32 * ((n - 1) % 250); s[a:a + 32] = bcd(f) * 2 + b"\xff" * 4 + bytes([0x80, 0x30, 8, 0, 0, 0, 0, 0]) + name.encode().ljust(12)
for n, f, t in ((1, 14694000, "2M"), (2, 44600000, "70 CM"), (3, 12000000, "AIR"), (251, 16255000, "WEATHER")): ch(n, f, t)
s[0x2200] = 0
for k, v in enumerate((220, 160, 100)): s[0x2201 + 67 * k:0x2201 + 67 * (k + 1)] = bytes([v]) * 67
s[0x23E0:0x23E6] = bytes([0x13, 0x10, 0x27, 0x24, 0, 0]); open(sys.argv[2], "wb").write(s)
b = bytearray(b"\xff" * 0x20000); b[0:8] = struct.pack("<II", 0x20004000, 0x08000101)
# a stand-in for the loader: ldr r0,[pc,#8]; ldr r1,[r0]; mov sp,r1; ldr r0,[r0,#4]; bx r0
b[0x100:0x110] = struct.pack("<HHHHHHI", 0x4802, 0x6801, 0x468D, 0x6840, 0x4700, 0x46C0, 0x08002000)
f = open(sys.argv[3], "rb").read(); b[0x2000:0x2000 + len(f)] = f; open(sys.argv[1], "wb").write(b)
