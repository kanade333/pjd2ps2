# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""Icon of the tool: a half-burned disc, under a lamp. Entirely computed here.

  python -I -X utf8 icone.py output.ico
"""
import math
import struct
import sys

TAILLES = [16, 20, 24, 32, 40, 48, 64, 128, 256]


def point(x, y):
    """Color and opacity at (x, y), center 0, disc radius 1"""
    r = math.hypot(x, y)
    if r > 1:
        return 0, 0, 0, max(0, min(.35, (1.09 - r) * 3)) if y > 0 else 0
    a = math.atan2(y, x)
    if r < .16:
        return 34, 24, 58, 1
    if r < .36:
        return 222, 214, 238, 1
    clair = .5 - .35 * (x * .5 + y * .85)
    if r < .70:
        c = [90 + 90 * clair, 34 + 40 * clair, 96 + 50 * clair]
    elif r < .755:
        return 255, 214, 130, 1
    else:
        c = [120 + 110 * clair, 112 + 108 * clair, 146 + 100 * clair]
    for centre, force in ((-2.2, .75), (.94, .75), (-.7, .3), (2.45, .3)):      # reflections
        u = (a - centre + math.pi) % (2 * math.pi) - math.pi
        if abs(u) < .42:
            f = force * (1 - (u / .42) ** 2)
            t = [.62 + .38 * math.cos(2 * math.pi * ((u + .42) / .84 * .82 - i / 3)) for i in range(3)]
            c = [v + (255 * w - v) * f for v, w in zip(c, t)]
    if r > .965:
        c = [v + (255 - v) * .5 for v in c]
    return *c, 1


def image(n):
    f = 8 if n < 64 else 4 if n < 200 else 3
    px = []
    for y in range(n):
        for x in range(n):
            s = [0, 0, 0, 0]
            for k in range(f * f):
                *c, a = point(((x + (k % f + .5) / f) / n * 2 - 1) * 1.08, ((y + (k // f + .5) / f) / n * 2 - 1) * 1.08)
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
