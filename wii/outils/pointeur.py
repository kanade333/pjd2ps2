# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The pointer of the HOME menu: the leek that Miku holds in the songs, drawn once from its own model, its leaves up to the left -> pointeur.tex
Try: PYTHONPATH=outils python -X utf8 wii/outils/pointeur.py folder [preview.png]"""
import math, os, sys, tempfile
from PIL import Image
import decor, habillage, rendu
MODELE = "MJI_00_01I"
AXE, LARGE = (-.027, .053, .998), (.995, -.093, .032)      # from its root to its leaves; the way they are the widest
COTE, BORD = 96, 2                                          # of the picture, in dots; nothing on its edge


def morceaux(fic):
    """the model, standing still -> [(points, triangles, places in the picture, colours, picture)]"""
    s = rendu.Scene(open(fic, "rb").read()); r = []
    for a, n, noeud, k, _, _ in s.groupes:
        s.poser(noeud, k, 0, None, rendu.UN)
        for i in range(a, a + n):
            q = s.pieces[i]; P, I, T, C, _ = s.liste(i); M = s.mondes[q[1]] if q[1] >= 0 else rendu.UN
            r.append(([tuple(sum(v[j] * M[j][e] for j in range(3)) + M[3][e] for e in range(3)) for v in P], I, T, [tuple(map(float, c)) for c in C], s.texture(q[0]) if q[0] >= 0 else None))
    return r


def dessin():
    """-> its picture, with what is around it see-through, and where its leaves end in it"""
    with tempfile.TemporaryDirectory() as d: f = os.path.join(d, "p.dcw"); decor.Scene(f"{habillage.E}{MODELE}.igb", effets=True).ecrire(f); L = morceaux(f)
    u = rendu.normer(AXE); w = rendu.normer(rendu.croix(u, LARGE)); v = rendu.croix(w, u); r = math.sqrt(.5)
    ecran = lambda p: (lambda a, b, c: ((b - a) * r, (a + b) * r, c))(*(sum(x * y for x, y in zip(p, e)) for e in (u, v, w)))      # its length goes up to the left, its width up to the right
    E = [[ecran(p) for p in l[0]] for l in L]; X, Y, Z = zip(*(e for l in E for e in l)); g = max(max(X) - min(X), max(Y) - min(Y)); cx, cy, cz = (max(X) + min(X)) / 2, (max(Y) + min(Y)) / 2, sum(Z) / len(Z); loin = 40 * g; vues = []
    for fond in (0., 0., 0.), (255., 255., 255.):           # on black, then on white: what changes is what one sees through
        t = rendu.Toile(fond); t.portee = 0; t.regarder(rendu.UN, 2 * math.degrees(math.atan(g * rendu.L / rendu.H / 2 / loin)), .1, 1000.)
        for e, (_, I, T, C, tex) in zip(E, L): t.triangles([(x - cx, y - cy, z - cz - loin) for x, y, z in e], I, T, C, tex, 0, 0, 0, True, True)
        vues.append(t.image())
    im = Image.new("RGBA", (rendu.L, rendu.H)); P = []
    N, B = (i.tobytes() for i in vues)
    for k in range(0, len(N), 3): n = N[k:k + 3]; a = max(0, 255 - max(y - x for x, y in zip(n, B[k:k + 3]))); P.append((*(min(255, round(x * 255 / a)) if a else 0 for x in n), a))
    im.putdata(P); c = (rendu.L - rendu.H) // 2; n = COTE - 2 * BORD; r_ = Image.new("RGBA", (COTE, COTE)); r_.paste(im.crop((c, 0, c + rendu.H, rendu.H)).resize((n, n), Image.LANCZOS), (BORD, BORD))
    haut = max(sum(x * y for x, y in zip(p, u)) for l in L for p in l[0]); M = [p for l in L for p in l[0]]; m = [sum(sum(x * y for x, y in zip(p, e)) for p in M) / len(M) for e in (v, w)]      # the end of its middle line
    x, y, _ = ((m[0] - haut) * r, (haut + m[0]) * r, 0); return r_, (BORD + n * (.5 + (x - cx) / g), BORD + n * (.5 - (y - cy) / g))


def tout(S): habillage.tex(dessin()[0], S + "/pointeur.tex")


if __name__ == "__main__":
    im, bout = dessin(); habillage.tex(im, sys.argv[1] + "/pointeur.tex"); print("the leaves end at %.1f %.1f of %d" % (*bout, COTE)); len(sys.argv) > 2 and im.save(sys.argv[2])
