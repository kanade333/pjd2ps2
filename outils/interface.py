# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""2D images of the interface -> .pln sheets for the PS2 (structures in ps2/src/formats.h).

  python -I -X utf8 interface.py planche image.png [pieces.txt] output.pln
  python -I -X utf8 interface.py police 16|12 output.pln
"""
import functools
import math
import os
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins
import exporter_ps2
import png

DONNEES = chemins.DONNEES
NOIR = 0xFFFF  # position of the all-black pieces: no texture


def ecrire(sortie, l, h, px, pal, morceaux):
    t = exporter_ps2.Tampon()
    t.ajouter(bytes(48))
    a = t.ajouter(b"".join(struct.pack("<4H", *m) for m in morceaux))
    tex = exporter_ps2.texture_8(t, l, h, px, pal)
    t.aligner(64)
    t.d[:48] = struct.pack("<4s3I", b"DPL1", len(t.d), len(morceaux), a) + tex
    open(sortie, "wb").write(t.d)
    print(f"{os.path.basename(sortie)}: {len(t.d)} bytes, {len(morceaux)} pieces, texture {l} x {h}")


def lire_decoupe(chemin):
    r = []
    for l in open(chemin, encoding="shift_jis").read().splitlines():
        c = l.split()
        if len(c) == 5 and all(x.lstrip("-").isdigit() for x in c[1:]):
            r.append(tuple(map(int, c[1:])))
    return r


def planche(image, decoupe, sortie):
    l, h, k, px, pal = png.lire_indices(image)
    if pal is None:
        px, pal = exporter_ps2.reduire(png.lire(image)[2])
    morceaux = lire_decoupe(decoupe) if decoupe else [(0, 0, l, h)]
    haut, bas = h, 0
    for i, (x, y, dx, dy) in enumerate(morceaux):
        dx, dy = min(dx, l - x), min(dy, h - y)
        noir = all(pal[c] == b"\0\0\0\xff" for c in set(b"".join(px[(y + j) * l + x:(y + j) * l + x + dx] for j in range(dy))))
        morceaux[i] = (NOIR, NOIR, dx, dy) if noir else (x, y, dx, dy)
        if not noir:
            haut, bas = min(haut, y), max(bas, y + dy)
    morceaux = [m if m[0] == NOIR else (m[0], m[1] - haut, *m[2:]) for m in morceaux]  # empty lines removed
    ecrire(sortie, l, bas - haut, px[l * haut:l * bas], pal, morceaux)


def illustration(image, sortie):
    """Background image of a song: the 480 x 272 screen is in the middle of a 512 x 512 texture"""
    l, h, k, px, pal = png.lire_indices(image)
    if pal is None:
        px, pal = exporter_ps2.reduire(png.lire(image)[2])
    x0, y0 = (l - 480) // 2, (h - 272) // 2
    px = b"".join(px[l * y + x0:l * y + x0 + 480] for y in range(y0, y0 + 272))
    ecrire(sortie, 480, 272, px, pal, [(0, 0, 480, 272)])


@functools.lru_cache(None)
def places():
    """{character: (row, column, half-cells)} in the images of the game's font, from font.txt"""
    r = {}
    for y, ligne in enumerate(open(os.path.join(DONNEES, "font.txt"), "rb").read().split(b"\r\n")):
        x = 0
        for c, d in zip(ligne.decode("shift_jis"), ligne.decode("cp932")):   # some signs have two names: － and −, ～ and 〜...
            n = len(c.encode("shift_jis"))
            r.setdefault(c, (y, x, n))
            r.setdefault(d, (y, x, n))
            x += n
    return r


TITRE = 22           # height of a title as an image; the PS2 draws it at the height of the letters
PIED = 16            # row where its letters stand
TITRE_L = 385, 470   # width beyond which it is condensed: a single line; two, put end to end, which stop before the panel of the menu


