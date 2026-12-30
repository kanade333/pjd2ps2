# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Le fond anime du menu et les cinq scenes de l'ecran titre, d'Extend. accueil.py <dossier>"""
import glob, os, re, sys
import decor
E = "donnees/wii/extend/Diva2ExData/"
def tout(S):
    decor.Scene(E + "HOM_00_00_00M.igb", effets=True, un_seul=True).ecrire(S + "/hom.dcw")
    for a, b in ("HOM_00_00_01M", "hom1"), ("HOM_00_00_02M", "hom2"), ("effect_mode", "mode"):
        s = decor.Scene(E + a + ".igb", effets=True, un_seul=True)      # hom1: the ring of light under the character, hom2: the two others and their flames
        s.pieces = [(*p[:5], 5, *p[6:]) if not p[5] and p[0] >= 0 and "hom_stage_02" in (s.images[p[0]][1][22] or "") else p for p in s.pieces]     # their dark discs say nothing of their blending: the PSP adds them to what is behind (measured), 5 = added at once, with the solid pieces
        s.ecrire(f"{S}/{b}.dcw")
    s = decor.Scene(E + "effect_mod.igb", effets=True)              # Module Convert. 3, 4: the rings on the right and on the left; 5 to 7: the column of light that comes, stays and goes
    for p, n, *g in s.groupes[5:8]:                                 # 8 to 10: the same for the character behind, whose light is halved once it is all white: a grey cloud
        q = len(s.pieces)
        for im, nd, c, dl, ns, mel, *r in s.pieces[p:p + n]:
            t, v, mode, d, h = s.couleurs[c] if c >= 0 else ([0], [[x / 255 for x in dl[15:19]]], 1, 0, 0); gris = "shine" in (s.images[im][1][22] or "")
            s.couleurs.append((t, [(.58, .53, .5, x[0]) if gris else (*(y / 2 for y in x[:3]), x[3]) for x in v], mode, d, h)); s.pieces += [(im, nd, len(s.couleurs) - 1, dl, ns, 1 if gris else mel, *r)] * (1 + gris)
        s.groupes.append((q, len(s.pieces) - q, *g))
    s.ecrire(S + "/hom3.dcw")
    decor.Scene(E + "field_sys.igb", effets=True).ecrire(S + "/res.dcw")
    for f in sorted(glob.glob(E + "TIT_*.igb")): a, v = re.search(r"TIT_(\d\d)_00_(\d\d)", f).groups(); decor.Scene(f, effets=True, un_seul=True).ecrire(f"{S}/tit{int(a)}{int(v)}.dcw")
if __name__ == "__main__": tout(sys.argv[1])
