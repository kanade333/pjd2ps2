# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Images des menus de la version Wii : python -X utf8 wii/outils/habillage.py wii/obj/chansons [apercu_dossier]
Les images d'Extend sont lues dans ses fichiers ; les touches sont dessinees par nous, ainsi que « (2nd) » dans le logo ; les manettes sont des photos (manettes.png)."""
import json, concurrent.futures as cf, glob, math, os, struct, sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
VIGNETTES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "vignettes.json"); MANETTES = os.path.join(os.path.dirname(VIGNETTES), "manettes.png"); E = "donnees/wii/extend/Diva2ExData/"; D2 = "donnees/wii/2nd/Diva2Data/"

def bords(im):
    """donne aux points vides qui touchent un dessin sa couleur, sans changer leur transparence : ils sont blancs dans les fichiers du jeu, et l'agrandissement de la console les melange aux traits sombres"""
    a = im.getchannel("A"); r = im.convert("RGB"); plein = a.point(lambda v: 255 if v else 0)
    if a.getextrema()[0]: return im
    for _ in range(2):
        q, m = r.copy(), plein.copy()
        for d in (1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1): v = ImageChops.offset(plein, *d); q.paste(ImageChops.offset(r, *d), (0, 0), ImageChops.subtract(v, m)); m = ImageChops.lighter(m, v)
        r, plein = q, m
    r.putalpha(a); return r
