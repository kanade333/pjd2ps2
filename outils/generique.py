# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The end credits ("Staff Credits") -> pieces of credits.pak.

generique.py: prints the lines, with their time and place. The texts, times, images and gestures come from the dump; the layout and
everything that moves (LIGNE to FORMES below) are ours. ps2/src/generique.c does the rest.
"""
import functools
import os
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins
import exporter_ps2
import interface
import png
from chambre import fichier

MODELE, ANIMATIONS, CAMERA, NOMS, EFFETS, FONDS, LOGOS = 0x6AB, 0x6AC, 0x6AD, 0x6AE, 0x6AF, 0x6B4, 0x6BE  # effects: 4; backgrounds: 5, every other one
SONS = (0x83, 0x6C6, 0x6C7)  # jump, end image, thanks
MUSIQUE = 54                 # bgm54.mus: BGM_47
TEXTE_ARRET, TEXTE, IMAGE_ARRET, IMAGE, FOND, POIREAU, ANIMATION, VITESSE, FIN = range(9)
MEMES = str.maketrans("－～∥", "−〜‖")  # the same bytes, read differently by font.txt

# Layout, in pixels of a 480 x 272 image: left edge of the two columns that are not centered, top of the first line, from one line to the next,
# and the same for the names that arrive in a crowd (rank 10 and up)
LARGE, LETTRE = 480, 16      # width of the image, height of the letters
COLONNES, HAUT, LIGNE, LIGNE_FOULE = (120, 250), 48, 26, 17

# In the order of GeneriqueFichier (ps2/src/formats.h), which says what each value is
REGLAGES = {
    "vitesse": 160, "entree": LARGE, "sortie": 2 * LARGE, "rappel": 0.12, "boite": (33, 83),
    "bords": (-16.2, 2.7), "tour": 18.9, "marche": (0.2, 0.05, 0.1), "course": (0.5, 0.1, 0.2), "ralenti": 0.6, "arret": 0.02,
    "cap": 48, "cap_pas": 16, "cap_pente": 3.4, "milieu": -6.7,
    "sauts": 3, "saut": 2.1, "saut_depart": -1, "saut_vitesse": 3.6, "vrille": 900,
    "eclaircir": 0.5, "remercier": 2, "fondu": 1, "tenue": 2, "quitter": 0.5,
}

# Animations: the first one, then those taken at random when she rests (6), walks (2), runs (2) and spins (2)
GESTES = [1, 1, 2, 3, 4, 6, 2, 7, 10, 8, 12, 9, 11]
# For each of the 13 animations: shape of the face, of the eyebrows, of the right hand and of the left one (ranks in the model). First, the start.
# AUCUNE keeps the basic face, dazed, and calm eyebrows. The basic hands hold a leek crosswise: they are not used.
AUCUNE = 255
CRIE, SOUFFLE, ETOURDIE = range(3)  # round eyes, mouth wide open or pointed; eyes crossed out
INQUIETS = 0
TIENT, OUVERTE = range(2)           # the hand closes on a leek, in line with the arm; or it is empty
FORMES = [
    (AUCUNE, AUCUNE, TIENT, OUVERTE),        # 0 the same as 1
    (AUCUNE, AUCUNE, TIENT, OUVERTE),        # 1 waves a leek
    (CRIE, AUCUNE, TIENT, TIENT),            # 2 waves two of them
    (ETOURDIE, AUCUNE, OUVERTE, OUVERTE),    # 3 sways
    (SOUFFLE, AUCUNE, OUVERTE, OUVERTE),     # 4 takes a deep breath
    (ETOURDIE, INQUIETS, OUVERTE, OUVERTE),  # 5 catches her breath, hands on her knees (not used)
    (CRIE, AUCUNE, OUVERTE, OUVERTE),        # 6 waves
    (AUCUNE, AUCUNE, OUVERTE, OUVERTE),      # 7 strolls
    (CRIE, AUCUNE, OUVERTE, OUVERTE),        # 8 runs with her arms out like a plane
    (ETOURDIE, AUCUNE, TIENT, TIENT),        # 9 spins like a propeller
    (SOUFFLE, AUCUNE, TIENT, OUVERTE),       # 10 parades, a leek in the air
    (SOUFFLE, INQUIETS, OUVERTE, OUVERTE),   # 11 turns, flapping her arms
    (CRIE, INQUIETS, TIENT, TIENT),          # 12 runs in a panic
    (CRIE, AUCUNE, OUVERTE, OUVERTE),        # 13 jumps, arms wide open
]


def lire():
    """-> [(time, type, number, column, rank, pause, speed, color, text)]; seconds from the start"""
    d = open(fichier(NOMS), "rb").read()
    lit = lambda f, o: struct.unpack_from("<" + f, d, o)
    n, o, date, r = lit("i", 4)[0], 8, 0, []
    for _ in range(n):
        delai, genre = lit("2i", o)
        o += 8
        date += delai
        numero = colonne = rang = pause = expo = 0
        couleur, texte = (255, 255, 255), ""
        if genre in (TEXTE_ARRET, TEXTE):
            colonne, rang = lit("2i", o)
            fin = d.index(b"\0", o + 8)
            texte, o = d[o + 8:fin].decode("cp932").translate(MEMES), fin + 1
            if genre == TEXTE_ARRET:
                pause, o = lit("i", o)[0], o + 4
            echelle, *couleur, expo = lit("i3Bb", o)
            assert echelle == 1000, texte
            o += 8
        elif genre in (IMAGE_ARRET, IMAGE):
            colonne, rang, numero = lit("3i", o)
            o += 12
            if genre == IMAGE_ARRET:
                pause, o = lit("i", o)[0], o + 4
            expo, o = lit("b", o)[0], o + 1
        elif genre == FOND:
            numero, pause = lit("2i", o)
            o += 8
        elif genre in (POIREAU, ANIMATION, VITESSE):
            numero, o = lit("i", o)[0], o + 4
        r.append((date / 1000, genre, numero, colonne, rang, pause / 1000, 2 ** (expo / 10), tuple(couleur), texte))
    assert o == len(d), (o, len(d))
    return r


def caracteres():
    return sorted({c for l in lire() for c in l[8]} | {" "})


def police(sortie):
    interface.police(16, sortie, caracteres(), 512)


def danse(source, sortie):
    exporter_ps2.exporter_danse(source, sortie, {"hachune_base": 0, **{f"hachune_{i:02}": i for i in range(1, 14)}})


def placer(colonne, rang, largeur):
    """-> (x, y) of a line, from its width"""
    x = COLONNES[colonne - 1] if colonne in (1, 2) else (LARGE - largeur) / 2
    return x, HAUT + (rang * LIGNE if rang < 10 else (rang - 10) * LIGNE_FOULE)


def lignes():
    """-> [(delay, kind, number, pause, speed, x, y, width, height, color, text)]: LigneGenerique"""
    avant, r = 0, []
    for date, genre, numero, colonne, rang, pause, vitesse, couleur, texte in lire():
        l, h = png.lire_indices(fichier(LOGOS + 2 * numero))[:2] if genre in (IMAGE_ARRET, IMAGE) else (8 * len(texte.encode("shift_jis")), LETTRE)
        x, y = placer(colonne, rang, l) if genre <= IMAGE else (0, 0)
        r.append((date - avant, genre, numero, pause, vitesse, x, y, l, h, couleur, texte))
        avant = date
    return r


def noms(sortie):
    """-> generique.dat (GeneriqueFichier in ps2/src/formats.h)"""
    num, t, l = {c: i for i, c in enumerate(caracteres())}, exporter_ps2.Tampon(), lignes()
    t.d += bytes(16)
    for nom, x in REGLAGES.items():
        x = x if isinstance(x, tuple) else (x,)
        t.d += struct.pack(f"<{len(x)}{'i' if nom == 'sauts' else 'f'}", *x)
    t.d += bytes(sum(FORMES, ())) + bytes(GESTES)
    a = t.ajouter(bytes(48 * len(l)))
    for i, (delai, genre, numero, pause, vitesse, x, y, large, haut, couleur, texte) in enumerate(l):
        o = t.ajouter(struct.pack(f"<{len(texte)}H", *(num[c] for c in texte)), 2)
        couleur = sum((c * 128 + 127) // 255 << 8 * k for k, c in enumerate((*couleur, 255)))
        struct.pack_into("<f2i6f3I", t.d, a + 48 * i, delai, genre, numero, pause, vitesse, x, y, large, haut, couleur, o, len(texte))
    t.aligner(64)
    struct.pack_into("<4s3I", t.d, 0, b"GEN3", len(t.d), len(l), a)
    open(sortie, "wb").write(t.d)
    print(f"{os.path.basename(sortie)}: {len(t.d)} bytes, {len(l)} lines")


def fond(n, sortie):
    """480 x 360, for a 4:3 screen: the game image and the sky continuing above it"""
    l, _, _, px, pal = png.lire_indices(fichier(FONDS + 2 * n))
    if pal is None:
        px, pal = exporter_ps2.reduire(png.lire(fichier(FONDS + 2 * n))[2])
    interface.ecrire(sortie, 480, 360, b"".join(px[l * y + 16:l * y + 496] for y in range(32, 392)), pal, [(0, 0, 480, 360)])


def logo(n, sortie):
    l, h, _, px, pal = png.lire_indices(fichier(LOGOS + 2 * n))
    interface.ecrire(sortie, l, h, px, pal, [(0, 0, l, h)])


def afficher():
    date = 0
    for delai, genre, numero, pause, vitesse, x, y, l, h, _, texte in lignes():
        date += delai
        print(f"{date:7.2f} {pause:4.1f} {REGLAGES['vitesse'] * vitesse:4.0f}   {x:4.0f} {y:4.0f} {l:4} {h:3}  "
              + (texte or f"{('logo', 'logo', 'sky', 'thanks', 'animation', 'speed', 'end')[genre - IMAGE_ARRET]} {numero}"))


if __name__ == "__main__":
    afficher()
