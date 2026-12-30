# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Choregraphies de chaque chanson, pretes a jouer : N.dan, et N_b.dan pour le second personnage d'un duo ; N_S, N_L, N_b_S, N_b_L : les memes pour un petit et un grand. Usage : python -X utf8 wii/outils/danses.py wii/obj/chansons [numeros]
Une image par 1/30 s : position du bassin (3 f32) puis un quaternion s16 par os ; les os sont donnes par leur nom (crc32), toutes coiffures reunies.
Parties : 0 la chanson, 1 a 5 les reussites, 6 l'echec."""
import array, concurrent.futures as cf, glob, math, os, re, struct, sys, zlib
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "outils")]
import igb, enbaya, animation
J = {"extend": ("donnees/wii/extend/Diva2ExData/", "donnees/wii/extend/Diva2ExScript/"), "2nd": ("donnees/wii/2nd/Diva2Data/", "donnees/wii/2nd/Diva2Script/")}
P = {0:0,1:1,2:4,3:2,4:2,5:2,6:11,7:3,8:2,9:6,13:2,14:1,17:2,18:3,19:4,20:3,21:4,22:2,24:1,25:0,26:2,29:2,32:0,33:3,46:3,47:3}
DUOS = "40 43 46 50 57 61 62 70 77 81 83 84 93 96".split()
INVERSE = {"57"}                             # there the first dancer has the file "sub" and the second one "main" (their lengths say so, and the real game shows it)
def coupes(j, n, perso=0):                   # the images where the picture jumps for this dancer: camera, stage, another dance, shown or hidden
    d = open(f"{J[j][1]}pv_{n}_easy.dsc", "rb").read(); v = struct.unpack(f"<{len(d)//4}i", d[:len(d)//4*4]); i, t, r = 0, 0, set()
    while i < len(v) and v[i] and v[i] != 32:
        if v[i] == 1: t = v[i+1] / 100000
        elif v[i] in (13, 14, 17) or (v[i] in (4, 7) and v[i+1] == perso): r.add(math.ceil(t * 30 - .1))
        i += 1 + P[v[i]]
    return sorted(r)
def ordres(j, n, perso=0):                   # (date, dance, moment of the dance at that date)
    d = open(f"{J[j][1]}pv_{n}_easy.dsc", "rb").read(); v = struct.unpack(f"<{len(d)//4}i", d[:len(d)//4*4]); i, t, r, fin, prete, visible, attend, encore = 0, 0, [], 0, None, 1, None, None
    while i < len(v) and v[i]:
        a = v[i+1:i+1+P[v[i]]]
        if v[i] == 1: t = a[0] / 100000
        elif v[i] == 8 and a[0] == perso: prete = a[1], t     # this dance counts its time from here, even if it only shows up later
        elif v[i] == 4 and a[0] == perso:
            visible = a[1]; encore = encore if visible else None
            if visible and attend: r.append((t, attend, 0)); encore = attend; attend = None
        elif v[i] == 7 and a[0] == perso:    # asked for while nobody is there, a dance only begins when they come back (songs 43 at 55 s, 91 at 28 s)
            if visible and a[1] == encore: i += 1 + P[v[i]]; continue    # the same dance, asked for again before anybody left: it goes on (song 23 at 111 s)
            attend = a[1] if not visible else None; encore = a[1] if visible else None
            if not attend: r.append((t, a[1], t - prete[1] if prete and prete[0] == a[1] else 0))
        elif v[i] == 32: fin = t
        i += 1 + P[v[i]]
    return r, fin or t + 3
class Source:                                # compressed keys, only read once they are needed
    def __init__(self, d): self.d = d; self.c = None
    def lire(self):
        if self.c is None: self.c = enbaya.colonnes(self.d)[2:]; self.d = None
        return self.c
class Danse:                                 # one animation: for each bone, its keys at 30 per second
    def __init__(self, g, a, cache):
        self.duree = a[9] / 1e9; self.p = {}; self.prets = {}; self.modes = set()                      # modes: 0 it starts over, 1 it stays on its last pose
        for p in g.liste(g.ref(a[5])):
            s = g.ref(p[3]) if p[3] >= 0 else None
            if s is not None and s.classe == "igEnbayaTransformSource":
                if s[3] not in cache: cache[s[3]] = Source(g.ref(g.ref(s[3])[2]).donnees)
                self.p[p[2]] = (cache[s[3]], s[2]); self.modes.add(g.ref(s[3])[5])
            else: self.p[p[2]] = (animation.Piste(g, p), None)
        self.n = max(1, round(self.duree * 30) + 1)
    def lire(self, nom, k):
        x = self.p.get(nom); k = min(k, self.n - 1)
        if x is None: return (0, 0, 0, 1), None
        if x[1] is None:
            p = x[0]
            if not hasattr(p, "q30"): p.q30 = animation.reechantillonner(p, self.n, 30); p.t30 = animation.translations(p, self.n, 30) if p.trans else None
            return p.q30[k], p.t30 and p.t30[k]
        q, nb, C = x[0].lire(); k = min(k, nb - 1); v = [c[k] * q for c in C[7 * x[1]:7 * x[1] + 7]]; return tuple(v[:4]), tuple(v[4:])
    def tours(self, nom):                    # all its turns, as they are in the files: four s16 per image
        r = self.prets.get(nom)
        if r is None:
            x, n = self.p.get(nom), self.n
            if x is None: r = FIXE * n
            elif x[1] is None: self.lire(nom, 0); r = serrer([c for v in x[0].q30 for c in v])
            else:
                q, nb, C = x[0].lire(); t = array.array("h", bytes(8 * n))
                for i, c in enumerate(C[7 * x[1]:7 * x[1] + 4]):
                    m = {v: max(-32767, min(32767, round(v * q * 32767))) for v in set(c)}; c = [m[v] for v in c[:n]]; t[i::4] = array.array("h", c + c[-1:] * (n - len(c)) if nb <= n else c)
                if sys.byteorder == "little": t.byteswap()
                r = t.tobytes()
            self.prets[nom] = r
        return r
    def places(self, nom):                   # and where it is: three f32 per image
        x, n = self.p.get(nom), self.n; self.lire(nom, 0)
        if x is None or x[1] is None and not x[0].t30: return bytes(12 * n)
        if x[1] is None: return struct.pack(f">{3 * n}f", *(c for v in x[0].t30 for c in v))
        q, nb, C = x[0].lire(); C = [[v * q for v in c[:n]] for c in C[7 * x[1] + 4:7 * x[1] + 7]]; return struct.pack(f">{3 * n}f", *(c for v in zip(*(c + c[-1:] * (n - len(c)) for c in C)) for c in v))
FIXE = struct.pack(">4h", 0, 0, 0, 32767)
def serrer(L): return struct.pack(f">{len(L)}h", *(max(-32767, min(32767, round(c * 32767))) for c in L))
def suite(b, a, k, n):                       # n images from the image k on, a bytes each; the last one stays
    r = b[a * k:a * (k + n)]; return r + b[-a:] * (n - len(r) // a)
def images(L, os_, racine):
    """L: [(first image, number of images, {bone: Danse})], one after the other -> the images as they are in the file. racine: the bone that gives the place, or None"""
    n = sum(x[1] for x in L); W = 3 + 2 * len(os_); r = array.array("I", bytes(4 * W * n)); assert r.itemsize == 4 and all(x[0] >= 0 for x in L)
    for i, o in enumerate(os_):
        b = array.array("I", b"".join(suite(p[o].tours(o), 8, k, m) if o in p else FIXE * m for k, m, p in L)); r[3 + 2 * i::W] = b[0::2]; r[4 + 2 * i::W] = b[1::2]
    if racine is not None:
        b = array.array("I", b"".join(suite(p[racine].places(racine), 12, k, m) if racine in p else bytes(12 * m) for k, m, p in L))
        for i in range(3): r[i::W] = b[i::3]
    return r.tobytes()
def tous(d, os_): return dict.fromkeys(os_, d) if d else {}
def ouvrir(f):
    g = igb.Igb(open(f, "rb").read()); c = {}; return {a[2]: Danse(g, a, c) for a in g.objets("igAnimation")}
def noms(f): return animation.Squelette(*(lambda g: (g, g.objets("igSkeleton")[0]))(igb.Igb(open(f, "rb").read()))).noms
def court(A): return {re.sub(r"^[a-z]+_", "", k): v for k, v in A.items()}
def reunir(F, noms_tete):                    # for each dance: bone -> the first of the head files that moves it
    R = {}
    for f in F:
        for k, d in court(ouvrir(f)).items():
            for o in noms_tete:
                if o in d.p: R.setdefault(k, {}).setdefault(o, d)
    return R
def revient(d):                              # does this dance start over when it is shorter than its turn, or stay on its last pose? The files say it. Without it: the ones that end where they began start over (in the real games, short dances of 18, 23, 24 and 62 do, they end 0.004 at most from their first place; others of 23, 38, 46, 50, 52 and 82 stay, 0.017 at least)
    if len(d.modes) == 1: return d.modes == {0}
    a, b = d.lire("root", 0)[1], d.lire("root", d.n - 1)[1]; return not a or not b or sum(abs(x - y) for x, y in zip(a, b)) < .01
def tailles(D, n): return "MSL" if glob.glob(f"{D}song{n}_anim_S_body*.igb") else "M"      # the duets have three dances for each one, as tall as Miku, small, tall (not 50, 62 and 81)
def fichiers(D, n, perso, taille="M"):
    if n in INVERSE: perso = 1 - perso
    T = sorted(glob.glob(f"{D}song{n}_anim*.igb")); F = [f for f in T if not re.search(r"_[SL]_|_[SL]\.igb", f)]; s = [f for f in F if "_sub" in f]; m = [f for f in F if "_sub" not in f]
    if n in DUOS and not s: s = [f for f in T if f.endswith("_S.igb")]     # 50 and 62: here M and S are the main dancer and the second one, not sizes
    F = [f.replace("_anim_M_", f"_anim_{taille}_") for f in (s if perso and s else m)]; return next(f for f in F if "body" in f), [f for f in F if "head" in f]
def un(q):
    j, n, S, nc, nt, perso, taille = q; D = J[j][0]; b, h = fichiers(D, n, perso, taille); corps, tete = court(ouvrir(b)), reunir(h, nt)
    o, fin = ordres(j, n, perso)
    if {f"song{x[1] - 1:02d}" for x in o} - set(corps):     # a dance stored with the partner of a duet
        b, h = fichiers(D, n, 1 - perso, taille)
        for A, B in (corps, court(ouvrir(b))), (tete, reunir(h, nt)):
            for k, v in B.items(): A.setdefault(k, v)
    parts = [[(None, 0)] * (int(fin * 30) + 60)]; manque = set(); sauts = coupes(j, n, perso)
    for i, (t, k, dep) in enumerate(o):
        a, b = round(t * 30), round(o[i + 1][0] * 30) if i + 1 < len(o) else len(parts[0]); nom = f"song{k - 1:02d}"
        if nom not in corps: manque.add(nom); continue
        d = max(1, corps[nom].n - 1); m = b - a + round(dep * 30) - d; tour = d if m > (6 if i + 1 < len(o) else d + 60) and revient(corps[nom]) else 10 ** 9      # a dance shorter than its turn starts over (seen in the real game on song 24); a few images too many, or the end of the song: it stays on its last pose
        for x in range(a, min(b, len(parts[0]))):
            y = x - a + round(dep * 30); r = x - y % tour; suivante = min((c for c in sauts if c > r), default=10 ** 9)                          # it never starts over for three images or less before a cut: it waits for it on its last pose (seen in 18, 43 and 91), and goes on after the cut (23, 24, 46)
            parts[0][x] = (nom, d if y >= tour and x < suivante and suivante - r <= 3 else y % tour)
    premier = next((x for x in parts[0] if x[0]), (next(iter(corps)), 0)); parts[0] = [x if x[0] else premier for x in parts[0]]
    for nom in ["clear_%02d" % k for k in range(1, 6)] + ["fail"]: parts.append([(nom, k) for k in range(corps[nom].n)] if nom in corps else [premier])
    e, deb, bc, bt = b"", 0, bytearray(), bytearray()
    for p in parts:
        e += struct.pack(">2I", deb, len(p)); deb += len(p); L = []
        for nom, k in p:                     # the images that follow each other, together
            if L and L[-1][0] == nom and L[-1][1] + L[-1][2] == k: L[-1][2] += 1
            else: L.append([nom, k, 1])
        bc += images([(k, m, tous(corps.get(nom), nc)) for nom, k, m in L], nc, nc[1]); bt += images([(k, m, tete.get(nom, {})) for nom, k, m in L], nt, None)
    if j == "2nd":                           # there each ending is one still pose; the bones that it leaves out stay as the song has left them (the hair of 27)
        for B, os_, T in (bc, nc, lambda k: corps[k].p if k in corps else ()), (bt, nt, lambda k: tete.get(k, ())):
            W = 12 + 8 * len(os_); a = W * min(len(parts[0]) - 1, round(fin * 30) + 20); i = W * len(parts[0])
            for nom, _ in (x for p in parts[1:] for x in p):
                for k, o in enumerate(os_):
                    if o not in T(nom): B[i + 12 + 8 * k:i + 20 + 8 * k] = B[a + 12 + 8 * k:a + 20 + 8 * k]
                i += W
    f = f"{S}/{n}{'_b' if perso else ''}{'_' + taille if taille != 'M' else ''}.dan"
    open(f, "wb").write(struct.pack(">2I", len(nc), len(nt)) + e + b"".join(struct.pack(">I", zlib.crc32(x.encode())) for x in nc + nt) + bc + bt)
    return n, perso, len(parts[0]), len(o), sorted(manque), [len(p) for p in parts[1:]], len(set().union(*tete.values()) if tete else ()), os.path.getsize(f)
def seule(b, h, sortie, nc, nt, nom=None):   # one animation of the menus, as the part 0 of a file of its own
    corps, tete = court(ouvrir(b)), reunir(h, nt); nom = nom or max((k for k in corps if k != "base"), key=lambda k: corps[k].n); d = corps[nom]; T = tete.get(nom) or tete.get(max(tete, key=lambda k: max(x.n for x in tete[k].values())), {}); bc, bt = bytearray(), bytearray()
    bc += images([(0, d.n, tous(d, nc))], nc, nc[1]); bt += images([(0, d.n, T)], nt, None)
    open(sortie, "wb").write(struct.pack(">2I", len(nc), len(nt)) + struct.pack(">14I", 0, d.n, *(d.n, 0) * 6) + b"".join(struct.pack(">I", zlib.crc32(x.encode())) for x in nc + nt) + bc + bt); return nom, d.n
HOME = "Normal In NormalAct Good GoodAct Bad BadAct".split()          # the 7 parts of h0N.dan; "Out" is alone in k0N.dan
def home(perso, sortie, nc, nt):             # the page Home: waiting, arriving, and the moods, for one character
    b = f"{J['extend'][0]}home{perso:02d}_anim_"; corps, tete = court(ouvrir(b + "body.igb")), reunir(sorted(glob.glob(b + "head*.igb")), nt)
    for nom, P in (f"h{perso:02d}", HOME), (f"k{perso:02d}", ["Out"] * 7):
        e, deb, bc, bt = b"", 0, bytearray(), bytearray()
        for i, m in enumerate(P):
            d = corps[m]; T = tete.get(m, {}); e += struct.pack(">2I", deb, d.n if nom[0] == "h" or not i else 0)
            if i and nom[0] == "k": continue
            deb += d.n
            bc += images([(0, d.n, tous(d, nc))], nc, nc[1]); bt += images([(0, d.n, T)], nt, None)
        with open(f"{sortie}/{nom}.dan", "wb") as f: f.write(struct.pack(">2I", len(nc), len(nt)) + e + b"".join(struct.pack(">I", zlib.crc32(x.encode())) for x in nc + nt) + bc + bt)
    return perso, sum(corps[m].n for m in HOME)
if __name__ == "__main__":
    S = sys.argv[1]; L = [os.path.basename(f)[:-4] for f in sorted(glob.glob(S + "/*.niv"))]; L = [n for n in L if not sys.argv[2:] or n in sys.argv[2:]]
    nc = noms(J["extend"][0] + "skin00_000b.igb"); assert nc[1] == "root"
    nt = sorted({p for f in glob.glob(J["extend"][0] + "song68_anim_head*.igb") for d in ouvrir(f).values() for p in d.p})
    E = J["extend"][0] + "EDT_EX_00_000A_b00"; print("accueil", seule(E + "_body.igb", sorted(glob.glob(E + "_head*.igb")), S + "/accueil.dan", nc, nt)); print("home", [home(i, S, nc, nt) for i in range(9)])
    Q = [(j, n, S, nc, nt, k, t) for n in L for j in ["extend" if os.path.exists(f"{J['extend'][1]}pv_{n}_easy.dsc") else "2nd"] for k in range(1 + (n in DUOS)) for t in tailles(J[j][0], n)]
    with cf.ProcessPoolExecutor(14) as x: r = list(x.map(un, Q))
    for q in r:
        if q[4] or q[6] < len(nt) - 2 or len(L) < 5: print(q)
    print(nt, len(r), "choregraphies,", sum(q[7] for q in r) >> 20, "Mo")
