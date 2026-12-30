# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The levels of the PSP's editor chosen by the person ("Custom DLC", read by dlc.py), as songs of the PS2 game.

  python -I -X utf8 niveaux.py       those of the working folder, with their numbers

They come after the songs of perso/, in the order of the list: the files of the first one are per17.pak and per17.mus, its song has the number 117.
Everything in them comes from the level itself and from the game: nothing has to be written by hand.
  chanson.dat   its title, cut if it is long             clip.dat     its stages and its dances
  script0.dsc   its only level, "Play Edit"              clic.vag     its button sound; no such file for a silent one
  depart.pln    the start sheet of the game's editor     cadre.pln    the frame of its results
What the menus need to know about all of them is in commun.pak (chansons.dat, dlc.dat) and in accueil.pak (dlc.pln).
They are made with the others (fabriquer.py, perso:17 son:17...), again when the level has changed.
"""
import os
import re
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins
import chambre
import dlc
import exporter_ps2
import interface
import musique
import png

AVANT = 16                              # the songs of perso/ have the numbers before (N_PERSO, ps2/src/records.h)
FEUILLE, CADRE = 1067, 1073             # pv_start_edit, result_win_edit: ranks in DivaDataList; the text that cuts each one comes just before
# The files of the 42 button sounds of the editor, EDIT_nnn.adx, in the order of their numbers; 0 is silence
CLICS = [*range(1, 7), *range(40, 45), *range(8, 28), *range(29, 40)]
SANS_TITRE = "No Title"                 # in the list only: the original game writes nothing on the sheet, in the banner and in the results
RESTE = 5                               # seconds of music kept after the end: the picture has time to go dark
EXTRAIT = 45                            # the music heard from the list starts there, like that of the other added songs


def numeros():
    """Of their files"""
    return range(AVANT + 1, AVANT + 1 + len(dlc.choisis()))


def de(n):
    return dlc.choisis()[n - AVANT - 1]


def titre(l):
    """In the characters of the game, as they are: nothing is changed in it"""
    return interface.texte_exact(l["titre"] or SANS_TITRE)


def date(piece):
    """When what this piece takes from the levels last changed; 0 if it takes nothing from them"""
    m = re.match(r"per(\d\d)/", piece)
    if m and int(m[1]) > AVANT:
        return os.path.getmtime(de(int(m[1]))["fichier"])
    f = os.path.join(chemins.DLC, dlc.LISTE)
    if piece not in ("commun/chansons.dat", "commun/dlc.dat", "commun/police.pln", "commun/police12.pln") or not os.path.exists(f):
        return 0
    return max(map(os.path.getmtime, [f] + [l["musique"] for l in dlc.choisis()] * (piece == "commun/dlc.dat")))


# ---- the lists of the menus ----
def lignes(premier):
    """Their lines of chansons.dat, like those of fabriquer.liste. premier: number of the song whose files are per01"""
    return [(premier + n - 1, l["tempos"][0][1], 0, 0, 0, l["module"] + 1 if l["module"] < 53 else 0, titre(l)) for n, l in zip(numeros(), dlc.choisis())]


def extrait(l):
    """Where its music starts in the list. The MP3 can be much shorter than the level: then from its beginning, and never in a silence"""
    fin = min(l["duree"] + RESTE, dlc.secondes(l["musique"]) - l["decalage"])
    return max(EXTRAIT if fin > 2 * EXTRAIT else 0, -l["decalage"])


def fiches(sortie):
    """dlc.dat: the digest that their records follow, their name of edition, where their music starts in the list (DlcFichier, ps2/src/formats.h)"""
    t, l = exporter_ps2.Tampon(), dlc.choisis()
    t.ajouter(bytes(16 + 12 * len(l)))
    for i, x in enumerate(l):
        struct.pack_into("<2If", t.d, 16 + 12 * i, x["empreinte"], t.ajouter(interface.texte_exact(x["artiste"]) + b"\0"), extrait(x))
    t.aligner(64)
    t.d[:16] = struct.pack("<4s3I", b"DLC1", len(t.d), len(l), 16)
    open(sortie, "wb").write(t.d)


def vignette(sortie):
    """dlc.pln: the backdrop of the start sheet, 128 x 64. The game writes the title of the level on it"""
    l, _, px = png.lire(chambre.fichier(FEUILLE))
    x0, y0, dx, dy = interface.lire_decoupe(chambre.fichier(FEUILLE - 1))[0]
    e = dx / 128
    y0 += (dy - 64 * e) / 2
    r = bytearray()
    for y in range(64):
        for x in range(128):
            points = [4 * (j * l + i) for j in range(int(y0 + y * e), int(y0 + y * e) + 4) for i in range(int(x0 + x * e), min(l, int(x0 + x * e) + 4))]
            r += bytes(sum(px[o + k] for o in points) // len(points) for k in range(3)) + b"\xff"
    ind, pal = exporter_ps2.reduire(bytes(r))
    interface.ecrire(sortie, 128, 64, ind, pal, [(0, 0, 128, 64)])


# ---- the files of a level ----
def chanson(n, sortie):
    """chanson.dat: no lyrics, no effects, no microphone"""
    t = exporter_ps2.Tampon()
    t.ajouter(bytes(48))
    nom = t.ajouter(interface.texte_exact(dlc.court(de(n)["titre"])) + b"\0")
    t.aligner(64)
    t.d[:40] = struct.pack("<4s6Ii2I", b"CHA1", len(t.d), nom, 0, nom, 0, nom, -1, 0, 0)
    open(sortie, "wb").write(t.d)


def clip(n, sortie):
    """clip.dat: ClipFichier (ps2/src/formats.h). The stages and the dances have the same numbers as in outils/editeur.py"""
    places = de(n)["decors"] + de(n)["danses"]
    open(sortie, "wb").write(struct.pack(f"<4sI{len(places)}h", b"CLP1", 8 + 2 * len(places), *places))


def script(n, sortie):
    mots = dlc.script(de(n))
    open(sortie, "wb").write(struct.pack(f"<{len(mots)}i", *mots))


def travaux(n):
    """What its pack holds: [(file, function, arguments before the output)]"""
    planche = lambda rang: (interface.planche, chambre.fichier(rang), chambre.fichier(rang - 1))
    r = [("chanson.dat", chanson, n), ("clip.dat", clip, n), ("script0.dsc", script, n), ("depart.pln", *planche(FEUILLE)), ("cadre.pln", *planche(CADRE))]
    bruit = de(n)["bruit"]
    return r + ([("clic.vag", musique.bruit, os.path.join(chemins.DONNEES, f"EDIT_{CLICS[bruit - 1]:03}.adx"))] if bruit else [])


def sources(n):
    """What its music depends on"""
    return [de(n)["musique"], de(n)["fichier"]]


def son(n, sortie):
    l = de(n)
    musique.morceau(l["musique"], sortie, l["decalage"], duree=l["duree"] + RESTE, silence=0)


if __name__ == "__main__":
    for n, l in zip(numeros(), dlc.choisis()):
        print(f"{100 + n} {l['titre'] or SANS_TITRE} / {l['artiste']}: {l['tempos'][0][1]} BPM, {l['duree']:.1f} s, {len(l['notes'])} notes, {l['empreinte']:08x}")
