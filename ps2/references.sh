#!/usr/bin/env bash
# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
# Makes the 72 check pictures again (two per song, without menus) and compares them with donnees/reference/: bash ps2/references.sh
# With one more argument: bash ps2/references.sh sale (memory full of leftovers at the start, as on a console).
# To be run after any change to the engine or the conversion: the picture must not change by a single pixel.
cd "$(dirname "$0")/.." || exit 1
rm -f donnees/ps2/cap_nn*.png
for d in 1 10 19 28; do echo "nn$d 100 4 400 chanson=$d-$((d + 8)) costume=29 auto capture=25,70 $*"; done |
    bash ps2/essai.sh | grep -E 'ERROR|Error|^---|\*\*\*'
etat=${PIPESTATUS[1]}; [ "$etat" -lt 2 ] || exit 1      # nothing could start: essai.sh has said why
bon=0; autres=()
compgen -G "donnees/ps2/cap_nn*.png" >/dev/null || { echo "No picture was made. Run this to see why: bash ps2/essai.sh \"chanson=1 auto capture=25\" 100"; exit 1; }
[ -d donnees/reference ] || { echo "Nothing to compare with yet: copy donnees/ps2/cap_nn*.png into donnees/reference"; exit 1; }
for r in donnees/reference/cap_nn*.png; do
    if cmp -s "$r" "donnees/ps2/${r##*/}"; then bon=$((bon + 1)); else autres+=("${r##*/}"); fi
done
echo "$bon identical pictures out of $((bon + ${#autres[@]})) ${autres[*]:0:12}"
[ ${#autres[@]} -eq 0 ] && [ "$etat" -eq 0 ]
