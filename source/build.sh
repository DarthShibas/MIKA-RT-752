#!/bin/bash
# Builds the firmware. Needs clang 18, lld, llvm and Python 3.
set -e
cd "$(dirname "$0")"
V=2.12
[ -f gen.h ] || python3 tools/gen.py
clang --target=thumbv6m-none-eabi -mcpu=cortex-m0plus -mfloat-abi=soft -ffreestanding -O2 -fomit-frame-pointer -ffunction-sections -fdata-sections \
  -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -DVERSION="\"$V\"" -nostdlib -fuse-ld=lld -Wl,--gc-sections -Wl,-u,vectors -T link.ld main.c hw.c -o mika.elf
llvm-objcopy -O binary mika.elf mika.raw
python3 tools/pack.py mika.raw "MIKA_v${V}_RT-752.bin"
llvm-size mika.elf | tail -1
