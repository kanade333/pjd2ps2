# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The square letters of the game, cut out of its own pictures: the titles of the songs (17 dots high), the screen before a song (11 dots) and the authors (9 dots).
From them, three fonts for our english words: 1 the titles of the pages (12 dots, two tones, as « DIVA » and « PV » of the real titles), 2 the screen before a song, 3 its small line.
A letter that a size never shows comes from another size. The games of a player may hold other pictures than the original ones: a word is only cut
if its letters are as large as in the original games (lettres.json, made by habillage.py), else another picture, another size or the other font of the game gives it."""
import json, os
from PIL import Image, ImageChops
import titres
try: LETTRES = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "lettres.json"), encoding="ascii"))      # None: when habillage.py makes it
except FileNotFoundError: LETTRES = None
RELEVE = {}                                                 # when it is made: word -> how large each of its letters is
J = {"extend": "donnees/wii/extend/Diva2ExData/", "2nd": "donnees/wii/2nd/Diva2Data/"}
GRANDS = (9, 19, 21, 22, 39, 43, 44, 45, 50, 58, 61, 63, 65, 68, 75, 78, 86, 91)             # names written only with latin letters
MELES = {37: "Baby", 38: "(DSLRremix-re:edit)", 82: "(I.M.PLSE-EDIT)", 96: "-AppendMix-"}    # the end of some others
PETITS = {57: "WhiteFlame", 63: "KazuP", 74: "North-T", 82: "sasakure.UK", 47: "DECO*27", 52: "40mP", 75: "mikuru396", 11: "OSTERproject", 95: "Programming&AllInstrumental:ryo",
          44: "19'sSoundFactory", 46: "DixieFlatline", 59: "baker", 81: "wowaka", 94: "daniwell", 79: "samfree", 71: "azuma"}   # the last line of the authors
def morceaux(a, seuil=60):
    """the columns of a line that hold something -> [(x0, x1)]"""
    r, x = [], 0; p = [a.crop((x, 0, x + 1, a.height)).getextrema()[1] > seuil for x in range(a.width)]
    while x < a.width:
        if p[x]:
            d = x
            while x < a.width and p[x]: x += 1
            r.append((d, x))
        else: x += 1
    return r
def lignes(a, seuil=40):
    """the lines of a picture, from top to bottom -> [(y0, y1)]"""
    r, y = [], 0; p = [a.crop((0, y, a.width, y + 1)).getextrema()[1] > seuil for y in range(a.height)]
    while y < a.height:
        if p[y]:
            d = y
            while y < a.height and p[y]: y += 1
            r.append((d, y))
        else: y += 1
    return r
def planche(n): return Image.open(f"{J['extend' if n >= 66 or n in (37, 39, 40, 41, 53, 65) else '2nd']}pv_start_{n:02d}.png").convert("RGBA").getchannel("A")
def mesure(m, pied):
    """[width, height, how far under the foot, how much ink] of a letter; None: there is nothing"""
    q = m.point(lambda v: 255 * (v > 100)).getbbox(); return q and [q[2] - q[0], q[3] - q[1], q[3] - pied, round(sum(m.getdata()) / 255)]
def justes(nom, L):
    """which letters of this word are those of the original games; L: [(mask, row of the foot)]. None when it is another word or another font: one of its letters may look like the right one by chance"""
    v = [mesure(*q) for q in L]
    if LETTRES is None: RELEVE[nom] = v; return [True] * len(L)
    e = LETTRES["mots"].get(nom, []); bons = [bool(a and b and all(abs(x - y) <= 1 for x, y in zip(a[:3], b)) and abs(a[3] - b[3]) <= max(3, .2 * b[3])) for a, b in zip(v, e)]; return bons if len(e) == len(v) and all(bons) else None
def couper(r, b, m, t, nom):
    """the letters t of the line b, whose columns are m -> r[letter] = (mask, row under the letters that stand on the line); nom: this word in lettres.json"""
    fond = lambda x0, x1: b.crop((x0, 0, x1, b.height)).point(lambda v: 255 * (v > 100)).getbbox(); pied = sorted(q[3] for c, (x0, x1) in zip(t, m) if c not in "gjpqy(),;&:.-*'@" and (q := fond(x0, x1)))
    if not pied: return
    L = [(b.crop((x0 - 1, 0, x1 + 1, b.height)), pied[len(pied) // 2]) for x0, x1 in m]
    for c, q, v in zip(t, L, justes(nom, L) or ()):
        if v: r.setdefault(c, q)
def alphabets():
    """-> big, middle, small: {letter: (mask, its foot)}"""
    G, M, P = {}, {}, {}
    for n, t, r in [(n, titres.NOMS[n].replace(" ", ""), G) for n in GRANDS] + [(n, t, G) for n, t in MELES.items()] + [(n, t, P) for n, t in PETITS.items()]:
        a = planche(n).crop((0, 272, 480, 360)); L = lignes(a) or [(1, 2)]; y0, y1 = L[0] if r is G else L[-1]; b = a.crop((0, y0 - 1, 480, y1 + 1)); m = morceaux(b)[-len(t):]
        if len(m) == len(t): couper(r, b, m, t, f"{0 if r is G else 2}:{n}")
    a = planche(94)
    for t, q, r in ("EASY", (2, 464, 72, 490), M), ("NORMAL", (98, 464, 190, 490), M), ("HARD", (194, 464, 262, 490), M), ("EXTREME", (290, 464, 391, 490), M), ("0123456789", (94, 360, 260, 376), M):
        b = a.crop(q); m = morceaux(b, 90 if t[0] == "0" else 60)
        if len(m) == len(t): couper(r, b, m, t, "94:" + t)
    return G, M, P
def hauteur_E(A, k): return mesure(*A[k]["E"])[1] if LETTRES is None else LETTRES["E"][k]
def secours(c):
    """the letter of 16 dots of the game, without its dark edge -> (mask, its foot), height of its capitals"""
    f = titres.lettres(16); l = lambda c: ImageChops.multiply(f(c).getchannel("A"), f(c).convert("L")); q = Image.new("L", (10, 16)); q.paste(l(c), (1, 0)); e = l("E").point(lambda v: 255 * (v > 90)).getbbox(); return (q, e[3]), e[3] - e[1]
def prendre(c, k, A):
    """(mask, foot) of a letter at the size of the alphabet k: its own, or the one of another alphabet, or the one of the menus"""
    if c in A[k]: return A[k][c]
    j = next((j for j in range(3) if c in A[j]), None); (m, pied), e = (A[j][c], hauteur_E(A, j)) if j is not None else secours(c); s = hauteur_E(A, k) / e; return cadrer(m, pied, s, s, 40, 28), 28
def tenir(g, l):
    """the letter in a cell of this width: in the middle, and narrower if it does not fit"""
    if g.width == l: return g
    r = Image.new("RGBA", (l, g.height), (255, 255, 255, 0)); q = g.getchannel("A").getbbox()
    if q: m = g.crop((q[0], 0, q[2], g.height)); m = m.resize((max(1, l - 2), g.height), Image.LANCZOS) if m.width > l - 2 else m; r.paste(m, ((l - m.width) // 2, 0))
    return r
def mot(t, k=0):
    """a line in the big letters of the titles of the songs (k 0), or in the small ones of the authors (2), closer to one another"""
    A = alphabets(); G = {c: prendre(c, k, A) for c in t if c != " "}; h = max(m.height for m, _ in G.values()) + 12; S, x = Image.new("L", (24 * len(t), h)), 0
    for c in t:
        if c == " ": x += 11 - 3 * k; continue
        m, pied = G[c]; q = m.getbbox(); m = m.crop((q[0], 0, q[2], m.height)); a = Image.new("L", S.size); a.paste(m, (x, h - 8 - pied)); S.paste(255, (0, 0), a); x += m.width + (0 if k else 1)
    return S.crop(S.getbbox())
def cadrer(m, pied, kx, ky, h, base):
    """the letter at its new size in a cell of this height, its foot on the row `base`"""
    s = Image.new("L", (m.width + 8, m.height + 80)); s.paste(m, (4, 40)); q = m.point(lambda v: 255 * (v > 60)).getbbox(); l = max(1, round((q[2] - q[0]) * kx)); x = 4 + (q[0] + q[2]) / 2; y = 40 + pied
    return s.resize((l + 2, h), Image.LANCZOS, box=(max(0, x - (l + 2) / 2 / kx), y - base / ky, min(s.width, x + (l + 2) / 2 / kx), y + (h - base) / ky))
def police(k):
    """-> (height, {character: cell}); k: 1 titles of the pages, 2 screen before a song, 3 its small line"""
    G, M, P = alphabets(); h, cap = ((22, 12), (22, 11), (18, 9))[k - 1]; base = (17, 16, 13)[k - 1]; r = {}; A = G, M, P
    for c in map(chr, range(33, 127)):
        for j in (1, 0, 2) if k < 3 else (2, 1, 0):
            if c in A[j]: ky = cap / hauteur_E(A, j); r[c] = cadrer(*A[j][c], ky * (1, .94, 1)[0 if k != 1 else 1], ky, h, base); break
        else:
            if LETTRES and c in LETTRES["lettres"]: (m, pied), e = secours(c); r[c] = cadrer(m, pied, cap / e, cap / e, h, base)
    if k == 1:                                  # the real letters of the titles, then the two tones: clear above, darker under
        for f, t, q in ("room", "DIVA", (56, 22, 102, 44)), ("prvd", "PV", (56, 22, 82, 44)):
            b = Image.open(J["extend"] + f"menu_title_{f}.png").convert("RGBA").getchannel("A").crop(q)
            L = [(b.crop((x0 - 1, 0, x1 + 1, 22)), 17) for x0, x1 in morceaux(b)]; r.update({c: q for c, (q, _), v in zip(t, L, justes(t, L) or ()) if v})
    for c, m in r.items():
        i = Image.new("L", m.size, 255)
        if k == 1: i.paste(178, (0, 12, m.width, 22))
        r[c] = Image.merge("LA", (i, m))
    return h, r
# --- the help bar and the signs of the buttons ---------------------------------------------------------------------
BITS = {"A": "0E 11 11 1F 11 11 11", "B": "1E 11 11 1E 11 11 1E", "C": "0E 11 10 10 10 11 0E", "X": "11 11 0A 04 0A 11 11", "Y": "11 11 0A 04 04 04 04", "Z": "1F 01 02 04 08 10 1F", "1": "04 0C 04 04 04 04 0E", "2": "0E 11 01 06 08 10 1F",
        "+": "00 04 04 1F 04 04 00", "-": "00 00 00 1F 00 00 00", "S": "0E 11 10 0E 01 11 0E", "L": "10 10 10 10 10 10 1F", "P": "1E 11 11 1E 10 10 10", "R": "1E 11 11 1E 14 12 11", "^": "04 0E 1F 0E 0A 0A 00"}   # five dots by seven, as the ones of the real signs; ^ is a house
def lettre(m, c, x, y, v):
    for j, q in enumerate(BITS[c].split()):
        for i in range(5):
            if int(q, 16) >> (4 - i) & 1: m.putpixel((x + i, y + j), v)
def forme(l, h, dessin):
    """a white shape with soft edges: drawn eight times larger"""
    from PIL import ImageDraw
    g = Image.new("L", (l * 8, h * 8)); dessin(ImageDraw.Draw(g), l * 8 - 1, h * 8 - 1); return g.resize((l, h), Image.BOX)
def signes(noms):
    """-> the picture of the bar and of the signs, [(x, y, width, height) of each sign] of four kinds: white, in the bar; blue, in the windows; metal, on the screen before a song; PIECES of that screen"""
    E = J["extend"]; h1, h2, mb = (Image.open(E + n + ".png").convert("RGBA") for n in ("menu_help_01", "menu_help_02", "menu_base_01")); S = Image.new("RGBA", (512, 128), (221, 221, 221, 0)); S.paste(h1.crop((32, 110, 512, 128)), (0, 0)); R = [[], []]; x, y = 0, 20
    vrais = {"CROIX": (h1, 346, 0, 11), "VERTICAL": (h1, 450, 11, 7), "HAUT": (h1, 450, 11, 7), "BAS": (h1, 450, 11, 7), "HORIZONTAL": (h1, 346, 33, 11), "GAUCHE": (h1, 346, 33, 11), "DROITE": (h1, 346, 33, 11), "STICK": (h2, 92, 0, 11), "GC_START": (h2, 0, 0, 25),
             "CL_L": (h2, 322, 0, 12), "GC_L": (h2, 322, 0, 12), "CL_R": (h2, 218, 0, 12), "GC_R": (h2, 218, 0, 12), "CERCLE": (h1, 0, 0, 11), "CROIX_F": (h1, 94, 0, 11), "TRIANGLE": (h1, 94, 33, 11), "CARRE": (h1, 262, 0, 11),
             "PS_L1": (h2, 322, 0, 12), "PS_R1": (h2, 218, 0, 12), "PS_SELECT": (h2, 322, 44, 29), "PS_START": (h2, 0, 0, 25)}   # those the game has
    textes = {"PLUS": "+", "MOINS": "-", "HOME": "^", "C": "C", "Z": "Z", "GC_C": "C", "CL_ZL": "ZL", "CL_ZR": "ZR", "PS_L2": "L2", "PS_R2": "R2", "PS_PS": "PS"}; rond = lambda g, l, h: g.ellipse((0, 0, l, h), fill=255); carre = lambda g, l, h: g.rounded_rectangle((0, 0, l, h), 20, fill=255)
    for n in noms:
        if n in vrais: im, u, v, l = vrais[n]; c = im.crop((u, v, u + l, v + 11))
        elif n.startswith("F_"): R[0].append(R[0][noms.index(n[2:])]); continue
        else:
            t = textes.get(n, n[-1]); l = 11 if len(t) == 1 else 17; m = forme(l, 11, carre if n in ("C", "Z", "CL_ZL", "CL_ZR", "GC_Z", "PS_L2", "PS_R2") else rond)
            for i, q in enumerate(t): lettre(m, q, 3 + 6 * i, 2, 0)
            c = Image.new("RGBA", (l, 11), (221, 221, 221, 0)); c.putalpha(m)
        if x + c.width > 510: x, y = 0, 50                                                              # the first row is full
        S.paste(c, (x, y)); R[0].append((x, y, c.width, 11)); x += c.width + 2
    S.paste(h1.crop((12, 0, 14, 11)), (486, 2)); R[0].append((486, 2, 2, 11)); x = 0                      # the two dots, beside the bar
    for n in noms:                                                                                      # white edge, blue inside, white letter
        if n in ("CERCLE", "CROIX_F"): u, v = (193, 0) if n == "CERCLE" else (193, 14); c = mb.crop((u, v, u + 13, v + 14))
        elif n in vrais or n.startswith("F_"): R[1].append((0, 0, 0, 0)); continue
        else:
            t = textes.get(n, n[-1]); l = 13 if len(t) == 1 else 19; f = carre if n in ("C", "Z", "CL_ZL", "CL_ZR", "GC_Z", "PS_L2", "PS_R2") else rond; m, d = Image.new("L", (l, 14)), Image.new("L", (l, 14)); m.paste(forme(l, 13, f), (0, 0)); d.paste(forme(l - 3, 10, f), (1, 1)); c = Image.new("RGBA", (l, 14), (255, 255, 255, 0)); c.paste((0, 112, 220, 255), (0, 0), d)
            for i, q in enumerate(t): lettre(c, q, 4 + 6 * i, 3, (255, 255, 255, 255))
            c.putalpha(m)
        y = 34; assert x + c.width <= 510; S.paste(c, (x, y)); R[1].append((x, y, c.width, 14)); x += c.width + 2
    S.paste(mb.crop((208, 28, 213, 42)), (x, 34)); R[1].append((x, 34, 5, 14)); pv = Image.open(E + "pv_start_37.png").convert("RGBA"); R += [], []; x, y = 0, 64
    nu = pv.crop((482, 99, 502, 119)); g = nu.load()                                                    # the round metal buttons of the screen before a song: the cross goes away, the letter comes in its place
    for j in range(5, 15):
        for i in range(5, 15): k = (i - 4) / 11; g[i, j] = tuple(round(u * (1 - k) + v * k) for u, v in zip(g[4, j], g[15, j]))
    for n in noms:
        if n in ("CERCLE", "CROIX_F", "TRIANGLE"): j = {"CERCLE": 75, "CROIX_F": 99, "TRIANGLE": 123}[n]; c = pv.crop((482, j, 502, j + 20))
        elif n in vrais and n not in ("CL_L", "CL_R", "GC_L", "GC_R", "GC_START", "PS_L1", "PS_R1", "PS_START", "PS_SELECT") or n.startswith("F_"): R[2].append((0, 0, 0, 0)); continue
        else:
            t = textes.get(n, "S" if n in ("GC_START", "PS_START", "PS_SELECT") else n[3] if n in ("PS_L1", "PS_R1") else n[-1]); c = nu.copy()
            for i, q in enumerate(t): lettre(c, q, (7 if len(t) == 1 else 4) + 6 * i, 6, (168, 168, 164, 255))
        if x > 490: x, y = 0, y + 21
        S.paste(c, (x, y)); R[2].append((x, y, 20, 20)); x += 21
    x = 0                                                                                               # its other pieces: PIECES
    for b in (482, 50, 22, 20), (486, 8, 12, 10), (95, 408, 58, 16), (160, 408, 68, 16), (150, 426, 14, 14), (200, 426, 14, 14), (165, 442, 33, 14), (392, 466, 39, 18), (433, 466, 47, 18), (485, 28, 15, 15): S.paste(pv.crop((b[0], b[1], b[0] + b[2], b[1] + b[3])), (x, 107)); R[3].append((x, 107, *b[2:])); x += b[2] + 2
    for t in "Sound", "Clear Rank": c = mot(t, 2); c = c if LETTRES is None or list(c.size) == LETTRES["tailles"][t] else c.resize(LETTRES["tailles"][t], Image.LANCZOS); b = Image.new("RGBA", c.size, (255, 255, 255, 0)); b.putalpha(c); S.paste(b, (x, 107)); R[3].append((x, 107, *c.size)); x += c.width + 2
    return S, R
if __name__ == "__main__":
    import sys; W = Image.new("RGB", (1500, 620), (24, 34, 70)); y = 6
    for k, T in (1, ("DIVA Room", "Rhythm Game", "Home", "Character Select", "Module Convert", "How to Play", "PV Gallery", "Music Box", "Picture Library", "Settings", "Play Record", "Shop", "Result", "Movies", "Buttons", "Edit")), (2, ("EASY NORMAL HARD EXTREME", "HIGH SCORE", "MAX COMBO", "CLEAR COUNT", "0123456789", "CLEAR RANK")), (3, ("START", "RETURN", "BUTTON SOUND", "Button sound", "CLEAR RANK", "Clear rank", "COMBO", "OVER")):
        h, r = police(k); print(k, "manquent", "".join(c for c in map(chr, range(33, 127)) if c not in r)); x = 6
        for t in T:
            if x + len(t) * 14 * 3 > 1490: x = 6; y += h * 3 + 2
            for c in t:
                if c == " " or c not in r: x += 15; continue
                m = r[c]; m = m if m.mode == "LA" else Image.merge("LA", (Image.new("L", m.size, 255), m)); q = m.resize((m.width * 3, m.height * 3), Image.NEAREST); W.paste(q.convert("RGB"), (x, y), q.getchannel("A")); x += q.width
            x += 30
        y += h * 3 + 10
    W.save(sys.argv[1])
