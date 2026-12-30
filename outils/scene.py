# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Converts an Alchemy scene (stage, effect, item, notes, cameras) into a file ready for the PS2.

  python -I -X utf8 scene.py scene.igb output.scn

A scene is a list of nodes (fixed or animated matrix) and of textured pieces, in the drawing order
of the game. Each child of the root forms a group that can be drawn alone: a stage or an effect of the script.
The objects of a stage (particles, candles...) are separate files, attached to its nodes by name.
The structures match ps2/src/formats.h.
"""
import os
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import igb
import mat
from exporter_ps2 import MSCAL_DECOR, NOP, PAR_BANDE, PAR_LISTE, ST_1_1, ST_3_1, Tampon, giftag, paquet, texture, unpack
from modele import bandes_en_triangles

IDENTITE = tuple(float(i % 5 == 0) for i in range(16))
SANS, NORMAL, ADDITIF = 0, 1, 2
CIBLE_TEXTURE = 9  # igTransform whose matrix moves the texture, not the vertices
NOEUD_UV = 8
UV_MAX = 2048        # the GS only counts texels from -2048 to 2047, repeats included
PAQUET_QWC = 124   # a full packet, in 16-byte units


def _suite(g, o, k):
    """Contents of an igVec3fList, igVec4fList, igQuaternionfList..."""
    l = g.ref(o)
    return list(struct.iter_unpack(f"<{k}f", g.ref(l[4]).donnees[:4 * k * l[2]])) if l and l[2] else []


def _temps(g, o):
    l = g.ref(o)
    return struct.unpack_from(f"<{l[2]}q", g.ref(l[4]).donnees) if l[2] else ()


def paquets(sommets, melange, texturee):
    """Vertices (xyz, integer uv, color, flag) -> VIF1 packets. Flag: 1 = no triangle, 0x20 = reverse winding."""
    prim = 4 | melange << 6
    r = b""
    for k in range(0, len(sommets), PAR_BANDE):
        s = sommets[k:k + PAR_BANDE]
        n = len(s)
        p = NOP + NOP + ST_1_1 + unpack("V4_32", 1, 0) + giftag(n, prim, texturee)
        p += NOP + NOP + ST_3_1 + unpack("V4_32", n, 1) + b"".join(struct.pack("<3fI", *x[0], x[3]) for x in s)
        p += unpack("V2_16", n, 2) + b"".join(struct.pack("<2h", *x[1]) for x in s)
        p += unpack("V4_8", n, 3, 1) + b"".join(x[2] for x in s) + MSCAL_DECOR
        p += NOP * (-len(p) // 4 % 4)
        assert n < PAR_BANDE or len(p) == PAQUET_QWC * 16
        r += p
    return r


def sphere(points):
    """-> center and radius of a sphere that contains them"""
    c = [(min(p[k] for p in points) + max(p[k] for p in points)) / 2 for k in range(3)]
    return *c, max(sum((x - y) ** 2 for x, y in zip(p, c)) for p in points) ** 0.5


def boite(points):
    """-> center (x, y, z, 1) and half sizes (x, y, z, 0) of the box that contains them"""
    lo, hi = [min(p[k] for p in points) for k in range(3)], [max(p[k] for p in points) for k in range(3)]
    return struct.pack("<8f", *((a + b) / 2 for a, b in zip(lo, hi)), 1, *((b - a) / 2 * 1.0001 for a, b in zip(lo, hi)), 0)


def paquets_peau(sommets, longueurs, melange, faces):
    """Vertices (xyz, uv, matrices, weight of the first one, color) -> VIF1 packets for the skinning microcode"""
    if faces:  # back faces are culled triangle by triangle
        s = [sommets[i] for i in bandes_en_triangles(longueurs, [x[0] for x in sommets])]
        return b"".join(paquet(3 | melange << 6, s[k:k + PAR_LISTE]) for k in range(0, len(s), PAR_LISTE))
    r, base = b"", 0
    for n in longueurs:
        r += b"".join(paquet(4 | melange << 6, sommets[k:min(k + PAR_BANDE, base + n)])
                      for k in range(base, base + max(n - 2, 1), PAR_BANDE - 2))  # 2 vertices repeated
        base += n
    return r


OS_MAX = 8          # matrices of a skinned piece (PeauFichier)


def partager(sommets, longueurs, faces):
    """A skinned piece moved by too many bones -> [(its bones, vertices, strips)], with OS_MAX bones at most each: every strip is cut
    where one bone too many would come in, and its parts go with those that use the same ones"""
    if faces:
        sommets, longueurs = [sommets[i] for i in bandes_en_triangles(longueurs, [x[0] for x in sommets])], None
        longueurs = [3] * (len(sommets) // 3)
    utiles = lambda x: {x[2][0]} | ({x[2][1]} if x[3] < 1 else set())
    morceaux, base = [], 0
    for n in longueurs:
        debut, os_ = base, set()
        for i in range(base, base + n):
            if len(os_ | utiles(sommets[i])) > OS_MAX:
                morceaux.append((os_, debut, i))
                debut = i - 2               # the next triangle needs the last two vertices again
                os_ = set().union(*(utiles(sommets[k]) for k in range(debut, i)))
            os_ = os_ | utiles(sommets[i])
        morceaux.append((os_, debut, base + n))
        base += n
    r = []
    for os_, a, b in morceaux:
        if b - a < 3:
            continue
        g = min((g for g in r if len(g[0] | os_) <= OS_MAX), key=lambda g: len(g[0] | os_) - len(g[0]), default=None)
        if g is None:
            g = [set(), [], []]
            r.append(g)
        g[0] |= os_
        g[1] += sommets[a:b]
        g[2].append(b - a)
    return [(sorted(o), s, l) for o, s, l in r]


def bandes(longueurs):
    """Sequence of (vertex, flag): strips joined end to end, cut again to fit in the packets."""
    r, base = [], 0
    for n in longueurs:
        i = 0
        while n >= 3 and i < n - 2:
            libre = PAR_BANDE - len(r) % PAR_BANDE
            if libre < 3:  # no room for a triangle: fill up with dummy vertices
                r += [(base + i, 1)] * libre
                libre = PAR_BANDE
            k = min(n - i, libre)
            r += [(base + i + j, 1 if j < 2 else (i + j & 1) << 5) for j in range(k)]
            i += k - 2
        base += n
    return r


def recouper(triangles, taille):
    """Triangles [(xyz, uv, color) x 3] whose texture repeats too much -> triangles that are small enough, each one recentered.
    Every side that is too long is cut in the middle: two neighbors cut their common side at the same place."""
    r, pile = [], triangles[::-1]
    long = lambda a, b: any(abs(x - y) * t > UV_MAX for x, y, t in zip(a[1], b[1], taille))
    milieu = lambda a, b: (tuple((x + y) / 2 for x, y in zip(a[0], b[0])), tuple((x + y) / 2 for x, y in zip(a[1], b[1])),
                           bytes((x + y) // 2 for x, y in zip(a[2], b[2])))
    while pile:
        if len(r) + len(pile) > 50000:          # the largest piece of the game gives 1,254: the coordinates are damaged
            raise ValueError("texture coordinates")
        t = pile.pop()
        k = next((k for k in range(3) if long(t[k], t[(k + 1) % 3])), None)
        if k is None:
            d = [int((min(s[1][j] for s in t) + max(s[1][j] for s in t)) // 2) for j in (0, 1)]
            r += [(p, (u - d[0], v - d[1]), c) for p, (u, v), c in t]
        else:
            a, b, c = t[k], t[(k + 1) % 3], t[(k + 2) % 3]
            m = milieu(a, b)
            pile += [(m, b, c), (a, m, c)]
    return r


def couleurs_de(g, numeros=None):
    """Sources of the animated colors: [2] times, [3] duration in ns, [4] 0 loops, 1 stops, [7] values. numeros: as in _pompes_de"""
    return list(Scene._pompes_de(None, g, numeros).values())


class Scene:
    """un_groupe: the whole scene forms group 0. table: (pump, pump, duration) of each group, -1 = none.
    objets: {"decor": group, "noeud": name, "fichier": name, "panneau": mode or None, "decalage": seconds}"""

    def __init__(self, g, dossier, un_groupe=False, table=None, objets=()):
        self.g, self.dossier, self.horloge = g, dossier, 0
        self.noeuds, self.pieces, self.groupes, self.couleurs, self.cameras = [], [], [], [], []
        self.images, self._couleur, self._fixe, self._ext = [], {}, {}, {}
        self.horloges = []  # (duration, offset) of the objects
        self.os = {}        # skin matrix -> (node of the bone, inverse of its base pose)
        self.rangs = {}     # piece -> rank imposed among the transparent ones (added songs)
        info, racine, etat = self._ouvrir()
        self.duree = info[9] / 1e9
        enfants = g.liste(g.ref(racine[7]))
        groupes = [enfants] if un_groupe else [[e] for e in enfants]
        self.manquants = []  # anchors not found
        for i, liste in enumerate(groupes):
            p, n = len(self.pieces), len(self.noeuds)
            self._fixe = {}
            self.pompes = self._pompes_de(g, {x for x in table[i][:2] if x >= 0} if table else None)
            self.objets = {}
            for o in objets:
                if o["decor"] == i:
                    self.objets.setdefault(o["noeud"], []).append(o)
            for e in liste:
                self._visite(e, etat, -1, IDENTITE)
            self.manquants += [(i, x) for x in self.objets]
            self.groupes.append((p, len(self.pieces) - p, n, len(self.noeuds) - n, table[i][2] if table else self.duree,
                                 liste[0][2] or "" if len(liste) == 1 else ""))

    def _ouvrir(self):
        """-> igSceneInfo, root and attributes of the root of the current file"""
        g = self.g
        info = next(o for o in g.liste(g.ref(g.racine)) if isinstance(o, igb.Objet) and o.est("igSceneInfo"))
        racine = g.ref(info[5])
        return info, racine, self._etat(racine, {}) if racine.est("igAttrSet") else {}

    def _pompes_de(self, g, numeros=None):
        """Animated color attributes -> source. numeros: active igDataPumpInfo, None = all"""
        r = {}
        for k, i in enumerate(g.infos("igDataPumpInfo")):
            if numeros is None or k in numeros:
                for p in g.liste(g.ref(i[5])):
                    if p[4] == "igColorAttr" and p[5] == "_color":
                        r[p[2]] = g.ref(g.ref(p[6])[3])
        return r

    def _fichier(self, nom):
        if nom not in self._ext:
            self._ext[nom] = igb.ouvrir(os.path.join(self.dossier, nom))
        return self._ext[nom]

    def _objet(self, o, etat, parent, m):
        """Attaches an object: it has its own clock and can always face the camera"""
        garde = self.g, self.pompes, self.horloge, self.objets
        self.g, self.objets = self._fichier(o["fichier"]), {}
        self.pompes = self._pompes_de(self.g)
        info, racine, propre = self._ouvrir()
        self.horloges.append((info[9] / 1e9, o["decalage"]))
        self.horloge = len(self.horloges)
        if o["panneau"] is not None:
            parent = self._noeud(parent, m)
            self.noeuds.append((parent, IDENTITE, None, 1 + o["panneau"], 0))
            parent, m = len(self.noeuds) - 1, IDENTITE
        for e in self.g.liste(self.g.ref(racine[7])):
            self._visite(e, {**etat, **propre}, parent, m)
        self.g, self.pompes, self.horloge, self.objets = garde

    def _etat(self, o, etat):
        etat = dict(etat)
        for a in self.g.liste(self.g.ref(o[8])):
            if isinstance(a, igb.Objet) and not a.est("igGeometryAttr1_5"):
                etat[a.classe] = a
        return etat

    def _noeud(self, parent, m):
        """Number of the fixed node `m` attached to `parent`"""
        if m == IDENTITE:
            return parent
        if (parent, m) not in self._fixe:
            self._fixe[parent, m] = len(self.noeuds)
            self.noeuds.append((parent, m, None, 0, 0))
        return self._fixe[parent, m]

    def _visite(self, o, etat, parent, m):
        g = self.g
        if not isinstance(o, igb.Objet):
            return
        if o.est("igTransform"):
            s = g.ref(o[10])
            anime = s is not None and s.est("igTransformSequence1_5") and s[11] >= 0 and _temps(g, s[11])
            if o[9] == CIBLE_TEXTURE:
                # a fixed scale goes into the UVs: only a scroll remains, and its integer part can be removed
                echelle = self._echelle(s) if anime else (1, 1) if tuple(o[8][:12]) == IDENTITE[:12] else None
                etat = {**etat, "uv": (len(self.noeuds), echelle)}
                self.noeuds.append((-1, tuple(o[8]), (g, s, s[15] & 1 if echelle else s[15]) if anime else None, NOEUD_UV, self.horloge))
            elif anime:
                p = self._noeud(parent, m)
                parent, m = len(self.noeuds), IDENTITE
                self.noeuds.append((p, IDENTITE, (g, s, s[15]), 0, self.horloge))
            else:
                m = tuple(mat.mul(o[8], m)) if m != IDENTITE else tuple(o[8])
            if o.est("igJoint"):
                self.os[id(g), self.horloge, o[12]] = self._noeud(parent, m), tuple(o[11])
        elif o.est("igCamera"):
            numero = int("".join(c for c in o[2] if c.isdigit()) or 0)
            self.cameras.append((self._noeud(parent, m), numero, o[8], o[9], o[10]))
            return
        elif o.est("igAttrSet"):
            etat = self._etat(o, etat)
            for a in g.liste(g.ref(o[8])):
                if isinstance(a, igb.Objet) and a.est("igGeometryAttr1_5"):
                    self._geometrie(o, a, etat, self._noeud(parent, m))
        if o.est("igGroup"):
            for e in g.liste(g.ref(o[7])):
                self._visite(e, etat, parent, m)
        for x in self.objets.pop(o[2], ()):
            self._objet(x, etat, parent, m)

    def _echelle(self, s):
        """Scale (u, v) of a texture that otherwise only scrolls; None if it rotates or changes size"""
        tours = _suite(self.g, s[3], 4) if s[15] & 6 else ()
        e = _suite(self.g, s[4], 3) if s[15] & 8 else [(1, 1, 1)]
        if any(max(map(abs, q[:3])) > 1e-5 for q in tours) or any(abs(x - y) > 1e-5 for v in e for x, y in zip(v, e[0])):
            return None
        return e[0][:2]

    def _image(self, etat):
        t = etat.get("igTextureBindAttr")
        s = etat.get("igTextureStateAttr")
        if t is None or (s is not None and not s[4]):
            return -1
        g, a = self.g, self.g.ref(t[4])
        if isinstance(a, igb.Externe):  # 'maru.png 0 1 1 ...' in a neighboring file
            nom, fichier = a.chaines[a.valeurs[1]].split(" ")[0], a.chaines[a.valeurs[3]]
            g = self._fichier(fichier)
            im = next(i for i in g.objets("igImage") if os.path.basename(i[22]) == nom)
        else:
            im = g.ref(a[12]) if a is not None else None
            if im is None:
                return -1
        cle = next((k for k, (g2, i2) in enumerate(self.images) if g2 is g and i2 is im), None)
        if cle is None:
            cle = len(self.images)
            self.images.append((g, im))
        return cle

    def couleur(self, etat):
        a = etat.get("igColorAttr")
        if a is None:
            return -1
        cle = id(self.g), a.index, self.horloge
        if cle not in self._couleur:
            self._couleur[cle] = len(self.couleurs)
            s = self.pompes.get(a.index)
            if s is None:
                self.couleurs.append(((0,), [a[4]], 1, 0.0, 0))
            else:
                self.couleurs.append((_temps(self.g, s[2]), _suite(self.g, s[7], 4), s[4], s[3] / 1e9, self.horloge))
        return self._couleur[cle]

    def _geometrie(self, o, a, etat, noeud):
        g = self.g
        if a[6] not in (3, 4):  # separate triangles or strips
            raise ValueError(f"primitive {a[6]} not supported")
        va = g.ref(a[4])
        n = va[3]
        ptr = struct.unpack("<20i", g.ref(va[2]).donnees)
        pos = list(struct.iter_unpack("<3f", g.ref(ptr[0]).donnees[:12 * n]))
        uv = list(struct.iter_unpack("<2f", g.ref(ptr[11]).donnees[:8 * n])) if ptr[11] >= 0 else [(0.0, 0.0)] * n
        image = self._image(etat) if ptr[11] >= 0 else -1
        c = g.ref(ptr[2]).donnees[:4 * n] if ptr[2] >= 0 else b"\xff" * (4 * n)
        f = [(x * 128 + 127) // 255 for x in range(256)]  # the GS multiplies by color / 128
        e = f if image >= 0 else range(256)               # without a texture the color comes out as is
        col = [bytes((e[c[i]], e[c[i + 1]], e[c[i + 2]], f[c[i + 3]])) for i in range(0, 4 * n, 4)]
        b = etat.get("igBlendStateAttr")
        melange = SANS
        if b is not None and b[4]:
            q = etat["igBlendFunctionAttr"]
            melange = {(4, 5): NORMAL, (4, 1): ADDITIF}[q[4], q[5]]
        fa = etat.get("igCullFaceAttr")
        faces = fa is not None and bool(fa[4])
        if a[6] == 3:
            longueurs = [3] * a[7]
        else:
            pl = g.ref(a[13])
            longueurs = struct.unpack_from(f"<{pl[3]}I", g.ref(pl[2]).donnees)
        peau = etat.get("igVertexBlendStateAttr")
        peau = etat["igVertexBlendMatrixListAttr"] if peau is not None and peau[4] and va[8] >= 0 else None
        if peau is not None:
            l = g.ref(peau[4])
            peau = [(id(g), self.horloge, i) for i in struct.unpack_from(f"<{l[2]}i", g.ref(l[4]).donnees)]
        # UV: remove the common integer part (repeated textures), then fit them into 16 bits as precisely as possible
        noeud_uv, echelle = etat.get("uv", (-1, (1, 1)))
        if echelle:
            uv = [(u * echelle[0], v * echelle[1]) for u, v in uv]
            dec = [int((min(x[k] for x in uv) + max(x[k] for x in uv)) // 2) for k in (0, 1)]
            uv = [(u - dec[0], v - dec[1]) for u, v in uv]
        taille = [self.images[image][1][k] for k in (2, 3)] if image >= 0 else (0, 0)
        if echelle and not peau and any(abs(x) * t > UV_MAX - t for u in uv for x, t in zip(u, taille)):
            t = bandes_en_triangles(longueurs, pos)
            pos, uv, col = zip(*recouper([[(pos[i], uv[i], col[i]) for i in t[k:k + 3]] for k in range(0, len(t), 3)], taille))
            n, longueurs = len(pos), [3] * (len(pos) // 3)
        suite = bandes(longueurs)
        if not suite:
            return
        ampleur = max(max(abs(u), abs(v)) for u, v in uv)
        bits = next(k for k in range(12, -1, -1) if ampleur * (1 << k) < 32767)
        q = 1 << bits
        ent = [(round(u * q), round(v * q)) for u, v in uv]
        if peau:
            ix, poids = g.ref(va[8]).donnees, list(struct.iter_unpack("<2f", g.ref(va[7]).donnees[:8 * n]))
            som = [(pos[i], uv[i], [min(x, len(peau) - 1) for x in ix[2 * i:2 * i + 2]], poids[i][0], col[i]) for i in range(n)]
            vif, boites = paquets_peau(som, longueurs, melange != SANS, faces), b""
            if len(peau) > OS_MAX:
                *centre, rayon = sphere(pos)
                for os_, s, l in partager(som, longueurs, faces):
                    rang = {x: k for k, x in enumerate(os_)}
                    s = [(p, u, [rang[a], rang.get(b, rang[a])], w, c) for p, u, (a, b), w, c in s]
                    self.pieces.append((image, noeud, self.couleur(etat) if ptr[2] < 0 else -1, (paquets_peau(s, l, melange != SANS, faces), b""),
                                        len(s), melange, faces, 1 / q, centre, rayon * 3, ampleur, o[2], noeud_uv, [peau[x] for x in os_]))
                return
        else:
            som = [(pos[i], ent[i], col[i], d) for i, d in suite]
            vif = paquets(som, melange != SANS, image >= 0)
            boites = b"".join(boite([x[0] for x in som[k:k + PAR_BANDE]]) for k in range(0, len(som), PAR_BANDE))
        *centre, rayon = sphere(pos)
        self.pieces.append((image, noeud, self.couleur(etat) if ptr[2] < 0 else -1,
                            (vif, boites), len(som), melange, faces, 1 / q, centre, rayon * 1.5 if peau else rayon,
                            ampleur, o[2], noeud_uv, peau))

    def _texture(self, i, t):
        return texture(*self.images[i], t)

    def _sequence(self, t, g, s, canaux, horloge):
        """Animated transform -> 64 bytes"""
        temps = _temps(g, s[11])
        l = [_suite(g, s[2 + k], n) if canaux & bit else [] for k, (n, bit) in enumerate(((3, 1), (4, 6), (3, 8)))]
        ctl = [_suite(g, s[12 + k], 3) if canaux & bit else [] for k, bit in enumerate((1, 6, 8))]
        interp = bytes(s[16])[:3]       # translation, rotation, scale: 0 step, 1 linear, 2 Bezier, 3 arc
        for k, (v, bit) in enumerate(zip(l, (1, 6, 8))):
            assert not canaux & bit or len(v) == len(temps), f"channel {k}: {len(v)} values for {len(temps)} keys"
            assert not canaux & bit or interp[k] != 2 or len(ctl[k]) >= 2 * len(temps) - 2, "control points missing"
        plat = lambda v: t.ajouter(b"".join(struct.pack(f"<{len(x)}f", *x) for x in v)) if v else 0
        return struct.pack("<I4BI5f8I", len(temps), canaux, *interp, s[8], s[18] / 1e9, s[17] / 1e9, *s[10],
                           plat([[x / 1e9] for x in temps]), *(plat(v) for v in l), *(plat(v) for v in ctl), horloge)

    def ecrire(self, sortie):
        t = Tampon()
        t.d += bytes(64)
        o_tex = t.ajouter(bytes(32 * len(self.images)))
        o_noeuds = t.ajouter(bytes(80 * len(self.noeuds)))
        o_pieces = t.ajouter(bytes(64 * len(self.pieces)))
        o_groupes = t.ajouter(b"".join(struct.pack("<4If12s", *x[:5], x[5].encode("ascii", "replace")[:11]) for x in self.groupes))
        o_couleurs = t.ajouter(bytes(64 * len(self.couleurs)))
        o_cameras = t.ajouter(b"".join(struct.pack("<2i3f3I", *x, 0, 0, 0) for x in self.cameras))
        o_horloges = t.ajouter(b"".join(struct.pack("<2f", *x) for x in self.horloges))
        for i in range(len(self.images)):
            struct.pack_into("<32s", t.d, o_tex + 32 * i, self._texture(i, t))
        for i, (parent, m, s, panneau, horloge) in enumerate(self.noeuds):
            q = t.ajouter(self._sequence(t, *s, horloge)) if s is not None else 0
            struct.pack_into("<16fi2I", t.d, o_noeuds + 80 * i, *m, parent, q, panneau)
        for i, (temps, v, mode, duree, horloge) in enumerate(self.couleurs):
            struct.pack_into("<I4BI5f8I", t.d, o_couleurs + 64 * i, len(temps), 16, 0, 0, 0, mode, duree, 0, 0, 0, 0,
                             t.ajouter(struct.pack(f"<{len(temps)}f", *(x / 1e9 for x in temps))), 0,
                             t.ajouter(b"".join(struct.pack("<4f", *x) for x in v)), 0, 0, 0, 0, horloge)
        places = {}  # an object present several times keeps only one copy of its vertices
        for i, (image, noeud, coul, v, n, melange, faces, q, centre, rayon, _, _, uv, peau) in enumerate(self.pieces):
            if v not in places:
                places[v] = t.ajouter(v[0], 64), t.ajouter(v[1]) if v[1] else 0
            o_peau = 0
            if peau:
                l = [self.os[x] for x in peau]
                assert len(l) <= OS_MAX, f"{len(l)} bones"
                inverses = t.ajouter(b"".join(struct.pack("<16f", *m) for _, m in l), 16)
                o_peau = t.ajouter(struct.pack("<I8h3I", len(l), *([x for x, _ in l] + [-1] * OS_MAX)[:OS_MAX], inverses, 0, 0))
            struct.pack_into("<3i3I2Bh5f2I", t.d, o_pieces + 64 * i, image, noeud, coul, places[v][0], len(v[0]) // 16, n,
                             melange, faces, uv, q, *centre, rayon, o_peau, places[v][1])
            struct.pack_into("<f", t.d, o_pieces + 64 * i + 56, self.rangs.get(i, 0))
        t.aligner(64)
        struct.pack_into("<4s13IfI", t.d, 0, b"DSC6", len(t.d), len(self.images), o_tex, len(self.noeuds), o_noeuds,
                         len(self.pieces), o_pieces, len(self.groupes), o_groupes, len(self.couleurs), o_couleurs,
                         len(self.cameras), o_cameras, self.duree, o_horloges)
        with open(sortie, "wb") as f:
            f.write(t.d)
        return len(t.d)


def exporter(source, sortie, **options):
    s = Scene(igb.ouvrir(source), os.path.dirname(source), **options)
    n = s.ecrire(sortie)
    anim = sum(x[2] is not None for x in s.noeuds)
    print(f"{os.path.basename(sortie)}: {n} bytes, {len(s.pieces)} pieces, {sum(p[4] for p in s.pieces)} vertices, "
          f"{len(s.images)} textures, {len(s.noeuds)} nodes including {anim} animated, {len(s.groupes)} groups, "
          f"{len(s.cameras)} cameras, {s.duree:.2f} s")
    return s


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    exporter(*sys.argv[1:3])
