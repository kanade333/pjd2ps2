# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Icon of the save in the PS2 menu: a plate bearing the image of the PSP game (ICON0.PNG).

  python -I -X utf8 icone.py folder     -> folder/icone.sys and folder/icone.icn
"""
import os
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins
import nom
import png

IMAGE = os.path.join(chemins.ISO, "PSP_GAME", "ICON0.PNG")
COTE, HAUT = 128, 72  # texture; lines taken by the image, the rest is a gradient for the edge


def titre(*lignes):
    """Title in full-width characters, the only ones the console menu knows"""
    large = "".join(chr(ord(c) + 0xFEE0) if "!" <= c <= "~" else "\u3000" for c in "".join(lignes))
    return large.encode("shift_jis"), 2 * len(lignes[0])


def sys_(sortie):
    texte, coupe = titre(*nom.SAUVEGARDE)
    d = struct.pack("<4sHHII", b"PS2D", 0, coupe, 0, 0x50)
    for c in ((20, 60, 80), (10, 90, 110), (30, 150, 160), (20, 110, 140)):
        d += struct.pack("<4i", *c, 0)
    for v in ((0.3, 0.6, 0.4), (-0.5, -0.2, -0.3), (0, -0.6, 0.5)):     # three lights
        d += struct.pack("<4f", *v, 0)
    for v in ((0.48, 0.48, 0.48), (0.5, 0.5, 0.5), (0.3, 0.3, 0.3), (0.8, 0.8, 0.8)):
        d += struct.pack("<4f", *v, 0)
    d += texte.ljust(68, b"\0") + b"icone.icn".ljust(64, b"\0") * 3
    open(sortie, "wb").write(d.ljust(964, b"\0"))


def texture():
    l, h, px = png.lire(IMAGE)[:3]
    r = bytearray()
    for y in range(COTE):
        for x in range(COTE):
            if y < HAUT:  # average of the covered pixels
                x0, x1, y0, y1 = x * l // COTE, max(x * l // COTE + 1, (x + 1) * l // COTE), y * h // HAUT, max(y * h // HAUT + 1, (y + 1) * h // HAUT)
                q = [px[(j * l + i) * 4:(j * l + i) * 4 + 3] for j in range(y0, y1) for i in range(x0, x1)]
                c = [sum(p[k] for p in q) // len(q) for k in range(3)]
            else:
                f = (y - HAUT) / (COTE - HAUT)
                c = [int(a + (b - a) * f) for a, b in zip((60, 210, 200), (20, 110, 130))]
            r += struct.pack("<H", c[0] >> 3 | c[1] >> 3 << 5 | c[2] >> 3 << 10 | 0x8000)
    return bytes(r)


def icn(sortie):
    X, Y0, Y1, Z = 2.4, -4.0, -1.35, 0.25
    v1, v2 = HAUT / COTE, 1.0
    coins = lambda *p: p
    faces = [  # four corners (top left, top right, bottom left, bottom right), normal, image or edge
        (coins((-X, Y0, -Z), (X, Y0, -Z), (-X, Y1, -Z), (X, Y1, -Z)), (0, 0, -1), 1),
        (coins((X, Y0, Z), (-X, Y0, Z), (X, Y1, Z), (-X, Y1, Z)), (0, 0, 1), 1),
        (coins((X, Y0, -Z), (X, Y0, Z), (X, Y1, -Z), (X, Y1, Z)), (1, 0, 0), 0),
        (coins((-X, Y0, Z), (-X, Y0, -Z), (-X, Y1, Z), (-X, Y1, -Z)), (-1, 0, 0), 0),
        (coins((-X, Y0, Z), (X, Y0, Z), (-X, Y0, -Z), (X, Y0, -Z)), (0, -1, 0), 0),
        (coins((-X, Y1, -Z), (X, Y1, -Z), (-X, Y1, Z), (X, Y1, Z)), (0, 1, 0), 0)]
    fixe = lambda x: int(round(x * 4096))
    s = b""
    for c, n, image in faces:
        haut, bas = (0.004, v1 - 0.012) if image else (v1 + 0.02, v2 - 0.01)
        uv = ((0.996, haut), (0.004, haut), (0.996, bas), (0.004, bas))  # the console menu sees x reversed
        for k in (0, 1, 2, 2, 1, 3):
            s += struct.pack("<3hH", *map(fixe, c[k]), 1024) + struct.pack("<3hH", *map(fixe, n), 0)
            s += struct.pack("<2h4B", *map(fixe, uv[k]), 128, 128, 128, 128)
    tete = struct.pack("<IIIfI", 0x010000, 1, 7, 1.0, 36)
    anime = struct.pack("<IIfII", 1, 1, 1.0, 0, 1) + struct.pack("<4I", 0, 1, 0, 0)  # a single pose
    open(sortie, "wb").write(tete + s + anime + texture())


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sys_(os.path.join(sys.argv[1], "icone.sys"))
    icn(os.path.join(sys.argv[1], "icone.icn"))
