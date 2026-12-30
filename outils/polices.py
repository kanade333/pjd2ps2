# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Fonts of Windows: what they contain and the width of their characters, to write a text with several of them."""
import functools
import os
import struct

DOSSIER = os.path.join(os.environ.get("WINDIR", "C:/Windows"), "Fonts")


@functools.lru_cache(None)
def lire(nom):
    """-> {character code: width, for a size of 1}; empty if the font is not there"""
    chemin = os.path.join(DOSSIER, nom)
    if not os.path.exists(chemin):
        return {}
    d = open(chemin, "rb").read()
    u16, u32 = lambda o: struct.unpack_from(">H", d, o)[0], lambda o: struct.unpack_from(">I", d, o)[0]
    debut = u32(12) if d[:4] == b"ttcf" else 0
    t = {d[o:o + 4]: u32(o + 8) for o in range(debut + 12, debut + 12 + 16 * u16(debut + 4), 16)}
    em, nombre = u16(t[b"head"] + 18), u16(t[b"hhea"] + 34)
    largeur = lambda g: u16(t[b"hmtx"] + 4 * min(g, nombre - 1)) / em
    r, table = {}, t[b"cmap"]
    for i in range(u16(table + 2)):
        plateforme, genre, s = struct.unpack_from(">HHI", d, table + 4 + 8 * i)
        s += table
        if plateforme != 3 or genre not in (1, 10):
            continue
        if u16(s) == 12:
            for k in range(u32(s + 12)):
                a, b, g = struct.unpack_from(">III", d, s + 16 + 12 * k)
                r.update((x, largeur(g + x - a)) for x in range(a, b + 1))
        elif u16(s) == 4:
            n = u16(s + 6)
            for k in range(0, n, 2):
                fin, a, ecart, renvoi = u16(s + 14 + k), u16(s + 16 + n + k), u16(s + 16 + 2 * n + k), u16(s + 16 + 3 * n + k)
                for x in range(a, min(fin, 0xFFFE) + 1):
                    g = u16(s + 16 + 3 * n + k + renvoi + 2 * (x - a)) if renvoi else x
                    if g and g + ecart & 0xFFFF:
                        r[x] = largeur(g + ecart & 0xFFFF)
    return r


def morceaux(texte, noms):
    """[(font, piece of text, width for a size of 1)]: each character in the first font that has it"""
    r = []
    for c in texte:
        nom = next((n for n in noms if ord(c) in lire(n)), None)
        if nom is None:
            raise ValueError(f"no font for {c!r}")
        if r and r[-1][0] == nom:
            r[-1][1] += c
            r[-1][2] += lire(nom)[ord(c)]
        else:
            r.append([nom, c, lire(nom)[ord(c)]])
    return r
