# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The menus, read in the program of the image -> accueil.dat (AccueilFichier in ps2/src/formats.h): texts, places, excerpts of the list, conditions
of the costumes, camera of the home screen."""
import struct

import chemins  # noqa: must come first
import chambre
import igb
import interface
import mat
from programme import chaine, lire

table = lambda a, n: [chaine(x) for x in lire(a, f"{n}I")]
suite = lambda *a: [chaine(x) for x in a]

# In the order of the T_... of ps2/src/habillage.h
TEXTES = [
    ("ACCUEIL", lambda: table(0x8B705E0, 8)), ("AIDE", lambda: table(0x8B70290, 32)), ("MENU", lambda: ["Menu"]),
    ("QUESTION", lambda: table(0x8B70458, 1) + table(0x8B70464, 1) + table(0x8B70488, 1) + table(0x8B70494, 3)),
    ("OPTIONS", lambda: suite(0x8B70654, 0x8B70658)), ("OPTIONS_AIDE", lambda: table(0x8B706A8, 2) + table(0x8B706B8, 2)),
    ("BPM", lambda: suite(0x8B70C74)), ("NIVEAUX", lambda: table(0x8B25C54, 3)), ("SCORE", lambda: suite(0x8B70C94)),
    ("ENJOY", lambda: suite(0x8B70CE8)), ("JOUER", lambda: table(0x8B70D38, 2)), ("CONDITION", lambda: suite(0x8B70DD4, 0x8B70DE8, 0x8B70DC4)),
    ("DECIDE", lambda: suite(0x8B70E50)), ("FERME", lambda: suite(0x8B722A8)),
    ("AMENAGER", lambda: suite(0x8B710DC)), ("LOT", lambda: suite(0x8B710EC, 0x8B71100, 0x8B71114, 0x8B71128)),
    ("PLACES", lambda: [interface.signes(x) for x in table(0x8B70EF4, 6)]),
    ("MUSIQUE", lambda: suite(0x8B71244, 0x8B722B4)), ("RIEN", lambda: suite(0x8B722A0)),
    ("PAUSE", lambda: suite(0x8B276E0, 0x8B276E8, 0x8B276F0, 0x8B27680)),
    ("GAINS", lambda: suite(0x8B27754, 0x8B27734, 0x8B27778, 0x8B27798, 0x8B277B4)), ("RESULTATS", lambda: table(0x8B31634, 2)),
    ("PAGE", lambda: suite(0x8B72460)), ("GENERIQUE", lambda: suite(0x8B73750)), ("RETOUR", lambda: suite(0x8B737DC)),
    ("MODES", lambda: table(0x8B56B10, 5)), ("MODES_AIDE", lambda: table(0x8B57CC0, 6)),
    ("EDITEUR", lambda: suite(0x8B59E3C, 0x8B59E64, 0x8B59E8C, 0x8B59EB4, 0x8B59EDC, 0x8B59F04)),
    ("QUITTER", lambda: suite(0x8B59F30, 0x8B59F58)), ("CHOISIR", lambda: suite(0x8B59F6C, 0x8B56C1C)),
    ("GALERIE", lambda: table(0x8B72900, 198)), ("AUTEURS", lambda: table(0x8B732F4, 198)), ("GREAT", lambda: table(0x8B26DA0, 1)),
    ("ATTENTION", lambda: suite(0x8B704B8)), ("CROCHETS", lambda: suite(0x8B2FD90)),
    # the least width of each reward window, in letters: the constants that the program compares, in the order of GAINS
    ("LARGEURS", lambda: [str(int(struct.unpack("<f", bytes(2) + lire(a, "2s")[0])[0])) for a in (0x8868634, 0x88683B8, 0x88688B0, 0x8868B2C, 0x8869094)])]


def places():
    """In the order of the P_... of ps2/src/habillage.h: read in the tables, or measured on the screen of the game when it computes them"""
    p = {(l[2], l[3]): l[4:6] for l in (lire(0x8B651EC + 28 * k, "4i3f") for k in range(20, -1, -1))}
    return [(63, 0), (0, 0), (0, 8), (0, 0),            # the banner
            p.get((0, 9), (288, 45)), (306, 116),       # the help: its frame, its text
            (320, 26), (327, 33),                       # ACHIEVEMENT, and the number
            (2, 70), (2, 220), (5, 73), (5, 223),       # arrows, ends of the list
            (2, 3), (329, 41), (344, 59),               # icon of a line; frame and picture of a costume
            (337, 208), (331, 206), (375, 214),         # the big button, its glow, its text
            (115, 169),                                 # arrows of a setting
            (142, 213), (165, 236)]                     # title screen


def camera():
    """eye, target, angle, nearest, farthest: those of the file of the home screen"""
    g = igb.ouvrir(chambre.fichier(0x54))
    m = {}

    def visite(o, monde):
        if not isinstance(o, igb.Objet):
            return
        if o.est("igTransform"):
            monde = mat.mul(o[8], monde)
            m[o[2]] = monde
        if o.est("igGroup"):
            for x in g.liste(g.ref(o[7])):
                visite(x, monde)

    for info in g.objets("igSceneInfo"):
        visite(g.ref(info[5]), [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1])
    c = next(o for o in g.objets("igCamera") if "camera_base_00" in (o[2] or ""))
    return [*m["camera_base_00"][12:15], *m["camera_base_00_aim"][12:15], *struct.unpack("<3f", struct.pack("<3f", c[8], c[9], c[10]))]


def textes():
    return [x for _, f in TEXTES for x in f()]      # with their spaces: they count in the centering


def tous():
    """For the font"""
    return [x.replace("\u3000", "  ") for x in textes() + conditions()]


def conditions():
    r = []
    for c in range(106):
        v = lire(0x8B26024 + 32 * c, "8i")
        r += [chaine(v[2] & 0xFFFFFFFF), chaine(v[4] & 0xFFFFFFFF)] if v[0] != -99 else ["", ""]
    return r


def fichier(sortie):
    from exporter_ps2 import Tampon
    t, noms = Tampon(), {}
    ecrire = lambda s: noms.setdefault(s, 0) or noms.__setitem__(s, t.ajouter(interface.texte_exact(s) + b"\0")) or noms[s]
    lieux, tx, cond = places(), textes(), conditions()
    n = 4 * (4 + 2 * len(lieux) + 9 + 72) + 4 * (240 + 36 + 53 + len(cond) + len(tx))
    t.ajouter(bytes(n))
    corps = struct.pack("<4s3I", b"ACC1", 0, len(lieux), len(tx)) + struct.pack(f"<{2 * len(lieux)}f", *sum(map(tuple, lieux), ()))
    corps += struct.pack("<9f", *camera()) + b"".join(struct.pack("<2f", *x) for x in zip(lire(0x8B25C60, "36f"), lire(0x8B25CF0, "36f")))
    corps += struct.pack("<240i", *lire(0x8B72480, "240i")) + struct.pack("<89i", *lire(0x8B25D80, "36i"), *lire(0x8B2727C, "53i"))
    corps += struct.pack(f"<{len(cond) + len(tx)}I", *map(ecrire, cond + tx))
    assert len(corps) == n
    t.aligner(64)
    t.d[:n] = corps
    struct.pack_into("<I", t.d, 4, len(t.d))
    open(sortie, "wb").write(t.d)
