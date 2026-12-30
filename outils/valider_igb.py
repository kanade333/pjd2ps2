# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Opens all the extracted IGBs and summarizes classes, fields and memory pools.

  python -I -X utf8 valider_igb.py donnees/afs/DivaDataList
"""
import collections
import os
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import igb

if len(sys.argv) < 2:
    sys.exit(__doc__)
dossier = sys.argv[1]
ok, autres, erreurs = 0, 0, collections.defaultdict(list)
classes, pools, champs = collections.Counter(), collections.Counter(), {}
fichiers_par_classe = collections.defaultdict(set)
for n in sorted(os.listdir(dossier)):
    d = open(os.path.join(dossier, n), "rb").read()
    if d[0x28:0x2C] != b"\xda\xfa\0\0":
        autres += 1
        continue
    try:
        g = igb.Igb(d)
    except Exception as e:
        erreurs[f"{type(e).__name__}: {e}"].append(n)
        continue
    ok += 1
    for o in g.objets():
        classes[o.classe] += 1
        fichiers_par_classe[o.classe].add(n)
        champs.setdefault(o.classe, [(s, t.replace("MetaField", "")) for s, (t, _) in o.champs.items()])
    for m in g.memoires():
        pools[(m.pool, m.type)] += len(m.donnees)
print(f"IGBs read: {ok}   with errors: {sum(map(len, erreurs.values()))}   not IGB: {autres}")
for e, l in sorted(erreurs.items(), key=lambda x: -len(x[1]))[:15]:
    print("  !", len(l), e, l[:4])
print("\n== classes (objects, files)")
for c, k in classes.most_common():
    print(f"{k:8} {len(fichiers_par_classe[c]):5}  {c:34} {champs[c]}")
print("\n== bytes per pool and type")
for (p, t), k in pools.most_common(25):
    print(f"{k:12}  {p}  {t}")
