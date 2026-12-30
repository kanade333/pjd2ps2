#!/bin/bash
# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
# Gathers the captures of a test: planche.sh output.png columns width [prefix] [their folder]. It needs a full ffmpeg in the PATH.
[ $# -ge 3 ] || { echo "planche.sh output.png columns width [prefix] [folder, donnees/ps2 by default]" >&2; exit 1; }
sortie=$(realpath -m "$1")
projet=$(cd "$(dirname "$0")/.." && pwd)
cd "${5:-$projet/donnees/ps2}" || exit 1
f=(cap_"$4"[0-9][0-9][0-9].png)
[ -f "${f[0]}" ] || exit 0
mkdir -p "$(dirname "$sortie")" && python -I -X utf8 "$projet/outils/planche.py" "$sortie.grand.png" "$2" "${f[@]}" &&
    ffmpeg -y -loglevel error -i "$sortie.grand.png" -vf scale="$3":-1 "$sortie" && rm "$sortie.grand.png"
