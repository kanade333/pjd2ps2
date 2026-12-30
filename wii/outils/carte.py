# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""A song sheet of ours -> a creation of the level editor, put on the disc (u_cNN.bin; the game lists it with those of the player).
  python -X utf8 wii/outils/carte.py          every wii/perso/*.map -> wii/obj/edition/     (wii/perso: a folder of your own, not supplied)
The sheet: "field value" (titre, auteur, etoiles, module, air: the audio sheet of wii/perso, fin: last bar), then
  [scene]  bar[.beat]  decor N | effet N [beats [speed]] | danse N [speed or auto [blend]] | visage N | bouche N | regard N force | cligne N | objet N hand
           | place side height depth turn [> side height depth turn beats] | camera side height depth around above distance [> the same six, beats]
           | chance beats | paroles colour beats text        (the numbers are those shown by the editor; perso B: "B:danse 4")
  [notes]  bar, four groups of four sixteenths (t o x c, a b v h q arrows, < > arrows to the side, - hold), then a figure"""
import glob, math, os, re, struct, sys
TIC, S = 12, "wii/obj/edition/"
P = dict(tempo=0, chance=1, note=2, camera=3, decor=4, effet=5, paroles=6, place=7, danse=8, objet=9, visage=10, bouche=11, regard=12, cligne=13, visible=14, ombre=15)
T = {"t": 0, "o": 1, "x": 2, "c": 3, "a": 4, "b": 5, "v": 6, "h": 7, "q": 6, ">": 5, "<": 7}
def figure(nom, u, n):                      # u: beat inside the bar; -> x, y, angle it comes from
    m = re.fullmatch(r"(\w+)-([gd])([<>])", nom); f, cote, sens = m.groups(); x0 = 60 if cote == "g" else 228; v = u / 4 if sens == ">" else 1 - u / 4; x = x0 + 192 * v
    y = {"haut": 72, "milieu": 126, "bas": 180, "monte": 180 - 108 * u / 4, "descend": 72 + 108 * u / 4, "arc": 168 - 84 * math.sin(math.pi * u / 4), "bol": 84 + 84 * math.sin(math.pi * u / 4), "zig": 96 if int(u * 2) & 1 else 156}[f]
    a = 0 if y > 130 else 180; return round(x), round(y), a + (12 if (cote == "g") == (a == 180) else -12)
def vitesse(n, bpm):                        # the speed at which this dance lasts a whole number of double beats
    d = open(f"{S}e_d{n:03d}.dan", "rb").read(16); s = struct.unpack_from(">I", d, 12)[0] / 30; t = 120 / bpm; k = max(1, round(s / t)); return max(60, min(150, round(100 * s / (k * t))))
def carte(chemin, sortie, airs):
    c, part, E, L = {"etoiles": "5", "module": "00_000"}, "", [], open(chemin, encoding="utf8").read().splitlines(); listes = {g: [] for g in ("danse", "objet", "decor", "effet")}
    lignes = {"scene": [], "notes": []}
    for l in L:
        l = l.split("#")[0].rstrip()
        if not l: continue
        if l[0] == "[": part = l[1:-1]
        elif part: lignes[part].append(l)
        else: k, _, v = l.partition(" "); c[k] = v.strip()
    son = dict(l.split(None, 1) for l in open(f"wii/perso/{c['air']}.txt", encoding="utf8").read().splitlines() if l.strip()); bpm = float(son["bpm"]); num = airs[c["air"]]
    def poser(t, d, p, *v): assert len(v) <= 14 and all(-32768 <= x < 32768 for x in v), (t, p, v); E.append((t, p, d, list(v) + [0] * (14 - len(v))))
    def garder(g, n): n not in listes[g] and listes[g].append(n); return n
    poser(0, 0, 0, round(bpm * 10), 4); fin = int(c["fin"]) * 48
    for l in lignes["scene"]:
        ou, mot, *a = l.split(); m, _, b = ou.partition("."); t = (int(m) - 1) * 48 + round((float(b or 1) - 1) * TIC) if b != "" or not _ else 0; w = 0
        if mot[:2] == "B:": w, mot = 9, mot[2:]
        n = [float(x) for x in a if re.fullmatch(r"-?[\d.]+", x)]; q = P[mot] + (w if P[mot] >= 7 else 0); r = lambda v, k: [round(x * k) for x in v]
        if mot == "decor": poser(t, 0, q, -2 if a[0] == "blanc" else -1 if a[0] == "noir" else garder("decor", int(a[0]) - 1))
        elif mot == "effet": poser(t, round(n[1] * TIC) if len(n) > 1 else 0, q, -1 if a[0] == "rien" else garder("effet", int(a[0]) - 1), int(n[2]) if len(n) > 2 else 100)
        elif mot == "danse": i = garder("danse", int(a[0]) - 1); poser(t, 0, q, i, vitesse(i, bpm) if len(a) < 2 or a[1] == "auto" else int(a[1]), 0, int(a[2]) if len(a) > 2 else 6)
        elif mot == "objet": poser(t, 0, q, -1 if a[0] == "rien" else garder("objet", int(a[0]) - 1), int(a[1]) if len(a) > 1 else 1)
        elif mot == "camera": f = lambda v: r(v[:3], 100) + r(v[3:5], 10) + r(v[5:6], 100); u = f(n[:6]); poser(t, round(n[12] * TIC) if len(n) > 6 else 0, q, *u, *(f(n[6:12]) if len(n) > 6 else u), 50, 0)
        elif mot == "place": f = lambda v: r(v[:3], 100) + r(v[3:4], 10); u = f(n[:4]); poser(t, round(n[8] * TIC) if len(n) > 4 else 0, q, *u, *(f(n[4:8]) if len(n) > 4 else u))
        elif mot == "chance": poser(t, round(n[0] * TIC), q)
        elif mot == "paroles": z = " ".join(a[2:]).encode("ascii", "replace")[:26].ljust(26, b"\0"); poser(t, round(n[1] * TIC), q, int(n[0]), *struct.unpack(">13h", z))
        else: poser(t, 0, q, *(int(x) - (mot in ("visage", "bouche", "regard") and k == 0) for k, x in enumerate(n)))
    tenue = None; N = []
    for l in lignes["notes"]:
        z = l.split(); m, cases, f = int(z[0]), "".join(z[1:5]), z[5]; assert len(cases) == 16, l
        for i, k in enumerate(cases):
            t = (m - 1) * 48 + i * 3
            if k == "-":
                if N and N[-1][3] == t: N[-1][3] = t + 3; N[-1][2] = t + 3 - N[-1][0]
            elif k != ".": x, y, a = figure(f, i / 4, m); N.append([t, T[k], 0, t + 3, x, y, a])
            if N and k != "-" and N[-1][3] == t: N[-1][3] = -1
    pris = []
    for i, (t, k, d, _, x, y, a) in enumerate(N):
        assert t >= 48 and t < fin, ("note", t); suiv = N[i + 1][0] if i + 1 < len(N) else fin
        if d: d = min(d, suiv - 6); d = d // 6 * 6
        if d >= TIC: poser(t, d, 2, 8 + (k & 3), x, y, a * 10)
        else: poser(t, 0, 2, k, x, y, a * 10)
    E.sort(key=lambda e: (e[0], e[1])); cles = [(e[0], e[1]) for e in E]; assert len(set(cles)) == len(cles), [k for k in cles if cles.count(k) > 1][:5]
    g = [listes[k] for k in ("danse", "objet", "decor", "effet")]; assert all(len(v) <= m for v, m in zip(g, (30, 10, 20, 10))) and len(E) <= 3200
    poids = sum((os.path.getsize(S + f % i) + 4095) // 4096 for v, f in zip(g, ("e_d%03d.dan", "e_o%02d.dcw", "e_f%03d.dcw", "e_e%02d.dcw")) for i in v); assert poids <= 6000, poids
    b = lambda s, n: s.encode("ascii", "replace")[:n - 1].ljust(n, b"\0")
    r = struct.pack(">I", 1) + b(c["titre"], 32) + b(c.get("auteur", ""), 24) + b(c["module"], 8) + b(c.get("module2", ""), 8) + bytes([num, int(c["etoiles"]), int(c.get("bruit", 0)), *map(len, g), 0])
    r += struct.pack(">hHI", int(son.get("decalage", 0)), fin, 0) + bytes(8) + b"".join(bytes(v).ljust(32, b"\0") for v in g) + struct.pack(">I", len(E)) + b"".join(struct.pack(">HHBx14h", t, d, p, *v) for t, p, d, v in E)
    h = 2166136261
    for x in r: h = (h ^ x) * 16777619 & 0xFFFFFFFF
    open(sortie, "wb").write(b"CRE1" + struct.pack(">I", h) + r); print(os.path.basename(chemin), "->", sortie, len(E), "elements,", sum(e[1] == 2 for e in E), "notes, memory", poids, "listes", [len(v) for v in g])
def tout():
    noms = [os.path.splitext(os.path.basename(f))[0] for f in sorted(glob.glob("wii/perso/*.txt"))]; airs = {n: 12 + i for i, n in enumerate(noms)}
    for i, f in enumerate(sorted(glob.glob("wii/perso/*.map"))): carte(f, f"{S}u_c{i:02d}.bin", airs)
if __name__ == "__main__": tout()
