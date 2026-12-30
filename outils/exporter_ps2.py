# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Converts models and dances into files ready for the PS2.

  python -I -X utf8 exporter_ps2.py modele skin00.igb body.mdl
  python -I -X utf8 exporter_ps2.py danse  song01_anim_bod body.dan

The structures match ps2/src/formats.h.
"""
import array
import os
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import animation
import igb
import modele
import textures

PAR_LISTE = 81       # vertices per VU1 pass (at most: the microcodes rely on it): multiple of 3 for separate triangles...
PAR_BANDE = 80       # ... and even for strips, which thus keep their winding
ADR_MATRICES = 8     # address of the matrices in VU1 memory (see ps2/vu/peau.vsm)
IPS = 30


class Tampon:
    """File being built: reserve space, align, fix up the addresses."""

    def __init__(self):
        self.d = bytearray()

    def aligner(self, n):
        self.d += bytes(-len(self.d) % n)
        return len(self.d)

    def ajouter(self, x, alignement=16):
        p = self.aligner(alignement)
        self.d += x
        return p


# ---- VIF codes ----
def vif(cmd, num=0, imm=0):
    return struct.pack("<I", cmd << 24 | num << 16 | imm)


NOP = vif(0)
ST_1_1, ST_3_1 = vif(0x01, 0, 0x0101), vif(0x01, 0, 0x0103)  # contiguous write / one slot out of three
MSCAL, MSCAL_DECOR = vif(0x14), vif(0x14, 0, 256)  # addresses of the two microcodes (see ps2/src/affichage.c)


def unpack(fmt, num, adr, sans_signe=0):  # relative to the double buffer (bit 15)
    return vif({"V4_32": 0x6C, "V4_16": 0x6D, "V4_8": 0x6E, "V2_16": 0x65}[fmt], num, 0x8000 | sans_signe << 14 | adr)


def giftag(n, prim, texturee=True):
    # registers ST, RGBAQ, XYZ2; EOP; PRIM in the tag
    prim |= 1 << 3 | texturee << 4  # Gouraud shading, texture
    return struct.pack("<QQ", n | 1 << 15 | 1 << 46 | prim << 47 | 3 << 60, 0x512)


def paquet(prim, sommets):
    """One VU1 pass. Per vertex, 3 slots: position + weight, UV + matrix addresses, color."""
    n = len(sommets)
    r = NOP + NOP + ST_1_1 + unpack("V4_32", 1, 0) + giftag(n, prim)
    r += NOP + NOP + ST_3_1 + unpack("V4_32", n, 1)
    for (x, y, z), _, _, w, _ in sommets:
        r += struct.pack("<4f", x, y, z, w)
    r += NOP + NOP + NOP + unpack("V4_16", n, 2)
    for _, (u, v), (a, b), _, _ in sommets:
        r += struct.pack("<4h", round(u * 4096), round(v * 4096), ADR_MATRICES + 4 * a, ADR_MATRICES + 4 * b)
    r += bytes(-len(r) % 16)
    r += NOP + NOP + NOP + unpack("V4_8", n, 3, 1) + b"".join(c for *_, c in sommets)
    r += bytes(-len(r) % 16)
    return r + MSCAL + NOP * 3


def reduire(px, couleurs=256):
    """RGBA pixels -> (indices, palette of at most 256 colors), by median cut"""
    n = {}
    for i in range(0, len(px), 4):
        n[px[i:i + 4]] = n.get(px[i:i + 4], 0) + 1
    boites = [list(n)]
    while len(boites) < couleurs:
        etendue = lambda b: max((max(c[k] for c in b) - min(c[k] for c in b), k) for k in range(4))
        i = max((i for i, b in enumerate(boites) if len(b) > 1), key=lambda i: etendue(boites[i]), default=None)
        if i is None:
            break
        b = boites.pop(i)
        k = etendue(b)[1]
        b.sort(key=lambda c: c[k])
        boites += [b[:len(b) // 2], b[len(b) // 2:]]
    pal, index = [], {}
    for i, b in enumerate(boites):
        s = sum(n[c] for c in b)
        pal.append(bytes(round(sum(c[k] * n[c] for c in b) / s) for k in range(4)))
        index.update((c, i) for c in b)
    return bytes(index[px[i:i + 4]] for i in range(0, len(px), 4)), pal


# place of the 16 x 16 pixel blocks in an 8-bit page (128 x 64): the GS interleaves the bits of x and y
BLOCS_8 = [x & 1 | (y & 1) << 1 | (x & 2) << 1 | (y & 2) << 2 | (x & 4) << 2 for y in range(4) for x in range(8)]


def blocs(l, h, tbw):
    """Video memory used, in blocks of 256 bytes (gaps included)"""
    return 1 + max((y // 4 * (tbw // 2) + x // 8) * 32 + BLOCS_8[y % 4 * 8 + x % 8]
                   for y in range((h + 15) // 16) for x in range((l + 15) // 16))


def texture_8(t, l, h, px, pal):
    """Adds an 8-bit image to the buffer -> TextureFichier"""
    pal = [bytes(c[:3]) + bytes([(c[3] + 1) // 2]) for c in pal]  # opacity: 128 = full
    pal += [bytes(4)] * (256 - len(pal))
    # the GS stores palettes in blocks: entries 8-15 and 16-23 of each group of 32 are swapped
    ordre = [i & ~0x18 | (i & 8) << 1 | (i & 16) >> 1 for i in range(256)]
    tbw = max(2, (l + 127) // 128 * 2)  # multiple of 2: an 8-bit texture page is 128 pixels wide
    return struct.pack("<2H4B4I2I", l, h, 0x13, (l - 1).bit_length(), (h - 1).bit_length(), tbw,
                       t.ajouter(px, 64), len(px), t.ajouter(b"".join(pal[i] for i in ordre), 64), blocs(l, h, tbw), 0, 0)


def texture(g, im, t):
    """Alchemy image -> TextureFichier (everything becomes 8-bit with a palette); None: white"""
    if im is None:
        return texture_8(t, 16, 16, bytes(256), [(255, 255, 255, 255)])
    if im[17] >= 0:
        l, h, pas, d, clut = im[2], im[3], im[19], g.ref(im[13]).donnees, g.ref(im[17])
        if im[18] == 4 and pas < 16:    # the PSP reads such rows every 16 bytes at least: the tiny ones run out before the last rows, which stay dark
            pas, d = 16, d.ljust(16 * h, b"\0")
        c = g.ref(clut[5]).donnees
        pal = [c[4 * i:4 * i + 4] for i in range(clut[3])]
        if im[18] == 8:
            px = b"".join(d[y * pas:y * pas + l] for y in range(h))
        else:
            px = bytes(d[y * pas + x // 2] >> (4 * (x & 1)) & 15 for y in range(h) for x in range(l))
    else:
        l, h, px = textures.image(g, im)
        px, pal = reduire(px)
    return texture_8(t, l, h, px, pal)


def exporter_modele(source, coiffure, sortie):
    g = igb.ouvrir(source)
    matrices = []

    def matrice(os=None, bm=None):
        c = (255 if os is None else os, 255 if bm is None else bm)
        if c not in matrices:
            matrices.append(c)
        return matrices.index(c)

    lots = modele.aplatir(g, matrice)
    images = []
    for l in lots:
        if l.image not in images:
            images.append(l.image)
    t = Tampon()
    t.d += bytes(48)
    o_tex = t.ajouter(bytes(32 * len(images)))
    o_lots = t.ajouter(bytes(80 * len(lots)))
    o_mat = t.ajouter(b"".join(struct.pack("<2B", *m) for m in matrices))
    for i, im in enumerate(images):
        struct.pack_into("<32s", t.d, o_tex + 32 * i, texture(g, im, t))
    for i, l in enumerate(lots):
        locales = sorted({j for p, w in zip(l.joints, l.poids) for j, x in zip(p, w) if x > 0})
        assert len(locales) <= 8, f"{l.nom}: {len(locales)} matrices"
        num = {m: k for k, m in enumerate(locales)}
        # the GS multiplies by color / 128: 255 (PSP white) becomes 128
        col = l.couleurs or b"\xff" * (4 * len(l.positions))
        col = bytes((c * 128 + 127) // 255 for c in col)
        som = [(p, uv, (num[a], num.get(b, num[a])), w[0], col[4 * k:4 * k + 4])
               for k, (p, uv, (a, b), w) in enumerate(zip(l.positions, l.uvs, l.joints, l.poids))]
        faces = "igCullFaceAttr" in l.etat and bool(l.etat["igCullFaceAttr"][4])
        voile = "igBlendStateAttr" in l.etat and bool(l.etat["igBlendStateAttr"][4])  # see-through (costumes 6 and 35)
        o_base = o_morph = 0
        if l.bandes and not faces:
            vif_ = b"".join(paquet(4 | voile << 6, som[k:min(k + PAR_BANDE, n0 + n)])
                            for n0, n in l.bandes for k in range(n0, n0 + max(n - 2, 1), PAR_BANDE - 2))  # 2 vertices repeated
            par = 0
        else:
            if l.bandes:  # back faces are culled triangle by triangle
                som = [som[k] for k in l.triangles]
            vif_ = b"".join(paquet(3 | voile << 6, som[k:k + PAR_LISTE]) for k in range(0, len(som), PAR_LISTE))
            par = PAR_LISTE
        o_vif = t.ajouter(vif_, 64)
        if l.morph:
            assert not l.bandes, "morph on a strip: not supported"
            o_base = t.ajouter(b"".join(struct.pack("<4f", *p, w) for p, _, _, w, _ in som), 64)
            table = b""
            for idx, v in l.morph:
                table += struct.pack("<4I", len(idx), t.ajouter(struct.pack(f"<{len(idx)}H", *idx)),
                                     t.ajouter(b"".join(struct.pack("<3f", *x) for x in v)), 0)
            o_morph = t.ajouter(table)
        elif voile:  # its middle at rest gives its rank among the see-through pieces of the stage
            o_base = t.ajouter(struct.pack("<4f", *((min(x) + max(x)) / 2 for x in zip(*l.positions)), 1), 16)
        plein = len(paquet(3, som[:par])) if par and len(som) > par else 0
        struct.pack_into("<2I8B8I", t.d, o_lots + 80 * i, images.index(l.image), len(locales),
                         *(locales + [0] * (8 - len(locales))), o_vif, len(vif_) // 16, len(som), len(l.morph),
                         o_morph, o_base, plein, 48)
        t.d[o_lots + 80 * i + 48:o_lots + 80 * i + 72] = l.nom.encode("ascii", "replace")[:23].ljust(24, b"\0")
        struct.pack_into("<2I", t.d, o_lots + 80 * i + 72, faces | voile << 1, par)
    t.aligner(64)
    struct.pack_into("<4s8I", t.d, 0, b"DMD1", len(t.d), len(images), o_tex, len(lots), o_lots, len(matrices), o_mat, coiffure)
    with open(sortie, "wb") as f:
        f.write(t.d)
    print(f"{os.path.basename(sortie)}: {len(t.d)} bytes, {len(lots)} batches, {len(images)} textures, {len(matrices)} matrices")


def numero_mouvement(nom):
    """Number of a motion: 1 to 24 = those of the song (MOUVEMENT command), 101 to 104 = success, 100 = failure, 0 = idle"""
    n = nom.split("_", 1)[1]
    return int(n[4:]) + 1 if n.startswith("song") else 100 + int(n[-1]) if n.startswith("clear") else 100 if n == "fail" else 0


def exporter_danse(source, sortie, numeros=None):
    """numeros: {name: number} of the motions to keep, None = all those of a song"""
    exporter_danses([(source, numeros)], sortie)


def suivis(quats):
    """Unit quaternions in 1/32767, one after the other"""
    r, p = [], None
    for a, b, c, d in quats:
        m = sum((a * a, b * b, c * c, d * d)) ** 0.5 or 1
        if p and sum((p[0] * a, p[1] * b, p[2] * c, p[3] * d)) < 0:
            m = -m  # same hemisphere from one key to the next: direct interpolation
        p = a, b, c, d = a / m, b / m, c / m, d / m
        r += round(a * 32767), round(b * 32767), round(c * 32767), round(d * 32767)
    return r


def exporter_danses(sources, sortie):
    """Several files with the same skeleton into one: [(source, numeros)]"""
    sq, liste = None, []
    for source, numeros in sources:
        g = igb.ouvrir(source)
        s = animation.Squelette(g, g.objets("igSkeleton")[0])
        assert sq is None or (s.noms, s.parents, s.bm) == (sq.noms, sq.parents, sq.bm), source
        sq = sq or s
        liste += [(numeros[n] if numeros else numero_mouvement(n), n, v) for n, v in animation.animations(g).items() if not numeros or n in numeros]
    liste.sort(key=lambda x: x[:2])
    t = Tampon()
    t.d += bytes(64)
    o_par = t.ajouter(struct.pack(f"<{len(sq.parents)}b", *sq.parents))
    o_tr = t.ajouter(b"".join(struct.pack("<4f", *x, 1) for x in sq.translations))
    o_inv = t.ajouter(b"".join(struct.pack("<16f", *m) for m in sq.inverses))
    o_bm = t.ajouter(bytes(next(i for i, b in enumerate(sq.bm) if b == k) for k in range(len(sq.inverses))))
    o_mvt = t.ajouter(bytes(32 * len(liste)))
    for k, (numero, _, (pistes, duree)) in enumerate(liste):
        tenues = {p.tenue for p in pistes} - {None}
        assert len(tenues) < 2, (sortie, numero)
        pistes = {p.nom: p for p in pistes}
        n = max(1, round(duree / 1e9 * IPS)) + 1
        quats = [animation.reechantillonner(pistes.get(x), n, IPS) for x in sq.noms]
        racine = next((i for i, x in enumerate(sq.noms) if x in pistes and pistes[x].trans), -1)
        d, pas = array.array("h", bytes(8 * n * len(quats))), 4 * len(quats)
        for j, q in enumerate(quats):
            q = suivis(q[:1] if sq.noms[j] not in pistes or not pistes[sq.noms[j]].quats else q)
            for c in range(4):
                v = array.array("h", q[c::4])
                d[4 * j + c::pas] = v if len(v) == n else v * n
        o_q = t.ajouter(d.tobytes(), 64)
        o_rac = 0
        if racine >= 0:
            o_rac = t.ajouter(b"".join(struct.pack("<4f", *x, 1) for x in animation.translations(pistes[sq.noms[racine]], n, IPS)), 64)
        struct.pack_into("<2iIf3I", t.d, o_mvt + 32 * k, numero, racine, n, max(duree, 0) / 1e9, o_q, o_rac, True in tenues)
    t.aligner(64)
    ou = lambda nom: sq.noms.index(nom) if nom in sq.noms else -1
    struct.pack_into("<4s2I5i7I", t.d, 0, b"DAN2", len(t.d), len(sq.noms), ou("head"), ou("hip"), ou("R_hand"), ou("L_hand"), 0,
                     len(sq.inverses), o_par, o_tr, o_inv, o_bm, len(liste), o_mvt)
    with open(sortie, "wb") as f:
        f.write(t.d)
    print(f"{os.path.basename(sortie)}: {len(t.d)} bytes, {len(sq.noms)} bones, {len(liste)} motions")


def durees_danses(chemin):
    """{number: seconds} of an already exported file"""
    d = open(chemin, "rb").read()
    n, o = struct.unpack_from("<2I", d, 52)
    return {struct.unpack_from("<i", d, o + 32 * i)[0]: struct.unpack_from("<f", d, o + 32 * i + 12)[0] for i in range(n)}


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    if sys.argv[1] == "modele":
        exporter_modele(sys.argv[2], 0, sys.argv[3])
    else:
        exporter_danse(*sys.argv[2:])
