#!/bin/bash
# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
# Compiles, then runs one or more tests in PCSX2, all at the same time.
#   essai.sh "arguments" [seconds]
#   essai.sh < lines "name seconds columns width arguments": the captures of each one go to $PLANCHES/name.png
# CIBLE=game.iso: tests this image instead of the program alone; LARGE=400: width of the lines
# Returns 1 if a test finds an error, does not reach its end in time or if its sheet is missing, 2 if it stopped before the tests.
arret() { [ -z "$1" ] || echo "$1" >&2; exit 2; }
[ -z "$PLANCHES" ] || PLANCHES=$(realpath -m "$PLANCHES")
cd "$(dirname "$0")/.." || arret
python -I -c "" 2>/dev/null || arret "Python does not start: these scripts need it in the PATH, under the name python"
sortie=$("$(command -v make || echo /c/msys64/usr/bin/make)" -C ps2 -j8 2>&1); etat=$?
echo "$sortie" | grep -E '[Ee]rror|warning|undefined|note:|\*\*\*' || [ $etat -eq 0 ] || echo "$sortie"
[ $etat -eq 0 ] || arret
cible=${CIBLE:-donnees/ps2/portage.elf}
photos=$(dirname "${cible//\\//}")          # the captures arrive next to what is tested
[ -n "$CIBLE" ] || [ -f donnees/ps2/commun.pak ] ||
    arret "donnees/ps2 has no game files yet. To do first: python -I -X utf8 outils/convertir.py game.iso output.iso travail=donnees"
[ -n "$CIBLE" ] || cp ps2/obj/portage.elf donnees/ps2/ || arret
un() {
    python -I -X utf8 outils/tester_ps2.py "$cible" "$2" "PORTAGE: DONE" "$1" 2>&1 | cut -c1-"${LARGE:-240}" |
        grep -E 'PORTAGE|ERROR|---|TLB|xception|[Ee]rror|Unknown' | grep -v "TLB spad"
}
juger() { grep -q -- "--- text found" "$1" && ! grep -qE "ERROR|[Ee]rror" "$1" || etat=1; }
j=$(mktemp -d); trap 'rm -r "$j"' EXIT
if [ $# -gt 0 ]; then
    rm -f "$photos"/cap_[0-9]*.{png,brut}
    un "$1" "${2:-40}" | tee "$j/un"
    juger "$j/un"
    exit $etat
fi
noms=()
while read -r nom s c l a; do
    [ -n "$nom" ] || continue
    rm -f "$photos/cap_$nom"[0-9][0-9][0-9].{png,brut}
    [ -z "$PLANCHES" ] || rm -f "$PLANCHES/$nom.png"
    { un "prefixe=$nom $a" "$s"
      [ -z "$PLANCHES" ] || [[ $a != *capture=* ]] || { bash ps2/planche.sh "$PLANCHES/$nom.png" "$c" "$l" "$nom" "$photos" 2>&1 &&
          [ -f "$PLANCHES/$nom.png" ]; } || echo "ERROR: no sheet $PLANCHES/$nom.png"
    } > "$j/$nom" </dev/null &
    noms+=("$nom")
done
wait
for nom in "${noms[@]}"; do
    echo "== $nom"; grep -vE "PORTAGE: start|sound ready|KB in .* ms|PORTAGE: DONE" "$j/$nom"
    juger "$j/$nom"
done
exit $etat
