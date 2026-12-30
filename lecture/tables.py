# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The rules, the rewards and the places of the pictures, read in the program of the image -> tables.dat (TablesFichier in ps2/src/formats.h).

Each value is in a table of the program, or made by one of its instructions; they are written in the order of the fields of the structure.
"""
import struct

import chemins  # noqa: must come first
import dsc
from programme import D, BASE, appels, entier, lire, mot, reel

CHANSONS, COSTUMES = 36, 53


def places(liste, registre, n):
    """Where the game puts each piece of a sheet: (x, y) by number of the piece, the first one met"""
    r = {}
    for _, entiers, f in liste:
        if f.get(12) is not None and f.get(13) is not None:
            r.setdefault(entiers.get(registre), (f[12], f[13]))
    return [r.get(k, (0, 0)) for k in range(n)]


def notes(ajouter):
    ajouter("3f", *map(reel, (0x8848F4C, 0x8848F58, 0x8848F64)))
    ajouter("4f", *map(reel, (0x8857E04, 0x8857E1C, 0x8857E34, 0x8857E4C)))
    ajouter("i", entier(0x8857968))
    un = lambda *a: reel(*a) if a else 1
    ajouter("3f", un(0x8859E9C, 0x8859EA8), un(), un(0x8859EB8, 0x8859EBC))
    ajouter("3f", un(0x8859E94, 0x8859ED8), un(0x8859EE0, 0x8859EE4), un(0x8859EEC, 0x8859EF0))
    ajouter("3f", un(0x8859E88, 0x8859F10), un(), un())
    ajouter("3f", un(), un(0x8859F3C, 0x8859F40), un())
    ajouter("3i", *dsc.trajectoire())
    ajouter("9i", *map(entier, (0x8865F1C, 0x8865FD0, 0x8866084, 0x8866134, 0x88661E4, 0x8866278, 0x886630C, 0x88663A0)), 0)
    ajouter("9i", *lire(0x8B27854, "9i"))
    ajouter("9i", *map(entier, (0x8865F68, 0x886601C, 0x88660CC, 0x886617C, 0x8866224, 0x88662B8, 0x886634C, 0x88663E0, 0x886647C)))
    ajouter("2i", entier(0x8864500), entier(0x886B3EC))
    ajouter("3fi", reel(0x886751C, 0x8867538), reel(0x88674AC, 0x88674C0), reel(0x88674B0), entier(0x88674A4))
    ajouter("5i", 50, 5, 100, 50, 5)                   # tens of the combo, Chance Time, combo shown: noted in the function that counts


def clip(ajouter):
    ajouter("34i", *dsc.parametres())
    ajouter("156f", *lire(0x8B24788, "156f"))
    # the scene of the results: camera, hands and face for each rank, 0 = failed
    code = 0x8867A70
    oeil, cible = appels(code, 0x88494C4), appels(code, 0x88494B4)
    trois = lambda appel: [appel[2][k] for k in (12, 13, 14)]
    passages = (0x8869800, 0x8869830), (0x886A640, 0x886A6C0), (0x886A590, 0x886A5C0), (0x886A4A0, 0x886A500), (0x886A370, 0x886A420)
    for rang, passage in enumerate(passages):
        mains, tete, bouche, regard = ([x for x in appels(code, cible) if passage[0] <= x[0] < passage[1]] for cible in (0x885D6F0, 0x885DA14, 0x885D4A4, 0x885D7AC))
        ajouter("6f", *trois(oeil[rang or 5]), *trois(cible[rang or 6]))
        ajouter("2i", *(next(r[6] for _, r, _ in mains if r[5] == cote) for cote in (0, 1)))
        ajouter("3i", *(x[0][1][5] if x else -1 for x in (tete, bouche, regard)))
        ajouter("3f", bouche[0][2][12] if bouche else 0, *(regard[0][2][k] if regard else 0 for k in (12, 13)))
    ajouter("6f", *trois(oeil[0]), *trois(cible[0]))
    ajouter("2f", cible[5][2][13], reel(0x886A3E8))
    ajouter("5f", *(reel(*a) for a in ((0x886998C, 0x8869990), (0x88681E4, 0x88681F0), (0x8868204,), (0x88681CC, 0x8868214), (0x88681C0, 0x8868228))))
    ajouter("f", .2)                                    # height of the shadow at the start
    # for these costumes, the shape 4 of the hands becomes the 1 (a series of comparisons)
    sans = sum(1 << (mot(a) & 0xFFFF) for a in range(0x88567A4, 0x8856848, 4) if mot(a) >> 16 == 0x2403)
    ajouter("2i2I", entier(0x8856790), entier(0x8856848), sans & 0xFFFFFFFF, sans >> 32)


def ecrans(ajouter):
    # during a song
    ajouter("8f", *map(reel, (0x88A9548, 0x88A96CC, 0x88A93F8, 0x88A9430, 0x88A95E8, 0x88A976C, 0x88A9524, 0x88A96A4)))
    ajouter("4f", *map(entier, (0x886C188, 0x886C18C, 0x886C3B0, 0x886C3B4)))
    ajouter("5f", *map(reel, (0x88A93EC, 0x88A9E30, 0x88A9E3C, 0x88A91AC, 0x88A91B0)))
    ajouter("6f", *map(reel, (0x88A8DAC, 0x88A8DE4, 0x88A8FE8, 0x88A7048, 0x88A8FE8, 0x88A90B8)))
    ajouter("4f", *map(reel, (0x88A8CE4, 0x88A8D10, 0x88A8D4C, 0x88A8D78)))
    ajouter("2f", 240, 112)                             # lyrics under a clip, pause window: noted
    # the list
    for k in (0, 1, 19, 24, 25, 26, 27):
        ajouter("2f", *lire(0x8B1F5F8 + 24 * k + 12, "2f"))
    ajouter("f", reel(0x8AF35E4))
    for k in range(10):
        ajouter("2f", *lire(0x8B1F584 + 12 * k, "2f"))
    # title screen, demonstration, loading
    p = places(appels(0x88A55A4, 0x8847598), 8, 9)
    ajouter("6f", *p[8], *p[6], *places(appels(0x8862E70, 0x8847598), 8, 1)[0])
    ajouter("10f10if", *lire(0x8B71820, "10f"), *lire(0x8B71848, "10i"), reel(0x8ACEFD0))
    # choice of a song: the panel, and the buttons of the levels
    p = {(l[2], l[3]): l[4:6] for l in (lire(0x8B651EC + 28 * k, "4i3f") for k in range(20, -1, -1))}
    ajouter("20f", *sum((p.get((0, k), (0, 0)) for k in range(9)), ()), *p[1, 0])
    ajouter("6f", *lire(0x8B70BC4 + 24, "3i"), *lire(0x8B70BE8 + 24, "3i"))
    ajouter("3f", reel(0x8ABE8F8), entier(0x8ABEC24), mot(0x8ABF1D4) & 0xFFFF)
    # start sheet
    ajouter("52f", *sum(places([x for x in appels(0x88A6CA0, 0x88457D0) if 0x88A77AC <= x[0] < 0x88A7C28], 6, 26), ()))
    ajouter("4f", *map(reel, (0x88A7A84, 0x88A7A98, 0x88A7B18, 0x88A7B30)))
    ajouter("4f", reel(0x88A7B90, 0x88A7B94), reel(0x88A7B98), reel(0x88A7BF4, 0x88A7BF8), reel(0x88A7BFC))
    ajouter("2f", reel(0x88A7A74), reel(0x88A7B14))
    # results
    p = {a: (f.get(12), f.get(13)) for a, _, f in appels(0x88AAB54, 0x8847598)}
    ajouter("12f", *sum((p[a] for a in (0x88AAC04, 0x88AAC40, 0x88AACC4, 0x88AAE38, 0x88AAE80, 0x88AAF38)), ()))
    ajouter("6f", *map(reel, (0x88AB300, 0x88AB30C, 0x88AB2B4, 0x88AB304, 0x88AB290, 0x88AB2D4)))
    ajouter("6f", reel(0x88AB070), reel(0x88AB05C), reel(0x88AB068), reel(0x88AB904, 0x88AB908), reel(0x88AB90C), reel(0x88AB8EC))
    ajouter("6f", entier(0x88ABC90), entier(0x88ABC90 + 4), *lire(0x8B31614, "4i"))


def suites():
    """[(song, how many times it must be cleared on NORMAL, song that it opens)]"""
    r = []
    for s in range(32):
        p = lire(0x8B124E8 + 4 * s, "I")[0]                 # where the game deals with this song
        if mot(p) >> 16 == 0x1000:                          # the number is stored during the jump
            p += 4
        if s not in (16, 17) and entier(p) < CHANSONS:
            r.append((s, 0, entier(p)))
    return r + [(16, 0, entier(0x886C5F8)), (16, entier(0x886C5F0), entier(0x886C600)), (16, entier(0x886C5D4), entier(0x886C5E4)),
                (17, entier(0x886C658), entier(0x886C668)), (17, entier(0x886C63C), entier(0x886C64C))]


def recompenses(ajouter):
    s = suites()
    ajouter("121i", len(s), *sum(s, ()), *[0] * (120 - 3 * len(s)))
    for c in range(2 * COSTUMES):
        v = lire(0x8B26024 + 32 * c, "8i")
        ajouter("5i", v[0], v[1], v[3], *((32, 5) if v[0] == -3 else (v[5], v[7])))     # these two: noted
    ajouter("36i", *lire(0x8B25D80, "36i"))
    ajouter("8i", *(entier(a) - 122 for a in (0x886D2C4, 0x886D47C, 0x886D634, 0x886D8EC, 0x886DAA4, 0x886DCDC, 0x886DDAC, 0x886DE7C)))
    ajouter("2i", entier(0x886DEF8), entier(0x886DF3C))
    a = 0x8B2FD98                                           # five lists in a row; the code knows the last rank of each
    for fin in (0x886C86C, 0x886C8EC, 0x886C968, 0x886CB44, 0x886CC24):
        n = entier(fin) + 1
        ajouter("29i", n, *lire(a, f"{n}i"), *[0] * (28 - n))
        a += 4 * n
    ajouter("7i", *map(entier, (0x886C8D4, 0x886C8CC, 0x886C84C, 0x886CB24, 0x8861F90, 0x8861FCC, 0x8861F94)))
    for x in ((0x8867654, 0x886765C, 0x8867684), (0x8867648, 0x8867650, 0x88676B4), (0x886763C, 0x8867644, 0x88676E4),
              (0x8867630, 0x8867638, 0x8867714), (0x8867624, 0x886762C, 0x8867744)):
        ajouter("3i", *map(entier, x))
    ajouter("6i", *lire(0x8B315C4, "6i"))
    ajouter("36s176s200s", *(D[a - BASE:][:n] for a, n in ((0x8B24BF0, 36), (0x8B24A58, 175), (0x8B24C6C, 198))))


def rythme(ajouter):
    # noted in the functions that count these durations; the others are read there
    ajouter("5fi", .75, .75, 2, 1, 2, 100)
    ajouter("4f", reel(0x8867C2C), reel(0x8867C90), .5, .7)
    ajouter("4f", reel(0x8B0B298), reel(0x8B0B2D8), 1, 1)
    ajouter("2f", 1, 1)                                 # bands of a Chance Time, camera of a failure: noted


def fichier(sortie):
    d = bytearray(8)

    def ajouter(forme, *v):
        d.extend(struct.pack("<" + forme, *v))

    for partie in (notes, clip, ecrans, recompenses, rythme):
        partie(ajouter)
    struct.pack_into("<4sI", d, 0, b"TAB1", len(d))
    with open(sortie, "wb") as f:
        f.write(d)