def tex(im, fic, f=0):
    """f : 0 RGBA8, 1 RGB565, 2 IA8 (blanc et transparence) ; sans fic : rend les octets"""
    if im.mode == "RGB": im.info.pop("transparency", None)  # kept from the palette of the file: that color would become a hole
    im = im.convert("RGBA"); im = im if f == 1 else bords(im); L, H = im.size; assert L % 4 == 0 and H % 4 == 0, (fic, im.size); p = im.tobytes(); o = 64 if f == 0 else 32; r = bytearray(o * (L * H // 16))
    if f == 1:                                              # chaque pixel sur 16 bits : d'abord rouge et haut du vert, puis bas du vert et bleu
        ou = lambda *x: (int.from_bytes(x[0], "little") | int.from_bytes(x[1], "little")).to_bytes(L * H, "little"); R, V, B = (p[i::4] for i in range(3))
        P = [(ou(R.translate(HAUT_R), V.translate(HAUT_V)), 0, 1), (ou(V.translate(BAS_V), B.translate(BAS_B)), 1, 1)]
    else: P = [(p, k, 4, c) for c, k in (((3, 0), (0, 1), (1, 32), (2, 33)) if f == 0 else ((3, 0), (0, 1)))]
    for q, k, n, *c in P:                                   # n octets par pixel dans q ; k : place dans la tuile
        c = c[0] if c else 0; l = L * n
        for j in range(4):
            x = b"".join(q[l * y:l * y + l] for y in range(j, H, 4))
            for i in range(4): r[k + 2 * (4 * j + i)::o] = x[n * i + c::4 * n]
    r = struct.pack(">III20x", L, H, f) + r
    if not fic: return r
    open(fic, "wb").write(r)
HAUT_R, HAUT_V, BAS_V, BAS_B = (bytes(g(x) for x in range(256)) for g in (lambda x: x & 0xF8, lambda x: x >> 5, lambda x: (x >> 2 & 7) << 5, lambda x: x >> 3))

# --- letters: five alphabets -----------------------------------------------------
def police():
    """The letters of the game itself -> image, [(height, [(x, y, width, step) of the characters 32 to 127])]: the ones of the menus (12 dots), then the
    square ones of lettrage.py: titles of the pages, screen before a song, its small line; at last the ones of 16 dots, for the records of a song. In the first, ` is the small dot, ~ the star of the levels, 127 the wide dash of what is still closed, { and } the wide % and : of the records.
    Each letter goes where the program looks for it (lettres.json); they are only put one after the other when that table is made."""
    import lettrage; ou = {}; T = lettrage.LETTRES and lettrage.LETTRES["place"]
    for y, r in enumerate(open(E + "font.txt", "rb").read().split(b"\r\n")):
        x = 0
        for c in r.decode("cp932"): ou.setdefault(c, (x, y)); x += len(c.encode("cp932"))
    F = {}
    def petite(c, h=12):                 # a letter of 12 dots, or of 16
        v = {"~": "\u2605", "`": "\u30fb", "\x7f": "\uff0d", "{": "\uff05", "}": "\uff1a"}.get(c, c); u = h // 2; l = h if v != c else u
        if v not in ou or c == " ": return Image.new("RGBA", (l, h), (255, 255, 255, 0))
        x, y = ou[v]; n = y // 32 + 1; F[h, n] = F.get((h, n)) or Image.open(E + f"font{'12dot_' if h == 12 else ''}{n:02d}.png").convert("RGBA"); y %= 32; return F[h, n].crop((x * u, y * h, x * u + l, y * h + h))
    a = Image.new("RGBA", (512, 512), (255, 255, 255, 0)); y0, larg = 0, []; bas = lambda im: im.getchannel("A").point(lambda v: 255 * (v > 90)).getbbox()[3]
    for k in range(5):
        h, d = (14 + k, {}) if k in (0, 4) else lettrage.police(k); x, m = 0, []; pied = bas(d["E"]) if d else 0
        for c in map(chr, range(32, 128)):
            if c in d: g = d[c].convert("RGBA"); l = pas = g.width
            else:                        # a square letter that no picture of the game has: the one of the menus, on the same line
                q = petite(c, 16 if k == 4 else 12); pas = q.width; l = pas + 2; g = Image.new("RGBA", (l, h), (255, 255, 255, 0)); g.paste(q, (1, pied - bas(petite("E")) if d else 1))
            if T: q = T[k][1][ord(c) - 32]; a.paste(lettrage.tenir(g, q[2]), tuple(q[:2])); m.append(tuple(q)); y0 = q[1]; continue
            if x + l > 512: x, y0 = 0, y0 + h + 1
            a.paste(g, (x, y0)); m.append((x, y0, l, pas)); x += l + 1
        larg.append((h, m)); y0 += h + 1
    return a.crop((0, 0, 512, (y0 + 3) // 4 * 4)), larg

# --- touches : cases de 32, dessinees quatre fois plus grandes ---------------------
K = 4; T = 32 * K; BL = (255, 255, 255, 255); FO = (16, 30, 62, 255); CY = (90, 225, 255, 255)
NOMS = ("CROIX HAUT DROITE BAS GAUCHE VERTICAL HORIZONTAL W_A W_B W_1 W_2 PLUS MOINS HOME STICK C Z "
        "CL_A CL_B CL_X CL_Y CL_L CL_R CL_ZL CL_ZR GC_A GC_B GC_X GC_Y GC_Z GC_L GC_R GC_START GC_C TRIANGLE CERCLE CROIX_F CARRE F_HAUT F_DROITE F_BAS F_GAUCHE PS_L1 PS_R1 PS_L2 PS_R2 PS_SELECT PS_START PS_PS").split()
def touche(nom):
    im = Image.new("RGBA", (T, T), (0, 0, 0, 0)); g = ImageDraw.Draw(im); c = T / 2; F = lambda t: ImageFont.load_default(t * K)
    def lettre(s, t, y=0, x=0, col=BL): g.text((c + x * K, c + y * K), s, font=F(t), fill=col, anchor="mm", stroke_width=round(.55 * K), stroke_fill=col)
    def rond(r, w=2.2): g.ellipse((c - r * K, c - r * K, c + r * K, c + r * K), fill=FO, outline=BL, width=round(w * K))
    def boite(l, h, r=4, y=0): g.rounded_rectangle((c - l * K, c + (y - h) * K, c + l * K, c + (y + h) * K), radius=r * K, fill=FO, outline=BL, width=round(2 * K))
    def pointe(k, d, r, col):   # triangle vers k, a la distance d du centre
        a = k * math.pi / 2; q = [(0, -d - r), (r, -d), (-r, -d)]; g.polygon([(c + K * (x * math.cos(a) - y * math.sin(a)), c + K * (x * math.sin(a) + y * math.cos(a))) for x, y in q], fill=col)
    if nom in ("CROIX", "HAUT", "DROITE", "BAS", "GAUCHE", "VERTICAL", "HORIZONTAL"):
        e, b = 13.5 * K, 5 * K; pts = [(-b, -e), (b, -e), (b, -b), (e, -b), (e, b), (b, b), (b, e), (-b, e), (-b, b), (-e, b), (-e, -b), (-b, -b), (-b, -e), (b, -e)]
        g.polygon([(c + x, c + y) for x, y in pts], fill=FO); g.line([(c + x, c + y) for x, y in pts], fill=BL, width=round(2 * K), joint="curve")
        for k in {"HAUT": [0], "DROITE": [1], "BAS": [2], "GAUCHE": [3], "VERTICAL": [0, 2], "HORIZONTAL": [1, 3]}.get(nom, []):
            a = k * math.pi / 2; q = [(-5, -13.5), (5, -13.5), (5, -4), (-5, -4)]
            g.polygon([(c + K * (x * math.cos(a) - y * math.sin(a)), c + K * (x * math.sin(a) + y * math.cos(a))) for x, y in q], fill=CY, outline=BL, width=round(1.6 * K)); pointe(k, 6, 4, FO)
    elif nom == "W_A": rond(12.5); lettre("A", 16)
    elif nom == "W_B":
        g.polygon([(c + x * K, c + y * K) for x, y in ((-9, -13), (9, -13), (12, 9), (7, 13), (-7, 13), (-12, 9))], fill=FO, outline=BL, width=round(2.2 * K)); lettre("B", 15)
    elif nom in ("W_1", "W_2"): rond(11); lettre(nom[-1], 15)
    elif nom in ("PLUS", "MOINS"):
        rond(9.5, 2); g.rectangle((c - 5 * K, c - 1.2 * K, c + 5 * K, c + 1.2 * K), fill=BL)
        if nom == "PLUS": g.rectangle((c - 1.2 * K, c - 5 * K, c + 1.2 * K, c + 5 * K), fill=BL)
    elif nom == "HOME":
        rond(12, 2); g.polygon([(c + x * K, c + y * K) for x, y in ((0, -7.5), (8, 0), (5.5, 0), (5.5, 6.5), (1.8, 6.5), (1.8, 2), (-1.8, 2), (-1.8, 6.5), (-5.5, 6.5), (-5.5, 0), (-8, 0))], fill=CY)
    elif nom == "STICK":
        rond(8.5, 2); g.ellipse((c - 4 * K, c - 4 * K, c + 4 * K, c + 4 * K), outline=CY, width=K)
        for k in range(4): pointe(k, 10.5, 4, BL)
    elif nom == "C": rond(9.5, 2); lettre("C", 13)
    elif nom == "Z": boite(12, 10); lettre("Z", 15)
    elif nom in ("CL_A", "CL_B", "CL_X", "CL_Y"): rond(12); lettre(nom[-1].lower(), 18, -1)
    elif nom in ("CL_L", "CL_R", "GC_L", "GC_R"):
        s = -1 if nom[-1] == "L" else 1; q = [(-13 * s, -7), (4 * s, -9), (11 * s, -6), (14 * s, 9), (-13 * s, 9)]
        g.polygon([(c + x * K, c + y * K) for x, y in q], fill=FO); g.line([(c + x * K, c + y * K) for x, y in q + q[:2]], fill=BL, width=round(2 * K), joint="curve"); lettre(nom[-1], 14, .5, -s)
    elif nom in ("CL_ZL", "CL_ZR"): boite(14, 9); lettre(nom[-2:], 13)
    elif nom in ("PS_L1", "PS_R1", "PS_L2", "PS_R2"):
        s = -1 if nom[3] == "L" else 1; h = 7 if nom[-1] == "1" else 10; q = [(-13 * s, -h), (6 * s, -h), (13 * s, -h + 5), (14 * s, h), (-14 * s, h)]
        g.polygon([(c + x * K, c + y * K) for x, y in q], fill=FO); g.line([(c + x * K, c + y * K) for x, y in q + q[:2]], fill=BL, width=round(2 * K), joint="curve"); lettre(nom[-2:], 12, .5)
    elif nom == "PS_SELECT": boite(8, 5, 1.5, -4); lettre("SELECT", 7.5, 9)
    elif nom == "PS_START": q = [(c + x * K, c + y * K) for x, y in ((-7, -11), (9, -4), (-7, 3))]; g.polygon(q, fill=FO); g.line(q + q[:2], fill=BL, width=round(2 * K), joint="curve"); lettre("START", 7.5, 9)
    elif nom == "PS_PS": rond(12, 2); lettre("PS", 12)
    elif nom == "GC_A": rond(14, 2.6); lettre("A", 19)
    elif nom == "GC_B": rond(10); lettre("B", 13)
    elif nom in ("GC_X", "GC_Y"):                                                # haricots : X debout, Y couche
        v = nom == "GC_X"; b = [(6 * math.cos(a) + (0 if v else 6 * math.sin(math.pi * t) * 0), 0) for a, t in ()]
        q = [(-2.5 + 3 * math.cos(math.pi * t / 1), 0) for t in ()]
        m = Image.new("L", (T, T), 0); h = ImageDraw.Draw(m); n = 24
        for i in range(n + 1):
            t = i / n * 2 - 1; x, y = 3.5 * (1 - t * t) - 1.5, 7 * t; x, y = (x, y) if v else (y, -x); h.ellipse((c + (x - 7.5) * K, c + (y - 7.5) * K, c + (x + 7.5) * K, c + (y + 7.5) * K), fill=255)
        i2 = m.filter(ImageFilter.MinFilter(2 * round(1.05 * K) + 1)); im.paste(BL, (0, 0), m); im.paste(FO, (0, 0), i2); lettre(nom[-1], 13, 0 if v else -1.5, 1 if v else 0)
    elif nom == "GC_Z": boite(13, 6.5, 3); lettre("Z", 12)
    elif nom == "GC_START": rond(7.5, 1.8); g.text((c, c + 11.5 * K), "START", font=F(8), fill=BL, anchor="mm", stroke_width=1, stroke_fill=BL)
    elif nom == "GC_C":
        rond(9.5, 2); lettre("C", 12, col=(255, 220, 70, 255))
        for k in range(4): pointe(k, 11, 3.6, BL)
    elif nom == "TRIANGLE": q = [(c + 12.5 * K * math.sin(a), c + 2 * K - 12.5 * K * math.cos(a)) for a in (0, 2.0944, 4.18879)]; g.line(q + q[:2], fill=BL, width=round(4 * K), joint="curve")
    elif nom == "CERCLE": g.ellipse((c - 11 * K, c - 11 * K, c + 11 * K, c + 11 * K), outline=BL, width=round(4 * K))
    elif nom == "CROIX_F":
        for s in (1, -1): g.line((c - 9 * K, c - 9 * K * s, c + 9 * K, c + 9 * K * s), fill=BL, width=round(4 * K))
    elif nom == "CARRE": g.rectangle((c - 9.5 * K, c - 9.5 * K, c + 9.5 * K, c + 9.5 * K), outline=BL, width=round(4 * K))
    else: fleche(g, c, c, 13 * K, ("F_HAUT", "F_DROITE", "F_BAS", "F_GAUCHE").index(nom), fill=BL)
    return im
def fleche(g, cx, cy, r, k, **o):
    a = k * math.pi / 2; q = [(0, -1), (.95, 0), (.42, 0), (.42, .9), (-.42, .9), (-.42, 0), (-.95, 0)]
    g.polygon([(cx + r * (x * math.cos(a) - y * math.sin(a)), cy + r * (x * math.sin(a) + y * math.cos(a))) for x, y in q], **o)
def touches():
    a = Image.new("RGBA", (512, 128), (255, 255, 255, 0))
    for i, n in enumerate(NOMS): a.paste(touche(n).resize((32, 32), Image.LANCZOS), (i % 16 * 32, i // 16 * 32))
    return a

# --- notes sans signe : la touche est posee dessus par le jeu ------------------------
def notes():
    A = 4; T = 64 * A; C = [(60, 220, 120), (255, 70, 80), (80, 150, 255), (255, 120, 220)]; im = Image.new("RGBA", (4 * T, 4 * T)); g = ImageDraw.Draw(im); R = 26 * A
    for k in range(4):
        x = k * T + T / 2; c = C[k]
        for l, cible in ((0, 1), (1, 0)):
            y = l * T + T / 2; g.ellipse((x - R, y - R, x + R, y + R), fill=(20, 22, 30, 150) if cible else c + (255,), outline=(210, 215, 225, 255) if cible else BL, width=3 * A)
            if not cible: g.arc((x - R * .8, y - R * .8, x + R * .8, y + R * .8), 200, 300, fill=(255, 255, 255, 120), width=3 * A)
            y += 2 * T; fleche(g, x, y, 28 * A, k, fill=(20, 22, 30, 190) if cible else c + (255,), outline=(210, 215, 225, 255) if cible else BL, width=3 * A)
    return im.resize((256, 256), Image.LANCZOS)

# --- manettes : cinq cases de 256 x 128 ---------------------------------------------
def manettes():
    """cinq photos d'Evan-Amos (domaine public, Wikimedia Commons), detourees et sans logo : l'image est deja prete, a cote de ce fichier"""
    im = Image.open(MANETTES).convert("RGBA"); assert im.size == (512, 384), im.size; return im

# --- logo : « extend » decale, « (2nd) » dessine du meme trait ------------------------
def logo():
    o = Image.open(E + "title.png").convert("RGBA").crop((0, 64, 264, 188)); o.paste((0, 0, 0, 0), (258, 0, 264, 124)); z = Image.new("RGBA", (272, 124), (0, 0, 0, 0)); z.paste(o, (4, 0)); o = z; R = Image.new("RGBA", o.size, (0, 0, 0, 0)); Z = 4; L, H = o.size; Y = 90; DX = -5
    P = o.load(); mag, gris = Image.new("L", o.size, 0), Image.new("RGBA", o.size, (0, 0, 0, 0)); m, q = mag.load(), gris.load()
    for y in range(Y, H):
        for x in range(L):
            r, v, b, a = P[x, y]
            if a < 128: continue
            if r - v > 12 and (x > 60): m[x, y] = min(255, round((255 - v) * 255 / 255))
            elif r - v <= 12 and max(r, v, b) < 236: q[x, y] = (133, 145, 152, min(255, round((255 - r) * 255 / 122)))
    dec = Image.new("L", o.size, 0); dec.paste(mag, (DX, 0)); G = dec.resize((L * Z, H * Z), Image.LANCZOS); G2 = Image.new("L", G.size, 0); t = ImageDraw.Draw(G2)
    def trait(*pts):
        q = [(x * Z, y * Z) for x, y in pts]; t.line(q, fill=255, width=round(e * Z), joint="curve")
        for x, y in q: t.ellipse((x - e * Z / 2, y - e * Z / 2, x + e * Z / 2, y + e * Z / 2), fill=255)
    # « (2nd) » : taille reduite (K), pose sur la meme ligne que « extend »
    K, bas_ = .62, 114.5; x0 = 188.5 + DX + 18; e = 2.2
    def lettre(x, *pts): trait(*((x0 + (x + a) * K, bas_ + (b - 114.5) * K) for a, b in pts))
    h, b_ = 99, 112.5; x = 4
    lettre(x, (3, 94), (0, 97.5), (0, 111), (3, 114.5)); x += 9
    lettre(x, (0, h), (13, h), (13, 105.7), (0, 105.7), (0, b_), (13, b_)); x += 20
    lettre(x, (0, b_), (0, h), (13, h), (13, b_)); x += 20
    lettre(x, (13, 93), (13, b_), (0, b_), (0, h), (13, h)); x += 19
    lettre(x, (0, 94), (3, 97.5), (3, 111), (0, 114.5)); print("logo finit a", x0 + (x + 3) * K)
    haut = o.copy(); haut.paste((0, 0, 0, 0), (0, Y, L, H)); gros = ImageChops.lighter(ImageChops.lighter(G, G2), gris.getchannel("A").resize((L * Z, H * Z), Image.LANCZOS))
    halo = gros.filter(ImageFilter.MaxFilter(2 * 3 * Z - 3)).filter(ImageFilter.GaussianBlur(Z * .5)).resize((L, H), Image.LANCZOS)
    R.alpha_composite(haut); bas = Image.new("RGBA", o.size, (0, 0, 0, 0)); bas.paste((255, 255, 255, 255), (0, 0), halo); bas.alpha_composite(gris); c = Image.new("RGBA", o.size, (0, 0, 0, 0)); c.paste((236, 0, 140, 255), (0, 0), G.resize((L, H), Image.LANCZOS)); bas.alpha_composite(c); c = Image.new("RGBA", o.size, (0, 0, 0, 0)); c.paste((133, 145, 152, 255), (0, 0), G2.resize((L, H), Image.LANCZOS)); bas.alpha_composite(c); R.alpha_composite(bas)   # « (2nd) » du gris de « Project DIVA »
    return R

def bilan(D=E):
    a = Image.open(D + "result_win_nm.png").convert("RGBA").crop((0, 0, 480, 256)); p = a.load()
    return a

DOUBLES = {"00_001", "00_002", "00_062", "00_063", "00_064", "00_065", "05_000", "05_007", "05_008"}   # the same as 07_001, 06_002, 06_062..., 08_000...: other characters filed under Miku and MEIKO
def petits():
    """small digits, NEW, SET, ACHIEVEMENT, and « POINT » cut out of a title bar"""
    a = Image.open(E + "menu_base_02.png").convert("RGBA"); b = Image.open(E + "menu_title_home.png").convert("RGBA").crop((410, 4, 440, 16)); g = b.convert("RGB").convert("L").point(lambda v: 255 if v > 150 else 0); a.paste((0, 0, 0, 0), (120, 60, 150, 72)); a.paste((255, 255, 255, 255), (120, 60), g)
    q = Image.open(E + "menu_result.png").convert("RGBA").crop((145, 209, 161, 225)); a.paste((0, 0, 0, 0), (160, 60, 176, 76)); a.paste((255, 255, 255, 255), (160, 60), q.getchannel("A"))   # a white star too
    q = Image.open(E + "load_base_01.png").convert("RGBA"); [a.paste(q.crop((10 * (i & 1), 10 * (i >> 1), 10 * (i & 1) + 10, 10 * (i >> 1) + 10)), (212 + 10 * i, 0)) for i in range(4)]; return a   # the loading dots
def planche_modules():
    n = {}
    for f in sorted(glob.glob(E + "mdul_thum_*_log.txt")):
        im = Image.open(f.replace("_log.txt", ".png")).convert("RGB")
        for l in open(f, encoding="cp932", errors="replace").read().split("\n")[3:]:
            q = l.split()
            if len(q) == 5 and q[0].startswith("mdid_thum_"): x, y, w, h = map(int, q[1:]); k = int(q[0][10:-4]); n[160 if k in n else k] = im.crop((x, y, x + w, y + h))   # the list of the game says 150 twice: the second one is 160
    return n

def planche_boutique():
    """the small pictures of the shop, in the order of our files: the objects of chambre.py, the styles, NO IMAGE, then the badges HELP ITEM and CHALLENGE ITEM, and HELP ITEM as in 2nd"""
    v = {}
    for f in sorted(glob.glob(E + "shop_thum_*_log.txt")):
        im = Image.open(f.replace("_log.txt", ".png")).convert("RGB")
        for l in open(f, encoding="cp932", errors="replace").read().split("\n")[3:]:
            q = l.split()
            if len(q) == 5 and q[0].startswith("thum_"): x, y, w, h = map(int, q[1:]); v[q[0][5:].removesuffix(".png")] = im.crop((x, y, x + w, y + h))
    n = lambda p, a, b: [f"{p}{k:02d}" for k in range(a, b + 1)]
    sol = (4, 7, 10, 21, 22, 24, 27, 28, 29, 30, 47, 51, 53, 101); petits = [k for k in range(63) if k not in sol] + [100]; murs = [*range(63, 100), *range(102, 114)]   # the game sorts them by where they stand
    d = dict(zip((*sol, *petits, *murs), n("cg01_", 1, 14) + n("cg02_", 1, 51) + n("cg03_", 1, 49))); L = [d[k] for k in range(114)] + n("cg01_ex", 1, 27) + n("cg02_ex", 1, 14) + n("cg03_ex", 1, 23)
    L += n("cg05_", 0, 8) + n("cg06_", 1, 7) + n("cg04_ex", 1, 12) + ["noig_01", "cg04_01", "cg04_04", "2nd"]; v["2nd"] = Image.open(D2 + "shop_thum_02.png").convert("RGB").crop((384, 320, 448, 384)); r = Image.new("RGB", (1024, -(-len(L) // 16) * 64), (51, 51, 51))
    for k, x in enumerate(L): r.paste(v[x].resize((64, 64)), (k % 16 * 64, k // 16 * 64))
    return r

def fiches():
    """the pages of the records: the nine faces, the panel, HAPPY, GOOD, BAD, the arrow, then the marks of a song (PERFECT, the same with a help item, not cleared, cleared, the same with a help item)"""
    a, b = (Image.open(E + f"plst_{n}_01.png").convert("RGBA") for n in ("base", "thmb")); r = Image.new("RGBA", (256, 256))
    for q, ou in ((b.crop((320, 16, 512, 208)), (0, 0)), (a.crop((298, 192, 512, 256)), (0, 192)), (a.crop((462, 0, 512, 60)), (194, 0)), (a.crop((201, 120, 221, 152)), (194, 64)), (a.crop((80, 164, 122, 244)), (200, 100))): r.paste(q, ou)
    return r

def galerie(a):                                         # a full screen of 480 x 272: in a square of 512 the picture is in the middle (the rectangle of the log is the whole square)
    i, f, S = a; im = Image.open(f).convert("RGB"); x, y = (16, 120) if im.size == (512, 512) else (0, 0); tex(im.crop((x, y, x + 480, y + 272)), f"{S}/image_{i:03d}.tex", 1); return im.size

def titre():
    """« PRESS START BUTTON », le cube des barres de titre, NEW GAME et LOAD GAME (choisi, puis non)"""
    a = Image.new("RGBA", (256, 64)); t = Image.open(E + "title.png").convert("RGBA"); a.paste(t.crop((0, 32, 208, 64)), (0, 0)); c = Image.open(E + "menu_result.png").convert("RGBA").crop((3, 1, 19, 17)); p = c.load()
    for y in range(16):
        for x in range(16):
            r, v, b, k = p[x, y]; p[x, y] = (r, v, b, max(0, min(255, (max(r, v, b) - 70) * 3)) if k else 0)
    for i in range(2): a.paste(t.crop((136 * i, 0, 136 * i + 120, 32)), (128 * i, 32))
    a.paste(c, (208, 0)); return a
def logos():
    """the three companies of the start of extend, without the white around them -> picture, [(row in it, width, height, its corner on the screen)]"""
    import lettrage; r, a, y, B = [], Image.new("RGBA", (256, 256), (255, 255, 255, 255)), 0, lettrage.LETTRES and lettrage.LETTRES["logos"]      # B: where the program looks for them
    for n in "SEGA", "Crypton", "dingo":
        q = Image.new("RGBA", (512, 512), (255, 255, 255, 255)); q.alpha_composite(Image.open(E + f"logo_{n}.png").convert("RGBA").crop((0, 0, 512, 512))); q = q.crop((16, 121, 496, 393))
        if B: y, l, h, x0, y0 = B[len(r)]; a.paste(q.crop((x0, y0, x0 + l, y0 + h)), (0, y)); r.append((y, l, h, x0, y0)); continue
        x0, y0, x1, y1 = ImageChops.difference(q.convert("RGB"), Image.new("RGB", q.size, (255, 255, 255))).getbbox()
        q = q.crop((x0 - 2, y0 - 2, x1 + 2, y1 + 2)); a.paste(q, (0, y)); r.append((y, *q.size, x0 - 2, y0 - 2)); y += q.height
    return a, r
def resultat(D=E):
    """les titres et l'aide du jeu sont effaces : les notres ont un texte. Celle de 2nd n'a pas d'etiquette CHALLENGE, et sa barre d'aide est la meme"""
    a = Image.open(D + "menu_result.png").convert("RGBA")
    if D != E: b = Image.open(E + "menu_result.png").convert("RGBA"); [a.paste(b.crop(q), q[:2]) for q in ((0, 22, 480, 48), (426, 192, 480, 210))]
    p = a.load()
    for y in range(22):
        for x in range(22, 100): p[x, y] = p[100, y]
    for y in range(22, 48):                                # the bar is dark and flat: what is light before 239 is the beginning of a word, in other pictures than the original ones
        for x in range(180, 239):
            if p[x, y][3] and max(p[x, y][:3]) > 40: p[x, y] = p[479, y]
        for x in range(239, 480): p[x, y] = p[238, y]
    return a
def fond():
    f = Image.open(E + "mtit_base_01.png").convert("RGB").crop((0, 0, 480, 272)); b = Image.open(E + "menu_title_rtmg.png").convert("RGBA").crop((32, 0, 512, 24)); b.paste(b.crop((410, 0, 440, 24)), (378, 0))
    f = f.convert("RGBA"); f.paste(b.crop((0, 0, 480, 21)), (0, 0)); return f                                 # a banner without text, see-through as in the game: the room, or the background that moves, shows behind it
def page_rang(E=E):
    """« clear rank », its title in our language (the screen before a song has the same background), without its button"""
    import lettrage
    a, b = (Image.open(E + f).convert("RGB").crop(q) for f, q in (("pv_rank_01.png", (16, 120, 496, 392)), ("pv_start_37.png", (0, 0, 480, 272)))); a.paste(b.crop((0, 0, 480, 60)), (0, 0)); p, q = a.load(), b.load()
    d = [round(sum(p[x, y][c] - q[x, y][c] for x in (378, 379, 380) for y in range(246, 266)) / 60) for c in range(3)]
    for y in range(244, 268):
        for x in range(382, 406): p[x, y] = tuple(max(0, min(255, q[x, y][c] + d[c])) for c in range(3))
    t = lettrage.mot("Clear Rank"); a.paste((255, 255, 255), (240 - t.width // 2, 31 - t.height // 2), t); return a
def mot_borde(t, k, h, coul, bords_):
    """a word as the game draws its own: letters k of lettrage.py, the colour of each of its rows, and around them the edges, from the outer one: (how far, its colour, how strong, lower and to the right by) -> picture, two dots larger on each side; h: its rows; k = 0: the letters of the menus, one dot bolder"""
    import lettrage, titres; H, A = lettrage.police(k) if k else (12, {}); m = Image.new("L", (200, H + 8)); x = 4
    if not k:
        for c in t: q = Image.new("L", (8, 12)); q.paste(titres.lettres()(c).getchannel("A"), (0, 0)); A[c] = ImageChops.lighter(q, ImageChops.offset(q, 1, 0))
    for c in t: m.paste(A[c].convert("RGBA").getchannel("A") if k else A[c], (x, 4)); x += A[c].width
    b = m.getbbox(); m = m.crop((b[0] - 2, b[1] - 2, b[2] + 2, b[3] + 2)); r = Image.new("RGBA", m.size, (0, 0, 0, 0))
    if b[3] - b[1] != h: m = m.resize((m.width, h + 4), Image.LANCZOS); r = r.resize(m.size)
    for n, q, force, d in bords_:
        g = Image.new("L", m.size); g.paste(m.point(lambda v: min(255, v * 2)), (d, d)); g = g.filter(ImageFilter.MaxFilter(2 * n + 1)).point(lambda v: v * force // 255); c = Image.new("RGBA", m.size, q + (0,)); c.putalpha(g); r.alpha_composite(c)
    c = Image.new("RGBA", m.size)
    for y in range(m.height): c.paste(coul[max(0, min(len(coul) - 1, y - 2))] + (255,), (0, y, m.width, y + 1))
    c.putalpha(m); r.alpha_composite(c); return r
def cadres():
    """menu_base_01 with « Yes » and « No » in the place of the two answers of the questions: as high, of the same colours. The words around them, which the Wii does not show, leave their place: they touch these two"""
    a = Image.open(E + "menu_base_01.png").convert("RGBA"); q = (61, 60, 72)
    for y, h in (0, 28), (56, 14): a.paste((255, 255, 255, 0), (186, y, 256, y + h))
    for t, y in ("Yes", 28), ("No", 42): m = mot_borde(t, 2, 11, [(242, 253, 255)] * 8 + [(229, 241, 243), (208, 218, 222), (181, 189, 194)], ((2, q, 90, 0), (1, q, 255, 0))); a.paste((255, 255, 255, 0), (186, y, 248, y + 14)); a.paste(m.crop((0, 1, m.width, 15)), (186, y))
    return a
def medailles():
    """home_base_02 with « Change » under the two portraits, golden or silver as there, and beside START the same button for the controllers that have a + instead"""
    a = Image.open(E + "home_base_02.png").convert("RGBA")
    for x, l, q in (100, ((205, 193, 127), (255, 249, 186), (255, 249, 186), (255, 249, 186), (254, 241, 168), (254, 232, 145), (246, 223, 135), (205, 178, 101)), (77, 68, 12)), (164, ((196, 199, 201), (248, 250, 252), (248, 250, 252), (248, 250, 252), (229, 229, 229), (216, 217, 218), (205, 207, 209), (171, 173, 176)), (52, 56, 60)):
        m = mot_borde("CHANGE", 0, 8, l, ((2, (18, 24, 26), 36, 0), (1, (2, 2, 2), 90, 1), (1, q, 128, 0))); a.paste((255, 255, 255, 0), (x, 114, x + 64, 128)); a.paste(m, (x + 11, 115))
    b = a.crop((228, 118, 256, 128)); b.paste((137, 231, 1, 255), (3, 2, 25, 8)); b.paste((57, 57, 57, 255), (11, 4, 16, 5)); b.paste((57, 57, 57, 255), (13, 2, 14, 7)); a.paste(b, (128, 40)); return a
def sans_vignette(costumes):
    """-> the costumes (CC_NNN) that need a portrait"""
    v = json.load(open(VIGNETTES)); return [c for c in costumes if c not in v and c not in DOUBLES]
def menus(S, costumes, portraits, A=None):
    """every picture of the menus; costumes: CC_NNN; portraits: {CC_NNN: picture}. -> metrics of the letters"""
    import lettrage, titres; pol, larg = police(); I = lambda f: Image.open(E + f + ".png"); O = {"police": (pol, 2), "touches": (touches(), 0), "notes": (notes(), 0), "manettes": (manettes(), 0), "signes": (lettrage.signes(NOMS)[0], 0), "fiche2": (page_rang(), 0), "fiche3": (page_rang(D2), 0), "logos": (logos()[0], 0), "logo": (logo(), 0), "bilan": (bilan(), 0), "bilan3": (bilan(D2), 0), "bilan2": (I("result_win_edit").convert("RGBA").crop((0, 0, 480, 256)), 0), "fiches": (fiches(), 0), "petits": (petits(), 0), "fond": (fond(), 0), "resultat": (resultat(), 0), "resultat2": (resultat(D2), 0), "titre": (titre(), 0), "demo": (I("start"), 0), "cadres": (cadres(), 0), "noms16": (titres.feuille16()[0], 2), "fiche": (I("pv_start_37").convert("RGB").crop((0, 0, 480, 272)), 0), "medailles": (medailles(), 0), "chambre": (I("room_base_01").convert("RGBA").crop((0, 0, 428, 232)), 0), "rangs": (I("home_base_02").convert("RGBA").crop((0, 128, 68, 220)), 0)}
    for n, f in ("icones", "menu_base_04"), ("chiffres", "pv_num"), ("sprites", "pv_sprite01"), ("vitrine", "shop_base_01"), ("boites", "home_base_01"), ("sombres", "menu_base_03"): O[n] = I(f), 0
    for n, f, l in ("icones", "menu_base_04", ((40, 160, 0, 200), (80, 160, 40, 200), (160, 160, 80, 200))), ("sombres", "menu_base_03", ((192, 48, 0, 120), (216, 48, 24, 120), (192, 72, 48, 120))):   # the help items that only 2nd has, in the free lines
        a, b, t = O[n][0].convert("RGBA"), Image.open(D2 + f + ".png").convert("RGBA"), 40 if n == "icones" else 24; O[n] = a, 0
        for x, y, u, v in l: a.paste(b.crop((x, y, x + t, y + t)), (u, v))
    ordre = sorted((int(c[:2]), int(c[3:])) for c in costumes if c not in DOUBLES); vign = json.load(open(VIGNETTES)); m = planche_modules(); v = Image.new("RGB", (1024, -(-len(ordre) // 16) * 64), (10, 16, 34))   # costume -> small picture of the game
    for k, c in enumerate(ordre):
        q = "%02d_%03d" % c; im = m.get(vign.get(q)) or portraits.get(q)
        if im: v.paste(im.resize((64, 64), Image.LANCZOS), (k % 16 * 64, k // 16 * 64))
        else: print("costume sans image", q)
    O["boutique"] = (planche_boutique(), 1); O["biblio"], O["galerie"] = (planche_biblio(), 1), (I("menu_info_gallery"), 0); import auteurs; O["auteurs"] = (auteurs.feuille()[0], 2); O["modules"] = (v, 1); open(S + "/modules.bin", "wb").write(struct.pack(">I", len(ordre)) + b"".join(struct.pack(">HH", *c) for c in ordre))
    import boutique, chambre; boutique.ecrire(S + "/boutique.bin", chambre.OBJETS, list(chambre.NOMS_STYLES.values()), ordre)
    for n, (im, f) in O.items():
        tex(im, f"{S}/{n}.tex", f)
        if A: b = Image.new("RGBA", im.size, (40, 50, 90, 255)); b.alpha_composite(im.convert("RGBA")); b.save(f"{A}/h_{n}.png")
    return larg
def illustrations():                                    # the loading screens, those of extend first: image_000.tex and the next ones
    return sorted(glob.glob(E + "load_[0-9][0-9].png")) + sorted(glob.glob(D2 + "load_[0-9][0-9].png"))
def bibliotheque():
    """the Visual Libraries of both games, page after page -> [(sheet of small pictures, place in it, number of image_NNN.tex, file)]; a film or the credits have no picture"""
    n = lambda d, p, a, b, k: [(f"{d}{p}_{i:0{k}d}.png") for i in range(a, b)]; t = [E + "glry_thum_load.png", E + "glry_thum_song.png"] + [D2 + f"glry_thum_{x}.png" for x in ("ed01", "ed02", "load", "song")]
    L = [(t[0], i, f) for i, f in enumerate(n(E, "load", 0, 32, 2))] + [(t[1], i, f) for i, f in enumerate(n(E, "poster", 32, 34, 2))] + [(t[1], i, None) for i in (2, 5, 3, 4)]
    L += [(t[2 + i // 64], i % 64, f) for i, f in enumerate(n(D2, "edit", 0, 98, 3))] + [(t[4], i, f) for i, f in enumerate(n(D2, "load", 0, 50, 2))] + [(t[5], i, f) for i, f in enumerate(n(D2, "song", 0, 45, 3))]
    L += [(t[5], 47 + i, f) for i, f in enumerate(n(D2, "poster", 0, 12, 2))] + [(t[5], i, None) for i in (45, 46)]
    d = {os.path.normcase(f): i for i, f in enumerate(illustrations())}; r = []
    for v, i, f in L:
        if f: d.setdefault(os.path.normcase(f), len(d))
        r.append((v, i, d[os.path.normcase(f)] if f else -1, f))
    return r
PAGES_BIBLIO = [(0, 24), (24, 10), (34, 4)] + [(38 + 24 * k, 24) for k in range(8)] + [(230, 13), (243, 2)]      # first picture, how many: the pages of extend, then the ones of 2nd
def table_biblio():
    """for the program: each picture of the library -> image_NNN.tex, its kind; the pages"""
    L = bibliotheque(); n = len(illustrations()); assert sum(k for _, k in PAGES_BIBLIO) == len(L) == 245 and all(a + k == b for (a, k), (b, _) in zip(PAGES_BIBLIO, PAGES_BIBLIO[1:]))
    import auteurs; ou = auteurs.feuille()[1]; noms = "static const struct { s16 x, y, l; } auteurs[N_BIBLIO] = {" + ", ".join("[%d]={%d,%d,%d}" % (i, *q) for i, q in sorted(ou.items())) + "};   // the names of the illustrators in auteurs.tex; no width: never seen\n"
    genre = lambda f, i: 0 if 0 <= i < n else 1 if f and "poster" in f else 2 if f and "edit_" in f else 3 if f else 4
    return ("#define N_BIBLIO %d\nenum { IM_CHARGEMENT, IM_AFFICHE, IM_EDITEUR, IM_CHANSON, IM_FILM };   // the pictures of the library: loading screens, posters, backgrounds of the editor, songs, films\nstatic const struct { s16 image; u8 genre; } biblio[N_BIBLIO] = {" % len(L)
            + ", ".join("{%d,%d}" % (i, genre(f, i)) for _, _, i, f in L) + "};\nstatic const u8 biblio_pages[][2] = {" + ", ".join("{%d,%d}" % q for q in PAGES_BIBLIO) + "};   // first picture, how many\n" + noms)
def images():                                           # every image_NNN.tex, by its number
    return [f for _, f in sorted({(i, f) for _, _, i, f in bibliotheque() if f})]
def planche_biblio():
    """their small pictures, 64 x 32, sixteen in a row"""
    r = Image.new("RGB", (1024, 512)); v = {}
    for k, (f, i, _, _) in enumerate(bibliotheque()):
        q = v.setdefault(f, None) or Image.open(f).convert("RGB"); v[f] = q; r.paste(q.crop((i % 8 * 64, i // 8 * 32, i % 8 * 64 + 64, i // 8 * 32 + 32)), (k % 16 * 64, k // 16 * 32))
    return r

def lettres(larg):
    """lettres.json: where the program looks for each letter, and how large each one is in the original games. Only numbers"""
    import lettrage; A = lettrage.alphabets(); [lettrage.police(k) for k in (1, 2, 3)]
    json.dump({"place": larg, "mots": lettrage.RELEVE, "E": [lettrage.hauteur_E(A, k) for k in range(3)], "lettres": "".join(sorted({c for a in A for c in a})), "tailles": {m: list(lettrage.mot(m, 2).size) for m in ("Sound", "Clear Rank")}, "logos": logos()[1]}, open(os.path.join(os.path.dirname(VIGNETTES), "lettres.json"), "w", encoding="ascii"), separators=(",", ":"))

if __name__ == "__main__":
    if sys.argv[1] == "logo": logo().save(sys.argv[2]); sys.exit()
    import lettrage, rendu, titres; lettrage.LETTRES = None
    if sys.argv[1] == "lettres": lettres(police()[1]); sys.exit()      # only the table of the letters
    S = sys.argv[1]; A = sys.argv[2] if len(sys.argv) > 2 else None; G = os.path.join(os.path.dirname(S.rstrip("/")), "images"); os.makedirs(G, exist_ok=True); C = sorted({f[1:7] for f in os.listdir("wii/obj/costumes")})
    larg = menus(S, C, {c: rendu.portrait(S, "wii/obj/costumes", c) for c in sans_vignette(C)}, A); lettres(larg); L = illustrations()
    with open("wii/jeu/habillage.h", "w", encoding="ascii") as h:
        h.write("// Made by wii/outils/habillage.py\n#pragma once\nenum { " + ", ".join("T_" + n for n in NOMS) + ", T_POINTS };\nstatic const struct { u16 x, y; u8 l; f32 pas; } lettres[5][96] = {\n" + ",\n".join("{" + ", ".join(f"{{{x},{y},{w},{p}}}" for x, y, w, p in q) + "}" for _, q in larg)
                + "};\nstatic const u8 hauteurs[5] = {" + ", ".join(str(x) for x, _ in larg) + "};\nenum { P_ETOILE, P_POINT, P_START, P_RETURN, P_GAUCHE, P_DROITE, P_OFF, P_HELP, P_CHALLENGE, P_NETTE, P_SON, P_RANG };\nstatic const struct { u16 x; u8 y, l, h; } signes[4][T_POINTS + 1] = {" + ", ".join("{" + ", ".join("{%d,%d,%d,%d}" % q for q in r) + "}" for r in lettrage.signes(NOMS)[1]) + "};   // the buttons: white in the help bar, blue in the windows, metal on the screen before a song, then the pieces of that screen\n#define N_IMAGES " + str(len(L)) + "       // the loading screens, first\nstatic const struct { u8 y, l, h; s16 a, b; } logos_[3] = {" + ", ".join("{%d,%d,%d,%d,%d}" % q for q in logos()[1]) + "};   // of the start: its row, its size, its corner on the screen\nstatic const struct { u8 n; u16 x, y, l; } noms16[] = {" + ", ".join("{%d,%d,%d,%d}" % q for q in titres.feuille16()[1]) + "};   // the names of the songs in 16 dots: number, place, width\n" + table_biblio())
    with cf.ProcessPoolExecutor(8) as x: r = list(x.map(galerie, [(i, f, G) for i, f in enumerate(images())]))
    print(len(C), "costumes,", len(r), "images", set(r))
