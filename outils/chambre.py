# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Miku's room: room styles, items, activities, markers and music (structures in ps2/src/formats.h).

  python -I -X utf8 chambre.py    prints what was read
"""
import math
import os
import struct
import sys
import types

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # first: it sets where the modules come from
import chansons
import exporter_ps2
import igb
import interface

DONNEES = chemins.DONNEES
STYLES, ACTIVITES, RARES = 10, 7, 3
TABLE, MUR, SOL = 58, 26, 28  # items of each kind, in this order
OBJETS = TABLE + MUR + SOL
PIECE, OBJET, ACTE, RARE = 0x5EE, 0x5F8, 0x668, 0x68B  # first ranks in DivaDataList
BRUITS = range(0x5DB, 0x5EE)
MARCHE = 0xC3
MUSIQUES = 48
MUSIQUE_CHAMBRE, PREMIERE_BONUS = 37, 40  # bgm37.mus: sound_02; songs 36 to 49, without a clip, follow from bgm40
LIBRE = 1e6


def fichier(rang):
    """Path of a DivaDataList entry; the extraction prefixes duplicate names with their rank"""
    nom = chansons.DONNEES[rang]
    double = os.path.join(DONNEES, f"{rang:04d}_{nom}")
    return double if os.path.exists(double) else os.path.join(DONNEES, nom)


def tous_les_noms():
    """The styles, then the table, wall and floor items"""
    import noms
    return noms.STYLES + noms.OBJETS


def lots(sortie):
    """-> lots.dat: count, then the names, 48 bytes each"""
    n = tous_les_noms()
    with open(sortie, "wb") as f:
        f.write(struct.pack("<I", len(n)) + b"".join(interface.champ(x, 48) for x in n))


def acte(k):
    """Ranks of the body, the hair (three hairstyles) and the script of activity k; 7 to 9: the rare ones"""
    r = ACTE + 5 * k if k < ACTIVITES else RARE + 5 * (k - ACTIVITES)
    return r, [r + 1, r + 2, r + 3], r + 4


def gestes(source, sortie):
    """0: base pose, 1: standby, 2: arrival, 3: departure, 4...: gestures. A rare one only has scenes, 1 to 7"""
    import animation
    fixes = {"miku_base": 0, "Standby": 1, "FrameIn": 2, "FrameOut": 3}
    numeros = {}
    for nom in animation.animations(igb.ouvrir(source)):
        numeros[nom] = fixes[nom] if nom in fixes else int(nom[-2:]) if nom.startswith("Rare") else 3 + int(nom[-1])
    assert len(set(numeros.values())) == len(numeros), (source, numeros)
    exporter_ps2.exporter_danse(source, sortie, numeros)


def marche(source, sortie):
    exporter_ps2.exporter_danse(source, sortie, {"miku_base": 0, "Walk": 1})


def allure():
    """The walk: units per second at which the foot on the ground does not slide, and seconds from one step to the next"""
    import animation
    g = igb.ouvrir(fichier(MARCHE))
    squelette = animation.Squelette(g, g.objets("igSkeleton")[0])
    pistes, duree = animation.animations(g)["Walk"]
    n = round(duree * 60 / 1e9) + 1
    pistes = [types.SimpleNamespace(nom=p.nom, q_const=p.q_const, quats=animation.reechantillonner(p, n, 60),
                                    trans=p.trans and animation.translations(p, n, 60)) for p in pistes]
    poses, vitesses = [animation.pose(squelette, pistes, i) for i in range(n)], []
    for nom in ("L_foot", "R_foot"):
        pied = [m[squelette.noms.index(nom)][12:15] for m in poses]
        pose = min(p[1] for p in pied) + .06
        vitesses += [(a[2] - b[2]) * 60 for a, b in zip(pied, pied[1:]) if max(a[1], b[1]) < pose]
    return round(sorted(vitesses)[len(vitesses) // 2], 1), duree / 2e9


def livre(source, sortie):
    exporter_ps2.exporter_danse(source, sortie, {"book_base": 0, **{f"book{i:02}": i for i in range(1, 7)}})


def musiques():
    """-> [(title, number of the bgm file, -1 = none)], in the order of the selection window"""
    import noms
    return noms.MUSIQUES


def vignettes():
    """Thumbnail of each prize: a piece of vign0, or 128 + a piece of vign1. Their names say it: place (0 style, 1 to 3 table, 4 wall, 5 and 6 floor), number"""
    noms = []
    for i in range(2):
        lignes = open(fichier(0x69A + 2 * i), encoding="latin1").read().split("\n")[3:]
        noms += [(x.split()[0], 128 * i + k) for k, x in enumerate(x for x in lignes if x.strip())]
    return [n for _, n in sorted(noms)]


def lire_reperes():
    g = igb.ouvrir(fichier(0x5D7))
    t = {o[2]: o[8] for o in g.objets("igTransform")}
    c = {o[2]: (o[8], o[9]) for o in g.objets("igCamera")}
    vue = lambda n: struct.pack("<8f", *t[n][12:15], *t[n + "_aim"][12:15], *c[n + "Shape"])
    lieu = lambda n: struct.pack("<4f", *t[n][12:15], math.atan2(t[n][8], t[n][10]))
    return vue, lieu


def reperes(sortie):
    """chambre.dat (ChambreFichier in formats.h)"""
    import noms
    d = open(fichier(0x53), "rb").read()
    vue, lieu = lire_reperes()
    t = exporter_ps2.Tampon()
    t.ajouter(bytes(160))
    actes = b""
    for k in range(ACTIVITES + RARES):
        n = f"act{k:02}" if k < ACTIVITES else f"rareact{k - ACTIVITES:02}"
        actes += (lieu(f"loc_{n}s") + lieu(f"loc_{n}e") if k < ACTIVITES else 2 * lieu(f"loc_{n}")) + vue("camera_" + n)
        for i in range(3):  # height, rotation, distance
            o = 66 + 60 * k + 12 * i
            actes += struct.pack("<2f", *(struct.unpack_from("<2f", d, o + 4) if d[o] else (-LIBRE, LIBRE)))
    a_actes = t.ajouter(actes)
    places = bytes(16) + vue("laycam_base") + struct.pack("<2i", 0, STYLES)
    for i, (premier, nombre) in enumerate([(0, TABLE)] * 3 + [(TABLE, MUR), (TABLE + MUR, SOL)]):
        places += (bytes(16) if i == 3 else lieu(f"loc_origin{i:02}")) + vue(f"laycam_obj{i:02}") + struct.pack("<2i", premier, nombre)
    a_places = t.ajouter(places)
    texte = lambda x: t.ajouter(interface.texte(x) + b"\0", 4)
    liste = lambda l: t.ajouter(struct.pack(f"<{len(l)}I", *l))
    a_styles = liste([texte(x) for x in noms.LISTE_STYLES])
    a_objets = liste([texte(x) for x in tous_les_noms()[STYLES:]])
    m = musiques()
    a_musiques = t.ajouter(b"".join(struct.pack("<Ii", a, n) for a, n in [(texte(x), n) for x, n in m]))
    a_ordre = liste(list(getattr(noms, "ORDRE_MUSIQUES", range(len(m)))))
    conditions = getattr(noms, "CONDITIONS", [(-1, 0)] * (STYLES + OBJETS))
    a_lots = t.ajouter(b"".join(struct.pack("<2b", v - 256 if v > 127 else v, -1 if k < 0 else k + 8 * bool(g)) for v, (k, g) in zip(vignettes(), conditions)), 4)
    a_rangs = liste(list(getattr(noms, "ORDRE_OBJETS", range(STYLES, STYLES + OBJETS))))
    t.aligner(64)
    entete = struct.pack("<4s7I", b"CHB1", len(t.d), a_actes, a_places, a_styles, a_objets, len(m), a_musiques)
    entete += struct.pack("<4f", *struct.unpack_from("<4f", d)) + vue("overcam") + d[16:18] + d[26:31] + d[31:66]
    entete += bytes(noms.PAS)                    # first of the two footstep sounds of each style
    entete += struct.pack("<3I2f", a_ordre, a_lots, a_rangs, *struct.unpack_from("<2f", d, 18))
    assert len(entete) <= 160, len(entete)
    t.d[:len(entete)] = entete
    open(sortie, "wb").write(t.d)
    print(f"{os.path.basename(sortie)}: {len(t.d)} bytes")


if __name__ == "__main__":
    print(*tous_les_noms(), sep=", ")
    print(musiques())
    for k in range(ACTIVITES + RARES):
        a, b, c = acte(k)
        print(k, *(os.path.basename(fichier(x)) for x in (a, *b, c)))
