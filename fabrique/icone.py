# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Icon of the tool: 01, in turquoise on white. Two plain digits computed here: no font, no picture.

  python -I -X utf8 icone.py output.ico
"""
import math
import struct
import sys

TAILLES = [16, 20, 24, 32, 40, 48, 64, 128, 256]
BLANC, TURQUOISE = (255, 255, 255), (22, 176, 167)


def boite(x, y, l, h, r):
    """Distance to a rounded rectangle, half sizes l and h; below 0 inside"""
    a, b = abs(x) - l + r, abs(y) - h + r
    return math.hypot(max(a, 0), max(b, 0)) + min(max(a, b), 0) - r


def trait(x, y, a, b, c, d, large):
    """Distance to a straight stroke from (a, b) to (c, d)"""
    t = max(0, min(1, ((x - a) * (c - a) + (y - b) * (d - b)) / ((c - a) ** 2 + (d - b) ** 2)))
    return math.hypot(x - a - t * (c - a), y - b - t * (d - b)) - large


def point(x, y):
    """Color and opacity at (x, y), from -1 to 1"""
    fond = boite(x, y, .97, .97, .34)
    if fond > 0:
        return 0, 0, 0, 0
    zero = abs(boite(x + .33, y, .27, .47, .27)) - .105
    un = min(trait(x, y, .56, -.47, .56, .47, .105), trait(x, y, .56, -.47, .30, -.24, .105))
    return *(TURQUOISE if min(zero, un) < 0 or fond > -.07 else BLANC), 1


def image(n):
    f = 8 if n < 64 else 4 if n < 200 else 3
    px = []
    for y in range(n):
        for x in range(n):
            s = [0, 0, 0, 0]
            for k in range(f * f):
                *c, a = point(((x + (k % f + .5) / f) / n * 2 - 1), ((y + (k // f + .5) / f) / n * 2 - 1))
                s = [s[i] + c[i] * a for i in range(3)] + [s[3] + a]
            a = s[3]
            px.append(bytes([*(min(255, round(s[i] / a)) if a else 0 for i in (2, 1, 0)), round(255 * a / f / f)]))
    lignes = [b"".join(px[y * n:y * n + n]) for y in range(n - 1, -1, -1)]
    masque = bytes((n + 31) // 32 * 4 * n)
    return struct.pack("<3I2H6I", 40, n, 2 * n, 1, 32, 0, 0, 0, 0, 0, 0) + b"".join(lignes) + masque


def main(sortie):
    images = [image(n) for n in TAILLES]
    ou, tete = 6 + 16 * len(images), struct.pack("<3H", 0, 1, len(images))
    for n, d in zip(TAILLES, images):
        tete += struct.pack("<4B2H2I", n % 256, n % 256, 0, 0, 1, 32, len(d), ou)
        ou += len(d)
    with open(sortie, "wb") as f:
        f.write(tete + b"".join(images))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main(sys.argv[1])
