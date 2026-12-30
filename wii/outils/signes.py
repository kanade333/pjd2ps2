# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Les notes d'une chanson, telles que dans le jeu : cibles, notes, effets d'une frappe, trainees (fichiers d'Extend, les memes dans 2nd). signes.py <dossier>"""
import sys
import decor
E = "donnees/wii/extend/Diva2ExData/"
EFFETS = "26", "27", "28", "03", "04"                            # COOL, FINE, SAFE, SAD, wrong button (29, the combo, is never seen in these two games)
def tout(S):
    from PIL import Image
    import habillage
    s = decor.Scene(E + "target.igb", effets=True); g = s.groupes; assert len(g) == 25 and all(x[1] == 2 for x in g[1:13])
    seul = lambda k, main: next((i, 1, *g[k][2:]) for i in range(g[k][0], g[k][0] + 2) if (s.pieces[i][1] >= 0) == main)
    g += [seul(k, False) for k in range(1, 13)] + [seul(1, True)]   # 25 to 36: the targets without their hand, 37: the hand alone
    n = [s.ecrire(S + "/notes.dcw")]
    for i, e in enumerate(EFFETS):                               # five times the same thing in each file: one is enough, it can be drawn several times
        s = decor.Scene(f"{E}ep00_00_{e}.igb", effets=True); p, m, a, b, *_ = s.groupes[0]; assert p == a == 0; s.groupes, s.pieces = s.groupes[:1], s.pieces[:m]; n.append(s.ecrire(f"{S}/ep{i}.dcw"))
    im = Image.new("RGBA", (128, 256))                           # the trail and its rainbow, then the body of the notes to hold, one for each button
    for i, f in enumerate(("line", "line02", "line03", "line04", "line05")): im.paste(Image.open(E + f + ".png").convert("RGBA").crop((0, 32 if i else 0, 128, 64)), (0, i and 32 + 32 * i))
    habillage.tex(im, S + "/lignes.tex", 0)
    for f, x in ("pv_sprite01", "sprites2"), ("pv_num", "chiffres2"): habillage.tex(Image.open(f"donnees/wii/2nd/Diva2Data/{f}.png"), f"{S}/{x}.tex", 0)   # the screen of 2nd: names of the levels, arc
    return n
if __name__ == "__main__": print([x >> 10 for x in tout(sys.argv[1])], "Ko")
