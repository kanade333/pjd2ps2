# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""Decoding of igImage textures to RGBA. Their rows follow one another: no PSP "swizzle" here."""


def palette(g, clut):
    d, fmt, n = g.ref(clut[5]).donnees, clut[2], clut[3]
    if fmt == 7:  # RGBA 8888
        return [d[4 * i:4 * i + 4] for i in range(n)]
    raise ValueError(f"palette in format {fmt} not supported")


def image(g, im):
    """-> (width, height, RGBA bytes)"""
    l, h, bpp, pas = im[2], im[3], im[18], im[19]
    d = g.ref(im[13]).donnees
    clut = g.ref(im[17]) if im[17] >= 0 else None
    if clut is not None:
        pal = palette(g, clut)
        if bpp == 8:
            px = [pal[d[y * pas + x]] for y in range(h) for x in range(l)]
        elif bpp == 4:
            px = [pal[(d[y * pas + x // 2] >> (4 * (x & 1))) & 15] for y in range(h) for x in range(l)]
        else:
            raise ValueError(f"{bpp} bpp with a palette")
        return l, h, b"".join(px)
    if im[11] == 7:  # direct RGBA 8888 (the bpp field is then 0)
        return l, h, b"".join(d[y * pas:y * pas + 4 * l] for y in range(h))
    if im[11] == 5:  # RGB 888
        return l, h, b"".join(d[y * pas + 3 * x:y * pas + 3 * x + 3] + b"\xff" for y in range(h) for x in range(l))
    raise ValueError(f"image {l}x{h} {bpp} bpp format {im[11]} not supported")
