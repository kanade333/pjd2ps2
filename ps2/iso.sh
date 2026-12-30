#!/bin/bash
# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
# Compiles and builds the ISO, donnees/iso_ps2/portage.iso. The data comes from outils/fabriquer.py tout.
cd "$(dirname "$0")/.." || exit 1
sortie=$("$(command -v make || echo /c/msys64/usr/bin/make)" -C ps2 -j8 2>&1); etat=$?
echo "$sortie" | grep -E '[Ee]rror|warning|undefined|note:|\*\*\*' || [ $etat -eq 0 ] || echo "$sortie"
[ $etat -eq 0 ] || exit 1
[ -f donnees/ps2/commun.pak ] || {
    echo "donnees/ps2 has no game files yet. To do first: python -I -X utf8 outils/convertir.py game.iso output.iso travail=donnees" >&2; exit 1; }
cp ps2/obj/portage.elf donnees/ps2/ && mkdir -p donnees/iso_ps2 || exit 1
python -I -X utf8 outils/disque.py donnees/iso_ps2/portage.iso
