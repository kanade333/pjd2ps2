# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The picture that a PS2 shows before a game: the first twelve sectors of its disc.

  python -I -X utf8 logo_ps2.py game.iso|game.bin      says whether it is there, and for which consoles

None is supplied. A person who wants it before this game picks an image of a PS2 game of their own, and it is copied from there (convertir.py, logo=).
It has to come from the same region as the console: the one of a PAL game is garbled on the others, and the other way round.
"""
import sys

SECTEUR, N = 2048, 12
LIGNES = {"NTSC": 384, "PAL": 344}              # dots in each line


def marque(serie):
    """Every disc mixes a byte of its own into the whole picture. It comes from its number, and the console expects that one"""
    return (int(serie.split("_")[1].replace(".", "")) & 31) << 3 | 5


def lire(chemin):
    """-> (picture as it is on that disc, "NTSC" or "PAL"), or None"""
    with open(chemin, "rb") as f:
        d = f.read(N * 2352)
    if d[:12] == b"\0" + b"\xff" * 10 + b"\0":  # image of a CD with everything around its sectors
        debut = 24 if d[15] == 2 else 16
        d = b"".join(d[k + debut:k + debut + SECTEUR] for k in range(0, len(d), 2352))
    d = d[:N * SECTEUR]
    # white letters on black: most dots are like the first one, and most lines like the one above
    if len(d) < N * SECTEUR or not .5 < d.count(d[0]) / len(d) < .95:
        return None
    pareils = {r: sum(a == b for a, b in zip(d, d[n:])) / (len(d) - n) for r, n in LIGNES.items()}
    region = max(pareils, key=pareils.get)
    return (d, region) if pareils[region] > .8 else None


def secteurs(serie, image=None):
    """The start of our disc: this picture, or a black one. Left empty, it would be a grey bar"""
    m = marque(serie)
    return bytes(x ^ image[0] ^ m for x in image) if image else bytes([m]) * (N * SECTEUR)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    r = lire(sys.argv[1])
    print(f"PlayStation 2 logo, {r[1]}" if r else "no PlayStation 2 logo")
