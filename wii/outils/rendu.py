# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Images d'un moment d'une chanson, calculees sans console ni carte graphique : le meme spectacle que wii/jeu (pv.c, scene.c, miku.c), relu
dans les fichiers convertis. Sert a l'animation de lancement et au portrait des costumes sans vignette, sur l'ordinateur de chacun.
Essai : rendu.py dossier_chansons dossier_costumes chanson debut pas nombre dossier_images"""
import concurrent.futures as cf, math, os, struct, sys, zlib
from itertools import accumulate, repeat
from PIL import Image
L, H = 480, 272
U = struct.unpack_from
UN = ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))
RAD = .017453293

def mul(a, b):
    return tuple(tuple(x[0] * b[0][j] + x[1] * b[1][j] + x[2] * b[2][j] + (b[3][j] if i == 3 else 0) for j in range(3)) + (float(i == 3),) for i, x in enumerate(a))
def normer(v):
    n = math.sqrt(sum(x * x for x in v)); return tuple(x / n for x in v) if n > 0 else tuple(v)
def croix(a, b): return a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]
def tourner(x, y, z, w):
    return (1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)), (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)), (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y))
def m44(d, o): v = U(">16f", d, o); return v[:4], v[4:8], v[8:12], v[12:]

def texture(d, o):
    """-> [(largeur, hauteur, pixels (r, g, b, a))] : the picture and its smaller copies"""
    l, h, q, niv = U(">2H2I", d, o); r = []
    for _ in range(niv + 1):
        px = [None] * (l * h)
        for y in range(0, h, 4):
            for x in range(0, l, 4):
                for k in range(16):
                    X, Y = x + (k & 3), y + (k >> 2)
                    if X < l and Y < h: px[Y * l + X] = (d[q + 2 * k + 1], d[q + 32 + 2 * k], d[q + 33 + 2 * k], d[q + 2 * k])
                q += 64
        r.append((l, h, px)); l, h = l // 2, h // 2
    return r

# ---- picture ----
class Toile:
    portee = 1                                          # as on the PSP: a triangle that reaches too far out of the picture is thrown away whole (trop_loin of scene.c)
    def __init__(self, fond=(0., 0., 0.)): self.c = [fond] * (L * H); self.z = [0.] * (L * H)      # z: 1 / distance
    def regarder(self, oeil, fov, pres, loin):
        self.oeil, self.pres, self.loin = oeil, pres, loin; self.fx = L / 2 / math.tan(fov * RAD / 2); a = oeil
        self.vue = [(*a[i][:3], -sum(a[3][k] * a[i][k] for k in range(3))) for i in range(3)]
    def triangles(self, pts, ix, uvs, cols, tex, melange, faces, test, ecrit, strict=0, profond=1):
        """pts: in front of the eye; ix: three by three; cols: one per point, or a single one"""
        pres, fx, cx, cy = self.pres, self.fx, L / 2, H / 2; une = isinstance(cols, tuple)
        if self.portee:
            lim = 2048 * L / 480 / fx; F = [p[2] < -pres and (abs(p[0]) > -lim * p[2] or abs(p[1]) > -lim * p[2]) for p in pts]
            if any(F): ix = [i for k in range(0, len(ix) - 2, 3) if not (F[ix[k]] or F[ix[k + 1]] or F[ix[k + 2]]) for i in ix[k:k + 3]]
        for k in range(0, len(ix) - 2, 3):
            t = ix[k], ix[k + 1], ix[k + 2]; P = [pts[i] for i in t]
            if P[0][2] > -pres and P[1][2] > -pres and P[2][2] > -pres: continue
            V = [(*p, *uvs[i], *(cols if une else cols[i])) for p, i in zip(P, t)]
            if P[0][2] > -pres or P[1][2] > -pres or P[2][2] > -pres:                   # cut at the near side
                W = []
                for a, b in zip(V, V[1:] + V[:1]):
                    if a[2] <= -pres: W.append(a)
                    if (a[2] <= -pres) != (b[2] <= -pres): f = (-pres - a[2]) / (b[2] - a[2]); W.append(tuple(x + (y - x) * f for x, y in zip(a, b)))
                V = W
            S = [(cx - fx * v[0] / v[2], cy + fx * v[1] / v[2], -1 / v[2], *(-x / v[2] for x in v[3:])) for v in V]
            for j in range(1, len(S) - 1): self.un(S[0], S[j], S[j + 1], tex, melange, faces, test, ecrit, strict, profond, une and cols)
    def un(self, a, b, c, tex, melange, faces, test, ecrit, strict, profond, unie):
        xa, ya, xb, yb, xc, yc = a[0], a[1], b[0], b[1], c[0], c[1]; s = (xb - xa) * (yc - ya) - (xc - xa) * (yb - ya)
        if not s or (faces and s > 0) or max(xa, xb, xc) < 0 or min(xa, xb, xc) > L: return
        y0, y1 = max(0, math.ceil(min(ya, yb, yc) - .5)), min(H - 1, math.ceil(max(ya, yb, yc) - .5) - 1)
        if y0 > y1: return
        dx = [((q - p) * (yc - ya) - (r - p) * (yb - ya)) / s for p, q, r in zip(a[2:], b[2:], c[2:])]; dy = [((r - p) * (xb - xa) - (q - p) * (xc - xa)) / s for p, q, r in zip(a[2:], b[2:], c[2:])]
        if tex:
            w0, h0, _ = tex[0]; n = 0
            if len(tex) > 1:                                                             # which copy: how many texels under one pixel, in the middle
                m = [(p + q + r) / 3 for p, q, r in zip(a[2:], b[2:], c[2:])]; z = m[0]; g = [((d[1] * z - m[1] * d[0]) / z / z * w0, (d[2] * z - m[2] * d[0]) / z / z * h0) for d in (dx, dy)]
                k = max(math.hypot(*g[0]), math.hypot(*g[1])); n = max(0, min(len(tex) - 1, round(math.log2(k) - .4))) if k > 0 else 0
            tw, th, px = tex[n]; rep = not (tw & tw - 1 or th & th - 1); mu, mv = tw - 1, th - 1
        C, Z = self.c, self.z; aretes = [(p, q) for p, q in ((a, b), (b, c), (c, a)) if p[1] != q[1]]; loin = 1 / self.loin; sol = math.floor; vite = tex and rep and profond and not strict and not unie and melange < 3
        for y in range(y0, y1 + 1):
            Y = y + .5; X = [p[0] + (q[0] - p[0]) * (Y - p[1]) / (q[1] - p[1]) for p, q in aretes if min(p[1], q[1]) <= Y < max(p[1], q[1])]
            if len(X) < 2: continue
            x0, x1 = max(0, math.ceil(min(X) - .5)), min(L, math.ceil(max(X) - .5))
            if x0 >= x1: continue
            ex, ey = x0 + .5 - xa, Y - ya; z, u, v, r, g, bl, al = (p + ex * d + ey * e for p, d, e in zip(a[2:], dx, dy)); dz, du, dv, dr, dg, db, da = dx; o = y * L + x0
            if vite:                                                                     # the usual case, without the questions of the others: same numbers in the end
                f = o + x1 - x0
                for i, zi, z, u, v, r, g, bl, al in zip(range(o, f), Z[o:f], *(accumulate(repeat(d, x1 - x0 - 1), initial=p) for p, d in ((z, dz), (u, du), (v, dv), (r, dr), (g, dg), (bl, db), (al, da)))):
                    if z > loin and z >= zi:
                        k = 1 / z; fu = u * k * tw - .5; fv = v * k * th - .5; iu = sol(fu); iv = sol(fv); fu -= iu; fv -= iv; j = iu & mu; m = iu + 1 & mu; e = (iv & mv) * tw; f = (iv + 1 & mv) * tw
                        k3 = fu * fv; k1 = fu - k3; k2 = fv - k3; k0 = 1 - fu - k2; pr, pv, pb, pa = px[e + j]; qr, qv, qb, qa = px[e + m]; sr, sv, sb, sa = px[f + j]; tr, tv, tb, ta = px[f + m]
                        A = al * k * ((pa * k0 + qa * k1 + sa * k2 + ta * k3) / 255)
                        if A > test:
                            R = r * k * ((pr * k0 + qr * k1 + sr * k2 + tr * k3) / 255); G = g * k * ((pv * k0 + qv * k1 + sv * k2 + tv * k3) / 255); B = bl * k * ((pb * k0 + qb * k1 + sb * k2 + tb * k3) / 255)
                            if not melange: C[i] = R, G, B
                            else:
                                f = A / 255; p, q, s_ = C[i]
                                if melange == 1: e = 1 - f; C[i] = R * f + p * e, G * f + q * e, B * f + s_ * e
                                else: R = R * f + p; G = G * f + q; B = B * f + s_; C[i] = R if R < 255 else 255, G if G < 255 else 255, B if B < 255 else 255
                            if ecrit: Z[i] = z
                continue
            for i in range(o, o + x1 - x0):
                zi = Z[i]
                if z > loin and (not profond or (z > zi if strict else z >= zi)):
                    k = 1 / z
                    if unie: R, G, B, A = unie
                    else: R, G, B, A = r * k, g * k, bl * k, al * k
                    if tex:
                        fu, fv = u * k * tw - .5, v * k * th - .5; iu, iv = math.floor(fu), math.floor(fv); fu -= iu; fv -= iv
                        if rep: j, m, e, f = iu % tw, (iu + 1) % tw, iv % th * tw, (iv + 1) % th * tw
                        else: j, m, e, f = min(max(iu, 0), tw - 1), min(max(iu + 1, 0), tw - 1), min(max(iv, 0), th - 1) * tw, min(max(iv + 1, 0), th - 1) * tw
                        p, q, s_, t = px[e + j], px[e + m], px[f + j], px[f + m]; k3 = fu * fv; k1, k2 = fu - k3, fv - k3; k0 = 1 - fu - k2
                        A *= (p[3] * k0 + q[3] * k1 + s_[3] * k2 + t[3] * k3) / 255
                        if A > test:
                            R *= (p[0] * k0 + q[0] * k1 + s_[0] * k2 + t[0] * k3) / 255; G *= (p[1] * k0 + q[1] * k1 + s_[1] * k2 + t[1] * k3) / 255; B *= (p[2] * k0 + q[2] * k1 + s_[2] * k2 + t[2] * k3) / 255
                    if A > test:
                        if melange:
                            f = A / 255; p = C[i]
                            if melange == 1: e = 1 - f; C[i] = (R * f + p[0] * e, G * f + p[1] * e, B * f + p[2] * e)
                            elif melange == 4: C[i] = (max(0, p[0] - R * f), max(0, p[1] - G * f), max(0, p[2] - B * f))
                            else:
                                if melange == 3: f = 1
                                C[i] = (min(255, R * f + p[0]), min(255, G * f + p[1]), min(255, B * f + p[2]))
                        else: C[i] = (R, G, B)
                        if ecrit: Z[i] = z
                z += dz; u += du; v += dv; r += dr; g += dg; bl += db; al += da
    def image(self): im = Image.new("RGB", (L, H)); im.putdata([(int(r + .5), int(g + .5), int(b + .5)) for r, g, b in self.c]); return im

# ---- stages, effects, cameras (scene.c) ----
class Sequence:
    def __init__(self, d, o):
        n, self.canaux, *self.i, self.mode, self.duree, self.decalage = U(">I4BI2f", d, o); self.pivot = U(">3f", d, o + 20); t, *cles, h = U(">8I", d, o + 32); self.horloge = h; self.n = n
        self.t = U(f">{n}f", d, t); lire = lambda p, k, m=n: [U(f">{k}f", d, p + 4 * k * i) for i in range(m)] if p else None
        self.v = lire(cles[0], 3), lire(cles[1], 4), lire(cles[2], 3); self.c = [lire(p, 3, 2 * n - 2) for p in cles[3:]]
    def placer(self, t):
        d, c, n = self.duree, self.t, self.n; t = max(t, 0)
        if self.mode == 2 and d > 0:
            t = math.fmod(t, 2 * d); t = 2 * d - t if t > d else t
        elif self.mode != 1 and d > 0: t = math.fmod(t, d)
        if n == 1 or t <= c[0]: return 0, 0, 0.
        if t >= c[-1]: return (n - 1, 0, (t - c[-1]) / (d - c[-1])) if self.mode == 3 and d > c[-1] else (n - 1, n - 1, 0.)
        a, b = 0, n - 1
        while b - a > 1:
            m = (a + b) // 2
            if c[m] <= t: a = m
            else: b = m
        return a, b, (t - c[a]) / (c[b] - c[a])
    def valeur(self, k, p, mode=None):
        a, b, f = p; mode = self.i[k] if mode is None else mode; v, c = self.v[k], self.c[k]; f = f if mode else 0; g = 1 - f
        if mode == 2 and c and a < b: q = g * g * g, 3 * f * g * g, 3 * f * f * g, f * f * f; return [sum(x * y for x, y in zip(q, z)) for z in zip(v[a], c[2 * a], c[2 * a + 1], v[b])]
        if k == 1 and not self.canaux & 4 and sum(x * y for x, y in zip(v[a], v[b])) < 0: f = -f      # the short way round, for quaternions only
        return [g * x + f * y for x, y in zip(v[a], v[b])]
    def matrice(self, t):
        p, can = self.placer(t), self.canaux; m = [(1., 0., 0.), (0., 1., 0.), (0., 0., 1.)]
        if can & 4:
            x, y, z = (q * RAD for q in self.valeur(1, p)[:3]); cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
            m = [(cy * cz, cy * sz, -sy), (sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy), (cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy)]
        elif can & 2: m = tourner(*normer(self.valeur(1, p, min(1, self.i[1]))))
        v = self.valeur(0, p) if can & 1 else (0, 0, 0); c = self.pivot; bas = tuple(v[i] + c[i] - sum(c[k] * m[k][i] for k in range(3)) for i in range(3))
        if can & 8: s = self.valeur(2, p); m = [tuple(x * s[i] for x in m[i]) for i in range(3)]
        return (*(tuple(x) + (0.,) for x in m), bas + (1.,))

class Scene:
    def __init__(self, d):
        assert d[:4] == b"DCW1"; self.d = d; _, _, nt, t, nn, n, np, p, ng, g, nc, c, nk, k, _, h = U(">4s13IfI", d)
        self.noeuds = [(m44(d, n + 80 * i), *U(">iII", d, n + 80 * i + 64)) for i in range(nn)]; self.seqs = {x[2]: Sequence(d, x[2]) for x in self.noeuds if x[2]}
        self.pieces = [U(">3i3I4bi4fIi", d, p + 64 * i) for i in range(np)]; self.groupes = [U(">4IfI", d, g + 24 * i) for i in range(ng)]; self.coul = [Sequence(d, c + 64 * i) for i in range(nc)]
        self.cams = [U(">2i3f2If2I", d, k + 40 * i) for i in range(nk)]; self.horloges = h; self.t0 = t; self.tex, self.dl, self.mondes = {}, {}, [None] * nn
    def texture(self, i):
        if i not in self.tex: self.tex[i] = texture(self.d, self.t0 + 16 * i)
        return self.tex[i]
    def heure(self, h, t):
        if not h: return t
        du, de = U(">2f", self.d, self.horloges + 8 * h - 8); return math.fmod(t + de, du) if du > 0 else t
    def poser(self, a, n, t, monde, oeil):
        M = self.mondes
        for i in range(a, a + n):
            l, pa, seq, pan = self.noeuds[i]
            if pan and pan != 8:
                q = (M[pa] if pa >= 0 else monde or UN)[3]; z = [oeil[3][k] - q[k] for k in range(3)]; y = oeil[1][:3] if pan == 4 else (0, 1, 0); x = normer(croix(y, z)); y, z = (croix(z, x), z) if pan == 4 else (y, croix(x, y))
                M[i] = x + (0,), normer(y) + (0,), normer(z) + (0,), tuple(q[:3]) + (1,); continue
            if seq: s = self.seqs[seq]; l = s.matrice(self.heure(s.horloge, t))
            M[i] = mul(l, M[pa]) if pa >= 0 else mul(l, monde) if monde and not pan else l
    def camera(self, numero, t):
        for nd, num, fov, pres, loin, n, mode, du, ot, oa in self.cams:
            if num != numero or nd < 0: continue
            if n: q = object.__new__(Sequence); q.n, q.mode, q.duree, q.t = n, mode, du, U(f">{n}f", self.d, ot); v = U(f">{n}f", self.d, oa); a, b, f = q.placer(t); fov = v[a] + (v[b] - v[a]) * f
            r = nd
            while self.noeuds[r][1] >= 0: r = self.noeuds[r][1]
            self.poser(r, nd - r + 1, t, None, UN); m = self.mondes[nd]; return (*(normer(x[:3]) + (0,) for x in m[:3]), m[3]), fov, pres, loin
    def liste(self, i):
        """the piece i as triangles -> points, indices, uv, colours, bones"""
        if i in self.dl: return self.dl[i]
        d, p = self.d, self.pieces[i]; P, I, T, C, O = [], [], [], [], None
        if p[15]:
            nm, om, ns, os_, ni, oi = U(">6I", d, p[15]); I = U(f">{ni}H", d, oi); O = [(U(">i", d, om + 68 * k)[0], m44(d, om + 68 * k + 4)) for k in range(nm)], []
            for k in range(ns): v = U(">5f4B4B4f", d, os_ + 44 * k); P.append(v[:3]); T.append(v[3:5]); C.append(v[5:9]); O[1].append([(a, w) for a, w in zip(v[9:13], v[13:]) if w > 0])
        else:
            o, fin = p[3], p[3] + p[4]
            while o + 3 <= fin:
                if not d[o]: o += 1; continue                # the zeros between two packets
                genre, n = U(">BH", d, o); o += 3; b = len(P)
                for k in range(n): v = U(">3f4B2f", d, o + 24 * k); P.append(v[:3]); C.append(v[3:7]); T.append(v[7:])
                o += 24 * n
                for k in range(n - 2) if genre == 0x99 else range(0, n - 2, 3): I += (b + k + (k & 1), b + k + 1 - (k & 1), b + k + 2) if genre == 0x99 else (b + k, b + k + 1, b + k + 2)
        self.dl[i] = P, I, T, C, O; return self.dl[i]
    def dessiner(self, toile, n, t, devant, attente):
        if not 0 <= n < len(self.groupes): return
        a, np, nd, nn, du, _ = self.groupes[n]; t = min(t, -du - .001) if du < 0 else t; monde = toile.oeil if devant else None; self.poser(nd, nn, t, monde, toile.oeil); V = toile.vue
        for i in range(a, a + np):
            p = self.pieces[i]; mel, c = p[6], (1., 1., 1., 1.)
            if p[2] >= 0: s = self.coul[p[2]]; k = s.placer(self.heure(s.horloge, t)); c = [x + (y - x) * k[2] for x, y in zip(s.v[1][k[0]], s.v[1][k[1]])]
            c = tuple(float(int(min(1, max(0, x)) * 255 + .5)) for x in c)
            if mel and not c[3] and mel != 3: continue
            P, I, T, C, O = self.liste(i)
            if O:
                M = [mul(inv, self.mondes[o]) for o, inv in O[0]]; Q = []
                for q, w in zip(P, O[1]): Q.append([sum(k * (q[0] * M[m][0][e] + q[1] * M[m][1][e] + q[2] * M[m][2][e] + M[m][3][e]) for m, k in w) for e in range(3)])
                P = Q; W = UN; ce = [sum(q[e] for q in P) / len(P) for e in range(3)]
            else: W = self.mondes[p[1]] if p[1] >= 0 else monde or UN; ce = p[11:14]
            m = [[*(sum(V[r][k] * W[x][k] for k in range(3)) for x in range(3)), sum(V[r][k] * W[3][k] for k in range(3)) + V[r][3]] for r in range(3)]
            (a0, a1, a2, a3), (b0, b1, b2, b3), (c0, c1, c2, c3) = m; Q = [(a0 * x + a1 * y + a2 * z + a3, b0 * x + b1 * y + b2 * z + b3, c0 * x + c1 * y + c2 * z + c3) for x, y, z in P]
            if p[10] >= 0: u = self.mondes[p[10]]; du, dv = (u[3][k] - math.floor(u[3][k]) for k in (0, 1)); T = [(u[0][0] * x + u[1][0] * y + du, u[0][1] * x + u[1][1] * y + dv) for x, y in T]
            f = Q, I, T, C if c == (255.,) * 4 else c, self.texture(p[0]) if p[0] >= 0 else None, mel, p[7], p[16]
            if mel: d = [r[0] * ce[0] + r[1] * ce[1] + r[2] * ce[2] + r[3] for r in m]; attente.append((-sum(x * x for x in d), len(attente), f))
            else: toile.triangles(*f, True)
def transparents(toile, attente, profond):
    for _, _, f in sorted(attente, key=lambda x: x[:2]) if profond else attente: toile.triangles(*f, False, profond=profond)
    attente.clear()

# ---- character (miku.c) ----
NEUTRE = 19
OMBRE = 2.5
FACES = {0: ((.8,), (1, 0, -.7, .3)), 1: ((0, 1.1, 0, 0, 0, 0, 0, .05), (0, -.4, -.4, 1)), 2: ((0, 0, 1.1), (0, .8, 1.1, -.6)), 3: ((0, 0, 0, 1.4), (0, -.5, -.5, 1.3)), 4: ((0, 0, 0, .15, 1.1), (-.6, 0, -.2, .9, 1.1)), 5: ((0, 0, 0, 0, 0, 1), (0, .5, 1.2, -.6)),
         6: ((.2, .25), (0, -.2, -.3, .9)), 7: ((.9, 0, 0, 0, 0, 0, 0, .05), (.6, .4, .4, -.3)), 8: ((.7, 0, 0, 0, 0, 0, 0, .3), (.9, 0, -.4)), 9: ((1, 0, 0, 0, 0, 0, 0, .2), (0, -.3, -.4, 1)), 10: ((.7, 0, 0, 0, 0, .4), (0, .6, .6, -.2)), 11: ((.2, .1), (.4, 0, -.5, .7)),
         12: ((0, 0, 0, .5), (0, .9, .2)), 13: ((.6, .3), (0, 0, 0, .8)), 15: ((0, 0, 0, 0, 0, 0, .7), (.3, 0, 0, .3)), 16: ((0, 0, 0, 0, 0, 0, .5), (1.1, 0, -.6)), 17: ((0, 0, 0, 0, 0, .7, .2), (0, .5, .7, -.2)), 18: ((0, 0, 0, 0, 0, 0, .9, .1), (0, 0, 0, .7)), 20: ((0, 0, 0, .3), (0, 0, 0, .8)), 21: ((.3, 0, 0, 0, 0, .3), (0, .2, .3, .3))}
REGARDS = 1, 2, 4, 8, 5, 9, 6, 10, 0
def avance(debut, duree, t): s = t - debut; return 1 if duree <= 0 or s >= duree else 0 if s <= 0 else s / duree
class Perso:
    def __init__(self, d, danse, partie=0, boucle=0):
        assert d[:4] == b"PER1"; self.d = d; _, _, n, t = U(">4s3I", d); self.tex = [texture(d, t + 16 * i) for i in range(n)]; self.blocs = []; self.boucle = boucle
        e = U(">16I", danse); nc, nt = e[:2]; noms = U(f">{nc + nt}I", danse, 64); base = 64 + 4 * (nc + nt); a, h = 12 + 8 * nc, 12 + 8 * nt; tout = sum(e[3 + 2 * i] for i in range(7)); self.n = e[3 + 2 * partie]; self.danse = danse
        ou = (base + e[2 + 2 * partie] * a, a, noms[:nc]), (base + tout * a + e[2 + 2 * partie] * h, h, noms[nc:])
        for k in 0, 1:
            rac, tete, no, nm, nl, ns, ni, nci, o, m, l, s, x, c = U(">2i12I", d, 32 + 56 * k); b = {"racine": rac, "tete": tete, "images": ou[k][0], "pas": ou[k][1]}
            b["os"] = [U(">Ii3f", d, o + 20 * i) for i in range(no)]; P = {q: i for i, q in reversed(list(enumerate(ou[k][2])))}; b["piste"] = [P.get(q[0], -1) for q in b["os"]]
            b["mat"] = [(U(">i", d, m + 68 * i)[0], m44(d, m + 68 * i + 4)) for i in range(nm)]; b["lots"] = [U(">i3I", d, l + 16 * i) for i in range(nl)]; S = [U(">5f4B4B4f", d, s + 44 * i) for i in range(ns)]
            b["pos"], b["uv"], b["coul"] = [v[:3] for v in S], [v[3:5] for v in S], [v[5:9] for v in S]; b["poids"] = [[(q, w) for q, w in zip(v[9:13], v[13:]) if w > 0] for v in S]; b["ind"] = U(f">{ni}H", d, x); b["cib"] = [U(">5I", d, c + 20 * i) for i in range(nci)]; self.blocs.append(b)
        self.place, self.angle = (0, 0, 0), 0; self.debut()
    def debut(self): self.expr, self.main, self.bou, self.reg = NEUTRE, [2, 2], [8, 0, 0, [0.] * 8], [8, 0, 0, 0, [0.] * 4]; self.ferme = self.bouge = self.vers = 0; self.cligne = 1; self.yeux = 0, 0; self.repos = 0
    def bouche(self, t): b = self.bou; f = avance(b[1], b[2], t); return [x * (1 - f) + (f if i == b[0] else 0) for i, x in enumerate(b[3])]
    def regard(self, t): r = self.reg; f = avance(r[1], r[2], t); return [x * (1 - f) + (r[3] * f if REGARDS[r[0]] >> i & 1 else 0) for i, x in enumerate(r[4])]
    def ordre(self, code, a, t):
        if code == 22 and a[1] != self.expr and 0 <= a[1] <= 22: self.expr = a[1]; self.bouge = self.ferme = 0; self.repos = t; self.cligne = a[1] not in (1, 2, 4)
        elif code == 18: self.bouge = 1; self.vers = a[1] == 1; self.yeux = t, a[2] * .001; self.cligne = 0
        elif code == 19 and a[2] != self.bou[0]: self.bou = [a[2], t, a[3] * .001, self.bouche(t)]
        elif code == 21 and a[1] != self.reg[0] and 0 <= a[1] <= 8: self.reg = [a[1], t, a[2] * .001, a[3] * .001, self.regard(t)]
        elif code == 20 and a[1] in (0, 1): self.main[a[1]] = a[2]
    def fermeture(self, t):
        f = float(self.ferme)
        if self.bouge:
            a = avance(*self.yeux, t); f = a if self.vers else 1 - a
            if a >= 1: self.bouge = 0; self.ferme = self.vers; self.repos = t; self.cligne |= not self.vers
        if self.cligne and not self.ferme and not self.bouge:
            s = t - self.repos - 3 - ((int(self.repos * 1000) * 2654435761 & 0xFFFFFFFF) >> 24) * (3 / 256)
            if 0 <= s < .12: f = s / .06 if s < .06 else 2 - s / .06
            elif s >= .12: self.repos = t
        return f
    def squelette(self, b, corps, im, origine):
        d = self.danse; i = int(im); j = i + 1 if i + 1 < self.n else 0 if self.boucle else i; f = im - i; A, B = b["images"] + i * b["pas"], b["images"] + j * b["pas"]; z = self.blocs[0]
        p = lambda k: U(">3f", d, z["images"] + k * z["pas"]); q, u, v = (sum(abs(x - y) for x, y in zip(p(k), p(l))) for k, l in ((max(i - 1, 0), i), (i, j), (j, min(j + 1, self.n - 1))))
        if u > 1 and (u > 30 or u > 3 * q and u > 3 * v): f = 0                            # a cut, not a flight (miku.c)
        M = []
        for k, (_, pa, *t) in enumerate(b["os"]):
            c = b["piste"][k]; r = UN[0][:3], UN[1][:3], UN[2][:3]
            if c >= 0:
                u, v = U(">4h", d, A + 12 + 8 * c), U(">4h", d, B + 12 + 8 * c); g = -f if sum(x * y for x, y in zip(u, v)) < 0 else f; r = tourner(*normer([x * (1 - f) + y * g for x, y in zip(u, v)]))
            if corps and k == b["racine"] and any(U(">3f", d, A)): t = [x * (1 - f) + y * f for x, y in zip(U(">3f", d, A), U(">3f", d, B))]      # no place in the dance: the one of the body at rest (miku.c)
            M.append(mul((r[0] + (0,), r[1] + (0,), r[2] + (0,), (*t, 1)), M[pa] if pa >= 0 else origine))
        return M
    def poser(self, danse, t, e):
        im = max(0, danse * 30); im = math.fmod(im, self.n) if self.boucle else min(im, self.n - 1); a = self.angle * RAD; c, s = math.cos(a), math.sin(a)
        self.mondes = [self.squelette(self.blocs[0], 1, im, ((c, 0, -s, 0), (0, 1, 0, 0), (s, 0, c, 0), (*self.place, 1)))]; self.mondes.append(self.squelette(self.blocs[1], 0, im, self.mondes[0][self.blocs[0]["tete"]])); self.pts = []
        o, sou = FACES.get(self.expr, ((), ())); o = [*o, *[0] * (8 - len(o))]; w = {(0, i): o[i] * (1 - e) for i in range(7)}; w[0, 16] = o[7] + e * (1.08 - o[7])
        w |= {(1, i): x for i, x in enumerate(sou)} | {(0, 8 + i): x for i, x in enumerate(self.bouche(t))} | {(g, i): x for g in (2, 3) for i, x in enumerate(self.regard(t))}
        for i in 0, 1:
            if 0 <= self.main[i] < 8: w[4 + i, self.main[i]] = 1
        for b, M in zip(self.blocs, self.mondes):
            P = list(b["pos"])
            for genre, num, n, ind, ec in b["cib"]:
                k = w.get((genre, num), 0)
                if k:
                    for i, v in zip(U(f">{n}H", self.d, ind), struct.iter_unpack(">3f", self.d[ec:ec + 12 * n])): p = P[i]; P[i] = p[0] + k * v[0], p[1] + k * v[1], p[2] + k * v[2]
            m = [mul(inv, M[i]) for i, inv in b["mat"]]; Q = []
            for (x, y, z), w_ in zip(P, b["poids"]):
                X = Y = Z = 0
                for q, k in w_: q = m[q]; X += k * (x * q[0][0] + y * q[1][0] + z * q[2][0] + q[3][0]); Y += k * (x * q[0][1] + y * q[1][1] + z * q[2][1] + q[3][1]); Z += k * (x * q[0][2] + y * q[1][2] + z * q[2][2] + q[3][2])
                Q.append((X, Y, Z))
            self.pts.append(Q)
    def ombre(self, toile, sol):                                  # as on PSP: a round one under the hips, darker towards the middle
        h = self.mondes[0][self.blocs[0]["racine"]][3]; n = 24; P = [(h[0], sol, h[2])] + [(h[0] + OMBRE * math.cos(k * math.tau / n), sol, h[2] + OMBRE * math.sin(k * math.tau / n)) for k in range(n)]
        Q = [tuple(a * x + b * y + c * z + d for a, b, c, d in toile.vue) for x, y, z in P]; toile.triangles(Q, [i for k in range(n) for i in (0, k + 1, (k + 1) % n + 1)], [(0, 0)] * len(Q), [(0, 0, 0, 153)] + [(0, 0, 0, 0)] * n, None, 1, 0, -1, False)
    def dessiner(self, toile, attente=None):                                        # attente: the see-through pieces of the stage, sorted with those of the costume
        A = [] if attente is None else attente; m = toile.vue; (a0, a1, a2, a3), (b0, b1, b2, b3), (c0, c1, c2, c3) = m
        for b, P in zip(self.blocs, self.pts):
            Q = [(a0 * x + a1 * y + a2 * z + a3, b0 * x + b1 * y + b2 * z + b3, c0 * x + c1 * y + c2 * z + c3) for x, y, z in P]
            for im, de, n, fa in b["lots"]:
                if im < 0: continue
                I = b["ind"][de:de + n]
                if fa & 2: A.append((-sum((sum(Q[i][e] for i in I) / n) ** 2 for e in range(3)), len(A), (Q, I, b["uv"], b["coul"], self.tex[im], 1, 0, -1)))
                else: toile.triangles(Q, I, b["uv"], b["coul"], self.tex[im], 1, 0, 100, True)
        if attente is None: transparents(toile, A, 1)

# ---- the show (pv.c) ----
PREMIERS = "00_000 01_000 02_000 03_000 06_002 07_001 04_000 05_001".split()
def de_2nd(dc, n):
    f = f"{dc}/menu.bin"; d = open(f, "rb").read() if os.path.exists(f) else bytes(4); return any(U(">2I", d, 32 + 48 * i) == (n, 1) for i in range(U(">I", d)[0]))
class Spectacle:
    def __init__(self, dc, dk, n):
        lire = lambda f: open(f, "rb").read(); d = lire(f"{dc}/{n:02d}.pv"); magie, _, no, o, *cam, de, ef, q0, q1, fin = U(">4s7I2if", d); assert magie == b"PV01"; q1 = q0 if U(">I", d, 52)[0] & 4 else q1; ou = lambda x: Scene(d[x:x + U(">I", d, x + 4)[0]]) if x else None
        self.ordres = [U(">f6i", d, o + 28 * i) for i in range(no)]; self.cam = [ou(x) for x in cam]; self.decor, self.effets = ou(de), Scene(lire(f"{dc}/{n:02d}_MM.dcw")) if U(">I", d, 52)[0] & 2 else ou(ef); self.fin = fin
        c = ["00_000_2" if not q and de_2nd(dc, n) and os.path.exists(f"{dk}/s00_000_2.per") else PREMIERS[q] for q in (q0, q1)]        # Miku of 2nd for its songs (pv.c)
        self.persos = [Perso(lire(f"{dk}/s{c[i]}.per"), lire(f"{dc}/{n:02d}{'_b' * i}.dan")) if q >= 0 else None for i, q in enumerate((q0, q1))]
        self.debut()
    def debut(self):
        for s in self.persos:
            if s: s.debut(); s.place, s.angle = (0, 0, 0), 0
        self.i = self.type = self.plan = self.lieu = 0; self.date, self.lieu_date, self.e = [-1, 0], 0, {}; self.p = [{"vu": 1, "ombre": 1, "sol": .02} for _ in "ab"]
    def avancer(self, t):
        while self.i < len(self.ordres) and self.ordres[self.i][0] <= t:
            q, code, *p = self.ordres[self.i]; self.i += 1; c = p[0] == 1; s, k = self.persos[c], self.p[c]
            if code == 13:
                self.type, self.plan = p[0] == 1, p[1]
                if self.type or self.date[0] < 0: self.date[self.type] = q
            elif code == 14:
                if self.lieu != p[0]: self.lieu, self.lieu_date = p[0], q
            elif code == 17: self.lieu = 0 if self.lieu == p[0] else self.lieu
            elif code == 9: self.e.pop(p[1], None); self.e[p[1]] = p[0], q     # kept in the order of the launches, as in pv.c
            elif code == 4: k["vu"] = p[1] == 1
            elif code == 5: k["ombre"] = p[1] == 1
            elif code == 29: k["sol"] = p[1] * .001
            elif s and code == 2: s.place = [x * .001 for x in p[1:4]]
            elif s and code == 3: s.angle = p[1] * .001
            elif s: s.ordre(code, p, q)
        self.yeux = [s.fermeture(t) if s else 0 for s in self.persos]
    def image(self, t):
        r = self.cam[self.type] and self.cam[self.type].camera(self.plan, t - max(0, self.date[self.type])); m, fov, pres, loin = r or (((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 4, 16, 1)), 54.43, .2, 500)
        T = Toile(); T.regarder(m, fov, max(pres, .05), loin if loin > 10 else 500); A = []
        if self.lieu and self.decor: self.decor.dessiner(T, self.lieu - 1, t - self.lieu_date, 0, A)
        L_ = [(s, k) for s, k, e in zip(self.persos, self.p, self.yeux) if s and k["vu"] and not s.poser(t, t, e)]
        for s, k in L_:
            if k["ombre"]: s.ombre(T, s.place[1] + k["sol"])
        for s, _ in L_: s.dessiner(T, A)
        E = [(n - 1, q, self.effets.groupes[n - 1][5]) for k, (n, q) in self.e.items() if 1 <= k < 7 and self.effets and 0 < n <= len(self.effets.groupes)]
        for n, q, c in E:
            if c != 1: self.effets.dessiner(T, n, t - q, 0, A)
        transparents(T, A, 1); T.regarder(m, 54.43, .05, 500)                   # fixed to the screen: a view of its own
        for n, q, c in E:
            if c == 1: self.effets.dessiner(T, n, t - q, 1, A); transparents(T, A, 0)
        return T.image()

def portrait(dc, dk, costume):
    """le costume debout, comme la page des modules : 120 x 120 autour du visage"""
    lire = lambda f: open(f, "rb").read(); p = Perso(lire(f"{dk}/s{costume}.per"), lire(f"{dc}/accueil.dan"), 0, 1); p.poser(0, 0, 0); h = p.mondes[0][p.blocs[0]["tete"]][3]
    T = Toile((10., 16., 34.)); T.regarder(((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (h[0], h[1] + .25, h[2] + 6.2, 1)), 54.43, .2, 100); p.dessiner(T); return T.image().crop((180, 76, 300, 196))

def _preparer(*a): global SP; SP = Spectacle(*a)
def _une(a): k, debut, pas = a; t = debut + k * pas; SP.debut(); SP.avancer(t); return k, SP.image(t)
def film(dc, dk, chanson, debut, pas, nombre, processus):
    """-> [(numero, image)], dans le desordre"""
    with cf.ProcessPoolExecutor(processus, initializer=_preparer, initargs=(dc, dk, chanson)) as x: yield from x.map(_une, [(k, debut, pas) for k in range(nombre)])
if __name__ == "__main__":
    dc, dk, n, de, pas, nb, S = sys.argv[1:8]; os.makedirs(S, exist_ok=True)
    for k, im in film(dc, dk, int(n), float(de), float(pas), int(nb), min(24, os.cpu_count() or 4)): im.save(f"{S}/{k:03d}.png")
