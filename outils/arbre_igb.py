# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Prints the scene tree of an IGB.

  python -I -X utf8 arbre_igb.py file.igb [depth]
"""
import os
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import igb

if len(sys.argv) < 2:
    sys.exit(__doc__)
g = igb.ouvrir(sys.argv[1])
pmax = int(sys.argv[2]) if len(sys.argv) > 2 else 40


def court(v, t):
    if t in ("igObjectRefMetaField", "igMemoryRefMetaField"):
        return repr(g.ref(v)) if v >= 0 else "-"
    if isinstance(v, tuple):
        return "(" + " ".join(f"{x:.4g}" for x in v) + ")"
    if isinstance(v, bytes):
        return v.hex()
    return repr(v)


def aff(o, p, vus):
    if o is None or p > pmax:
        return
    ind = "  " * p
    print(ind + repr(o), " ".join(f"{s}={court(v, t)}" for s, (t, v) in o.champs.items()) if isinstance(o, igb.Objet) else "")
    if not isinstance(o, igb.Objet) or o.index in vus:
        return
    vus = vus | {o.index}
    if o.est("igDataList"):
        c = g.liste(o)
        if isinstance(c, list):
            for x in c:
                aff(x, p + 1, vus)
        return
    for s, (t, v) in o.champs.items():
        if t == "igObjectRefMetaField" and v >= 0:
            aff(g.ref(v), p + 1, vus)


aff(g.ref(g.racine), 0, frozenset())
