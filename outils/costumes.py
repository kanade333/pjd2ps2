# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The costumes: a body skinNN.igb and its head skinNN_head.igb, in disc order.

costumes.py: prints the list. Hairstyle: 0 two pigtails, 1 one in the middle, 2 one on the left, 3 short hair (no animation)."""
import functools
import os
import re
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # first
import chansons
import igb
import interface
import modele

CORPS = [n for n in chansons.DONNEES.values() if re.fullmatch(r"skin\d\d\.igb", n)]
TETES = [n.replace(".", "_head.") for n in CORPS]
NOMBRE = len(CORPS)
NOMS = [f"Costume {i + 1}" for i in range(NOMBRE)]


@functools.lru_cache(None)
def coiffure(n):
    """From the bones that carry the hair: none, one lock of hair (three bones), or two"""
    g, matrices = igb.ouvrir(os.path.join(chemins.DONNEES, TETES[n])), []

    def matrice(os=None, bm=None):
        matrices.append(bm)
        return len(matrices) - 1

    lots = modele.aplatir(g, matrice)
    if not any(matrices):
        return 3
    if max(filter(None, matrices)) > 3:
        return 0
    x = [p[0] for l in lots for p, j, w in zip(l.positions, l.joints, l.poids) if any(matrices[a] and b > 0 for a, b in zip(j, w))]
    return 2 if sum(x) / len(x) > .3 else 1


def liste(sortie):
    """-> costumes.dat: "COS2", count, then a 48-byte name per costume"""
    with open(sortie, "wb") as f:
        f.write(struct.pack("<4sI", b"COS2", NOMBRE) + b"".join(interface.champ(n, 48) for n in NOMS))


if __name__ == "__main__":
    for n in range(NOMBRE):
        print(n, NOMS[n], coiffure(n), CORPS[n], TETES[n])
