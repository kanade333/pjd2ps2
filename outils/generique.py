# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""The end credits ("Staff Credits") -> pieces of credits.pak.

generique.py: prints the lines, with their time and place. The texts, times, images and gestures come from the dump; the layout
is ours (mise_en_page), like everything that moves (ps2/src/generique.c).
"""
import functools
import itertools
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

# Layout, in pixels of a 480 x 272 image: each block of lines is vertically centered on the same axis, above the character
AXE, MARGE = 112, 120        # the margin of the left-aligned lines
ECART, ECART_FOULE = 8, 16   # between the lines of a block; when names arrive in a crowd (rank 10 and up), they are staggered
ESPACE = 24                  # at least, between one block and the next
DEFILEMENT = 160             # pixels per second
FONDU = 2                    # seconds, from one sky to the next

# For each of the 13 animations: shape of the face, of the eyebrows, of the right hand and of the left one (ranks in the model).
# AUCUNE keeps the basic face, dazed, and calm eyebrows. The basic hands hold a leek crosswise: they are not used.
AUCUNE = 255
CRIE, SOUFFLE, ETOURDIE = range(3)  # round eyes, mouth wide open or pointed; eyes crossed out
INQUIETS = 0
TIENT, OUVERTE = range(2)           # the hand closes on a leek, in line with the arm; or it is empty
FORMES = [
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


@functools.lru_cache(None)
def visible(n):
    """-> (x, y, width, height) of the visible part of a logo, without its transparent edges"""
    l, _, _, px, pal = png.lire_indices(fichier(LOGOS + 2 * n))
    vus = [divmod(i, l) for i, c in enumerate(px) if pal[c][3]]
    (y0, y1), (x0, x1) = ((min(p[k] for p in vus), max(p[k] for p in vus) + 1) for k in (0, 1))
    return x0, y0, x1 - x0, y1 - y0


def mise_en_page():
    """-> [(time, pause, speed, x, y, width, height, color, text, logo)], in order of entry on screen.

    At its time, a line is at its place (x, y); it stays there for the length of the pause, then leaves. Lines with the same time form a block, and a block
    forms a group by itself, unless it has room to pass under a title longer than itself."""
    groupes, avant = [], []  # avant: rank, departure time and end of each line of the last group
    for date, bloc in itertools.groupby((x for x in lire() if x[1] <= IMAGE), key=lambda x: x[0]):
        lignes = []
        for _, _, logo, colonne, rang, pause, vitesse, couleur, texte in bloc:
            l, h = visible(logo)[2:] if logo else (8 * len(texte.encode("shift_jis")), 16)
            lignes.append((pause, DEFILEMENT * vitesse, MARGE if colonne else (480 - l) // 2, (rang, logo), l, h, couleur, texte, logo))
        v = lignes[0][1]
        libre = lambda tous: max((depart + (bord + ESPACE - x[2]) / v for x in lignes for rang, depart, bord in avant if tous or rang == x[3]), default=0)
        date += (480 - MARGE) / v
        if not libre(False) <= date < libre(True):
            date = max(date, libre(True))
            groupes.append([])
            avant = []
        groupes[-1] += [(date, *x) for x in lignes]
        avant += [(x[3], date + x[0], x[2] + x[4]) for x in lignes]
    r = []
    for g in groupes:
        rangs = sorted({x[4]: x[6] for x in g}.items())
        ecart = ECART if rangs[0][0][0] < 10 else ECART_FOULE
        hauts = dict(zip((rang for rang, _ in rangs), itertools.accumulate((h + ecart for _, h in rangs), initial=0)))
        haut = AXE - (sum(h + ecart for _, h in rangs) - ecart) // 2
        r += [(*x[:4], haut + hauts[x[4]], *x[5:]) for x in g]
    return sorted(r, key=lambda x: x[0] - (480 - x[3]) / x[2])


def caracteres():
    return sorted({c for l in lire() for c in l[8]} | {" "})


def police(sortie):
    interface.police(16, sortie, caracteres(), 512)


def danse(source, sortie):
    exporter_ps2.exporter_danse(source, sortie, {"hachune_base": 0, **{f"hachune_{i:02}": i for i in range(1, 14)}})


def noms(sortie):
    """-> generique.dat (GeneriqueFichier in ps2/src/formats.h)"""
    num = {c: i for i, c in enumerate(caracteres())}
    evenements, lignes = lire(), mise_en_page()
    merci, fin = (next(x[0] for x in evenements if x[1] == genre) for genre in (POIREAU, FIN))
    ciels = [(0, 0)] + [(x[0], x[2]) for x in evenements if x[1] == FOND]
    ciels = [x for i, x in enumerate(ciels) if not i or x[1] != ciels[i - 1][1]]
    t = exporter_ps2.Tampon()
    t.d += bytes(32) + bytes(sum(FORMES, ()))
    a = t.ajouter(bytes(32 * len(lignes)))
    for i, (date, pause, vitesse, x, y, l, h, couleur, texte, logo) in enumerate(lignes):
        o = t.ajouter(struct.pack(f"<{len(texte)}H", *(num[c] for c in texte)), 2)
        couleur = sum((c * 128 + 127) // 255 << 8 * k for k, c in enumerate((*couleur, 255)))
        struct.pack_into("<3f4h2I2H", t.d, a + 32 * i, date, pause, vitesse, x, y, l, h, couleur, o, len(texte), logo)
    c = t.ajouter(b"".join(struct.pack("<2fI", date, FONDU, n) for date, n in ciels))
    t.aligner(64)
    struct.pack_into("<4s5I2f", t.d, 0, b"GEN2", len(t.d), len(lignes), a, len(ciels), c, merci, fin)
    open(sortie, "wb").write(t.d)
    print(f"{os.path.basename(sortie)}: {len(t.d)} bytes, {len(lignes)} lines")


def fond(n, sortie):
    """480 x 360, for a 4:3 screen: the game image and the sky continuing above it"""
    l, _, _, px, pal = png.lire_indices(fichier(FONDS + 2 * n))
    if pal is None:
        px, pal = exporter_ps2.reduire(png.lire(fichier(FONDS + 2 * n))[2])
    interface.ecrire(sortie, 480, 360, b"".join(px[l * y + 16:l * y + 496] for y in range(32, 392)), pal, [(0, 0, 480, 360)])


def logo(n, sortie):
    l, h, _, px, pal = png.lire_indices(fichier(LOGOS + 2 * n))
    interface.ecrire(sortie, l, h, px, pal, [visible(n)])


if __name__ == "__main__":
    for date, pause, vitesse, x, y, l, h, _, texte, image in mise_en_page():
        print(f"{date:7.2f} {pause:4.1f} {vitesse:4.0f}   {x:4} {y:4} {l:4} {h:3}  {texte or f'logo {image}'}")
