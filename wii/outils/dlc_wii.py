# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The levels of the PSP's editor chosen by the person ("Custom DLC", read by outils/dlc.py), as creations of the Wii game.

  python -X utf8 wii/outils/dlc_wii.py folder [number...]      those of the working folder (chemins.DLC) -> folder, where the level editor already is (edition.py)

  u_cNN.bin  the level number NN - 7, a creation (CRE1, wii/jeu/creation.h). The first eight places are for the sheets of carte.py
  u_mNN.adx  the music of the level number NN + 1: ADX blocks, its start and its end already cut
  dlc.bin    what the menus need to know about all of them (wii/jeu/dlc.h)
  dlc.tex    their titles and their names of edition, in the letters of the game          dlcv.tex  the picture beside them in the list
Without a level none of these files is there, and nothing else on the disc depends on them.

What each thing becomes was seen on the screen of the real game: extend can convert a level of the first game itself. The same motions, stages, faces, mouths, button
sounds, notes and cameras under other numbers, the still pictures of the first game all black, and the outfits of the other singers their usual modules.
"""
import array
import math
import os
import re
import struct
import subprocess
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [p for p in (ICI, os.path.join(os.path.dirname(os.path.dirname(ICI)), "outils")) if p not in sys.path]
import chemins
import dlc
import musique
import noms_edition

PREMIER = 8                             # place of the first one among the creations of the disc (DLC_PREMIER, wii/jeu/dlc.h)
RESTE = 5                               # seconds of music kept after the end: the picture has time to go dark
EXTRAIT, LONG = 45, 40                  # the passage heard from the list starts there, and lasts so long
TIC = 6                                 # in a step, half a beat (wii/jeu/creation.h: 12 in a beat)
NIVEAU, MEMES, PREMIERE, BRUIT = 8, 2, 1, 4       # Creation.libre: made by the first game; everybody has the same size, as there; its first bar holds its beginning; 0 is a silent button
TRAJET = 1                              # Element.libre of a camera: it moves as in the first game, and its last two numbers are its tilt at both ends (tenths of a degree)
T_TEMPO, T_NOTE, T_CAMERA, T_DECOR, T_DANSE, T_VISAGE, T_BOUCHE, T_VISIBLE, T_MARQUE = 0, 2, 3, 4, 8, 10, 11, 14, 25
NOIR = 160                              # « Background (black) »
TENUES = {1: "07_001", 2: "06_002", 40: "01_000", 41: "02_000", 42: "03_000", 43: "08_000", 44: "05_001", 45: "04_000", 46: "00_040", 47: "00_041",
          48: "01_001", 49: "02_001", 50: "03_001", 51: "05_002", 52: "04_001", 53: ""}             # the others are modules of Miku with the same number; 53: the one of the player


def visage(n): return 19 if n == 13 else n                      # 13 is the plain face; extend has a side glance there
def bouche(n): return 8 if n == 6 else n                        # 6 is a closed mouth
def bruit(n): return n and noms_edition.O_B[n - 1] + 1
def decor(n): return noms_edition.O_F[n] if 0 <= n < 32 else NOIR         # our numbers follow the names of the files, those of the first game its lists
FICHIERS = sorted(f"mca00_{x}_body.igb" for x in noms_edition.D1)         # e_d000.dan to e_d071.dan (edition.liste)
def danse(n): return FICHIERS.index(f"mca00_{noms_edition.D1[n - 1]}_body.igb") if n > 0 else -1      # 0: standing still


def duree_danse(S, n):
    """Seconds of a turn of this motion of the first game (0: standing still)"""
    with open(f"{S}/e_d{danse(n):03d}.dan" if n > 0 else S + "/e_fin.dan", "rb") as f:
        return max(1, struct.unpack(">4I", f.read(16))[3] - 1) / 30


def vue(oeil, cible, haut):
    """Two points and an up vector -> what a camera of the editor holds: aimed point, turn, height, distance; and its tilt"""
    d = [a - b for a, b in zip(oeil, cible)]
    n = math.sqrt(sum(x * x for x in d))
    if n < 1e-6:
        d, n = [0, 0, 1], 0
    else:
        d = [x / n for x in d]
    plat = math.hypot(d[0], d[2])
    tour = math.atan2(d[0], d[2]) if plat > 1e-6 else math.atan2(-haut[0] * d[1], -haut[2] * d[1])       # straight down or up: the up vector says where it is turned
    droite = [math.cos(tour), 0, -math.sin(tour)]
    dessus = [d[1] * droite[2] - d[2] * droite[1], d[2] * droite[0] - d[0] * droite[2], d[0] * droite[1] - d[1] * droite[0]]
    a, b = (sum(x * y for x, y in zip(haut, v)) for v in (droite, dessus))
    penche = math.degrees(math.atan2(a, b)) if math.hypot(a, b) > 1e-6 else 0
    bon = lambda x: max(-32767, min(32767, round(x)))
    return [*(bon(c * 100) for c in cible), bon(math.degrees(tour) * 10), bon(math.degrees(math.atan2(d[1], plat)) * 10), bon(n * 100)], bon(penche * 10)


def tourner(a, b, u):
    """a turned towards b, as in the game (tourner, wii/jeu/creation.c)"""
    a, b = ([x / (math.hypot(*v) or 1) for x in v] for v in (a, b))
    c = max(-1, min(1, sum(x * y for x, y in zip(a, b))))
    if c > 1 - 3e-6:
        return a
    k = abs(a[0]) >= 1 - 3e-6
    cote = [x - y * c for x, y in zip(b, a)] if c > 3e-6 - 1 else [(i == k) - a[i] * a[k] for i in range(3)]
    n, dc = math.hypot(*cote), math.sqrt((1 + c) / 2)
    s, q = u * math.sqrt((1 - c) / 2), 1 - u + u * dc
    return [(x * (q * q - s * s) + y / n * 2 * s * q) / (q * q + s * s) for x, y in zip(a, cote)]


def morceaux(p, n):
    """A camera that moves for n steps, p: eye, aimed point and up vector at both ends -> [(first step, how many, the same six for this part)]. It is whole when its up
    vectors are square to the view. Those of a few ready-made cameras of the first game are not, and lean the picture in the middle of the move: two steps at a time then"""
    def biais(oeil, cible, haut):
        d = [a - b for a, b in zip(oeil, cible)]
        return abs(sum(a * b for a, b in zip(d, haut))) / (math.hypot(*d) * math.hypot(*haut) or 1)
    if n < 3 or max(biais(*p[:3]), biais(*p[3:])) < .01:
        return [(0, n, p)]

    def ici(k):
        if k in (0, n):
            return p[3:] if k else p[:3]
        a, b = ([x - y for x, y in zip(p[i], p[i + 1])] for i in (0, 3))
        u, c, d, h = k / n, [x + (y - x) * k / n for x, y in zip(p[1], p[4])], tourner(a, b, k / n), tourner(p[2], p[5], k / n)
        loin = math.hypot(*a) + (math.hypot(*b) - math.hypot(*a)) * u
        return [[x + y * loin for x, y in zip(c, d)], c, h]
    return [(k, min(2, n - k), [*ici(k), *ici(min(k + 2, n))]) for k in range(0, n, 2)]


def elements(l, S):
    """-> [(tic, track, tics that it lasts, extra, values)], stages, motions"""
    fin = l["mesures"][l["fin"]][0]
    E, decors, danses = {}, [], []

    def poser(pas, piste, *v, dure=0, plus=0):
        assert len(v) <= 14 and all(-32768 <= x < 32768 for x in v), (pas, piste, v)
        E[pas * TIC, piste] = dure * TIC, plus, [*v, *[0] * (14 - len(v))]

    # the tempo and the time signature, at the start of the bars where one of them changes
    for m in sorted({m for m, _ in l["tempos"] + l["signatures"] if m < l["fin"]}):
        poser(l["mesures"][m][0], T_TEMPO, dlc.valeur(l["tempos"], m) * 10, dlc.PAS[dlc.valeur(l["signatures"], m)] // 2)
    for m, c in enumerate(l["couleurs"][:l["fin"]]):
        if 0 < c < 4:
            poser(l["mesures"][m][0], T_MARQUE, c)

    avant = None
    for c in l["listes"][dlc.DECOR]:                            # the same stage again goes on
        d = decor(l["decors"][c[5] - 1])
        if c[1] < fin and d != avant:
            avant = d
            d in decors or decors.append(d)
            poser(c[1], T_DECOR, d)
    vue_, montree = None, 0                                     # hidden until the first order
    for c in ((0, 0, 0, 0), *l["listes"][dlc.AFFICHAGE]):
        if c[1] < fin and (c[3] != montree or not c[1]):
            montree = c[3]
            poser(c[1], T_VISIBLE, c[3])

    quand = dlc.instants(l)
    la, t0, vitesse, ou = None, 0.0, 0, 0.0                     # the motion of now, since when, how fast, where it was then (seconds of the motion)
    for c in l["listes"][dlc.DANSE]:
        if c[1] >= fin:
            continue
        d, v, t = max(0, l["danses"][c[3]]), round(c[4] / 10), quand(c[1])
        if d == la:                                             # the same one again: only its speed changes
            if v == vitesse:
                continue
            ou = (ou + (t - t0) * vitesse / 100) % duree_danse(S, d)
        else:
            ou = 0.0
        la, t0, vitesse = d, t, v
        d and (danse(d) in danses or danses.append(danse(d)))
        poser(c[1], T_DANSE, danse(d), min(v, 32767), round(ou * 100), 0, c[7] + 1, c[10] + 1)        # the hands stand in the level, for each motion

    cameras = [c for c in l["listes"][dlc.CAMERA] if c[1] < fin]
    for c, suivante in zip(cameras, [c[1] for c in cameras[1:]] + [fin]):
        for k, n, p in morceaux([[x / 1000 for x in c[i:i + 3]] for i in range(4, 22, 3)], c[3]):
            if c[1] + k < suivante:
                a, pa = vue(*p[:3])
                b, pb = vue(*p[3:]) if n else (a, pa)           # no length: a cut to its start
                poser(c[1] + k, T_CAMERA, *a, *b, pa, pb, dure=min(n, 65535 // TIC - c[1] - k), plus=TRAJET)
    for c in l["listes"][dlc.VISAGE]:
        if c[1] < fin:
            poser(c[1], T_VISAGE, visage(c[3]))
            poser(c[1], T_BOUCHE, bouche(c[4]))
    for c in l["notes"]:
        x, y = round(c[4] / 1000), round(c[5] / 1000)
        poser(c[1], T_NOTE, c[3], x or 1, y, round(c[6] / 100) % 3600)         # x = 0 would leave its place to the game
    return [(t, p, d, o, v) for (t, p), (d, o, v) in sorted(E.items())], decors, danses


def ascii_de(t, n):
    """In the letters that the console writes by itself; "" if it could not: then the menus take the picture. ` { } ~ are small signs there"""
    return t if len(t) < n and re.fullmatch(r"[ -_a-z|]*", t) else ""


def creation(k, S):
    """-> u_cNN.bin of the level number k + 1"""
    l = choisis()[k]
    E, decors, danses = elements(l, S)
    assert len(E) <= 3200 and len(decors) <= 20 and len(danses) <= 30, (len(E), decors, danses)
    tenue = TENUES.get(l["module"], f"00_{l['module']:03d}")
    champ = lambda t, n: t.encode("ascii").ljust(n, b"\0")
    r = struct.pack(">I", 1) + champ(ascii_de(l["titre"], 32), 32) + champ(ascii_de(l["artiste"], 24), 24) + champ(tenue, 8) + bytes(8)
    r += bytes([0, 5, bruit(l["bruit"]), len(danses), 0, len(decors), 0, NIVEAU | MEMES | PREMIERE | BRUIT])           # its music: wii/jeu/creation.c finds it with the digest
    r += struct.pack(">hHI", 0, l["mesures"][l["fin"]][0] * TIC, 0) + bytes(8)
    r += bytes(danses).ljust(32, b"\0") + bytes(32) + bytes(decors).ljust(32, b"\0") + struct.pack(">28xI", l["empreinte"])
    r += struct.pack(">I", len(E)) + b"".join(struct.pack(">HHBB14h", t, d, p, o, *v) for t, p, d, o, v in E)
    h = 2166136261
    for x in r:
        h = (h ^ x) * 16777619 & 0xFFFFFFFF
    with open(f"{S}/u_c{PREMIER + k:02d}.bin", "wb") as f:
        f.write(b"CRE1" + struct.pack(">I", h) + r)


def son(k, S, cote=None):
    """Its music, cut as the one of the PS2 (musique.morceau) -> u_mNN.adx. cote: 0 or 1, one side alone -> its blocks"""
    l, cadence = choisis()[k], 44100
    duree = l["duree"] + RESTE
    brut = subprocess.run([chemins.FFMPEG, "-v", "error", "-i", l["musique"], "-t", f"{max(.1, l['decalage'] + duree):.3f}", "-af", "volume=0dB", "-ac", "2", "-ar", str(cadence), "-f", "s16le", "-"],
                          capture_output=True, check=True, stdin=subprocess.DEVNULL, **chemins.SANS_FENETRE).stdout
    x, n, d = array.array("h"), -(-round(duree * cadence) // 32) * 32, round(l["decalage"] * cadence)
    x.frombytes(brut[:len(brut) & ~3])
    x = x[2 * d:] if d >= 0 else array.array("h", bytes(-4 * d)) + x
    x = x[:2 * n] + array.array("h", bytes(2 * max(0, 2 * n - len(x))))
    c = musique.coefficients(cadence)
    if cote is not None:
        return musique.encoder(x[cote::2], *c)
    reunir(k, S, *(musique.encoder(x[i::2], *c) for i in (0, 1)))


def reunir(k, S, g, d):
    with open(f"{S}/u_m{k:02d}.adx", "wb") as f:
        for i in range(0, len(g), 18):
            f.write(g[i:i + 18] + d[i:i + 18])


def extrait(l):
    """The passage heard from the list: from second 45, or from its beginning if it is short, and never in a silence"""
    fin = min(l["duree"] + RESTE, dlc.secondes(l["musique"]) - l["decalage"])
    a = max(EXTRAIT if fin > 2 * EXTRAIT else 0, -l["decalage"], 0)
    return a, max(a + 1, min(a + LONG, fin))


def textes(S):
    """dlc.tex -> {text: (x, y, width)}"""
    import habillage
    import titres
    from PIL import Image
    f = titres.lettres()

    def lisible(c):                                             # what the font of the game does not have becomes « ? »
        try:
            f(c)
            return c
        except (KeyError, UnicodeEncodeError):
            return "?"
    L = choisis()
    T = {t: titres.ligne("".join(map(lisible, t)), f) for l in L for t in (l["titre"], dlc.court(l["titre"]), l["artiste"]) if t}
    r, bouts, large = {}, [], 1024
    for t in sorted(T, key=lambda t: (-T[t].width, t)):         # the widest first: a line takes as many as it can
        q = next((q for q in bouts if q[0] + T[t].width + 2 <= large), None)
        if q is None:
            bouts.append(q := [0, 14 * len(bouts) + 1])
        r[t] = q[0] + 1, q[1], T[t].width
        q[0] += T[t].width + 2
    im = Image.new("RGBA", (large, max(4, 14 * len(bouts) + 5 & ~3)), (255, 255, 255, 0))
    for t, (x, y, _) in r.items():
        im.paste(T[t], (x, y))
    habillage.tex(im, S + "/dlc.tex", 2)
    fond = Image.open(habillage.E + "pv_start_edit.png").convert("RGB").crop((0, 16, 480, 256))         # the sheet of the editor; the game writes the title on it
    habillage.tex(fond.resize((128, 64), Image.LANCZOS), S + "/dlcv.tex", 1)
    return r


def index(S):
    """dlc.bin, once the musics are there (DlcFiche, wii/jeu/dlc.h)"""
    T, r = textes(S), b""
    for k, l in enumerate(choisis()):
        a, b = extrait(l)
        blocs = os.path.getsize(f"{S}/u_m{k:02d}.adx") // 36
        for t in l["titre"], dlc.court(l["titre"]), l["artiste"]:
            r += struct.pack(">3H", *T.get(t, (0, 0, 0)))
        bpm = l["tempos"][0][1]
        r += struct.pack(">HI2f", len(l["notes"]), l["empreinte"], a, b)
        r += struct.pack(">32sHhI16s", ascii_de(l["titre"], 32).encode("ascii"), bpm * 10, 0, round(blocs * 32 / 44.1), f"u_m{k:02d}.adx".encode())
    with open(S + "/dlc.bin", "wb") as f:
        f.write((d := struct.pack(">4sI8x", b"DLW1", len(choisis())) + r) + bytes(-len(d) % 32))


def choisis():
    """The levels of the working folder, as dlc.py says them, with the colours of their bars in the editor"""
    r = dlc.choisis()
    for l in r:
        if "couleurs" not in l:
            with open(l["fichier"], "rb") as f:
                l["couleurs"] = f.read()[0x8B2C:0x8B2C + 200]
    return r


if __name__ == "__main__":
    import concurrent.futures as cf
    S = sys.argv[1]
    K = [int(x) - 1 for x in sys.argv[2:]] or range(len(choisis()))
    with cf.ProcessPoolExecutor(int(os.environ.get("PROCESSUS", 6))) as ex:
        F = {k: [ex.submit(son, k, S, c) for c in (0, 1)] for k in K if not os.environ.get("SANS_SON")}
        for k in K:
            creation(k, S)
        for k, f in F.items():
            reunir(k, S, *(x.result() for x in f))
    index(S)
    print(len(choisis()), "levels ->", S)
