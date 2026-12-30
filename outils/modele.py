# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Flattens an igSkin model: list of triangle batches ready to draw.

Each vertex carries 2 influences (matrix, weight). A matrix is either a skin matrix (bm: a bone, after
the inverse of its base pose) or a bone (os), for rigid pieces, whose geometry is already expressed in
the bone's frame. A head without pigtails has no skin: its whole scene follows bone 1 (head_o), and the
igTransform are applied to the vertices.
"""
import struct

import igb
import mat


def _vec(g, m, n, k):
    return list(struct.iter_unpack(f"<{k}f", g.ref(m).donnees[:4 * k * n]))


class Lot:
    def __init__(self, nom, image, etat, positions, normales, uvs, joints, poids, triangles, morph, bandes, couleurs):
        self.nom, self.image, self.etat = nom, image, etat
        self.positions, self.normales, self.uvs = positions, normales, uvs
        self.joints, self.poids, self.triangles, self.morph = joints, poids, triangles, morph
        self.bandes, self.couleurs = bandes, couleurs  # bandes: [(start, length)], empty for separate triangles


def bandes_en_triangles(longueurs, pos):
    tri, base = [], 0
    for n in longueurs:
        for i in range(n - 2):
            a, b, c = base + i, base + i + 1, base + i + 2
            if i & 1:
                a, b = b, a
            if pos[a] != pos[b] and pos[b] != pos[c] and pos[a] != pos[c]:
                tri += [a, b, c]
        base += n
    return tri


def aplatir(g, matrice):
    """`matrice(os, bm)` -> matrix number; exactly one of the two is given."""
    lots = []

    def geometrie(o, at, etat, palette, os_rigide, pose):
        va = g.ref(at[4])
        n = va[3]
        ptr = struct.unpack("<20i", g.ref(va[2]).donnees)
        pos, nor, uv = _vec(g, ptr[0], n, 3), _vec(g, ptr[1], n, 3), _vec(g, ptr[11], n, 2)
        if at[6] == 4:
            pl = g.ref(at[13])
            longueurs = struct.unpack_from(f"<{pl[3]}I", g.ref(pl[2]).donnees)
            tri = bandes_en_triangles(longueurs, pos)
            bandes = [(sum(longueurs[:k]), x) for k, x in enumerate(longueurs)]
        elif at[6] == 3:
            tri, bandes = list(range(3 * at[7])), []
        else:
            raise ValueError(f"primitive {at[6]} not supported")
        if va[8] >= 0:
            ix, w = g.ref(va[8]).donnees, _vec(g, va[7], n, 2)
            joints = [(matrice(bm=palette[ix[2 * i]]), matrice(bm=palette[ix[2 * i + 1]])) for i in range(n)]
        else:
            m = matrice(os=os_rigide)
            joints, w = [(m, m)] * n, [(1.0, 0.0)] * n
        cibles = morphs(o) if o.est("igMorphInstance") else []
        if pose:
            pos = [mat.point(p, pose) for p in pos]
            cibles = [(idx, [mat.vecteur(d, pose) for d in deltas]) for idx, deltas in cibles]
        tex = etat.get("igTextureBindAttr")
        im = g.ref(g.ref(tex[4])[12]) if tex else None
        lots.append(Lot(o[2], im, etat, pos, nor, uv, joints, w, tri, cibles, bandes,
                        g.ref(ptr[2]).donnees[:4 * n] if ptr[2] >= 0 else b""))

    def morphs(o):
        b = g.ref(o[12])
        r = []
        for p, x in zip(g.liste(g.ref(b[6])), g.liste(g.ref(b[7]))):
            idx = struct.unpack_from(f"<{p[2]}i", g.ref(x[4]).donnees) if p[2] else ()
            r.append((idx, _vec(g, p[4], p[2], 3) if p[2] else []))
        return r

    def visite(o, etat, palette, os_rigide, pose=None):
        if not isinstance(o, igb.Objet):
            return
        if o.est("igBlendMatrixSelect"):
            l = g.ref(o[10])
            palette = struct.unpack_from(f"<{l[2]}i", g.ref(l[4]).donnees)
        if o.est("igModelViewMatrixBoneSelect"):
            os_rigide = o[8]
        if o.est("igTransform"):
            pose = mat.mul(o[8], pose) if pose else o[8]
        if o.est("igAttrSet"):
            etat = dict(etat)
            for at in g.liste(g.ref(o[8])):
                if at.est("igGeometryAttr1_5"):
                    geometrie(o, at, etat, palette, os_rigide, pose)
                else:
                    etat[at.classe] = at
        if o.est("igGroup") or o.est("igAttrSet"):
            for e in g.liste(g.ref(o[7])):
                visite(e, etat, palette, os_rigide, pose)

    peaux = g.objets("igSkin")
    for s in peaux:
        visite(g.ref(s[3]), {}, None, 0)
    if not peaux:
        visite(g.ref(g.objets("igSceneInfo")[0][5]), {}, None, 1)
    return lots
