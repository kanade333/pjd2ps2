#!/bin/bash
# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
# Addresses read on the rescue screen (photo of the TV) -> functions and lines of the program.
#   adresses.sh 00108768 00102668 ...                        the last compiled program
#   adresses.sh "2026-12-24 21:35" 00108768 00102668 ...     the version written at the top of the screen: if another program has been
#                                                            compiled since, its portage_debug.elf must have been kept, as
#                                                            donnees/livraisons/any_name_2026-12-24-21-35.elf
#   adresses.sh 1.0 00108768 00102668 ...                    a published version: "make -C ps2 VERSION=1.0" compiles it again
cd "$(dirname "$0")/.." || exit 1
f=ps2/obj/portage_debug.elf v=
while [ $# -gt 0 ] && [[ ! $1 =~ ^(0x)?[0-9A-Fa-f]{8}$ ]]; do v+=${v:+ }$1; shift; done      # not an address: the version
[ $# -gt 0 ] || { grep '^#  ' "$0" >&2; exit 1; }
if [ -n "$v" ]; then
    garde=$(ls donnees/livraisons/*_"${v//[ :]/-}".elf 2>/dev/null | head -1)
    if [ -z "$garde" ] && ! grep -qsF "\"$v\"" ps2/obj/version.c; then      # nor is it the last compiled program
        echo "Unknown version: $v (an address has 8 digits). \"make -C ps2 VERSION=1.0\" compiles a published one again. Kept:"
        ls donnees/livraisons 2>/dev/null | grep '\.elf$'; exit 1
    fi
    f=${garde:-$f}
fi
kit=${PS2DEV:-$(sed -n 's/^PS2DEV := *//p' ps2/local.mk 2>/dev/null)}
PATH=/c/msys64/mingw32/bin:$PATH "${kit:?PS2DEV: folder of the PS2 kit}"/ee/bin/mips64r5900el-ps2-elf-addr2line -f -p -e "$f" "$@"
