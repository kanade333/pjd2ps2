#!/usr/bin/env bash
# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
# Compiles the Wii program and its apploader -> wii/obj/jeu/sys/{main.dol,apploader.img,bi2.bin}. Needs devkitPPC and libogc (devkitPro),
# and python in the PATH: DEVKITPRO=/path/to/devkitPro bash wii/compiler.sh
set -e
cd "$(dirname "$0")/.."
K=${DEVKITPRO:-/opt/devkitpro}; export PATH="$K/devkitPPC/bin:$K/tools/bin:$PATH"; O=wii/obj; S=$O/jeu/sys; mkdir -p $S
powerpc-eabi-gcc -O2 -Wall -Wno-misleading-indentation -Wno-format-truncation -DGEKKO -mrvl -mcpu=750 -meabi -mhard-float -I"$K/libogc/include" wii/jeu/*.c -L"$K/libogc/lib/wii" -lasnd -lwiiuse -lbte -logc -lm -Wl,--wrap=IOS_Open -o $O/jeu.elf
powerpc-eabi-nm $O/jeu.elf | grep -q ' __wrap_IOS_Open$' || { echo 'error: linked without --wrap=IOS_Open (see dualshock.c)'; exit 1; }
elf2dol $O/jeu.elf $S/main.dol
powerpc-eabi-gcc -O2 -Wall -mcpu=750 -meabi -mno-sdata -ffreestanding -fno-builtin -nostdlib -Wl,-T,wii/amorce/amorce.ld -Wl,--build-id=none wii/amorce/amorce.c -o $O/amorce.elf
powerpc-eabi-objcopy -O binary $O/amorce.elf $O/amorce.bin
python -I - $O $S <<'FIN'
import struct, sys
o, s = sys.argv[1:]
a = open(o + "/amorce.bin", "rb").read()
open(s + "/apploader.img", "wb").write(b"2026/12/27".ljust(16, b"\0") + struct.pack(">IIII", 0x81200000, len(a), 0, 0) + a)
b = bytearray(8192)
b[27] = 2           # region: Europe
open(s + "/bi2.bin", "wb").write(b)
FIN
