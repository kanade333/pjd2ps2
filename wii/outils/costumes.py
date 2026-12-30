# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Tous les costumes -> sCC_NNN.per (corps, tete, textures, visages, mains). Usage : python -X utf8 wii/outils/costumes.py dossier_sortie [CC_NNN ...]
Structures : wii/jeu/miku.c. Un os est retrouve par son nom (crc32) : tout costume danse sur toute chanson."""
import concurrent.futures as cf, glob, os, struct, sys, zlib
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "outils")]
import igb, modele2, textures, animation
from decor import gx
DOS = "donnees/wii/extend/Diva2ExData/", "donnees/wii/2nd/Diva2Data/"
DEUX = "00_000_2",                          # the first Miku of 2nd: another head (its hair) and other seams than in Extend, only for the songs of 2nd
GENRES = {"faceShape": 0, "mayuShape": 1, "LeyeShape": 2, "ReyeShape": 3, "LhandShape": 4, "RhandShape": 5}
class Tampon(bytearray):
    def ajouter(self, b, a=4): self.extend(bytes(-len(self) % a)); p = len(self); self.extend(b); return p
def cibles(g, o, n):
    a = g.ref(o[12]); l = g.ref(a[5])
    for k, x in enumerate(g.liste(l)):
        s = g.liste(g.ref(x[3])); m = min(l[6], n); d = list(struct.iter_unpack("<3f", g.ref(g.ref(s[0][3])[4]).donnees[:12 * m])); L = [(i, v) for i, v in enumerate(d) if max(map(abs, v)) > 1e-5]
        if L: yield k, L
def bloc(t, g, images, sq=None):
    sq = sq or animation.Squelette(g, g.objets("igSkeleton")[0]); mats = []
    def matrice(os=None, bm=None):
        c = (os, -1) if bm is None else (sq.bm.index(bm), bm)
        if c not in mats: mats.append(c)
        return mats.index(c)
    lots = [l for l in modele2.aplatir(g, matrice) if l.triangles]; so, ll, ix, ci = bytearray(), bytearray(), [], bytearray(); morphs = {}; nv = 0
    for o in g.objets("igMorphInstance2"): morphs.setdefault(o[2], []).append(o)
    for l in lots:
        im = -1
        if l.image is not None:
            c = id(g), l.image.index
            if c not in images: images[c] = len(images), g, l.image
            im = images[c][0]
        for i, p in enumerate(l.positions):
            f = sorted(l.joints[i], key=lambda x: -x[1])[:4]; s = sum(x for _, x in f) or 1; f += [(0, 0)] * (4 - len(f))
            so += struct.pack(">3f2f4s4B4f", *p, *(l.uvs[i] if l.uvs else (0, 0)), l.couleurs[i] if l.couleurs else b"\xff" * 4, *(m for m, _ in f), *(x / s for _, x in f))
        fa, vo = (l.etat.get(x) if getattr(l, "etat", None) else None for x in ("igCullFaceAttr", "igBlendStateAttr"))      # vo: see-through (sleeves, veils, lace of some thirty costumes)
        ll += struct.pack(">i3I", im, len(ix), len(l.triangles), int(fa is not None and bool(fa[4])) | 2 * (vo is not None and bool(vo[4]))); ix += [k + nv for k in l.triangles]
        if l.nom in morphs and l.nom in GENRES:
            M = morphs[l.nom]; o = M[0] if len(M) == 1 else next((m for m in M if g.ref(g.ref(m[12])[5])[6] == len(l.positions)), None)      # a hand and the leek in it have the same name in the credits
            for k, L in cibles(g, o, len(l.positions)) if o else ():
                ci += struct.pack(">5I", GENRES[l.nom], k, len(L), t.ajouter(struct.pack(f">{len(L)}H", *(i + nv for i, _ in L))), t.ajouter(b"".join(struct.pack(">3f", *v) for _, v in L)))
        nv += len(l.positions)
    assert nv < 65536 and len(mats) <= 64 and len(sq.noms) <= 64
    osx = t.ajouter(b"".join(struct.pack(">Ii3f", zlib.crc32(n.encode()), sq.parents[i], *sq.translations[i]) for i, n in enumerate(sq.noms)))
    ma = t.ajouter(b"".join(struct.pack(">i16f", o, *(sq.inverses[b] if b >= 0 else (1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1))) for o, b in mats))
    lo, sm, xx, cx = t.ajouter(ll), t.ajouter(so), t.ajouter(struct.pack(f">{len(ix)}H", *ix)), t.ajouter(ci)
    rac = sq.noms.index("root") if "root" in sq.noms else -1; te = sq.noms.index("head") if "head" in sq.noms else 0
    return struct.pack(">i i 6I 6I", rac, te, len(sq.noms), len(mats), len(lots), nv, len(ix), len(ci) // 20, osx, ma, lo, sm, xx, cx), {GENRES[n] for n in morphs if n in GENRES}
def finir(t, images, sortie):
    o = t.ajouter(bytes(16 * len(images)))
    for k, g, im in images.values():
        L, H, px = textures.image(g, im); d, niv = gx(L, H, px); struct.pack_into(">2H2I", t, o + 16 * k, L, H, t.ajouter(d, 32), niv)
    t.ajouter(b"", 32); struct.pack_into(">4s3I", t, 0, b"PER1", len(t), len(images), o); open(sortie, "wb").write(t)
def un(q):
    c, S = q; f = c[:6]; D = next(d for d in DOS[c in DEUX:] if os.path.exists(f"{d}skin{f}b.igb")); lire = lambda s: igb.Igb(open(f"{D}skin{f}{s}.igb", "rb").read()); images = {}; t = Tampon(bytes(32 + 2 * 56)); gs = lire("b"), lire("h")
    (a, m1), (b, m2) = bloc(t, gs[0], images), bloc(t, gs[1], images); t[32:32 + 56], t[88:88 + 56] = a, b; finir(t, images, f"{S}/s{c}.per"); return c, len(t), sorted(m1 | m2)
if __name__ == "__main__":
    S = sys.argv[1]; os.makedirs(S, exist_ok=True); L = sys.argv[2:] or [*sorted({os.path.basename(f)[4:-5] for d in DOS for f in glob.glob(d + "skin*b.igb") if os.path.exists(f[:-5] + "h.igb")}), *DEUX]
    with cf.ProcessPoolExecutor(14) as x: R = list(x.map(un, [(c, S) for c in L]))
    print(len(R), "costumes,", sum(r[1] for r in R) >> 20, "Mo, le plus gros", max(r[1] for r in R) >> 10, "Ko; sans visage complet :", [(r[0], r[2]) for r in R if r[2] != [0, 1, 2, 3, 4, 5]])
