# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The songs, read in the table that the program of the image has. The rest is that of outils/chansons.py, which guesses them from the files.

chanson(k) -> dictionary with the names of the files (k starting from 0).
"""
import functools
import os
import struct

import chemins  # first
from programme import chaine, lire

chemins.reprendre("chansons", globals())

TABLE, TAILLE = 0x8B673F8, 1000
ORDRE = lire(0x8B27134, "36i")                                      # of the Free Play menu
VARIANTES = {32: (16, 40), 33: (17, 40), 34: (16, 41), 35: (17, 41)}     # sung by a guest: all comes from the base song, except the title, the music and the stars


def i32(a):
    return lire(a, "i")[0]


def duree(a):
    """From 64-bit nanoseconds to seconds"""
    return lire(a, "q")[0] / 1e9


def _chanson(k):
    b = TABLE + TAILLE * k
    v = lambda o: i32(b + o)
    decors = []
    for j in range(26):
        x = v(0x1B8 + 4 * j)
        if x <= 0:
            break
        decors.append(DONNEES[x])
    objets, p = [], v(0x3E0)
    while p > 0 and i32(p) != -1:
        o = [i32(p + 4 * j) for j in range(7)]
        # panneau: 0 turns around the vertical, 3 faces the eye; hasard: starts from 0 to 5 s late
        objets.append({"decor": o[0], "fichier": DONNEES.get(o[1]), "noeud": chaine(o[3]), "panneau": o[5] if o[4] else None,
                       "hasard": bool(o[6])})
        p += 28
    # effets: (how it ends, fixed in front of the camera, drawn with the stage, pump, pump, duration); pumps: the active igDataPumpInfo, -1 = none
    effets = []
    while len(effets) < 17 and v(0x220 + 8 * len(effets)) > 0:
        j = len(effets)
        x = v(0x224 + 8 * j)
        effets.append((v(0x220 + 8 * j), x & 1, x >> 8 & 1, v(0x2A8 + 16 * j), v(0x2AC + 16 * j), duree(b + 0x2B0 + 16 * j)))
    return {"nom": chaine(v(0)), "tempo": v(4), "son": SONS.get(v(8)), "fond": DONNEES.get(v(0xC)) if v(0x10) > 0 else None,
            "fonds": [(v(0x18 + 16 * j), v(0x1C + 16 * j), duree(b + 0x20 + 16 * j)) for j in range(max(v(0x10), 0))],
            "decors": decors, "clic": DONNEES.get(v(0x3B8)), "costume": v(0x3BC), "danse": DONNEES.get(v(0x3C0)),
            "danse_no": v(0x3C0), "cameras": [DONNEES.get(v(0x3C4)), DONNEES.get(v(0x3C8))], "script": SCRIPTS.get(v(0x3CC)),
            "effets": effets, "objets": objets, "etoiles": [v(0x3D0 + 4 * j) for j in range(3)]}


@functools.lru_cache(None)
def chanson(k):
    if k in VARIANTES:
        c = _chanson(k)
        return {**_chanson(base(k)), "costume": VARIANTES[k][1], **{x: c[x] for x in ("nom", "son", "etoiles")}}
    return _chanson(k)


CLICS = sorted({chanson(k)["clic"] for k in range(NOMBRE)})          # the sounds of a successful note
