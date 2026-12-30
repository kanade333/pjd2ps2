# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""What the level editor and the clips of the added songs borrow from the disc: dances, stages, cameras, read in the program of the image."""
import os

import chemins  # noqa: must come first
import chambre
import chansons
import exporter_ps2
import scene
from programme import chaine, lire

mots = lambda a, n: lire(a, f"{n}i")
DANSES, N_DANSES = 0x8B5C5FC, 73   # file of the body (then 3 for the hair), name, left hand, right hand, room it takes
DECORS, N_DECORS = 0x8B5E648, 228  # file, name, objects, room it takes
DECORS_3D = 32                     # the next ones are the pictures of the gallery, in the same order
CAMERAS, N_CAMERAS = 0x8B62DB4, 85  # name, duration in half beats, then eye, target and top at the start and at the end
EXPRESSIONS, BOUCHES = 15, 7       # how many, in the order of the codes
POSES = {"miku_edit_idle": 0, "miku_fail": 100, **{f"miku_clear_{n:02}": 100 + n for n in range(1, 5)}}


def mains(n):
    """The shape of her left hand and of her right one during a dance"""
    return mots(DANSES + 20 * n + 8, 2)


def noms(table, n, pas=4, place=0):
    return [chaine(mots(table + pas * i + place, 1)[0]) for i in range(n)]


def cameras():
    """[(name, duration, 9 floats of the start, 9 of the end)]"""
    r = []
    for i in range(N_CAMERAS):
        nom, duree, *v = lire(CAMERAS + 80 * i, "Ii18f")
        r.append((chaine(nom), duree, v[:9], v[9:]))
    return r


def danses(k, sortie):
    """All the dances in one file, numbered as in the list. k: 0 the body, 1 to 3 the hair of the three hairstyles"""
    l = [(chambre.fichier(mots(DANSES + 20 * n, 1)[0] + k), {"miku_edit00": n} if n else POSES) for n in range(N_DANSES)]
    exporter_ps2.exporter_danses(l, sortie)


def objets(a):
    """The objects hooked onto a stage, up to -1: file, reuse, node, billboard, mode, random start"""
    r = []
    while a and mots(a, 1)[0] >= 0:
        f, copie, noeud, panneau, mode, hasard = mots(a, 6)
        r.append({"decor": 0, "noeud": chaine(noeud), "fichier": chansons.DONNEES[f] if copie < 0 else r[copie]["fichier"],
                  "panneau": mode if panneau & 255 else None, "decalage": (len(r) + 1) * 2654435761 % 2 ** 32 / 2 ** 32 * 5 if hasard & 255 else 0})
        a += 24
    return r


def decor(n, sortie):
    fichier, _, o, _ = mots(DECORS + 16 * n, 4)
    s = scene.exporter(chambre.fichier(fichier), sortie, un_groupe=True, objets=objets(o))
    if s.manquants:
        print("  !", os.path.basename(sortie), "anchors not found:", s.manquants)
