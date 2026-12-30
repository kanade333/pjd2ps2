# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Flattens all the igSkin models and all the stages, decodes all the textures.

  python -I -X utf8 valider_modeles.py donnees/afs/DivaDataList
"""
import collections
import os
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import igb
import modele
import textures

if len(sys.argv) < 2:
    sys.exit(__doc__)
dossier = sys.argv[1]
err, prims, n_ok, tex_ok = collections.defaultdict(list), collections.Counter(), 0, 0
lignes = []
for f in sorted(os.listdir(dossier)):
    d = open(os.path.join(dossier, f), "rb").read()
    if d[0x28:0x2C] != b"\xda\xfa\0\0":
        continue
    g = igb.Igb(d)
    geo = g.objets("igGeometryAttr1_5")
    tri = 0
    for a in geo:
        prims[a[6]] += 1
        va = g.ref(a[4])
        tri += a[7] if a[6] == 3 else (va[3] - 2 * (g.ref(a[13])[3] if a[13] >= 0 else 1)) if a[6] in (4, 5) else 0
    vram = 0
    for im in g.objets("igImage"):
        try:
            textures.image(g, im)
            tex_ok += 1
            vram += im[12] + (g.ref(im[17])[6] if im[17] >= 0 else 0)
        except Exception as e:
            err[f"texture: {e}"].append(f)
    if g.objets("igSkin"):
        try:
            modele.aplatir(g, lambda **k: 0)
            n_ok += 1
        except Exception as e:
            err[f"model: {type(e).__name__} {e}"].append(f)
    if geo:
        lignes.append((f, len(d), len(geo), tri, len(g.objets("igImage")), vram, bool(g.objets("igSkin"))))
print(f"igSkin models flattened: {n_ok}   textures decoded: {tex_ok}   primitives: {dict(prims)}")
for e, l in sorted(err.items(), key=lambda x: -len(x[1])):
    print("  !", len(l), e, sorted(set(l))[:6])
print("\nthe heaviest (triangles):")
for x in sorted(lignes, key=lambda x: -x[3])[:12]:
    print(f"  {x[0]:26} {x[1]:9} B  {x[2]:4} batches {x[3]:6} tri  {x[4]:3} tex  {x[5]:9} B of textures")
print("\nthe heaviest (textures):")
for x in sorted(lignes, key=lambda x: -x[5])[:8]:
    print(f"  {x[0]:26} {x[1]:9} B  {x[2]:4} batches {x[3]:6} tri  {x[4]:3} tex  {x[5]:9} B of textures")
