# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The names of the illustrators under the pictures of the library (auteurs.txt: read on the screen of the real games), in the small letters of the
game -> auteurs.tex, and where each one is in it."""
import functools, os
from PIL import Image
L = 512
def lire():
    t = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "auteurs.txt"), encoding="utf-8").read().split("\n"); return {int(i): n for i, n in (l.split("\t") for l in t if "\t" in l and l[0] != "#")}
@functools.lru_cache(1)
def feuille():
    """-> the picture, {number in the library: (x, y, width with its shadow)}"""
    import titres
    f = titres.lettres(); N = lire(); I = {n: titres.ligne(n, f) for n in set(N.values())}; S = Image.new("RGBA", (L, 1024), (255, 255, 255, 0)); fins, ou = [], {}
    for n in sorted(I, key=lambda n: (-I[n].width, n)):     # the widest first: a line takes as many as it can
        l = I[n].width; k = next((k for k, x in enumerate(fins) if x + l + 1 <= L), len(fins))
        if k == len(fins): fins.append(1)
        S.paste(I[n], (fins[k], 14 * k)); ou[n] = fins[k], 14 * k, l; fins[k] += l + 1
    return S.crop((0, 0, L, (14 * len(fins) + 3) & ~3)), {i: ou[n] for i, n in N.items()}
if __name__ == "__main__":
    import sys; im, t = feuille(); fond = Image.new("RGB", im.size, (20, 30, 60)); fond.paste(im, (0, 0), im); fond.save(sys.argv[1]); print(im.size, len(t), "names")
