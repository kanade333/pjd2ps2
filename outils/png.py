# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""PNG without dependencies: writes RGBA, reads gray, RGB, 1 to 8-bit palette, RGBA."""
import struct
import zlib


def ecrire(chemin, largeur, hauteur, rgba):
    def bloc(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    lignes = b"".join(b"\0" + rgba[y * largeur * 4:(y + 1) * largeur * 4] for y in range(hauteur))
    with open(chemin, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + bloc(b"IHDR", struct.pack(">IIBBBBB", largeur, hauteur, 8, 6, 0, 0, 0))
                + bloc(b"IDAT", zlib.compress(lignes, 6)) + bloc(b"IEND", b""))


def lire_indices(chemin):
    """-> (width, height, bytes per pixel, raw pixels, RGBA palette or None)"""
    d = open(chemin, "rb").read()
    i, z, pal, trns = 8, b"", None, b""
    while i + 8 <= len(d):
        n, t = struct.unpack(">I4s", d[i:i + 8])
        c = d[i + 8:i + 8 + n]
        if t == b"IHDR":
            l, h, bits, typ, _, _, entrelace = struct.unpack(">IIBBBBB", c)
        elif t == b"PLTE":
            pal = c
        elif t == b"tRNS":
            trns = c
        elif t == b"IDAT":
            z += c
        elif t == b"IEND":
            break
        i += n + 12
    if entrelace or bits != 8 and (typ != 3 or bits > 8):
        raise ValueError(f"{chemin}: type {typ}, {bits} bits, interlace {entrelace}")
    k = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[typ]
    pas = (l * k * bits + 7) // 8
    z, prec, r = zlib.decompress(z), bytearray(pas), bytearray()
    for y in range(h):
        f, x = z[y * (pas + 1)], bytearray(z[y * (pas + 1) + 1:(y + 1) * (pas + 1)])
        for j in range(pas if f else 0):
            a = x[j - k] if j >= k else 0
            b, c = prec[j], prec[j - k] if j >= k else 0
            if f == 1:
                v = a
            elif f == 2:
                v = b
            elif f == 3:
                v = (a + b) >> 1
            else:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                v = a if pa <= pb and pa <= pc else b if pb <= pc else c
            x[j] = x[j] + v & 255
        prec = x
        r += x if bits == 8 else bytes(x[j * bits // 8] >> (8 - bits - j * bits % 8) & (1 << bits) - 1 for j in range(l))
    if pal is not None:
        n = len(pal) // 3
        pal = [pal[3 * j:3 * j + 3] + bytes([trns[j] if j < len(trns) else 255]) for j in range(n)]
    return l, h, k, bytes(r), pal


def lire(chemin):
    """-> (width, height, RGBA)"""
    l, h, k, px, pal = lire_indices(chemin)
    if pal:
        pal = pal + [bytes(4)] * (256 - len(pal))
        return l, h, b"".join(pal[x] for x in px)
    if k == 4:
        return l, h, px
    if k == 3:
        return l, h, b"".join(px[j:j + 3] + b"\xff" for j in range(0, len(px), 3))
    return l, h, b"".join(bytes((px[j], px[j], px[j], px[j + 1] if k == 2 else 255)) for j in range(0, len(px), k))
