# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Decoding of igImage textures to RGBA. Their rows follow one another: no PSP "swizzle" here."""


def palette(g, clut):
    d, fmt, n = g.ref(clut[5]).donnees, clut[2], clut[3]
    if fmt == 7:  # RGBA 8888
        return [d[4 * i:4 * i + 4] for i in range(n)]
    raise ValueError(f"palette in format {fmt} not supported")


DEUX_PIXELS = [bytes(x >> k & 15 for x in range(256)) for k in (0, 4)]     # 4 bits per pixel: the low half first


def lignes(d, pas, l, h):
    """The first l bytes of each of the h rows, which are `pas` bytes apart"""
    r = d[:l * h] if l == pas else b"".join(d[y * pas:y * pas + l] for y in range(h))
    if len(r) != l * h:
        raise IndexError("image cut short")
    return r


def indices(d, bpp, pas, l, h):
    """-> one palette number per pixel"""
    if bpp == 8:
        return lignes(d, pas, l, h)
    q = lignes(d, pas, (l + 1) // 2, h)
    r = bytearray(2 * len(q))
    r[0::2], r[1::2] = (q.translate(t) for t in DEUX_PIXELS)
    return lignes(bytes(r), l + 1, l, h) if l & 1 else bytes(r)


def image(g, im):
    """-> (width, height, RGBA bytes)"""
    l, h, bpp, pas = im[2], im[3], im[18], im[19]
    d = g.ref(im[13]).donnees
    clut = g.ref(im[17]) if im[17] >= 0 else None
    if clut is not None:
        pal = palette(g, clut)
        if bpp not in (4, 8):
            raise ValueError(f"{bpp} bpp with a palette")
        px = indices(d, bpp, pas, l, h)
        if px and max(px) >= len(pal):
            raise IndexError("color missing from the palette")
        if any(len(c) != 4 for c in pal):
            raise ValueError("palette cut short")
        r = bytearray(4 * l * h)
        for k in range(4):              # one color after the other, all the pixels at once
            r[k::4] = px.translate(bytes(c[k] for c in pal[:256]).ljust(256, b"\0"))
        return l, h, bytes(r)
    if im[11] == 7:  # direct RGBA 8888 (the bpp field is then 0)
        return l, h, lignes(d, pas, 4 * l, h)
    if im[11] == 5:  # RGB 888
        px, r = lignes(d, pas, 3 * l, h), bytearray(b"\xff") * (4 * l * h)
        for k in range(3):
            r[k::4] = px[k::3]
        return l, h, bytes(r)
    raise ValueError(f"image {l}x{h} {bpp} bpp format {im[11]} not supported")
