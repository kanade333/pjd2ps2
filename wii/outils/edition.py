# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""What the level editor needs from the discs: dances, stages, effects, objects in the hands, musics, button sounds.
Usage: python -X utf8 wii/outils/edition.py folder   -> e_dNNN.dan, e_fNNN.dcw, e_eNN.dcw, e_oNN.dcw, e_mNN.adx, e_bNN.adx and edition.txt (number, source file)
The numbers follow the names of the files: those of the first game, then 2nd, then extend."""
import glob, os, re, struct, sys, zlib, concurrent.futures as cf
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), "outils"]
import danses, decor, chansons
X, XU, D = "donnees/wii/extend/Diva2ExData/", "donnees/wii/extend/Diva2ExUmdData/", "donnees/wii/2nd/Diva2Data/"
def noms(motif, *dossiers):                 # the version of the first folder wins
    r = {}
    for d in dossiers:
        for f in glob.glob(d + "*.igb"):
            if re.fullmatch(motif, os.path.basename(f)): r.setdefault(os.path.basename(f), f.replace("\\", "/"))
    return [r[k] for k in sorted(r)]
def liste():
    dan = [f for m in (r"mca\d\d_[57]0_\d\d_([A-Z]_)?body\.igb", r"EDT_01_.*_body\.igb", r"EDT_EX_.*_body\.igb") for f in noms(m, X, D)]
    L = [("d", i, f) for i, f in enumerate(dan)] + [("f", i, f) for i, f in enumerate(noms(r"fst00_.*\.igb", XU, D))]
    L += [("e", i, f) for i, f in enumerate(noms(r"EDE_.*\.igb", X, D))] + [("o", i, f) for i, f in enumerate(noms(r"EDI_.*\.igb", X, D))]
    M = [f.replace("\\", "/") for d in ("2nd/Diva2Sound", "extend/Diva2ExSound") for f in sorted(glob.glob(f"donnees/wii/{d}/BGM_EDIT_*.aix"))]
    B = sorted(f.replace("\\", "/") for f in glob.glob(X + "EDIT_*.adx"))
    return L + [("m", i, f) for i, f in enumerate(M)] + [("b", i, f) for i, f in enumerate(B)]
def un(q):
    g, i, f, S, nc, nt = q; a = []
    if g == "d": s = f"{S}/e_d{i:03d}.dan"; danses.seule(f, sorted(glob.glob(f.replace("_body.igb", "_head*.igb"))), s, nc, nt)
    elif g in "feo":
        s = f"{S}/e_{g}{i:03d}.dcw" if g == "f" else f"{S}/e_{g}{i:02d}.dcw"; z = decor.Scene(f, effets=g == "e", un_seul=True, ailleurs=(X, D) if g == "f" else (), ecran=5 if g == "e" else 0); z.ecrire(s); a = [len(z.pieces), sum(p[4] for p in z.pieces), len(z.horloges), len(z.cameras), z.groupes[0][4:], *z.alertes[:3]]
    else:
        s = f"{S}/e_{g}{i:02d}.adx"; open(s, "wb").write(chansons.blocs(f) if g == "m" else open(f, "rb").read())
    return g, i, os.path.basename(f), os.path.getsize(s), a
def squelette():
    nc = danses.noms(danses.J["extend"][0] + "skin00_000b.igb"); assert nc[1] == "root"
    return nc, sorted({p for f in glob.glob(danses.J["extend"][0] + "song68_anim_head*.igb") for d in danses.ouvrir(f).values() for p in d.p})
def fin(S, nc, nt):                         # e_fin.dan: standing still, then the endings, as the parts of N.dan
    b = X + "edit_base_"; corps, tete = danses.court(danses.ouvrir(b + "body.igb")), danses.reunir(sorted(f for f in glob.glob(b + "head*.igb") if "_sub" not in f), nt); P = ["edit_idle"] + ["clear_%02d" % k for k in range(1, 6)] + ["fail"]
    e, deb, bc, bt = b"", 0, bytearray(), bytearray(); q = lambda v: struct.pack(">4h", *(max(-32767, min(32767, round(c * 32767))) for c in v))
    for m in P:
        d, T = corps[m], tete.get(m, {}); e += struct.pack(">2I", deb, d.n); deb += d.n
        for k in range(d.n):
            L = [d.lire(x, k) for x in nc]; bc += struct.pack(">3f", *(L[1][1] or (0, 0, 0))) + b"".join(q(v) for v, _ in L); bt += bytes(12) + b"".join(q(T[x].lire(x, k)[0] if x in T else (0, 0, 0, 1)) for x in nt)
    open(S + "/e_fin.dan", "wb").write(struct.pack(">2I", len(nc), len(nt)) + e + b"".join(struct.pack(">I", zlib.crc32(x.encode())) for x in nc + nt) + bc + bt)
TITRES = dict((int(x.split(" ", 1)[0]), x.split(" ", 1)[1]) for x in """1 World is Mine|4 Melt|6 Strobo Nights|9 Packaged|11 Marginal|13 Miracle Paint|16 Kouya to Mori to Mahou|17 Inochi no Uta|18 Hato|19 moon|20 Miku Miku Kin ni Gochuui
21 The secret garden|22 Dear cocoa girls|23 Birodo Arabesque|24 Lovelist Koushinchuu?|27 Miku Miku ni Shite Ageru|36 Hajimete no Koi ga Owaru|37 Kocchi Muite Baby|38 Finder|39 Yellow|40 Colorful x Melody|41 Hatsune Miku no Gekishou
42 Romeo to Cinderella|43 magnet|44 Dear|45 from Y to Y|46 Gemini|47 Ai Kotoba|48 Po Pi Po|49 Saihate|50 VOiCE -DIVA MIX-|51 Koiiro Byoutou|52 Kyodai Shoujo|53 Roshin Yuukai|54 Kokoro|55 Migikata no Chou|56 Double Lariat|57 Cantarella
58 Change me|59 Sound|60 Clover Club|61 Promise|62 Honto wa Wakatteru|63 Innocence|64 Hajimete no Oto|65 Just Be Friends|67 Hatsune Miku no Shoushitsu|68 StargazeR|69 Kin no Seiya Sousetsu|70 Migikata no Chou -39's-|71 Anata no Utahime
72 Hoshikuzu Utopia|73 Electric Angel|74 Time Limit|75 melody...|76 Iroha Uta|77 Colorful x Sexy|78 SPiCa -39's Giving Day-|79 Luka Luka Night Fever|80 Uta ni Katachi wa Nai|81 Ura-Omote Lovers|82 Hello, Planet.|83 Nayuta no Kanata made
84 Kodoku no Hate|85 Puzzle|86 Palette|87 Sennen no Dokusouka|88 Boukyaku Shinjuu|89 Rasetsu to Mukuro|90 Rolling Girl|91 Starduster|92 Paradichlorobenzene|93 Tsugai Kogarashi|94 Nekomimi Switch|95 Sekiran'un Graffiti
96 Rin Rin Signal|97 Ievan Polkka""".replace("\n", "|").split("|"))      # the title that a creation takes with the music of a song; the player can change it
BPM = [(104, 0), (124, 0), (165, 0), (120, 0), (111, 0), (120, 0), (176, 0), (153, 0), (155, 0), (130, 0), (180, 0), (134, 0)]     # measured; the player can change them
def catalogue(S, L):            # edition.bin: how many, the musics, the names, the titles of the songs by their numbers, then the lists of the real editor (their lines, what each thing takes, the names of the sounds); wii/perso/*.txt: the songs of the player (nom, bpm, decalage in ms, fichier)
    import noms_edition; L = sorted(L); n = {g: sum(q[0] == g for q in L) for g in "dfeom"}; A = [];     # sorted: the names go by the place of a file among those of its kind, and the converter hands the list out in slices
    assert (n["o"], n["f"]) == (68, 127), n; n["o"] += 1; n["f"] += 34      # the leeks of both hands; 32 pictures, the white, the black (creation.h)
    for i in range(n["m"]): A.append((noms_edition.M[i], BPM[i][0], BPM[i][1], os.path.getsize(f"{S}/e_m{i:02d}.adx") // 36 * 32 / 44.1, f"e_m{i:02d}.adx"))
    for i, f in enumerate(sorted(glob.glob("wii/perso/*.txt"))):
        c = dict(l.split(None, 1) for l in open(f, encoding="utf8").read().splitlines() if l.strip() and l[0] != "#"); s = f"u_{i:02d}.adx"
        t = son(f"wii/perso/{c['fichier'].strip()}", f"{S}/{s}", float(c.get("volume", 0))); A.append((c["nom"].strip(), float(c["bpm"]), int(c.get("decalage", 0)), t, s))
    LISTES = noms_edition.listes([os.path.basename(q[2]) for q in L if q[0] == "d"]); poids = {(q[0], q[1]): os.path.getsize(q[2]) // 1024 + 1 for q in L}; NOMS = {(g, i): x for g, (o, l) in LISTES.items() for i, x in zip(o, l)}
    r = struct.pack(">5I", n["d"], n["o"], n["f"], n["e"], len(A)) + b"".join(struct.pack(">32sHhI16s", a.encode("ascii", "replace")[:31], round(b * 10), d, round(t), f.encode()) for a, b, d, t, f in A)
    for g, mot in ("d", "Motion"), ("o", "Item"), ("f", "Stage"), ("e", "Effect"):
        for i in range(n[g]): r += (NOMS.get((g, i)) or f"{mot} {i + 1}").encode("ascii", "replace")[:23].ljust(24, b"\0")
    for i in range(100): r += TITRES.get(i, "").encode("ascii")[:27].ljust(28, b"\0")
    sons = noms_edition.couper(noms_edition.B); r += b"ORDR" + struct.pack(">5I", *(len(LISTES[g][0]) for g in "dofe"), len(sons)); C = {(g, i): c for g, (o, _) in LISTES.items() for i, c in zip(o, noms_edition.COUTS[g])}
    for g in "dofe": r += b"".join(struct.pack(">H", C.get((g, i), poids.get((g, i), 0))) for i in range(n[g]))
    for g in "dofe": r += bytes(LISTES[g][0])
    r += bytes(noms_edition.O_B)
    for x in sons: r += x.encode("ascii").ljust(24, b"\0")
    m = {}; LUS = {0: 1271, 1000: 1292, 2000: 1252, 3000: 1290, 4000: 1243, 5001: 1278, 6002: 1266, 7001: 1241, 8000: 1232}; poids_de = lambda f: sum(os.path.getsize(f[:-5] + x + ".igb") for x in "bh" if os.path.exists(f[:-5] + x + ".igb")) / 1024      # what a second character takes: read on the screen of extend for one module of each; it is the size of its files and as much again for each character
    F = {int(os.path.basename(f)[4:6]) * 1000 + int(os.path.basename(f)[7:10]): f for d in (D, X) for f in glob.glob(d + "skin[0-9][0-9]_[0-9][0-9][0-9]b.igb")}; plus = {k // 1000: LUS[k] - poids_de(F[k]) for k in LUS}
    for k, f in F.items(): m[k] = round(poids_de(f) + plus.get(k // 1000, 366))
    r += bytes(-len(r) % 4) + struct.pack(">I", len(m)) + b"".join(struct.pack(">2H", k, m[k]) for k in sorted(m))
    open(S + "/edition.bin", "wb").write(r + bytes(-len(r) % 32)); return A
def joues(S):                               # e_joues.dat: the red cheeks, in the frame of the bone head_ref: how many corners, colour, then the corners of the triangles
    import igb, modele2; l = next(l for l in modele2.aplatir(igb.ouvrir(next(d + "EDB_00_00E.igb" for d in (X, D) if os.path.exists(d + "EDB_00_00E.igb"))), lambda os=None, bm=None: 0) if l.triangles)
    r = struct.pack(">I4B", len(l.triangles), *l.couleurs[0]) + b"".join(struct.pack(">3f", *l.positions[i]) for i in l.triangles); open(S + "/e_joues.dat", "wb").write(r + bytes(-len(r) % 32))
def images(S):                              # the four picture sheets of the editor of extend, and a page
    joues(S)
    import habillage; from PIL import Image
    for i in range(1, 5):
        im = Image.open(f"{X}edit_base_{i:02d}.png").convert("RGBA")
        if i == 2: im.paste(Image.open(X + "menu_help_02.png").convert("RGBA").crop((32, 110, 512, 128)), (0, 236))      # its help bar, silver: at the free bottom of this sheet (editeur.c: barre_y)
        habillage.tex(im, f"{S}/ed{i}.tex", 0)
    import noms_edition, titres; im = Image.new("RGBA", (224, 14 * len(noms_edition.M_JEU)), (255, 255, 255, 0))                       # ed6: the names of its musics, one in each line of 14 dots, in the letters of the game (editeur.c: ligne_air)
    for i, t in enumerate(noms_edition.M_JEU): im.paste(titres.ligne(t), (0, 14 * i))
    habillage.tex(im, S + "/ed6.tex", 2)
    habillage.tex(Image.open(X + "pv_start_edit.png").convert("RGBA").crop((0, 0, 480, 272)), S + "/ed5.tex", 0)       # behind the title, before a creation is played
def son(entree, sortie, volume):            # any audio file -> the ADX blocks of the game; -> its length in ms
    import array, subprocess, musique
    x = array.array("h", subprocess.run(["ffmpeg", "-v", "error", "-i", entree, "-af", f"volume={volume}dB,alimiter=limit=0.95:level=0", "-ac", "2", "-ar", "44100", "-f", "s16le", "-"], capture_output=True, check=True).stdout)
    c1, c2 = 7334, -3283; n = len(x) // 64; r = bytearray(); h = [[0, 0], [0, 0]]
    v = [bloc(x[c::2], n, c1, c2) for c in (0, 1)]
    for i in range(n): r += v[0][18 * i:18 * i + 18] + v[1][18 * i:18 * i + 18]
    open(sortie, "wb").write(r); return n * 32 / 44.1
def bloc(x, n, c1, c2):                     # one side; the decoder is the one of wii/jeu/musique.c
    r = bytearray(); a = z = 0
    for i in range(n):
        s = x[32 * i:32 * i + 32]; p, q, m = a, z, 0
        for v in s: e = abs(v - ((c1 * p + c2 * q) >> 12)); m = e if e > m else m; q, p = p, v
        k = max(1, -(-m // 7)); 
        while True:
            p, q, o, trop = a, z, [], 0
            for v in s:
                y = (c1 * p + c2 * q) >> 12; d = v - y; e = (2 * d + k) // (2 * k); f = -8 if e < -8 else 7 if e > 7 else e; trop |= abs(e - f) > 1; o.append(f & 15); w = f * k + y; w = 32767 if w > 32767 else -32768 if w < -32768 else w; q, p = p, w
            if not trop or k > 4000: break
            k = k * 5 // 4 + 1
        a, z = p, q; r += struct.pack(">H", k - 1) + bytes(o[j] << 4 | o[j + 1] for j in range(0, 32, 2))
    return r
if __name__ == "__main__":
    S = sys.argv[1]; os.makedirs(S, exist_ok=True); L = liste(); nc, nt = squelette()
    with cf.ProcessPoolExecutor(10) as x: R = list(x.map(un, [(*q, S, nc, nt) for q in sorted(L, key=lambda q: -os.path.getsize(q[2]))]))
    images(S); fin(S, nc, nt); print("musiques", catalogue(S, L)[-2:]); import carte; carte.tout(); R.sort(); open("wii/obj/edition.txt", "w", encoding="utf8").write("\n".join(" ".join(map(str, q)) for q in R))
    for g in "dfeomb": z = [q[3] for q in R if q[0] == g]; print(g, len(z), sum(z) >> 10, "Ko", "max", max(z) >> 10)
    print("alertes", [q for q in R if any(isinstance(v, str) for v in q[4])][:10]); print("avec accessoires", [q[2] for q in R if q[0] == "f" and q[4][2]])
