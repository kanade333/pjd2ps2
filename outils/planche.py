# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Assembles PNGs (8-bit RGBA or RGB) into one sheet: planche.py output.png columns a.png b.png ..."""
import os
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import png


def planche(sortie, colonnes, fichiers):
    im = [png.lire(f) for f in fichiers]
    l, h = im[0][:2]
    lignes = (len(im) + colonnes - 1) // colonnes
    r = bytearray(l * colonnes * h * lignes * 4)
    for n, (_, _, px) in enumerate(im):
        x0, y0 = n % colonnes * l, n // colonnes * h
        for y in range(h):
            o = ((y0 + y) * l * colonnes + x0) * 4
            r[o:o + l * 4] = px[y * l * 4:(y + 1) * l * 4]
    png.ecrire(sortie, l * colonnes, h * lignes, bytes(r))


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    planche(sys.argv[1], int(sys.argv[2]), sys.argv[3:])
