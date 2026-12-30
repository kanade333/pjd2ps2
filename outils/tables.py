# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Our game settings -> tables.dat (TablesFichier in ps2/src/formats.h): the rules and the rewards (regles.py), the faces and the
results scene (visages.py), the position of the pictures on screen (disposition.py). Each section returns its values, field after field.

  python -I -X utf8 tables.py output.dat
"""
import os
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # noqa: must come first
import disposition
import regles
import visages

SECTIONS = [("3f4fi12f3i27i2i3f6i", regles.notes), ("34i156f" + 5 * "6f5i3f" + "14f2i2I", visages.clip), ("29f", disposition.partie),
            ("35f", disposition.liste), ("16f10i30f", disposition.menu), ("62f", disposition.depart), ("30f", disposition.resultats),
            ("870i412B", regles.gains), ("5fi10f", regles.rythme)]


def a_plat(v):
    return [y for x in v for y in a_plat(x)] if isinstance(v, (list, tuple)) else [v]


def fichier(sortie):
    corps = b"".join(struct.pack("<" + forme, *a_plat(section())) for forme, section in SECTIONS)
    with open(sortie, "wb") as f:
        f.write(struct.pack("<4sI", b"TAB1", 8 + len(corps)) + corps)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    fichier(sys.argv[1])
