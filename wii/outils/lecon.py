# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The pages of the lesson (Hachune in front of her blackboard) : python -X utf8 wii/outils/lecon.py wii/obj/chansons
The real ones are 17 pictures of 512 x 256 in pve_97.igb, with their Japanese text and the buttons of the PSP. Their drawings are cut out here, at the
scale they have there ; the game puts them back at the same place and writes the text in English, with the buttons of the controller in use (jeu.c, lecon())."""
import os, sys
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "outils")]      # this folder first: chambre.py, chansons.py, costumes.py and generique.py exist in both
from PIL import Image
VIDE = (0, 0, 0, 0)
FICHIER = "donnees/wii/extend/Diva2ExData/pve_97.igb"
# what goes where in lecon.tex: (page, its corner there, width, height) -> corner in the image. The same numbers are in jeu.c
CROIX = [(2, 166)] + [(k, 127) for k in (3, 4, 5, 6)]            # the pad: nothing pressed, then up, right, down, left
RONDS = [(2, 248)] + [(k, 209) for k in (3, 4, 5, 6)]            # the four buttons of the PSP, in the same order


def pages():
    """number (1 to 17) -> its picture"""
    import decor, rendu, tempfile
    f = os.path.join(tempfile.mkdtemp(), "l.scn"); decor.Scene(FICHIER, effets=True).ecrire(f)
    s = rendu.Scene(open(f, "rb").read()); os.remove(f); os.rmdir(os.path.dirname(f)); r = {}
    for n, g in enumerate(s.groupes, 1):
        l, h, p = s.texture(s.pieces[g[0]][0])[0][:3]
        im = Image.frombytes("RGBA", (l, h), bytes(p)) if isinstance(p, (bytes, bytearray)) else Image.new("RGBA", (l, h))
        if not isinstance(p, (bytes, bytearray)): im.putdata([tuple(int(v) for v in c) for c in p])
        r[n] = im.transpose(Image.FLIP_TOP_BOTTOM)
    return r


def sans_signe(im, x, y):
    """the round button whose centre is x y, without the sign engraved on it: each line goes on from one edge to the other"""
    b = im.crop((x - 11, y - 11, x + 11, y + 11)); p = b.load()
    for j in range(22):
        pts = [i for i in range(22) if p[i, j][3] > 250]
        if not pts or not 4 <= j <= 17: continue
        g, d = [i for i in (4, 5)], [i for i in (16, 17)]
        a = [sum(p[i, j][c] for i in g) / 2 for c in range(3)]; z = [sum(p[i, j][c] for i in d) / 2 for c in range(3)]
        for i in range(6, 16): k = (i - 4.5) / 12; p[i, j] = (*(round(u + (v - u) * k) for u, v in zip(a, z)), 255)
    return b


def planche(P):
    a = Image.new("RGBA", (512, 256), VIDE); met = lambda n, x, y, l, h, u, v: a.paste(P[n].crop((x, y, x + l, y + h)), (u, v))
    for i, (n, x) in enumerate(CROIX): met(n, x, 150, 64, 64, i * 64, 0)
    for i, (n, x) in enumerate(RONDS): met(n, x, 150, 64, 64, i * 64, 64)
    met(3, 303, 154, 57, 57, 320, 0)                             # where the note arrives
    met(1, 163, 166, 156, 32, 0, 128); met(7, 163, 166, 156, 32, 0, 160)     # the four notes, then the four notes with an arrow
    met(12, 155, 139, 176, 88, 160, 128)                         # the four notes to hold
    met(17, 104, 88, 252, 28, 0, 224)                            # the name of the song
    import habillage
    for i, (n, x, t, b, e) in enumerate(((3, 118, "TRIANGLE", (1, 3, 18, 20), 84), (4, 117, "CERCLE", (1, 2, 20, 20), 98), (5, 118, "CROIX_F", (2, 3, 17, 19), 87), (6, 117, "CARRE", (1, 3, 20, 20), 137))):     # the four signs, as they are written in the text; drawn by us if this copy has something else there
        c = P[n].crop((x, 54, x + 20, 74)).convert("RGBA").getchannel("A"); q = c.getbbox()
        if q and all(abs(u - v) <= 1 for u, v in zip(q, b)) and abs(sum(c.getdata()) // 255 - e) <= .2 * e: met(n, x, 54, 20, 20, 384 + i * 20, 0)
        else: a.paste(habillage.touche(t).resize((20, 20), Image.LANCZOS), (384 + i * 20, 0))
    # the four buttons again, without the signs of the PSP: the letters of the controller go there
    nu = P[2].crop((248, 150, 312, 214)); C = [(280, 163), (300, 183), (280, 203), (260, 183)]
    for x, y in C:
        q = nu.load()
        for j in range(-12, 12):
            for i in range(-12, 12):
                u, v = x - 248 + i, y - 150 + j
                if (i + .5) ** 2 + (j + .5) ** 2 < 10.6 ** 2 and 0 <= u < 64 and 0 <= v < 64: q[u, v] = VIDE
    a.paste(nu, (320, 64)); a.paste(sans_signe(P[3], 201, 203) if 0 else sans_signe(P[3], 241, 203), (384, 64)); a.paste(sans_signe(P[5], 241, 203), (408, 64))      # dark, then lit
    return a


def tout(S):
    import habillage
    habillage.tex(planche(pages()), os.path.join(S, "lecon.tex"))


if __name__ == "__main__":
    tout(sys.argv[1])
