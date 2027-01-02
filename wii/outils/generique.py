# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The staff credits of both games -> genJ.dat (lines), genJ.tex (letters), genJ_fK.tex (skies), genJ_l.tex (logos), genJ_s.tex (last picture), gen0_n.tex (figures and words of the points), genJ_K.dcw (landscapes, thanks), shachuneJ.per, genJ_K.dan.
J: 0 extend, 1 2nd. Usage: python -X utf8 wii/outils/generique.py wii/obj/chansons [music]      wii/jeu/generique.c does the rest."""
import os, re, struct, sys, zlib
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "outils")]
import animation, costumes, danses, decor, habillage, igb
from PIL import Image
J = ("donnees/wii/extend/Diva2ExData/", "donnees/wii/extend/Diva2ExScript/", "donnees/wii/extend/Diva2ExSound/"), ("donnees/wii/2nd/Diva2Data/", "donnees/wii/2nd/Diva2Script/", "donnees/wii/2nd/Diva2Sound/")
TEXTE_ARRET, TEXTE, IMAGE_ARRET, IMAGE, FOND, MERCI, ANIMATION, VITESSE, FIN = range(9); FONDS = "ebg00_00_00", "ebg00_00_01", "ebg01_00_00", "ebg01_00_01"
SIGNES = "♥™©®‼⁉"                       # written \0 to \5 in the texts; they are in the picture just after the last row that font.txt names
large = lambda t: sum(2 if c in SIGNES else len(c.encode("cp932")) for c in t)      # in columns of eight dots
LETTRE, CASE = 16, 18                    # height of the letters; their place in our picture, with an empty edge
# in dots of a 480 x 272 image, seen on films of the real games: left edge of the columns 1 and 2 (the others are centred), top of the first line, from one to the next, and the same for the crowd (rank 10 and up)
COLONNES, HAUT, LIGNE, LIGNE_FOULE = (136, 256), 56, 24, 16
def lire(j):
    """[(time, kind, number, column, rank, pause, speed, colour, text)], seconds from the start"""
    d = open(J[j][1] + "Staffroll.bin", "rb").read(); lit = lambda f, o: struct.unpack_from("<" + f, d, o); n, o, date, r = lit("i", 4)[0], 8, 0, []
    for _ in range(n):
        delai, genre = lit("2i", o); o += 8; date += delai; numero = colonne = rang = pause = expo = 0; couleur, texte = (255, 255, 255), ""
        if genre in (TEXTE_ARRET, TEXTE):
            colonne, rang = lit("2i", o); fin = d.index(b"\0", o + 8); texte, o = re.sub(r"\\([0-5])", lambda m: SIGNES[int(m[1])], d[o + 8:fin].decode("cp932", "replace").replace("\ufffd", "?")), fin + 1
            if genre == TEXTE_ARRET: pause, o = lit("i", o)[0], o + 4
            echelle, *couleur, expo = lit("i3Bb", o); o += 8      # its size is 1000 everywhere in the original games
        elif genre in (IMAGE_ARRET, IMAGE):
            colonne, rang, numero = lit("3i", o); o += 12
            if genre == IMAGE_ARRET: pause, o = lit("i", o)[0], o + 4
            expo, o = lit("b", o)[0], o + 1
        elif genre == FOND: numero, pause = lit("2i", o); o += 8
        elif genre in (MERCI, ANIMATION, VITESSE): numero, o = lit("i", o)[0], o + 4
        r.append((date / 1000, genre, numero, colonne, rang, pause / 1000, 2 ** (expo / 10), tuple(couleur), texte))      # 8 and more: the end, and what only extend has
    return r                                                # what may follow in another copy is not read
def police(j):
    """the letters used, eight or sixteen dots wide -> picture, {letter: (x, y, width)}"""
    ou = {}
    rangs = open(J[j][0] + "font.txt", "rb").read().split(b"\r\n"); ou.update((c, (2 * k, rangs.index(b""), 2)) for k, c in enumerate(SIGNES))
    for y, r in enumerate(rangs):
        x = 0
        for c in r.decode("cp932"): ou.setdefault(c, (x, y, len(c.encode("cp932")))); x += len(c.encode("cp932"))
    L = sorted({c for l in lire(j) for c in l[8]} - {" ", "\u3000"}); vides = [c for c in L if c not in ou]; L = [c for c in L if c in ou]      # vides: this copy has no picture for them, an empty place is left
    F = {}; m = 512 // CASE; h = (len(L) + m - 1) // m * CASE; a = Image.new("RGBA", (512, h + -h % 4), (0, 0, 0, 0)); r = {" ": (0, 0, 8), "\u3000": (0, 0, 16), **{c: (0, 0, 8 * large(c)) for c in vides}}
    for i, c in enumerate(L):
        x, y, l = ou[c]; n = y // 32 + 1; F[n] = F.get(n) or Image.open(J[j][0] + f"font{n:02d}.png").convert("RGBA"); y %= 32
        X, Y = i % m * CASE + 1, i // m * CASE + 1; q = F[n].crop((x * 8, y * 16, x * 8 + 8 * l, y * 16 + 16)); a.paste(q, (X, Y), q.getchannel("A").point(lambda v: 255 * (v > 0))); r[c] = X, Y, 8 * l      # white letters with a dark edge
    return a, r
def lignes(j):
    """[(delay, kind, number, pause, speed, x, y, width, height, colour, text)]"""
    avant, r = 0, []
    for date, genre, numero, colonne, rang, pause, vitesse, couleur, texte in lire(j):
        l, h = (256, 64) if genre in (IMAGE_ARRET, IMAGE) else (8 * large(texte), LETTRE)
        x, y = (COLONNES[colonne - 1] if colonne in (1, 2) else (480 - l) / 2, HAUT + (rang * LIGNE if rang < 10 else (rang - 10) * LIGNE_FOULE)) if genre <= IMAGE else (0, 0)
        r.append((date - avant, genre, numero, pause, vitesse, x, y, l, h, couleur, texte)); avant = date
    return r
def textes(j, S):
    a, ou = police(j); habillage.tex(a, f"{S}/gen{j}.tex", 2); L = lignes(j); t = decor.Tampon(); t.ajouter(bytes(32 + 48 * len(L)))
    for i, (delai, genre, numero, pause, vitesse, x, y, l, h, c, texte) in enumerate(L):
        o = t.ajouter(b"".join(struct.pack(">3H", *ou[k]) for k in texte)); struct.pack_into(">f2i6f3I", t.d, 32 + 48 * i, delai, genre, numero, pause, vitesse, x, y, l, h, c[0] << 24 | c[1] << 16 | c[2] << 8 | 255, o, len(texte))
    struct.pack_into(">4s3I", t.d, 0, b"GEN1", len(t.d), len(L), 32); open(f"{S}/gen{j}.dat", "wb").write(t.d); return len(L), a.size
def images(j, S):
    D = J[j][0]
    for k, f in enumerate(FONDS): habillage.tex(Image.open(D + f + ".png").convert("RGB").crop((16, 120, 496, 392)), f"{S}/gen{j}_f{k}.tex")
    l = Image.new("RGBA", (256, 128), (0, 0, 0, 0))
    for k, f in enumerate(("logo_Crypton_sr", "logo_PIAPRO_sr")): l.paste(Image.open(D + f + ".png").convert("RGBA"), (0, 64 * k))
    habillage.tex(l, f"{S}/gen{j}_l.tex"); s = Image.open(D + "logo_SEGA_sr.png").convert("RGB"); habillage.tex(s.crop((16, 120, 496, 392)) if s.size == (512, 512) else s, f"{S}/gen{j}_s.tex")
    if not j: habillage.tex(Image.open(D + "ui_num.png").convert("RGBA").crop((0, 0, 496, 96)), f"{S}/gen0_n.tex")      # the figures and the words of its game
def decors(j, S):
    for k, f in enumerate(("stf00_00_00", "stf00_00_01", "stf00_00_02", "stf00_00_03", "stf01_00_00")): decor.Scene(J[j][0] + f + ".igb", effets=True).ecrire(f"{S}/gen{j}_{k}.dcw")
def hachune(j, S):
    """her model as a costume with no head apart, and her gestures, seven in each file"""
    D = J[j][0]; g, a = igb.ouvrir(D + "hachune_skin.igb"), igb.ouvrir(D + "hachune_anim.igb"); sq = animation.Squelette(a, a.objets("igSkeleton")[0]); imgs = {}; t = costumes.Tampon(bytes(32 + 2 * 56))
    corps, _ = costumes.bloc(t, g, imgs, sq); vide = struct.pack(">i i 6I 6I", -1, 0, *[0] * 6, *[len(t)] * 6); t[32:88], t[88:144] = corps, vide; costumes.finir(t, imgs, f"{S}/shachune{j}.per")
    A = danses.ouvrir(D + "hachune_anim.igb"); G = sorted(k for k in A if "base" not in k); os_ = [n for n in sq.noms if n]
    for q in range(0, len(G), 7):
        L = [(0, max(1, A[k].n - 1), dict.fromkeys(os_, A[k])) for k in G[q:q + 7]]; L += L[-1:] * (7 - len(L)); e, d = b"", 0
        for x in L: e += struct.pack(">2I", d, x[1]); d += x[1]
        open(f"{S}/gen{j}_{q // 7}.dan", "wb").write(struct.pack(">2I", len(os_), 0) + e + b"".join(struct.pack(">I", zlib.crc32(n.encode())) for n in os_) + danses.images(L, os_, "root"))
    return len(G)
def convertir(j, S): n = textes(j, S); images(j, S); decors(j, S); return n, hachune(j, S)
def sons(S):                             # her jump, the picture of SEGA, the voice of the thanks, a name that the leek cuts, then the three others that only extend has
    import shutil
    for k, n in enumerate(("EDIT_029", "SEGA_003", "staff01", "EDIT_031", "staff02", "staff03", "staff04")): shutil.copyfile(J[0][0] + n + ".adx", f"{S}/gen{k + 1}.adx")
def musique(j, S):
    import chansons; open(f"{S}/m_staff{j}.adx", "wb").write(chansons.blocs(J[j][2] + "BGM_STAFFROLL_00.aix"))
if __name__ == "__main__":
    if sys.argv[1] == "voir":
        t = 0
        for d, g, n, p, v, x, y, l, h, c, z in lignes(int(sys.argv[2])): t += d; print(f"{t:7.2f} {g} {n} pause {p:.1f} x{v:.3f}  {x:4.0f} {y:3.0f} {l:3} {'%02x%02x%02x' % c} {z}")
        sys.exit()
    S = sys.argv[1]; sons(S)
    for j in 0, 1:
        print(("extend", "2nd")[j], convertir(j, S))
        if len(sys.argv) > 2: musique(j, S)
