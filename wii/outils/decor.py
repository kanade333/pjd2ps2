# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Decors, effets et cameras de 2nd et d'Extend -> fichier pour la Wii (gros-boutiste, listes d'affichage GX toutes faites).
Usage : python -X utf8 wii/outils/decor.py source.igb sortie.dcw     Structures : wii/jeu/scene.c
Regles : racine « Scene Root » = un decor ou un effet par enfant ; sinon tout le fichier est le numero 1."""
import os, re, struct, sys
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "outils")]
import igb, mat, modele, modele2, animation, textures
ID = tuple(float(i % 5 == 0) for i in range(16)); UV = 9; PAQUET = 48
def boule(pts):                                                  # -> centre, radius
    c = [(min(p[k] for p in pts) + max(p[k] for p in pts)) / 2 for k in range(3)]; return c, max(sum((x - y) ** 2 for x, y in zip(p, c)) for p in pts) ** .5
def suite(g, o, k):
    l = g.ref(o); return list(struct.iter_unpack(f"<{k}f", g.ref(l[4]).donnees[:4 * k * l[2]])) if l and l[2] else []
def temps(g, o):
    l = g.ref(o); return struct.unpack_from(f"<{l[2]}q", g.ref(l[4]).donnees) if l and l[2] else ()
def anime(g, s): return s is not None and s.classe == "igTransformSequence1_5" and s[11] >= 0 and bool(temps(g, s[11]))

class Tampon:
    def __init__(self): self.d = bytearray()
    def ajouter(self, b, a=4): self.d += bytes(-len(self.d) % a); p = len(self.d); self.d += b; return p

class Scene:
    def __init__(self, chemin, effets=False, un_seul=False, cameras=False, avec_objets=True, ailleurs=(), ecran=0, prise=ID, face=()):   # ecran: drawn for a camera so far in front of 0 0 0, and fixed to it; face: the effects that turn as a whole, around the vertical of 0 0 0, towards the eye
        self.dossier = os.path.dirname(chemin); self.ailleurs = ailleurs; self.ext = {}; self.g = self.fichier(os.path.basename(chemin)); self.cam_seules = cameras; self.avec_objets = avec_objets
        self.noeuds, self.pieces, self.groupes, self.couleurs, self.cameras, self.images, self.horloges = [], [], [], [], [], [], []
        self.fixes, self.coul, self.horloge, self.alertes, self.paquets = {}, {}, 0, [], {}
        info = self.g.infos("igSceneInfo")[0]; r = self.g.ref(info[5]); self.duree = info[9] / 1e9; self.pompes = self.pompes_de(self.g); self.angles = self.angles_de(self.g) if cameras else {}
        enf = [[e] for e in self.g.liste(self.g.ref(r[7]))] if r[2] == "Scene Root" and not un_seul else [[r]]
        for i, l in enumerate(enf, 1):
            p, n, c = len(self.pieces), len(self.noeuds), len(self.couleurs); self.fixes = {}; self.points = []; self.plein = False; self.durees = [0]
            pa = self.ajouter(-1, ID, None, 1) if i in face else -1
            for e in l: self.visite(e, {}, pa, (*ID[:14], -ecran, 1.0) if ecran else prise, None)
            self.groupes.append((p, len(self.pieces) - p, n, len(self.noeuds) - n, max(self.durees) / 1e9, 1 if ecran else self.couche() if effets else 2))
    def fichier(self, n):
        if n not in self.ext: self.ext[n] = igb.Igb(open(self.ou(n) or os.path.join(self.dossier, n), "rb").read())
        return self.ext[n]
    def ou(self, n): return next((f for d in (self.dossier, *self.ailleurs) if os.path.exists(f := os.path.join(d, n))), None)
    def couche(self):                                            # 1 fixed to the screen (nothing goes further than 27 there; the balloons of 47, tied to the stage, go to 53), 2 part of the stage, 0 else (as chansons.couche)
        axes = list(zip(*self.points)) or [(0,)] * 3; x, y, z = (sorted(a)[len(a) // 2] for a in axes)
        if max(axes[2]) <= .5 and -14 < z and min(axes[2]) > -30 and max(abs(x), abs(y)) <= abs(z) + .3: return 1
        return 2 if max(max(a) - min(a) for a in axes) > (19 if self.plein else 110) else 0
    def pompes_de(self, g): return {p[2]: g.ref(g.ref(p[6])[3]) for i in g.infos("igDataPumpInfo") for p in g.liste(g.ref(i[5])) if p[4] == "igColorAttr" and p[5] == "_color"}
    def angles_de(self, g):                                      # the zoom of the shots: camera name -> its animation (field of view, in degrees)
        return {i[2]: g.ref(g.ref(p[6])[3]) for i in g.infos("igDataPumpInfo") for p in g.liste(g.ref(i[5])) if p[4] == "igCamera" and p[5] == "_horizontalFieldOfView"}
    def noeud(self, parent, m):
        if m == ID: return parent
        if (parent, m) not in self.fixes: self.fixes[parent, m] = len(self.noeuds); self.noeuds.append((parent, m, None, 0))
        return self.fixes[parent, m]
    def ajouter(self, *n): self.noeuds.append(n); return len(self.noeuds) - 1
    def sequence(self, s, canaux): self.durees.append(s[18]); return (self.g, s, canaux, self.horloge)
    def visite(self, o, etat, parent, m, sq):
        g = self.g
        if not isinstance(o, igb.Objet): return
        if o.classe == "igActor": return self.acteur(o, etat, parent, m)
        if o.classe == "igSkin": return self.visite(g.ref(o[3]), etat, parent, m, sq)
        if o.est("igTransform"):
            s = g.ref(o[10]); a = anime(g, s)
            if o[9] == UV:
                etat = {**etat, "uv": self.ajouter(-1, tuple(o[8]), self.sequence(s, s[15]) if a else None, 8)}
            elif a: parent, m = self.ajouter(self.noeud(parent, m), ID, self.sequence(s, s[15]), 0), ID
            else: m = tuple(mat.mul(o[8], m)) if m != ID else tuple(o[8])
        elif o.est("igCamera"):
            self.cameras.append((self.noeud(parent, m), int((re.findall(r"\d+", o[2] or "") or [0])[0]), o[8], o[9], o[10], self.angles.get(o[2]))); return
        elif o.est("igBlendMatrixSelect") and sq:
            l = g.ref(o[10]); sq = {**sq, "palette": struct.unpack_from(f"<{l[2]}i", g.ref(l[4]).donnees)}
        elif o.est("igModelViewMatrixBoneSelect") and sq: sq = {**sq, "rigide": sq["os"][o[8]]}
        if o.est("igAttrSet"):
            etat = dict(etat); L = [a for a in g.liste(g.ref(o[8])) if isinstance(a, igb.Objet)]
            for a in L:
                if not a.est("igGeometryAttr2") and a.classe != "igMorphedGeometryAttr2": etat[a.classe] = a
            if not self.cam_seules:
                for a in L:
                    if a.est("igGeometryAttr2"): self.geometrie(o, a, etat, parent, m, sq)
        if o.est("igGroup") or o.est("igAttrSet"):
            for e in g.liste(g.ref(o[7])): self.visite(e, etat, parent, m, sq)
        if self.avec_objets and not self.horloge and o.get(2) and isinstance(o[2], str): self.objet(o[2], etat, parent, m)
    def objet(self, nom, etat, parent, m):                       # ef_candle00: the file ef_candle.igb hangs there
        if nom.startswith("RTS_00_c00_00O"): return              # song 42: a plain microphone the game leaves out, she already holds the one with the rose
        nom = {f"MKT_00_c00_00O_0{i}": f"MKT_00_c00_0{k}O" for i, k in ((3, 1), (4, 1), (5, 2), (6, 3), (7, 4))}.get(nom, nom)   # song 55: seven places all named after the first of its five objects; checked on the real picture
        t = re.fullmatch(r"((ef|obj)_\w+?|[A-Z0-9]{3}(_)\d\d_c\d\d_\d\dO)_?(\d\d)?", nom)
        f = t and next((x for z in (("_edit.igb", ".igb") if self.ailleurs else (".igb",)) for x in (nom + z, t[1] + z, t[1] + "AB"[int(t[4] or 0) // 2 % 2] + z, t[1] + "A" + z) if (z == ".igb" or self.ailleurs) and self.ou(x)), None)
        if not f: return
        garde = self.g, self.pompes, self.horloge; self.g = self.fichier(f); self.pompes = self.pompes_de(self.g); info = self.g.infos("igSceneInfo")[0]
        self.horloges.append((info[9] / 1e9, (len(self.horloges) * 1.37) % 5 if "candle" in nom else 0)); self.horloge = len(self.horloges)     # the sweeping beams of song 42 too: there and back in the 6.667 s of their file (two films of the real game)
        p = self.noeud(parent, m); mode = 4 if re.match("ef_(light(?!line)|pointlight)|obj_sun|MKT_00_c00_0[01]O", nom) else 1 if t[2] == "ef" or nom.startswith(("SIH_00_c00_00O", "RTS_00_c00_05O", "IRH_00_c00_00O")) else 0
        if mode: p = self.ajouter(p, ID, None, mode)
        self.visite(self.g.ref(info[5]), etat, p, ID, None); self.g, self.pompes, self.horloge = garde
    def acteur(self, o, etat, parent, m):
        g = self.g; c = g.ref(o[8]); skl = g.ref(c[3]) if c else None; app = g.ref(o[11]); racine = g.ref(app[3]) if app else None
        if skl is None or racine is None: return
        sq = animation.Squelette(g, skl); pistes = {}
        for e in g.liste(g.ref(c[6])) if g.ref(c[6]) else []:     # its animation states
            a = g.ref(e[2])
            if a is not None and a.est("igAnimation"):
                rang = {}
                for p in g.liste(g.ref(a[5])): rang[p[2]] = k = rang.get(p[2], -1) + 1; pistes.setdefault((p[2], k), p)     # several bones may have the same name: the real game always takes the first one that moves (the curtains of 59)
        t14 = o.get(14); t14 = tuple(t14) if isinstance(t14, tuple) and len(t14) == 16 else ID; base = self.noeud(parent, tuple(mat.mul(t14, m)) if t14 != ID else m); nos = []
        rang = {}
        for i, nom in enumerate(sq.noms):
            rang[nom] = k = rang.get(nom, -1) + 1; pa = nos[sq.parents[i]] if sq.parents[i] >= 0 else base; p = pistes.get((nom, 0)); s = g.ref(p[3]) if p is not None and p[3] >= 0 else None
            if anime(g, s):
                if not s[15] & 1: pa = self.ajouter(pa, tuple(mat.depuis_quat_trans((0, 0, 0, 1), sq.translations[i])), None, 0)
                nos.append(self.ajouter(pa, ID, self.sequence(s, s[15]), 0))
            else:
                tr = p[5] if p is not None and isinstance(p.get(5), tuple) and len(p[5]) == 3 and (any(p[5]) or nom == "karten4") else sq.translations[i]     # 0 0 0: it stays where the skeleton has it (the jets of water of song 61), except the front veil of song 57, the only piece fixed to such a bone
                nos.append(self.ajouter(pa, tuple(mat.depuis_quat_trans(p[4] if p is not None else (0, 0, 0, 1), tr)), None, 0))
        self.visite(racine, etat, base, ID, {"sq": sq, "os": nos, "palette": None, "rigide": None})
    def image(self, etat):
        t, s = etat.get("igTextureBindAttr"), etat.get("igTextureStateAttr")
        if t is None or (s is not None and not s[4]): return -1
        g = self.g; a = g.ref(t[4]); im = None
        if isinstance(a, igb.Externe):
            nom, f = a.chaines[a.valeurs[1]].split(" ")[0], a.chaines[a.valeurs[3]]
            try: g = self.fichier(os.path.basename(f)); im = next(i for i in g.objets("igImage") if os.path.basename(i[22] or "") == nom)
            except (OSError, StopIteration): self.alertes.append(f"image {nom} de {f}")
        elif a is not None: im = g.ref(a[12])
        if im is None: return -1
        k = next((k for k, (a, b) in enumerate(self.images) if a is g and b is im), None)
        if k is None: k = len(self.images); self.images.append((g, im))
        return k
    def couleur(self, etat):
        a = etat.get("igColorAttr")
        if a is None: return -1
        k = id(self.g), a.index, self.horloge
        if k not in self.coul:
            self.coul[k] = len(self.couleurs); s = self.pompes.get(a.index)
            if s is None: self.couleurs.append(((0,), [a[4]], 1, 0, 0))
            else: self.couleurs.append((temps(self.g, s[2]), suite(self.g, s[7], 4), s[4], s[3] / 1e9, self.horloge))
        s = self.pompes.get(a.index); self.durees.append(s[3] if s else 0); return self.coul[k]
    def geometrie(self, o, a, etat, parent, m, sq):
        g = self.g; pos, _, uv, coul, w = modele2.flux(g, g.ref(a[4])); n = len(pos)
        if not n: return
        ia = g.ref(a[5])
        if ia is not None and ia.classe == "igIndexArray" and ia[3]:
            d = g.ref(ia[2]).donnees; ix = struct.unpack_from(f"<{ia[3]}{'BHI'[{1: 0, 2: 1, 4: 2}[len(d) // ia[3]]]}", d); pos, uv, coul, w = ([x[i] for i in ix] if x else x for x in (pos, uv, coul, w)); n = len(pos)
        if a[7] == 4:
            l = g.ref(a[6]); lon = struct.unpack_from(f"<{l[3]}{ {8: 'B', 16: 'H', 32: 'I'}[l[4]] }", g.ref(l[2]).donnees)[:a[8]]
        elif a[7] == 3: lon = [3 * a[8]]
        else: self.alertes.append(f"primitive {a[7]}"); return
        if sum(lon) > n: self.alertes.append(f"{o[2]} : bandes {sum(lon)} / {n}"); return
        im = self.image(etat) if uv else -1; uv = uv or [(0, 0)] * n; b, q = etat.get("igBlendStateAttr"), etat.get("igBlendFunctionAttr"); mel = 0
        if b is not None and b[4] and q is not None: mel = 4 if q[6] == 2 else {(4, 5): 1, (4, 1): 2, (1, 1): 3}.get((q[4], q[5]), 1)
        fa = etat.get("igCullFaceAttr"); faces = int(fa is not None and bool(fa[4])); envers = faces and fa[5] == 1; at, af = etat.get("igAlphaStateAttr"), etat.get("igAlphaFunctionAttr")
        test = int(af[5] * 255) if at is not None and at[4] and af is not None else -1; c = self.couleur(etat) if coul is None else -1
        coul = coul or [b"\xff" * 4] * n; peau = None; self.plein |= not mel; nd = sq["rigide"] if sq and sq["rigide"] is not None else self.noeud(parent, m)
        if w is not None and sq and sq["palette"]:
            mats, som = [], []
            for i, v in enumerate(w):
                p, js = v if isinstance(v[0], tuple) else (v, range(len(v))); f = []
                for j, x in zip(js, p):
                    if x > .004 and j < len(sq["palette"]):
                        bm = sq["palette"][j]
                        if bm not in mats: mats.append(bm)
                        f.append((mats.index(bm), x))
                f = sorted(f, key=lambda x: -x[1])[:4] or [(0, 1)]; s = sum(x for _, x in f); f += [(0, 0)] * (4 - len(f))
                som.append(struct.pack(">5f4s4B4f", *pos[i], *uv[i], bytes(coul[i]), *(x for x, _ in f), *(x / s for _, x in f)))
            if not mats: mats = [sq["palette"][0]]
            z = sq["sq"]; tri = modele.bandes_en_triangles(lon, pos) if a[7] == 4 else list(range(lon[0]))
            if envers: tri = [x for i in range(0, len(tri), 3) for x in (tri[i], tri[i + 2], tri[i + 1])]
            peau = [(sq["os"][z.bm.index(x)], z.inverses[x]) for x in mats], b"".join(som), n, tri; dl = b""
        else:
            B, k, v = [], 0, [struct.pack(">3f4s2f", *pos[i], bytes(coul[i]), *uv[i]) for i in range(n)]
            if a[7] == 3: lon = [min(PAQUET, lon[0] - i) for i in range(0, lon[0], PAQUET)]
            for x in lon:
                if x >= 3:
                    w_ = list(range(k, k + x))
                    if envers: w_ = w_[:1] + w_ if a[7] == 4 else [w_[i + j] for i in range(0, x, 3) for j in (0, 2, 1)]   # its front is hidden, not its back (one stage, song 91): turned over
                    B.append((struct.pack(">BH", 0x99 if a[7] == 4 else 0x91, len(w_)) + b"".join(v[i] for i in w_), [pos[i] for i in w_]))
                k += x
            dl = self.empaqueter(B); n = sum(len(p) for _, p in B)
        ce, ray = boule(pos); self.points += self.places(pos[::max(1, n // 24)] , nd)
        self.pieces.append((im, nd, c, bytes(dl), n, mel, faces, etat.get("uv", -1), ce, ray, test, peau))
    def empaqueter(self, bandes):                                # strips (bytes, points) -> one display list, in packets of a few strips that begin on 32 bytes, each with its sphere: the game sorts only the triangles of those at the edge (scene.c, amputer)
        dl, P, b, pts = bytearray(), [], bytearray(), []
        for i, (o, p) in enumerate(bandes):
            b += o; pts += p
            if i + 1 == len(bandes) or len(pts) + len(bandes[i + 1][1]) > PAQUET + 8: b += bytes(-len(b) % 32); c, r = boule(pts); P.append((len(dl), len(b), len(pts), *c, r)); dl += b; b, pts = bytearray(), []
        dl = bytes(dl)
        if len(P) > 1: self.paquets[dl] = P
        return dl
    def places(self, pts, nd):                                   # where these points are in the middle of the animation, for couche
        while nd >= 0:
            pa, m, s, _ = self.noeuds[nd]; m = list(m)
            if s:
                g, q, can, _ = s
                for ch, bit, ou in (4, 8, (0, 5, 10)), (2, 1, (12, 13, 14)):
                    v = suite(g, q[ch], 3) if can & bit else ()
                    if v:
                        for x, y in zip(ou, v[len(v) // 2]): m[x] = y
            pts = [mat.point(p, m) for p in pts]; nd = pa
        return pts
    # ---- writing ----
    def seq(self, t, s):
        g, s, can, h = s; T = temps(g, s[11]); n = len(T); L = [suite(g, s[2 + k], c) if can & b else [] for k, (c, b) in enumerate(((3, 1), (4, 6), (3, 8)))]
        C = [suite(g, s[12 + k], 3) if can & b else [] for k, b in enumerate((1, 6, 8))]; it = list(bytes(s[16])[:3])
        for k, b in enumerate((1, 6, 8)):
            if can & b and len(L[k]) != n: can &= ~b; self.alertes.append(f"canal {k} : {len(L[k])} valeurs pour {n} cles")
            if can & b and it[k] == 2 and len(C[k]) < 2 * n - 2: it[k] = 1
        if self.cam_seules and can & 2 and L[1] and all(x * z + y * w > .4999999 for x, y, z, w in L[1]): L[1] = [(-x, y, -z, w) for x, y, z, w in L[1]]     # a camera turned by exactly 90 degrees all along: the real game tilts it the other way (37, 160 s; the only one of the 76 songs)
        pl = lambda v: t.ajouter(b"".join(struct.pack(f">{len(x)}f", *x) for x in v)) if v else 0
        return struct.pack(">I4BI5f8I", n, can, *it, s[8], s[18] / 1e9, s[17] / 1e9, *s[10], pl([[x / 1e9] for x in T]), *(pl(v) for v in L), *(pl(v) for v in C), h)
    def ecrire(self, sortie):
        t = Tampon(); t.d += bytes(64); T = [(textures.image(g, i)) for g, i in self.images]
        o_tex, o_n, o_p = t.ajouter(bytes(16 * len(T))), t.ajouter(bytes(80 * len(self.noeuds))), t.ajouter(bytes(64 * len(self.pieces)))
        o_g = t.ajouter(b"".join(struct.pack(">4IfI", *x) for x in self.groupes)); o_c = t.ajouter(bytes(64 * len(self.couleurs)))
        o_cam = t.ajouter(bytes(40 * len(self.cameras))); o_h = t.ajouter(b"".join(struct.pack(">2f", *x) for x in self.horloges))
        for i, (L, H, px) in enumerate(T):
            if min(L, H) >= 1:
                b, niv = gx(L, H, px); struct.pack_into(">2H2I", t.d, o_tex + 16 * i, L, H, t.ajouter(b, 32), niv)
        for i, (pa, m, s, pan) in enumerate(self.noeuds):
            o = t.ajouter(self.seq(t, s)) if s else 0; struct.pack_into(">16fi2I", t.d, o_n + 80 * i, *m, pa, o, pan)
        for i, (T2, v, mode, du, h) in enumerate(self.couleurs):
            struct.pack_into(">I4BI5f8I", t.d, o_c + 64 * i, len(T2), 16, 1, 1, 1, mode, du, 0, 0, 0, 0, t.ajouter(struct.pack(f">{len(T2)}f", *(x / 1e9 for x in T2))), 0, t.ajouter(b"".join(struct.pack(">4f", *x) for x in v)), 0, 0, 0, 0, h)
        for i, (nd, num, fov, pres, loin, a) in enumerate(self.cameras):
            T2, v = (temps(self.g, a[2]), [x[0] for x in suite(self.g, a[7], 1)]) if a is not None else ((), ())
            if not v or len(v) != len(T2) or max(v) - min(v) < .001: fov, T2, v = v[0] if v else fov, (), ()
            struct.pack_into(">2i3f2If2I", t.d, o_cam + 40 * i, nd, num, fov, pres, loin, len(v), a[4] if v else 0, a[3] / 1e9 if v else 0, t.ajouter(struct.pack(f">{len(v)}f", *(x / 1e9 for x in T2))) if v else 0, t.ajouter(struct.pack(f">{len(v)}f", *v)) if v else 0)
        deja = {}
        for i, (im, nd, c, dl, n, mel, faces, uvn, ce, ray, test, peau) in enumerate(self.pieces):
            op = 0
            if peau:
                M, so, ns, tri = peau; om = t.ajouter(b"".join(struct.pack(">i16f", x, *y) for x, y in M)); os_ = t.ajouter(so); oi = t.ajouter(struct.pack(f">{len(tri)}H", *tri)); op = t.ajouter(struct.pack(">6I", len(M), om, ns, os_, len(tri), oi))
            if dl not in deja: o, P = t.ajouter(dl, 32) if dl else 0, self.paquets.get(dl, ()); deja[dl] = o, len(P), t.ajouter(b"".join(struct.pack(">3I4fI", o + d, *x, 0) for d, *x in P)) if P else 0
            o, *P = deja[dl]; struct.pack_into(">3i3I4bi4f4I", t.d, o_p + 64 * i, im, nd, c, o, len(dl), n, mel, faces, 0, 0, uvn, *ce, ray * (1.6 if peau else 1), op, test & 0xffffffff, *P)
        t.ajouter(b"", 32)
        struct.pack_into(">4s13If", t.d, 0, b"DCW1", len(t.d), len(T), o_tex, len(self.noeuds), o_n, len(self.pieces), o_p, len(self.groupes), o_g, len(self.couleurs), o_c, len(self.cameras), o_cam, self.duree); struct.pack_into(">I", t.d, 60, o_h)
        open(sortie, "wb").write(t.d); return len(t.d)

def tuiles(L, H, p):
    """RGBA rows -> the 4 x 4 tiles of an RGBA8 texture: 16 times alpha and red, then 16 times green and blue. Beyond the picture, its edge again"""
    if L % 4: p = b"".join(p[4 * L * y:4 * L * (y + 1)] + p[4 * L * (y + 1) - 4:4 * L * (y + 1)] * (-L % 4) for y in range(H)); L += -L % 4
    if H % 4: p = p + p[-4 * L:] * (-H % 4); H += -H % 4
    r = bytearray(4 * L * H); l = 4 * L
    for j in range(4):
        q = b"".join(p[l * y:l * y + l] for y in range(j, H, 4))         # the rows j of all the tiles
        for i in range(4):
            for c, o in (3, 0), (0, 1), (1, 32), (2, 33): r[o + 2 * (4 * j + i)::64] = q[4 * i + c::16]
    return r
def moitie(L, H, p):
    """The picture twice smaller, both sides even: each colour counts as much as it is opaque"""
    l, h = L // 2, H // 2; n = l * h; haut, bas = (b"".join(p[4 * L * y:4 * L * y + 4 * L] for y in range(j, H, 2)) for j in (0, 1)); r = bytearray(4 * n)
    P = [[q[4 * i + c::8] for q in (haut, bas) for i in (0, 1)] for c in range(4)]; masque = int.from_bytes(b"\xff\0" * n, "little")
    for c in range(4):                                             # the plain average, all the pixels at once: each on 16 bits of a very long number
        s = 0
        for x in P[c]: d = bytearray(2 * n); d[::2] = x; s += int.from_bytes(d, "little")
        r[c::4] = (s >> 2 & masque).to_bytes(2 * n, "little")[::2]
    A = P[3]
    if not A[0] == A[1] == A[2] == A[3]:                           # the same thing as long as the four are equally opaque; one by one otherwise
        for k, (a, b, c, d) in enumerate(zip(*A)):
            if a != b or a != c or a != d:
                s = a + b + c + d
                for m in 0, 1, 2: w, x, y, z = P[m]; r[4 * k + m] = (w[k] * a + x[k] * b + y[k] * c + z[k] * d) // s
    return l, h, bytes(r)
def gx(L, H, p, mip=True):
    """RGBA8 tiles, with smaller and smaller copies when both sides are powers of two (steadier picture from afar)"""
    r = bytearray(); niv = 0; p2 = L & L - 1 == 0 and H & H - 1 == 0; p = bytes(p)
    if len(p) != 4 * L * H: raise ValueError(f"picture {L} x {H}: {len(p)} bytes")
    while True:
        r += tuiles(L, H, p)
        if not (mip and p2 and min(L, H) >= 16 and niv < 4): return bytes(r), niv
        L, H, p = moitie(L, H, p); niv += 1
if __name__ == "__main__":
    s = Scene(sys.argv[1], effets="pve_" in sys.argv[1]); n = s.ecrire(sys.argv[2])
    print(n >> 10, "Ko", len(s.pieces), "pieces", sum(p[4] for p in s.pieces), "sommets", len(s.images), "textures", len(s.noeuds), "noeuds", len(s.groupes), "groupes", [(round(x[4], 1), x[5]) for x in s.groupes], len(s.cameras), "cameras", s.alertes[:5])
