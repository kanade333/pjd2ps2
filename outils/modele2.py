# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Modeles de 2nd et d'Extend (IGB version 9) : igSkin -> lots de triangles, jusqu'a 8 influences par sommet.

Deux sortes de geometrie : flux separes (1 position, 2 couleur, 3 normale, 4 texture, 5 poids, 6 os), ou flux 14, bloc natif PSP :
nombre, format de sommet du GE, echelle, decalage, puis les sommets a l'octet 48."""
import struct
import igb, mat
import modele

def psp(d):
    """-> positions, normales, uvs, couleurs, poids (un groupe par sommet) d'un bloc natif"""
    n, f = struct.unpack_from("<2I", d); T = {1: ("b", 127), 2: ("h", 32767), 3: ("f", 1)}
    ech, dec = struct.unpack_from("<3f", d, 8), struct.unpack_from("<3f", d, 20)
    parts, p, maxi = {}, 0, 1
    for nom, t, k in (("w", f >> 9 & 3, (f >> 14 & 7) + 1), ("t", f & 3, 2), ("c", 4 if f >> 2 & 7 == 7 else 0, 4), ("n", f >> 5 & 3, 3), ("p", f >> 7 & 3, 3)):
        if nom == "c" and f >> 2 & 7 not in (0, 7): raise ValueError(f"couleur {f:x}")
        if not t: continue
        a = 1 if t == 4 else 1 << t - 1; maxi = max(maxi, a); p = (p + a - 1) & -a; parts[nom] = (p, t, k); p += a * k
    if f >> 11 & 3: raise ValueError("indices")
    pas = (p + maxi - 1) & -maxi
    if 48 + n * pas > len(d): raise ValueError(f"taille {48 + n * pas} / {len(d)} format {f:x}")
    def col(nom, un):
        if nom not in parts: return None
        q, t, k = parts[nom]
        if t == 4: return [d[48 + i * pas + q:][:4] for i in range(n)]
        c, m = T[t]; m = {1: 128, 2: 32768}.get(t, 1) if un else m
        if un and nom == "w": c = c.upper() if c != "f" else c
        return [tuple(x / m for x in struct.unpack_from(f"<{k}{c}", d, 48 + i * pas + q)) for i in range(n)]
    pos = [tuple(a * e + b for a, e, b in zip(v, ech, dec)) for v in col("p", 0)] if parts["p"][1] < 3 else col("p", 0)
    return pos, col("n", 0), col("t", 1), col("c", 0), col("w", 1)

def flux(g, va):
    r = {}
    for d in g.liste(g.ref(va[3])):
        o = g.ref(d[3]); r[d[4]] = (o, g.ref(o[4]).donnees)
    if 14 in r:
        o, b = r[14]; return psp(b)
    v = lambda k, n: list(struct.iter_unpack(f"<{n}f", r[k][1][:4 * n * r[k][0][2]])) if k in r else None
    pos = v(1, 3); n = len(pos); c = [r[2][1][4 * i:4 * i + 4] for i in range(n)] if 2 in r else None; w = None
    if 5 in r:
        k = r[5][0][2] // n; ww = struct.unpack_from(f"<{n * k}f", r[5][1]); j = r[6][1]
        w = [(ww[i * k:i * k + k], tuple(j[i * k:i * k + k])) for i in range(n)]
    return pos, v(3, 3), v(4, 2), c, w

def aplatir(g, matrice):
    """Lots dont chaque sommet porte [(matrice, poids)...] ; `matrice(os, bm)` comme dans modele.py. morphs : [positions...]"""
    lots = []
    def geometrie(o, at, etat, palette, rigide, pose):
        morph = []
        if at.classe == "igMorphedGeometryAttr2":
            base = g.ref(at[4])
        else: base = at
        pos, nor, uv, coul, w = flux(g, g.ref(base[4])); n = len(pos)
        if o.classe == "igMorphInstance2":
            ml = next((x for x in g.objets("igMorphVertexArrayList") if x.index == at[5]), None) if at.classe != "igGeometryAttr2" else None
            if ml: morph = [flux(g, x)[0] for x in g.liste(ml)]
        if base[6] >= 0:
            l = g.ref(base[6]); lon = struct.unpack_from(f"<{l[3]}{ {8: 'B', 16: 'H', 32: 'I'}[l[4]] }", g.ref(l[2]).donnees)[:base[8]]
            if sum(lon) != n: raise ValueError(f"bandes {sum(lon)} / {n}")
        if base[7] == 4: tri = modele.bandes_en_triangles(lon, pos)
        elif base[7] == 3: tri = list(range(3 * base[8]))
        else: raise ValueError(f"primitive {base[7]}")
        if tri and max(tri) >= n: raise ValueError("triangles hors du modele")
        if w is None: inf = [[(matrice(os=rigide), 1.0)]] * n
        else:
            inf = []
            for v in w:
                p, js = (v if isinstance(v[0], tuple) else (v, range(len(v))))
                q = [(matrice(bm=palette[j]), x) for j, x in zip(js, p) if x > .004]; s = sum(x for _, x in q) or 1
                inf.append([(m, x / s) for m, x in q] or [(matrice(bm=palette[0]), 1.0)])
        if pose:
            pos = [mat.point(p, pose) for p in pos]; nor = nor and [mat.vecteur(p, pose) for p in nor]; morph = [[mat.point(p, pose) for p in m] for m in morph]
        t = etat.get("igTextureBindAttr"); im = g.ref(g.ref(t[4])[12]) if t else None
        lots.append(modele.Lot(o[2], im, etat, pos, nor, uv, inf, None, tri, morph, [], coul))
    def visite(o, etat, palette, rigide, pose=None):
        if not isinstance(o, igb.Objet): return
        if o.est("igBlendMatrixSelect"):
            l = g.ref(o[10]); palette = struct.unpack_from(f"<{l[2]}i", g.ref(l[4]).donnees)
        if o.est("igModelViewMatrixBoneSelect"): rigide = o[8]
        if o.est("igTransform"):
            m = next(v for t, v in o.champs.values() if t == "igMatrix44fMetaField"); pose = mat.mul(m, pose) if pose else m
        if o.est("igAttrSet"):
            etat = dict(etat)
            for at in g.liste(g.ref(o[8])):
                if at.est("igGeometryAttr2") or at.classe == "igMorphedGeometryAttr2": geometrie(o, at, etat, palette, rigide, pose)
                else: etat[at.classe] = at
        if o.est("igGroup") or o.est("igAttrSet"):
            for e in g.liste(g.ref(o[7])): visite(e, etat, palette, rigide, pose)
    peaux = g.objets("igSkin")
    for s in peaux: visite(g.ref(s[3]), {}, None, 0)
    if not peaux: visite(g.ref(g.objets("igSceneInfo")[0][5]), {}, None, 1)
    return lots
