# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Jaquettes pour USB Loader GX : python -X utf8 wii/outils/jaquette.py <sortie> [captures...]
-> <sortie>/apps/usbloader_gx/images/{,2D/,full/,disc/}XPEP00.png. Illustration et logo lus dans les fichiers d'Extend, mise en page a nous, aucun logo de console."""
import os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import habillage
ID = "XPEP00"; L, CY, NUIT = Image.LANCZOS, (57, 197, 187, 255), (18, 24, 40, 255)
ill = Image.open(habillage.E + "load_30.png").convert("RGBA").crop((16, 120, 496, 392)); logo = habillage.logo(); logo = logo.crop(logo.getbbox())
def pol(t):
    try: return ImageFont.truetype(os.path.join(os.environ.get("WINDIR", "C:/Windows"), "Fonts", "segoeuib.ttf"), t)
    except OSError: return ImageFont.load_default(t)                                 # Wine

def poser_logo(im, l, x, y):
    g = logo.resize((l, round(l * logo.height / logo.width)), L); h = Image.new("L", im.size, 0); h.paste(g.getchannel("A"), (x, y))
    im.paste((255, 255, 255, 255), (0, 0), h.filter(ImageFilter.GaussianBlur(l // 40)).point(lambda v: min(255, v * 2))); im.alpha_composite(g, (x, y)); return g.height
def dessin(w, h, cx, haut=0):
    """illustration cadree en hauteur, centree sur cx"""
    r = ill.height - haut; l = r * w / h; x = max(0, min(ill.width - l, cx - l / 2)); return ill.resize((w, h), L, box=(x, haut, x + l, ill.height))
def face(w, h):
    b = h * 9 // 100; im = Image.new("RGBA", (w, h), "white"); im.paste(dessin(w, h - b, 232), (0, b)); d = ImageDraw.Draw(im)
    d.text((w // 18, b * 46 // 100), "PrimaPort Wii", font=pol(b * 52 // 100), fill=NUIT, anchor="lm"); d.rectangle((0, b - b // 14, w, b), fill=CY)
    l = w * 84 // 100; poser_logo(im, l, (w - l) // 2, h - round(l * logo.height / logo.width) - h * 3 // 100); return im
def tranche(w, h):
    im = Image.new("RGBA", (h, w), "white"); d = ImageDraw.Draw(im); d.text((h // 2, w * 47 // 100), "Project DIVA extend (2nd)", font=pol(w * 56 // 100), fill=NUIT, anchor="mm"); d.rectangle((0, w - w // 12, h, w), fill=CY); return im.rotate(-90, expand=True)
def dos(w, h, vues):
    im = Image.new("RGBA", (w, h), (238, 248, 252, 255)); f = dessin(w, h, 60); im = Image.blend(im, f, .35); d = ImageDraw.Draw(im); m = w // 16; l = (w - 3 * m) // 2; a = l * 3 // 4; y = poser_logo(im, w * 6 // 10, w * 2 // 10, m) + 2 * m
    for i, v in enumerate(vues[:4]):
        X, Y = m + i % 2 * (l + m), y + i // 2 * (a + m); d.rectangle((X - 6, Y - 6, X + l + 5, Y + a + 5), fill=CY); im.paste((Image.open(v) if isinstance(v, str) else v).convert("RGB").resize((l, a), L), (X, Y))
    y += 2 * (a + m)
    for t in ("76 songs from 2nd and extend", "4 levels, 167 modules", "Wii Remote, Nunchuk, Classic, GameCube"): d.text((w // 2, y + m // 2), t, font=pol(w // 22), fill=NUIT, anchor="mm"); y += w // 14
    return im
def perspective(src, q, taille):
    """src pose sur le quadrilatere q (hg, hd, bd, bg)"""
    M = []
    for (X, Y), (u, v) in zip(q, ((0, 0), (src.width, 0), (src.width, src.height), (0, src.height))): M += [[X, Y, 1, 0, 0, 0, -u * X, -u * Y, u], [0, 0, 0, X, Y, 1, -v * X, -v * Y, v]]
    for i in range(8):
        p = max(range(i, 8), key=lambda k: abs(M[k][i])); M[i], M[p] = M[p], M[i]; M[i] = [z / M[i][i] for z in M[i]]
        for k in range(8):
            if k != i: M[k] = [z - M[k][i] * y for z, y in zip(M[k], M[i])]
    s = Image.new("RGBA", (src.width + 2, src.height + 2), (0, 0, 0, 0)); s.paste(src, (1, 1)); im = src.transform(taille, Image.PERSPECTIVE, [r[8] for r in M], Image.BICUBIC, fillcolor=(0, 0, 0, 0)); return im
def relief(fa, tr):
    k = 6; im = Image.new("RGBA", (176 * k, 248 * k), (0, 0, 0, 0)); q = lambda *p: [(x * k, y * k) for x, y in p]
    im.alpha_composite(perspective(Image.blend(tr, Image.new("RGBA", tr.size, (0, 0, 0, 255)), .25), q((5, 12), (20, 4), (20, 244), (5, 236)), im.size)); im.alpha_composite(perspective(fa, q((20, 4), (171, 13), (171, 235), (20, 244)), im.size)); return im.resize((176, 248), L)
def disque():
    k = 1280; im = Image.new("RGBA", (k, k), (255, 255, 255, 255)); im.alpha_composite(ill.resize((k, k), L, box=(22, 0, 294, 272))); l = k * 56 // 100; poser_logo(im, l, (k - l) // 2, k * 68 // 100)
    m = Image.new("L", (k, k), 0); d = ImageDraw.Draw(m); d.ellipse((8, 8, k - 8, k - 8), fill=255); d.ellipse((k * .38, k * .38, k * .62, k * .62), fill=110); d.ellipse((k * .44, k * .44, k * .56, k * .56), fill=0); im.putalpha(m); return im.resize((160, 160), L)

def tout(S, vues):
    """S: the folder to copy; vues: four pictures of the game"""
    D = S + "/apps/usbloader_gx/images/"; [os.makedirs(D + x, exist_ok=True) for x in ("2D", "full", "disc")]
    f = face(960, 1344); f.convert("RGB").resize((160, 224), L).save(D + f"2D/{ID}.png"); relief(f, tranche(104, 1344)).save(D + f"{ID}.png"); disque().save(D + f"disc/{ID}.png")
    c = Image.new("RGB", (2048, 1360)); c.paste(dos(972, 1360, vues).convert("RGB"), (0, 0)); c.paste(tranche(104, 1360).convert("RGB"), (972, 0)); c.paste(face(972, 1360).convert("RGB"), (1076, 0)); c.resize((1024, 680), L).save(D + f"full/{ID}.png")
    for a, b in ("full", "boxcovers"), ("2D", "covers"): os.makedirs(f"{S}/wiiflow/{b}", exist_ok=True); shutil.copyfile(D + f"{a}/{ID}.png", f"{S}/wiiflow/{b}/{ID}.png")
if __name__ == "__main__": tout(sys.argv[1], sys.argv[2:])
