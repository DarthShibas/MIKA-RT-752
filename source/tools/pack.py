#!/usr/bin/env python3
"""Makes the file for the radio: the loader's marker and its checksum at the end of the 120 KB program area."""
import struct, sys
d = open(sys.argv[1], "rb").read()
assert len(d) <= 0x1DE00, "too big"
d = bytearray(d.ljust(0x1E000, b"\xff"))
d[-4:-2] = b"\xe2\xc7"
# the loader adds from 0x1400, and 0x1400-0x1FFF is empty (0xFF)
s = 0x5AA5 + 0xC00 * 255 + sum(d[:-2])
d[-2:] = struct.pack("<H", s & 0xFFFF)
open(sys.argv[2], "wb").write(d)
