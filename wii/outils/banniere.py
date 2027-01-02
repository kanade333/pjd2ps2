# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The animation of the game in the Wii Menu (opening.bnr): banniere.py folder_of_pictures music start output.bnr
85 pictures of the dance, 12 a second (CMPR), the logo, 7.13 seconds of music (19 beats at 160) in a loop (BNS); the icon.
The dance and the sound start together with the entrance: the loop of the pictures begins 30 pictures later than the one of the sound.
WiiFlow has only 4 MB for the whole file, its pictures and its sound at once: compressed pictures (LZ77, like the channels of the console), a file of 2 MB. All of it is written by us, without any tool or file of Nintendo."""
import concurrent.futures as cf, hashlib, math, os, struct, sys
from operator import mul
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageDraw
import habillage
N, PAS, L, H = 85, 5, 272, 152; TOUR, ENTREE = 428, 30       # frames (60 a second) of the loop and of the entrance
al = lambda b, n=32: b + bytes(-len(b) % n)

def cmpr(im):
    L, H = im.size; p = im.convert("RGB").tobytes(); r = bytearray(); l3 = 3 * L; coder = struct.Struct(">HHI").pack
    R5, R6 = [min(31, round(x * 31 / 255)) for x in range(256)], [min(63, round(x * 63 / 255)) for x in range(256)]; I5, I6 = [x * 255 // 31 for x in range(32)], [x * 255 // 63 for x in range(64)]
    for Y in range(0, H, 8):
        for X in range(0, L, 8):
            for y, x in ((Y, X), (Y, X + 4), (Y + 4, X), (Y + 4, X + 4)):
                o = y * l3 + 3 * x; q = p[o:o + 12] + p[o + l3:o + l3 + 12] + p[o + 2 * l3:o + 2 * l3 + 12] + p[o + 3 * l3:o + 3 * l3 + 12]
                C = q[::3], q[1::3], q[2::3]; lo = [min(V) for V in C]; hi = [max(V) for V in C]; e = [h - l for h, l in zip(hi, lo)]; a = e.index(max(e)); axe = C[a]; sa = sum(axe)
                for i, V in enumerate(C):                               # the diagonal of the box that follows the colours
                    if i != a and 16 * sum(map(mul, V, axe)) < sum(V) * sa: lo[i], hi[i] = hi[i], lo[i]
                u, v = R5[hi[0]] << 11 | R6[hi[1]] << 5 | R5[hi[2]], R5[lo[0]] << 11 | R6[lo[1]] << 5 | R5[lo[2]]
                if u < v: u, v = v, u
                if u == v: r += coder(u, v, 0); continue
                r0, v0, b0 = I5[u >> 11], I6[u >> 5 & 63], I5[u & 31]; r1, v1, b1 = I5[v >> 11], I6[v >> 5 & 63], I5[v & 31]; r2, v2, b2 = (2 * r0 + r1) // 3, (2 * v0 + v1) // 3, (2 * b0 + b1) // 3; r3, v3, b3 = (r0 + 2 * r1) // 3, (v0 + 2 * v1) // 3, (b0 + 2 * b1) // 3; w = 0
                for R, G, B in zip(*C):                                 # the nearest of the four, the first one if it is a tie
                    k = 0; d = (R - r0) ** 2 + (G - v0) ** 2 + (B - b0) ** 2
                    if (z := (R - r1) ** 2 + (G - v1) ** 2 + (B - b1) ** 2) < d: d = z; k = 1
                    if (z := (R - r2) ** 2 + (G - v2) ** 2 + (B - b2) ** 2) < d: d = z; k = 2
                    if (R - r3) ** 2 + (G - v3) ** 2 + (B - b3) ** 2 < d: k = 3
                    w = w << 2 | k
                r += coder(u, v, w)
    return bytes(r)
def tpl(im, f):
    """f : 14 CMPR, 6 RGBA8"""
    L, H = im.size
    if f == 14: d = cmpr(im)
    else: d = habillage.tex(im, None, 0)[32:]
    return al(struct.pack(">IIIII", 0x0020AF30, 1, 12, 0x14, 0) + struct.pack(">HHIIIIIIfBBBB", H, L, f, 0x40, 0, 0, 1, 1, 0, 0, 0, 0, 0) + bytes(0x40 - 0x38)) + d
def vue(im): return tpl(im.crop((3, 0, 477, 260)).resize((L, H), Image.LANCZOS), 14)
def une(a): i, D = a; return vue(Image.open(f"{D}/{i:03d}.png").convert("RGB"))

def u8(arbre):
    noeuds, noms, data = [], b"", b""
    def va(nom, x, parent):
        nonlocal noms, data
        i = len(noeuds); o = len(noms); noms += nom.encode() + b"\0"
        if isinstance(x, dict):
            noeuds.append([1, o, parent, 0])
            for k in x: va(k, x[k], i)
            noeuds[i][3] = len(noeuds)
        else: noeuds.append([0, o, len(data), len(x)]); data += al(x)
    va("", arbre, 0); t = 12 * len(noeuds) + len(noms); d0 = -(-(0x20 + t) // 64) * 64
    return al(struct.pack(">IIII16x", 0x55AA382D, 0x20, t, d0) + b"".join(struct.pack(">III", g << 24 | o, (a + d0) if not g else a, b) for g, o, a, b in noeuds) + noms, 64)[:d0].ljust(d0, b"\0") + data
def imd5(d): return b"IMD5" + struct.pack(">I8x", len(d)) + hashlib.md5(d).digest() + d

def lz77(d):
    """compression of the console: groups of 8 (one byte of flags), a copy = length - 3 on 4 bits, distance - 1 on 12"""
    r = bytearray(b"LZ77" + struct.pack("<I", 0x10 | len(d) << 8)); vu = {}; i, n = 0, len(d)
    while i < n:
        o = len(r); r.append(0); q = 0
        for b in range(8):
            if i >= n: break
            c = d[i:i + 3]; best = 0
            for j in vu.get(c, ()):
                if i - j > 4096 or best and d[j + best:j + best + 1] != d[i + best:i + best + 1]: continue
                k = 3; m = min(18, n - i)
                while k < m and d[j + k] == d[i + k]: k += 1
                if k > best and len(c) == 3 and m > 2: best, ou = k, j
                if best == 18: break
            if best: q |= 128 >> b; r += struct.pack(">H", (best - 3) << 12 | i - ou - 1)
            else: r.append(d[i])
            for k in range(i, i + (best or 1)): vu[d[k:k + 3]] = (k, *vu.get(d[k:k + 3], ())[:3])
            i += best or 1
        r[o] = q
    return bytes(r)
def adpcm(v):
    """one channel of 16-bit samples -> (coefficients, blocks): 14 samples in 8 bytes, 8 pairs of coefficients found by groups"""
    v = v + [0] * (-len(v) % 14); F = []
    for i in range(0, len(v), 14 * max(1, len(v) // 14 // 1500)):          # the best pair of a part of the blocks
        a = b = c = e = g = 0
        for k in range(max(2, i - 14), i + 14): x, y, z = v[k], v[k - 1], v[k - 2]; a += y * y; b += y * z; c += z * z; e += x * y; g += x * z
        t = a * c - b * b
        if t > 1e-3 * a * c and a: F.append((max(-15.9, min(15.9, (e * c - g * b) / t)), max(-15.9, min(15.9, (g * a - e * b) / t))))
    F.sort(); C = [F[(2 * k + 1) * len(F) // 16] for k in range(8)] if len(F) > 7 else [(0, 0), (.9, 0), (1.8, -.85), (1.6, -.7), (1.2, -.3), (1.9, -.95), (.5, 0), (1, 0)]
    for _ in range(12 if len(F) > 7 else 0):
        G = [[] for _ in C]
        for f in F: G[min(range(8), key=lambda k: (f[0] - C[k][0]) ** 2 + (f[1] - C[k][1]) ** 2)].append(f)
        C = [(sum(x for x, _ in g) / len(g), sum(y for _, y in g) / len(g)) if g else c for g, c in zip(G, C)]
    C = [(round(a * 2048), round(b * 2048)) for a, b in C]; r = bytearray(); h1 = h2 = 0
    for i in range(0, len(v), 14):
        p = v[i:i + 14]; y = [h1, *p[:13]]; z = [h2, h1, *p[:12]]; E = []
        for k, (a, b) in enumerate(C): E.append((max([abs(m - (a * n + b * o >> 11)) for m, n, o in zip(p, y, z)]), k))
        E.sort(); mieux = None
        for e, k in E[:2]:
            a, b = C[k]; s = 0
            while s < 12 and e > 7 << s: s += 1
            for s in (max(0, s - 1), s, min(12, s + 1)):
                u, w, q, t = h1, h2, [], 0
                for m in p:
                    d = a * u + b * w; n = max(-8, min(7, ((m << 11) - d + (1 << s + 10)) >> s + 11)); x = max(-32768, min(32767, d + (n << s + 11) + 1024 >> 11)); t += (x - m) ** 2; q.append(n & 15); w, u = u, x
                if mieux is None or t < mieux[0]: mieux = t, k << 4 | s, q, u, w
        _, e, q, h1, h2 = mieux; r.append(e); r += bytes(q[j] << 4 | q[j + 1] for j in range(0, 14, 2))
    return C, bytes(r)
def bns(voies, hz):
    """the sound of a channel, that starts again at its end"""
    n = len(voies[0]); (ca, a), (cb, b) = map(adpcm, voies); x = lambda C, d: struct.pack(">16h", *(v for c in C for v in c)) + struct.pack(">HHhhHhhH", 0, d[0], 0, 0, d[0], 0, 0, 0)
    info = b"INFO" + struct.pack(">IBBBBHHIIII", 0xA0, 0, 1, 2, 0, hz, 0, 0, n, 0x18, 0) + struct.pack(">8I", 0x20, 0x2C, 0, 0x38, 0, len(a), 0x68, 0) + x(ca, a) + x(cb, b); assert len(info) == 0xA0
    data = al(b"DATA" + struct.pack(">I", 8 + len(a) + len(b)) + a + b); return b"BNS " + struct.pack(">IIHHIIII", 0xFEFF0100, 0xC0 + len(data), 0x20, 2, 0x20, 0xA0, 0xC0, len(data)) + info + data

sec = lambda m, d: m + struct.pack(">I", 8 + len(al(d, 4))) + al(d, 4)
nom = lambda s, n: s.encode().ljust(n, b"\0")
def pane(m, n, x, y, l, h, alpha=255, plus=b""): return sec(m, struct.pack(">BBBB", 1, 4, alpha, 0) + nom(n, 16) + bytes(8) + struct.pack(">10f", x, y, 0, 0, 0, 0, 1, 1, l, h) + plus)
def image(n, mat, x, y, l, h, alpha=255, coul=(0xFFFFFFFF,) * 4, tex=1): return pane(b"pic1", n, x, y, l, h, alpha, struct.pack(">4IHBB", *coul, mat, tex, 0) + struct.pack(">8f", 0, 0, 1, 0, 0, 1, 1, 1) * tex)
def matiere(n, t):
    r = nom(n, 20) + struct.pack(">12h", 0, 0, 0, 0, 255, 255, 255, 255, 255, 255, 255, 255) + b"\xff" * 16
    if t is None: return r + struct.pack(">I", 0)
    return r + struct.pack(">I", 1 | 1 << 4 | 1 << 8) + struct.pack(">HBB", t, 0, 0) + struct.pack(">5f", 0, 0, 0, 1, 1) + bytes((1, 4, 30, 0))
def brlyt(l, h, tex, mats, panes, noms_):
    o, n = b"", b""
    for t in tex: o += struct.pack(">II", 8 * len(tex) + len(n), 0); n += t.encode() + b"\0"
    M = [matiere(*m) for m in mats]; p, k = b"", 12 + 4 * len(M)
    for m in M: p += struct.pack(">I", k); k += len(m)
    s = [sec(b"lyt1", struct.pack(">Bxxxff", 1, l, h)), sec(b"txl1", struct.pack(">HH", len(tex), 0) + o + n), sec(b"mat1", struct.pack(">HH", len(M), 0) + p + b"".join(M)), pane(b"pan1", "RootPane", 0, 0, l, h), sec(b"pas1", b"")] + panes + [sec(b"pae1", b""), sec(b"grp1", nom("RootGroup", 16) + bytes(4)), sec(b"grs1", b""), sec(b"grp1", nom("Tout", 16) + struct.pack(">HH", len(noms_), 0) + b"".join(nom(x, 16) for x in noms_)), sec(b"gre1", b"")]
    c = b"".join(s); return b"RLYT" + struct.pack(">HHIHH", 0xFEFF, 8, 16 + len(c), 16, len(s)) + c
def brlan(images, anims, textures=()):
    """anims : (nom, matiere?, [(b"RLPA", [(index, cible, cles)])]) ; cles (image, valeur) douces, ou RLTP (image, numero)"""
    o, n = b"", b""
    for t in textures: o += struct.pack(">I", 4 * len(textures) + len(n)); n += t.encode() + b"\0"
    ent = al(o + n, 4); corps, ou = b"", []; base = 20 + len(ent) + 4 * len(anims)
    for a, mat, tags in anims:
        T = []
        for m, E in tags:
            X = []
            for i, c, K in E:
                if m == b"RLTP": X.append(struct.pack(">BBBBHHI", i, c, 1, 0, len(K), 0, 12) + b"".join(struct.pack(">fHH", f, v, 0) for f, v in K))
                else: X.append(struct.pack(">BBBBHHI", i, c, 2, 0, len(K), 0, 12) + b"".join(struct.pack(">fff", f, v, 0) for f, v in K))
            k, p = 8 + 4 * len(X), b""
            for x in X: p += struct.pack(">I", k); k += len(x)
            T.append(m + struct.pack(">Bxxx", len(X)) + p + b"".join(X))
        k, p = 24 + 4 * len(T), b""
        for x in T: p += struct.pack(">I", k); k += len(x)
        ou.append(base + len(corps)); corps += nom(a, 20) + struct.pack(">BBH", len(T), mat, 0) + p + b"".join(T)
    c = sec(b"pai1", struct.pack(">HBxHHI", images, 1, len(textures), len(anims), 20 + len(ent)) + ent + b"".join(struct.pack(">I", x) for x in ou) + corps)
    return b"RLAN" + struct.pack(">HHIHH", 0xFEFF, 8, 16 + len(c), 16, 1) + c

CHANSON, DEBUT = 27, 1094 / 30             # the part chosen by the author: 7.07 s, 19 beats with the last image held a little
def pcm(adx, de, n):
    """n samples at 32 kHz from the second de, out of the ADX blocks of a song (44.1 kHz, 500 Hz): (left, right)"""
    b0 = max(0, int(de * 44100 / 32) - 40); b1 = min(len(adx) // 36, int((de + n / 32000) * 44100 / 32) + 3); V = [], []
    for c in 0, 1:
        a = z = 0; v = V[c]
        for b in range(b0, b1):
            o = 36 * b + 18 * c; e = adx[o] << 8 | adx[o + 1]
            for i in range(32):
                q = adx[o + 2 + i // 2]; q = q & 15 if i & 1 else q >> 4; a, z = max(-32768, min(32767, (q - 16 if q > 7 else q) * e + ((7334 * a - 3283 * z) >> 12))), a; v.append(a)
    # to 32 kHz: 320 filters of 24 points, cut just under 16 kHz
    F = []; T = 24
    for k in range(320):
        f = [(.70 * (math.sin(math.pi * .70 * x) / (math.pi * .70 * x) if x else 1)) * (.5 + .5 * math.cos(math.pi * x / (T / 2 + 1))) for x in (i - T // 2 + 1 - k / 320 for i in range(T))]; s = sum(f); F.append([x / s for x in f])
    r = [], []; p0 = round((de * 44100 - 32 * b0) * 320)
    for i in range(n):
        j, k = divmod(p0 + i * 441, 320); f = F[k]
        for c in 0, 1: r[c].append(sum(map(lambda x, y: x * y, f, V[c][j - T // 2 + 1:j + T // 2 + 1])))
    return r
def rgb5a3(im):
    p = im.convert("RGB").load(); L, H = im.size; return b"".join(struct.pack(">H", 0x8000 | p[x, y][0] >> 3 << 10 | p[x, y][1] >> 3 << 5 | p[x, y][2] >> 3) for Y in range(0, H, 4) for X in range(0, L, 4) for y in range(Y, Y + 4) for x in range(X, X + 4))
def enseigne(ill, logo):
    """banner.bin, what the Wii Menu shows of the save: its name, a picture of 192 x 64 (the logo on white, that melts into her) and an icon of 48 x 48. The game writes it next to its save"""
    fond = Image.new("RGB", (450, 150), (255, 255, 255)); fond.paste(ill, (112, -4)); b = fond.resize((192, 64), Image.LANCZOS).convert("RGBA")
    u = [min(1, max(0, (x - 70) / 52)) for x in range(192)]; m = Image.new("L", (192, 1)); m.putdata([round(255 * (1 - t * t * (3 - 2 * t))) for t in u]); b.paste((255, 255, 255, 255), (0, 0), m.resize((192, 64)))
    g = logo.crop(logo.getbbox()); h = round(g.height * 100 / g.width); b.alpha_composite(g.resize((100, h), Image.LANCZOS), (5, (64 - h) // 2))
    i = ill.crop((104, 0, 376, 272)).resize((48, 48), Image.LANCZOS); t = lambda s: s.encode("utf-16-be").ljust(64, b"\0")
    d = b"WIBN" + struct.pack(">IH22x", 0, 3) + t("Project DIVA 2nd & Extend") + t("PrimaPort") + rgb5a3(b) + rgb5a3(i); assert len(d) == 0x72A0; return d
def ecrire(V, adx, debut, S):
    """V: the N pictures as textures; adx: the blocks of the song"""
    VOIX = 0x10
    logo = habillage.logo(); T = {f"d{i:02d}.tpl": v for i, v in enumerate(V)}; T["logo.tpl"] = tpl(logo, 6); LX, LY = -182, -72
    lyt = brlyt(608, 456, ["d00.tpl", "logo.tpl"], [("Danse", 0), ("Logo", 1), ("Voile", None)], [image("Danse", 0, 0, 0, 832, 456), image("Voile", 2, 0, -128, 832, 200, 255, (0x04103000, 0x04103000, 0x041030E0, 0x041030E0), 0), image("Logo", 1, LX, LY, 224, 102)], ["Danse", "Voile", "Logo"])
    TX = [f"d{i:02d}.tpl" for i in range(N)]
    deb = brlan(ENTREE, [("Danse", 0, [(b"RLVC", [(0, VOIX, [(0, 0), (20, 255)])])]), ("Logo", 0, [(b"RLVC", [(0, VOIX, [(4, 0), (28, 255)])]), (b"RLPA", [(0, 0, [(4, LX - 90), (29, LX)])])]), ("Danse", 1, [(b"RLTP", [(0, 0, [(PAS * i, i) for i in range(ENTREE // PAS)])])])], TX)
    bou = brlan(TOUR, [("Danse", 0, [(b"RLVC", [(0, VOIX, [(0, 255)])])]), ("Logo", 0, [(b"RLVC", [(0, VOIX, [(0, 255)])]), (b"RLPA", [(0, 0, [(0, LX)]), (0, 1, [(TOUR * i // 4, LY + 5 * (i & 1)) for i in range(5)])])]), ("Danse", 1, [(b"RLTP", [(0, 0, sorted(((PAS * i - ENTREE) % TOUR, i) for i in range(N)))])])], TX)
    ban = u8({"arc": {"anim": {"banner_Loop.brlan": bou, "banner_Start.brlan": deb}, "blyt": {"banner.brlyt": lyt}, "timg": T}})
    # icone : l'illustration, puis le logo sur fond blanc, en fondu
    ill = Image.open(habillage.E + "load_30.png").convert("RGB").crop((16, 120, 496, 392)); a = ill.crop((62, 0, 425, 272)).resize((128, 96), Image.LANCZOS); b = Image.new("RGBA", (128, 96), (255, 255, 255, 255)); g = logo.resize((120, 56), Image.LANCZOS); b.alpha_composite(g, (4, 20))
    ico = u8({"arc": {"anim": {"icon.brlan": brlan(480, [("Logo", 0, [(b"RLVC", [(0, VOIX, [(0, 0), (200, 0), (230, 255), (440, 255), (470, 0)])])])])}, "blyt": {"icon.brlyt": brlyt(128, 96, ["miku.tpl", "logo.tpl"], [("Miku", 0), ("Logo", 1)], [image("Miku", 0, 0, 0, 128, 96), image("Logo", 1, 0, 0, 128, 96, 0)], ["Miku", "Logo"])}, "timg": {"miku.tpl": tpl(a.convert("RGBA"), 6), "logo.tpl": tpl(b, 6)}}})
    n = int(TOUR / 60 * 32000); R = 960                                       # the loop falls on the bar: the end melts for 30 ms into what comes before the start
    open(os.path.join(os.path.dirname(S), "enseigne.bin"), "wb").write(enseigne(ill, logo))
    son = bns([[max(-32768, min(32767, int(.8 * (v[i + R] if i < n - R else (v[i + R] * (n - i) + v[i + R - n] * (i + R - n)) / R)))) for i in range(n)] for v in pcm(adx, debut - R / 32000, n + R)], 32000); ban = lz77(ban)
    t = "Project DIVA extend (2nd)".encode("utf-16-be").ljust(84, b"\0"); e = bytearray(bytes(64) + b"IMET" + struct.pack(">IIIIII", 0x600, 3, len(ico), len(ban), len(son), 0) + t * 10 + bytes(588 + 16)); assert len(e) == 0x600, hex(len(e)); e[0x5F0:] = hashlib.md5(e).digest()
    f = bytes(e) + u8({"meta": {"banner.bin": imd5(ban), "icon.bin": imd5(ico), "sound.bin": imd5(son)}}); open(S, "wb").write(f); print(len(f), "octets : image", len(ban), "icone", len(ico), "son", len(son), n / 32000, "s")

if __name__ == "__main__":
    import chansons
    D, mus, debut, S = sys.argv[1], sys.argv[2], float(sys.argv[3]), sys.argv[4]
    with cf.ProcessPoolExecutor(12) as x: V = list(x.map(une, [(i, D) for i in range(N)], chunksize=4))
    ecrire(V, chansons.blocs(mus), debut, S)
