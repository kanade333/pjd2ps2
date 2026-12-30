# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""What the clips of the added songs borrow from the disc: the dances and the stages made for the game's own song editor.

  python -I -X utf8 editeur.py       their numbers, for the [scene] part of the song sheets (see perso.py)

Everything is found in the names of the files and of their nodes, in the order of the disc. The cameras are ours: "camera libre".
"""
import os
import re
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # noqa: must come first
import chambre
import chansons
import exporter_ps2
import igb
import scene

# A dance is four files in a row: the body, then the hair of the three hairstyles. Dance 0: the postures at rest and at the results
CORPS = [r for r, n in chansons.DONNEES.items() if re.match(r"edit_base_body|mca\d\d_[57]0_\d\d_([A-Z]_)?b", n)]
# A stage, followed by the objects to hook onto its nodes
SCENES = [r for r, n in chansons.DONNEES.items() if re.fullmatch(r"fst00_00_\d\df\.igb", n)]
N_DANSES, DECORS_3D = len(CORPS), len(SCENES)
N_DECORS = DECORS_3D + 196         # then the pictures: 59 loading screens, 137 of the gallery
EXPRESSIONS, BOUCHES = 15, 7       # how many there are (visages.py; 13: at rest, 14: eyes closed)
POSES = {"miku_edit_idle": 0, "miku_fail": 100, **{f"miku_clear_{n:02}": 100 + n for n in range(1, 5)}}
MAINS = 5, 5                       # left and right: half open, our choice for all the dances


def mains(n):
    """The shape of her hands during a dance"""
    return MAINS


def cameras():
    return []


def danses(k, sortie):
    """All the dances in one file. k: 0 the body, 1 to 3 the hair of the three hairstyles"""
    exporter_ps2.exporter_danses([(chambre.fichier(r + k), {"miku_edit00": n} if n else POSES) for n, r in enumerate(CORPS)], sortie)


def objets(n):
    """The objects of stage n: a node named ef_candle00 expects the file ef_candle_edit, which comes after the stage on the disc"""
    suite = SCENES[n + 1] if n + 1 < DECORS_3D else SCENES[n] + 1
    fichiers = [chansons.DONNEES[r] for r in range(SCENES[n] + 1, suite) if "_edit" in chansons.DONNEES[r]]
    noeuds = [o[2] for o in igb.ouvrir(chambre.fichier(SCENES[n])).objets("igNode") if re.match("(ef|obj)_", o[2] or "")] if fichiers else []
    r = []
    for noeud in dict.fromkeys(noeuds):
        genre = noeud.rstrip("0123456789")
        memes = sorted(x for x in set(noeuds) if x.rstrip("0123456789") == genre)
        choix = [f for f in fichiers if f.startswith(noeud + "_edit")] or [f for f in fichiers if re.match(genre + "[A-Z]?_edit", f)]
        if choix:                      # two curtains for four nodes: the first two, then the last two
            r.append(chansons.objet(-1, 0, noeud, choix[memes.index(noeud) * len(choix) // len(memes)]))
    return [{**o, "decalage": (i + 1) * 2654435761 % 2 ** 32 / 2 ** 32 * 5 if o["hasard"] else 0} for i, o in enumerate(r)]


def decor(n, sortie):
    s = scene.exporter(chambre.fichier(SCENES[n]), sortie, un_groupe=True, objets=objets(n))
    if s.manquants:
        print("  !", os.path.basename(sortie), "anchors not found:", s.manquants)


if __name__ == "__main__":
    for i, r in enumerate(CORPS):
        print(f"danse {i:<3} {chansons.DONNEES[r]}")
    for i, r in enumerate(SCENES):
        print(f"decor {i:<3} {chansons.DONNEES[r]}", *sorted({o["fichier"] for o in objets(i)}))
    print(f"image 1 to {N_DECORS - DECORS_3D}: the loading screens, then the gallery")
