# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""What the port adds to the original game, entirely drawn and computed here:
slide notes, ring of the held notes, link between the notes of a chord, and their sound effects.

  python -I -X utf8 ajouts.py image.png [editeur]     preview of the sheet (the notes, or the editor)
"""
import math
import os
import random
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import exporter_ps2
import interface
import musique
import png

FINESSE = 4      # points computed per pixel, in each direction
CADENCE = 32000
CHEVRON = [(6, 32), (32, 7), (56, 7), (30, 32), (56, 57), (32, 57)]


def polygone(x, y, p):
    """Distance to the outline, negative inside"""
    loin, tour = 1e9, 0
    for (ax, ay), (bx, by) in zip(p, p[1:] + p[:1]):
        long = math.dist((ax, ay), (bx, by))
        ux, uy = (bx - ax) / long, (by - ay) / long
        cote = min(long, max(0, (x - ax) * ux + (y - ay) * uy))          # where the closest point is on this side
        loin = min(loin, math.dist((x, y), (ax + ux * cote, ay + uy * cote)))
        tour += math.remainder(math.atan2(by - y, bx - x) - math.atan2(ay - y, ax - x), math.tau)    # the angle this side subtends
    return -loin if abs(tour) > math.pi else loin                        # inside, these angles add up to a full turn


def melange(a, b, t):
    t = max(0, min(1, t))
    return tuple(p + (q - p) * t for p, q in zip(a, b))


def vol(x, y):      # the slide note in flight, pointing left
    d = polygone(x, y, CHEVRON) - 2.5
    if d > 2.5:
        return 0, 0, 0, 0
    if d > -1.2:
        return 58, 34, 6, 1
    c = melange((255, 250, 205), (255, 172, 22), (x + 1.6 * y - 34) / 78)
    return *melange(c, (255, 255, 255), .75 if -4.2 < d < -2.4 and x + y < 62 else 0), 1


def cible(x, y):    # its target
    d = polygone(x, y, CHEVRON) - 2.5
    if d > 1.6:
        return 0, 0, 0, max(0, .5 - (d - 1.6) * .25)
    return (222, 221, 228, 1) if d > -2 else (28, 25, 50, .93)


def aiguille(x, y):  # turns around (8, 48)
    d = min(polygone(x, y, [(8, 3), (13, 17), (9.5, 17), (10.5, 52), (5.5, 52), (6.5, 17), (3, 17)]) - .6, abs(math.hypot(x - 8, y - 48) - 4.4) - 1.9)
    return (238, 238, 242, 1) if d < 0 else (24, 21, 44, .95) if d < 1.7 else (0, 0, 0, 0)


def rayon(x, y):    # streak of light, stretched into a link or bent into a ring
    return 255, 255, 255, min(1, math.exp(-((y - 8) / 1.9) ** 2) + .4 * math.exp(-((y - 8) / 3.6) ** 2)) * min(1, (8 - abs(y - 8)) / 2)


def perle(x, y):
    r = math.hypot(x - 16, y - 16)
    return 255, 255, 255, min(1, max(0, 1 - r / 16) ** 2 * .8 + max(0, min(1, 5.5 - r)))


MORCEAUX = [(vol, 0, 0, 64, 64), (cible, 64, 0, 64, 64), (aiguille, 0, 64, 16, 64), (rayon, 24, 68, 32, 16), (perle, 64, 64, 32, 32)]
L, H = 128, 128


# ---- level editor ----
def signe(n):
    """Small button of the editor, 24 x 24: triangle, circle, cross, square, slide notes"""
    haut, bas = [((150, 255, 215), (18, 176, 128)), ((255, 150, 165), (226, 34, 72)), ((165, 225, 255), (40, 128, 226)), ((255, 190, 245), (214, 74, 186)),
                 ((255, 240, 160), (240, 146, 10)), ((255, 240, 160), (240, 146, 10))][n]

    def f(x, y):
        x, y = x - 12, y - 12
        if n == 0:
            d = abs(polygone(x, y + .5, [(0, -8), (7.8, 5.6), (-7.8, 5.6)]) + .4) - 1.7
        elif n == 1:
            d = abs(math.hypot(x, y) - 7) - 1.7
        elif n == 2:
            u, v = (x + y) / math.sqrt(2), (x - y) / math.sqrt(2)
            d = min(math.hypot(max(abs(u) - 8, 0), v), math.hypot(max(abs(v) - 8, 0), u)) - 1.8
        elif n == 3:
            d = abs(max(abs(x), abs(y)) - 6.4) - 1.7
        else:
            d = polygone(x if n == 4 else -x, y, [(-8, 0), (1, -7), (7, -7), (-1.4, 0), (7, 7), (1, 7)]) - .6
        if d > 1.7:
            return 0, 0, 0, 0
        return (14, 14, 30, .95) if d > 0 else (*melange(haut, bas, (y + 8) / 16), 1)
    return f


def barre(x, y):    # hold duration: gets tinted and stretched in width
    d = abs(y - 6)
    return (255, 255, 255, 1) if d < 1.6 else (190, 190, 190, .85) if d < 4 else (20, 20, 40, .8) if d < 5.4 else (0, 0, 0, 0)


def marque(x, y):   # playhead, pointing down
    d = polygone(x, y, [(2.5, 2), (13.5, 2), (13.5, 6.5), (8, 12.5), (2.5, 6.5)]) - 1
    return (120, 255, 246, 1) if d < 0 else (4, 40, 52, .9) if d < 1.2 else (0, 0, 0, 0)


def halo(x, y):     # around the selected note
    d = abs(math.hypot(x - 20, y - 20) - 15)
    return 255, 255, 255, min(1, math.exp(-(d / 1.5) ** 2) + .35 * math.exp(-(d / 4) ** 2)) if d < 5 else 0


def point(x, y):
    return 255, 255, 255, max(0, min(1, 3.4 - math.hypot(x - 4, y - 4)))


EDITEUR = [(signe(n), 24 * n, 0, 24, 24) for n in range(5)] + [(signe(5), 0, 24, 24, 24), (barre, 24, 24, 8, 12), (marque, 36, 24, 16, 14), (halo, 56, 24, 40, 40),
                                                               (point, 100, 24, 8, 8)]


def planche_editeur(sortie):
    ind, pal = exporter_ps2.reduire(image(EDITEUR, 128, 64))
    interface.ecrire(sortie, 128, 64, ind, pal, [m[1:] for m in EDITEUR])


def image(morceaux=MORCEAUX, L=L, H=H):
    px = bytearray(4 * L * H)
    for f, x0, y0, l, h in morceaux:
        for y in range(h):
            for x in range(l):
                r = [0, 0, 0, 0]
                for k in range(FINESSE * FINESSE):
                    *c, a = f(x + (k % FINESSE + .5) / FINESSE, y + (k // FINESSE + .5) / FINESSE)
                    r = [r[i] + c[i] * a for i in range(3)] + [r[3] + a]
                a, o = r[3], 4 * ((y0 + y) * L + x0 + x)
                if a > 0:
                    px[o:o + 4] = bytes(min(255, round(v / a)) for v in r[:3]) + bytes([round(255 * a / FINESSE ** 2)])
    return bytes(px)


def planche(sortie):
    ind, pal = exporter_ps2.reduire(image())
    interface.ecrire(sortie, L, H, ind, pal, [m[1:] for m in MORCEAUX])


# ---- sound effects ----
def cloche(t, hz, vie):
    return 0 if t < 0 else min(1, t / .002) * sum(a * math.sin(2 * math.pi * hz * k * t) * math.exp(-t * (1 + .6 * (k - 1)) / vie)
                                                  for k, a in ((1, 1), (2.01, .35), (3.9, .12)))


def glissade():
    """A rising whoosh, with a crystal note"""
    hasard, bas, bande, r, n = random.Random(4), 0, 0, [], int(.24 * CADENCE)
    for i in range(n):
        p = i / n
        f = 2 * math.sin(math.pi * (900 + 3200 * p) / CADENCE)
        bande += f * (hasard.uniform(-1, 1) - bas - .25 * bande)
        bas += f * bande
        r.append(bande * math.sin(math.pi * min(1, p * 1.6 + .12)) ** 1.5 * .8 + .5 * cloche(i / CADENCE, 1568 + 900 * p, .06))
    return r


def tenue():
    """The note held to the end"""
    return [cloche(i / CADENCE, 1318, .07) + cloche(i / CADENCE - .06, 1976, .12) for i in range(int(.36 * CADENCE))]


BRUITS = [(glissade, .5), (tenue, .4)]


def bruit(n, sortie):
    f, force = BRUITS[n]
    e = f()
    crete = max(map(abs, e))
    e = [round(x / crete * force * 32767) for x in e]
    with open(sortie, "wb") as s:
        s.write(struct.pack("<4s4B2I", b"APCM", 1, 1, 0, 0, round(CADENCE * 4096 / 48000), len(e)) + musique.adpcm(e))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    haut = 64 if sys.argv[2:] else H
    px = bytearray(image(EDITEUR, L, haut) if sys.argv[2:] else image())
    for o in range(0, len(px), 4):   # on a blue background, as in the game
        a = px[o + 3]
        px[o:o + 4] = bytes((px[o + i] * a + (24, 40, 110)[i] * (255 - a)) // 255 for i in range(3)) + b"\xff"
    png.ecrire(sys.argv[1], L, haut, bytes(px))