@functools.lru_cache(None)
def titre(k):
    """Lines of the title of song k (starting from 0), in white on its start sheet -> [(width, opacities of TITRE rows)]"""
    nom = os.path.join(DONNEES, f"pv_start_{k + 1:02}")
    x0, y0, dx, dy = next(m for m in lire_decoupe(nom + ".txt") if m[2:] == (480, 80))
    l, _, _, px, pal = png.lire_indices(nom + ".png")
    a = bytes(pal[c][3] for c in px) if pal else png.lire(nom + ".png")[2][3::4]
    lignes = [a[(y0 + y) * l + x0:(y0 + y) * l + x0 + dx] for y in range(dy)]
    encre = [sum(v > 40 for v in r) for r in lignes] + [0] * 8
    haut = next((y for y, n in enumerate(encre) if n), None)
    if haut is None or haut > 30:
        return []
    bas = next(y for y in range(haut, dy + 1) if not any(encre[y:y + 8]))     # the authors follow, further down...
    fins = [y for y in range(haut + 12, bas + 1) if encre[y - 1] and not encre[y]]
    for i, y in enumerate(fins[:-1]):                                     # ... or closer, but in small letters
        debut = next(x for x in range(y, bas) if encre[x])
        if fins[i + 1] - debut < (.9 if debut - y > 5 else .75) * (fins[0] - haut):
            bas = y
            break
    if bas - haut > 26:
        m = min(range(haut + (bas - haut) * 35 // 100, haut + (bas - haut) * 65 // 100), key=lambda y: (encre[y], -y))
        tranches = [(haut, m + 1), (m + 1, bas)]
    else:
        tranches = [(min(haut, 3), bas)]
    pieds = [max(y for y in range(d, f) if encre[y] * 3 > max(encre[d:f])) - d for d, f in tranches]        # further down, there are only tails
    cales = [max(PIED, *pieds) - p for p in pieds]                        # the two halves of a long title stand on the same row
    total = max(TITRE, *(c + f - d for c, (d, f) in zip(cales, tranches)))
    blocs, r = [], []
    for c, (d, f) in zip(cales, tranches):
        bloc = ([bytes(dx)] * c + lignes[d:f] + [bytes(dx)] * total)[:total]
        colonnes = [x for x in range(dx) if any(b[x] > 40 for b in bloc)]
        blocs.append((bloc, colonnes[0], colonnes[-1] + 1 - colonnes[0]))
    e, v = max(1, sum(n for _, _, n in blocs) / TITRE_L[len(blocs) - 1]), total / TITRE
    for bloc, g, n in blocs:
        def moyenne(x, y):
            """Opacity of cell (x, y) once the title is condensed"""
            s = p = 0
            for j in range(int(y * v), min(len(bloc), math.ceil((y + 1) * v))):
                for i in range(int(x * e), min(n, math.ceil((x + 1) * e))):
                    c = (min(i + 1, (x + 1) * e) - max(i, x * e)) * (min(j + 1, (y + 1) * v) - max(j, y * v))
                    s, p = s + c * bloc[j][g + i], p + c
            return round(s / p) if p else 0

        large = int(n / e)
        rangee = lambda y: bloc[y][g:g + n] if e == v == 1 else bytes(moyenne(x, y) for x in range(large))
        r.append((large + 2, b"".join(b"\0" + rangee(y) + b"\0" for y in range(TITRE))))
    return r


def nom_en_image(k):
    """Text that displays this title: one character of our own per line. Without a readable title, its number"""
    return " ".join(chr(ZONE + 2 * k + i) for i in range(len(titre(k)))) or f"Song {k + 1}"


ZONE = 0xE000        # first of these characters


def police(corps, sortie, liste=None, l=128):
    """Characters 32 to 126, the special ones, then the others used by the game's texts; or those of the list (space first). Arranged in rows
    of l pixels"""
    base = {16: "font", 12: "font12dot_"}[corps]
    ou = places()
    if not liste and autres():
        l = 512
    feuilles, demi = {}, corps // 2
    px, morceaux = bytearray(), []
    colonne = 999
    titres = []
    for c in liste or [chr(i) for i in range(32, 127)] + list(SPECIAUX) + list(autres()):
        if ZONE <= ord(c) < 0xF900:
            titres.append(c)
            continue
        assert not liste or c in ou, f"character missing from the font: {c}"
        y, x, n = ou.get(c, (0, 0, 1))
        if (colonne + n) * demi > l:
            colonne = 0
            px += bytes(l * corps)
        if c != " ":
            f = y // 32
            if f not in feuilles:
                feuilles[f] = png.lire_indices(os.path.join(DONNEES, f"{base}{f + 1:02}.png"))
            fl, _, _, fpx, pal = feuilles[f]
        haut = len(px) // l - corps
        for j in range(corps if c != " " else 0):
            o = (y % 32 * corps + j) * fl + x * demi
            p = (haut + j) * l + colonne * demi
            px[p:p + n * demi] = fpx[o:o + n * demi]
        morceaux.append((colonne * demi, haut, n * demi, corps))
        colonne += n
    blancs, places_, libres = len(pal), {}, []           # titles: from widest to narrowest, each in the first row where it fits
    pal = list(pal) + [b"\xff\xff\xff" + bytes([i * 17]) for i in range(16)] * bool(titres)
    dessin = lambda c: titre((ord(c) - ZONE) // 2)[ord(c) - ZONE & 1]
    for c in sorted(titres, key=lambda c: -dessin(c)[0]) if corps == 12 else ():
        dx, a = dessin(c)
        r = next((r for r in libres if r[1] + dx <= l), None)
        if r is None:
            r = [len(px) // l, 0]
            libres.append(r)
            px += bytes([blancs]) * l * TITRE
        for y in range(TITRE):
            o = (r[0] + y) * l + r[1]
            px[o:o + dx] = bytes(blancs + (v + 8) // 17 for v in a[y * dx:y * dx + dx])
        places_[c] = r[1], r[0], dx, TITRE
        r[1] += dx
    morceaux += [places_.get(c, (0, 0, 1, 1)) for c in titres]
    assert len(px) // l <= 1024, f"font too tall for the PS2: {len(morceaux)} characters"
    # the cell of the space must stay transparent
    vide = next(i for i, c in enumerate(pal) if c[3] == 0)
    x, y, dx, dy = morceaux[0]
    for j in range(dy):
        px[(y + j) * l + x:(y + j) * l + x + dx] = bytes([vide]) * dx
    ecrire(sortie, l, len(px) // l, bytes(px), pal, morceaux)


# ---- texts ----
# On the PS2, a character takes one byte (32 to 129) or two: 130 + rank / 255, then 1 + rank % 255. These other characters are those
# that the texts to display really use: none in English, hundreds if there is Japanese.
SPECIAUX = "♪☆★"  # codes 127 to 129
SUITE = 130


def nettoyer(s):
    """Stray full-width signs in an English text become plain ones; the Japanese space is worth two"""
    s = s.replace("\u3000", "  ")
    if all(ord(c) < 127 or c in SPECIAUX or "！" <= c <= "～" for c in s):
        s = "".join(chr(ord(c) - 0xFEE0) if "！" <= c <= "～" else c for c in s)
    return s


@functools.lru_cache(None)
def autres():
    """{character: rank} of all the game's texts (titles, lyrics, costumes, items, music), if it is in the game's font"""
    import chambre
    import chansons
    import costumes
    r = [chansons.chanson(k)["nom"] for k in range(chansons.NOMBRE)] + [x for k in range(chansons.NOMBRE) for x in chansons.paroles(k)]
    r += costumes.NOMS + chambre.tous_les_noms() + [x for x, _ in chambre.musiques()]
    vus = {c for x in r for c in nettoyer(x) if not 32 <= ord(c) < 127 and c not in SPECIAUX}
    return {c: i for i, c in enumerate(sorted(c for c in vus if c in places() or ZONE <= ord(c) < 0xF900))}


def texte(s):
    """Game text -> bytes understood by the PS2"""
    r = bytearray()
    for c in nettoyer(s):
        if c in SPECIAUX:
            r.append(127 + SPECIAUX.index(c))
        elif 32 <= ord(c) < 127:
            r.append(ord(c))
        elif c in autres():
            n = autres()[c]
            r += bytes((SUITE + n // 255, 1 + n % 255))
        else:
            r.append(63)
    return bytes(r)


def champ(s, n):
    """The text in a field of n bytes, cut if needed between two characters"""
    r = b""
    for c in nettoyer(s):
        if len(r) + len(texte(c)) >= n:
            break
        r += texte(c)
    return r.ljust(n, b"\0")


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    a = sys.argv[1:]
    if a[0] == "planche":
        planche(a[1], a[2] if len(a) > 3 else None, a[-1])
    else:
        police(int(a[1]), a[2])
