# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""DIVA Room of Extend -> files for the Wii: furniture, objects, motions, scripts of the activities.
python -X utf8 wii/outils/chambre.py <Diva2ExData> <Diva2ExScript> <sortie>
sNN_K.dcw furniture K of style NN; o_NNN.dcw objects; a_NN.dcw things held in a hand; bulles.dcw; mSS_NN.dan motions; chambre.bin: the rest"""
import concurrent.futures as cf, glob, os, re, struct, sys, zlib
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "outils")]
import danses, decor, igb
MEUBLES = ("rom01", "bed01", "tab01", "chr01", "chr02", "shf01", "shf02")
ENSEMBLES = ["bed", "desk"] + [f"stand0{i}" for i in range(6)] + ["sit", "Ex_bed"] + [f"Ex_stand{i:02d}" for i in range(15)] + ["Ex_chair00", "Ex_chair01", "Ex_floor", "Ex_present"]
NOMS_STYLES = {"01": "Miku", "02": "Rin", "03": "Len", "04": "Luka", "05": "KAITO", "06": "MEIKO", "07": "Neru", "08": "Haku", "09": "Sakine", "14": "Imperial court", "15": "Candy house", "17": "Seaside house", "19": "Mini studio", "20": "Japanese castle", "21": "School house", "22": "Cherry blossom", "25": "Miku memorial", "26": "MEIKO memorial", "27": "Rin & Len memorial", "28": "Luka memorial", "29": "KAITO ice memorial", "30": "Spaceship", "31": "Secret lab", "32": "Tea party", "33": "393 Quest", "34": "Snow festival", "35": "Viking", "36": "Pinky cute"}
# and for the objects, in the order of their files
OBJETS = """Japanese tea set|Lantern|Candle stand|Table lamp|Heart cushion|Pig mosquito coil|Tube television|Leek body pillow|Microscope|Black telephone
Chalkboard|Aquarium|Globe|Jewelry box|Carved bear|Octopus pot|Birdcage|Electronic board|Blue diamond|Lab equipment
SLR camera|Speaker on a stand|Guitar amplifier|Gramophone|Synthesizer|Ornamental drum|Turntable|Electric guitar|House plant|Small house plant
Cactus|House of cards|Block robot|Block flower|Squeaky hammer|Paper fan|Fortune box|Wrapped chocolates|Wrapped candy|Tulip planter
Cherry bonsai|Mini carp streamers|Rose planter|Watermelon ornament|Sunflower planter|Maple bonsai|Ghost coffin|Ghost tree|Pumpkin light|Red boot
Mini Christmas tree|Christmas tree|Dodgeball|Balance ball|Beach ball|Nendoroid Miku|Nendoroid Rin|Nendoroid Len|Nendoroid Luka|Nendoroid KAITO
Nendoroid MEIKO|Nendoroid Neru|Nendoroid Haku|Tapestry|Route 39 classic board|Pirate flag|Hanging scroll (weak)|Calligraphy (song)|Pendulum clock|World map
Starry sky tapestry|Sweets wall ornament|Ethnic mask|Hockey mask|Wall speaker|Wall katana|Leek ornament|Basketball hoop|Ten-gallon hat|Opera curtain
Stuffed deer (head)|Wall candles|Record disc|Gold disc|Panel (spring)|Panel (summer)|Panel (autumn)|Panel (winter)|Hibiscus ornament|Magic mirror
Cuckoo clock|Wall lamp|Wall monitor|Eagle feather ornament|Bat ornament|Wreath|Santa ornament|Flower basket|Memory chip|Block television
Nendoroid Sakine|Hatsune Miku POP|Illustration poster 1|Illustration poster 2|Illustration poster 3|Illustration poster 4|Illustration poster 5|Illustration poster 6|Illustration poster 7|Illustration poster 8
Illustration poster 9|Illustration poster 10|Illustration poster 11|Illustration poster 12|Miku birthday cake|MEIKO birthday cake|Rin & Len RR cake|Luka birthday cake|KAITO birthday cake|Rocket launch pad
Shiteyanyo statue|Tako Luka plush|Pirori Miku figure|Pirorin figure|Hatsune Miku POP 2nd|Miku cushion|Circuit road|Tuna (Mr. Oma)|Papercraft Snow Miku|DIVA train
Teddy bear (brown)|Teddy bear (white)|Teddy bear (blue)|Teddy bear (sakura)|Cat box (calico)|Cat box (black)|Cat box (white)|Cat box (spotted)|Gardening kit|Pop-up book
Shuriken|Miku flower basket|i CUP drink|Rin & Len Xmas vignette|Luka & Tako Luka|KAITO in an ice cup|Space probe|Nendoroid Snow Miku|Shiteyanyo mascot|Nendoroid Hachune
Miku-dama & Luka-dama|Rin-dama & Len-dama|Kaito-dama & Meiko-dama|Tea set|Snow globe|Miku birthday poster|MEIKO fan club happi|Rin and Len poster|Luka poster|KAITO poster
Interior sticker A|Interior sticker B|Friend pin-up|CD rack|Result sign|Paper lantern (Miku)|Paper lantern (Rin, Len)|Paper lantern (Luka)|Paper lantern (KAITO)|Paper lantern (MEIKO)
Paper lantern (Haku)|Paper lantern (Neru)|Paper lantern (Sakine)|Hanging scroll (work)|Hanging scroll (angel)|Hanging scroll (tuning)|DIVA x Taiko no Tatsujin 1|DIVA x Taiko no Tatsujin 2""".replace("\n", "|").split("|")
# the sounds, numbered as the scripts do: the voices of each character (4, then the ones added by extend), then the effects
VOIX = [(c, v, "") for c, v in enumerate("miku rin len luka kait mei nel haku saki".split())]
SONS = [(c, k, f"voca_{v}{k + 1:02d}") for c, v, _ in VOIX for k in range(4)] + [(c, 4 + k, f"voca_ex_{v}{k + 1:02d}") for c, v, _ in VOIX for k in range((12, 12, 12, 13, 11, 11, 11, 11, 11)[c])] + [(-1, k, f"se_vo_{k:02d}") for k in range(1, 18)]
# where an object can stand: x, z, the furniture that carries it (-1 the ground, -2 a wall, then y and the angle)
PLACES = [(1.3, -1.7, 2, 0, 0), (-12.2, -11.6, 5, 0, 0), (-9.2, -11.6, 5, 0, 0), (-1.6, 10, 6, 0, 180), (2.2, 10, 6, 0, 180), (6, 10, 6, 0, 180), (13, -10, -1, 0, -45), (3, -13.3, -2, 7, 0), (9, -13.3, -2, 7, 0)]
# our own names for the activities
NOMS = dict(x.split("=") for x in """mr_01=Sing with a score|mr_02=Shy dance|mr_03=Air guitar|mr_04=Rehearsal|mr_05=Nap|mr_06=Deep sleep|mr_07=Daydream|mr_08=A bottle of milk|mr_09=Phone call in bed|mr_10=Learn a song in bed|mr_11=Write a song|mr_12=Look at a doll|mr_13=Stand microphone|mr_14=Text messages|mr_15=Sulk|mr_16=Dance
Ex_mr_gen_00=Stretching|Ex_mr_gen_01=More stretching|Ex_mr_gen_02=Mirror|Ex_mr_gen_03=Check the desk|Ex_mr_gen_04=Look around|Ex_mr_gen_05=Ate too much|Ex_mr_gen_06=Hungry|Ex_mr_gen_07=Lie on the bed|Ex_mr_gen_08=Looking for ideas|Ex_mr_gen_09=Win a video game|Ex_mr_gen_10=Lose a video game|Ex_mr_gen_11=Calligraphy|Ex_mr_gen_12=Rest on the bed
Ex_mr_fem_00=Which pose?|Ex_mr_fem_01=Phone call|Ex_mr_fem_02=Another call|Ex_mr_fem_03=Fashion walk|Ex_mr_mal_00=Which pose?|Ex_mr_mal_01=Phone call|Ex_mr_mal_02=Another call|Ex_mr_mal_03=Fashion walk
Ex_mr_kit_00=KAITO dances|Ex_mr_kit_01=Ice cream, my love|Ex_mr_len_00=Victory pose|Ex_mr_len_01=Look cool|Ex_mr_luka_00=Microphone check|Ex_mr_luka_01=Tuna|Ex_mr_mik_00=Good news online|Ex_mr_mik_01=Bad news online|Ex_mr_rin_00=Learn to wink|Ex_mr_sak_00=Cute pose
sp_ge_01=Photo session|sp_ge_02=Clap along|sp_ge_03=Lost something|sp_ge_04=Lost and found|sp_ge_05=Exercise|sp_haku_01=A rough evening|sp_kaito_01=Who ate it?|sp_kaito_02=Last ice cream|sp_kaito_03=Back to back|sp_kaito_04=Pose for the camera|sp_kaito_05=Air guitar class|sp_kaito_06=Air baseball|sp_kaito_07=Air baseball 2|sp_kaito_08=Clean the room
sp_luka_01=Dance class|sp_luka_03=A drink|sp_luka_04=Exercise club|sp_luka_05=A sad song|sp_luka_06=Song for two|sp_meiko_01=Yoga|sp_meiko_02=Cleaning duty|sp_meiko_03=Guitar evening|sp_meiko_04=A drink
sp_miku_01=Leek dance|sp_miku_02=Someone cleans|sp_miku_03=Look that way!|sp_miku_04=Look that way!|sp_miku_05=Look that way!|sp_miku_06=Look that way!|sp_miku_07=Look that way!|sp_miku_08=Look that way!|sp_miku_09=Look that way!|sp_miku_10=Look that way!|sp_miku_11=Small concert|sp_miku_12=Face to face|sp_miku_13=Yoga|sp_miku_14=Tea time|sp_miku_15=Tea time|sp_miku_16=Leek dance|sp_miku_17=Dance together|sp_miku_18=Air baseball|sp_miku_19=Air guitar duel|sp_miku_20=Air guitar duel|sp_miku_21=Air guitar duel|sp_miku_22=Air guitar duel|sp_miku_23=Daydream
sp_neru_01=A present|sp_ren_01=Singing lesson|sp_ren_02=Nap|sp_ren_03=Band practice|sp_ren_04=Strike a pose|sp_ren_05=Too noisy!|sp_ren_06=Lesson|sp_ren_07=Photo session|sp_ren_08=Air guitar duel|sp_ren_09=Air guitar duel|sp_rin_01=Singing lesson|sp_rin_02=Yoga|sp_rin_03=Nap|sp_rin_04=Queen for a day|sp_rin_05=Someone cleans|sp_rin_06=Small concert|sp_rin_07=Queen for a day|sp_rin_08=Too noisy!|sp_rin_09=Air guitar duel|sp_rin_10=Air guitar duel|sp_sakine_01=Guitar evening
Ex_sp_gen_00=Pose... perfect!|Ex_sp_gen_01=Pose... no good?|Ex_sp_gen_02=Not that pose!|Ex_sp_gen_06=A happy chat|Ex_sp_gen_07=Cheer up|Ex_sp_gen_08=Quarrel|Ex_sp_gen_09=A good duet|Ex_sp_gen_10=A bad duet|Ex_sp_gen_11=Phone show|Ex_sp_gen_12=Phone show 2|Ex_sp_gen_13=Phone show 3|Ex_sp_gen_14=Glow sticks|Ex_sp_gen_15=Glow sticks 2|Ex_sp_gen_16=Glow sticks 3|Ex_sp_gen_17=Party game|Ex_sp_gen_18=Party game 2|Ex_sp_gen_19=Party game 3|Ex_sp_gen_20=Model|Ex_sp_gen_21=Model 2|Ex_sp_gen_23=Text each other|Ex_sp_gen_24=A cold wind|Ex_sp_gen_25=Signals
Ex_sp_kit_00=Colour melody|Ex_sp_len_00=Photo shoot|Ex_sp_rin_00=In step|Ex_sp_rin_01=Out of step|Ex_sp_rin_02=Photo shoot""".replace("\n", "|").split("|"))
HOTES = {"mik": 0, "miku": 0, "rin": 1, "len": 2, "ren": 2, "luka": 3, "kit": 4, "kaito": 4, "meiko": 5, "neru": 6, "haku": 7, "sak": 8, "sakine": 8}
CADEAU = ENSEMBLES.index("Ex_present")
def invite(n): return -1 if n < 0 else sum(n >= x for x in (80, 97, 110, 127, 140, 154, 158, 162))
# orders written for the Wii: date, code, five words
O_MOUV, O_PLACE, O_ANGLE, O_VOIR, O_ALLER, O_TOURNER, O_VISAGE, O_OEIL, O_CIBLE, O_LOIN, O_VERS, O_ORBITE, O_ZOOM, O_BORNE, O_CHAISE, O_CHAISE_A, O_OBJET, O_MAIN, O_POSE, O_POSE_P, O_POSE_A, O_BULLE, O_BULLE_P, O_BULLE_F, O_NOIR, O_LIBRE, O_MODE, O_ANGLES, O_SON, O_HAUT = range(1, 31)

def lire_script(f, mouvement):
    d = open(f, "rb").read(); o = 0; t = 0.; L = []; ens = {}; qui = [-1, None]
    def o_(c, *a): L.append((t, c, [struct.pack(">f", x) if isinstance(x, float) else struct.pack(">i", x) for x in a]))
    while o + 2 <= len(d):
        n, = struct.unpack_from("<H", d, o)
        if not n: break
        c, a = d[o + 2], d[o + 3:o + 2 + n]; o += 2 + n
        F = lambda i, k=1: struct.unpack_from(f"<{k}f", a, i)
        if c == 2:
            ens[a[0], 0] = struct.unpack_from("<i", a, 5)[0]
            if a[0]: n = struct.unpack_from("<i", a, 1)[0]; qui[1] = -2 if n < 0 else invite(n)
        elif c == 3 and a[1]: ens[a[0], a[1]] = struct.unpack_from("<i", a, 2)[0]
        elif c == 0x15: t += F(0)[0]
        elif c == 7: k, = struct.unpack_from("<i", a, 2); o_(O_MOUV, a[0], mouvement(ens[a[0], a[1]], k), *F(6))
        elif c == 5: o_(O_PLACE, a[0], *F(1, 3))
        elif c == 6: o_(O_ANGLE, a[0], F(5)[0])
        elif c == 8: o_(O_VOIR, a[0], a[1])
        elif c == 0x1f: o_(O_ALLER, a[0], *F(1, 4))
        elif c == 0x20: o_(O_TOURNER, a[0], F(1)[0], F(9)[0])
        elif c == 9: o_(O_VISAGE, 22, a[0], a[1], 0, 0)
        elif c == 0xa: o_(O_VISAGE, 19, a[0], 0, a[1], round(F(2)[0] * 1000))
        elif c in (0xb, 0xc): o_(O_VISAGE, 20, a[0], c - 0xb, a[1], 0)
        elif c == 0xd: o_(O_VISAGE, 21, a[0], a[1], *(round(x * 1000) for x in F(2, 2)))
        elif c == 0xe: o_(O_VISAGE, 18, a[0], a[1], round(F(2)[0] * 1000), 0)
        elif c == 0xf: o_(O_OEIL, *F(0, 3))
        elif c == 0x10: o_(O_CIBLE, *F(0, 3))
        elif c == 0x12: o_(O_LOIN, *F(0))
        elif c == 0x17: o_(O_VERS, *F(0, 4))
        elif c in (0x18, 0x19): o_(O_ORBITE, c - 0x18, *F(0, 3))
        elif c == 0x1d: o_(O_ZOOM, *F(0, 2))
        elif 0x23 <= c <= 0x26: o_(O_BORNE, c - 0x23, a[0], *F(1, 2))
        elif c == 0x2c: o_(O_CHAISE, a[0], *F(1, 3))
        elif c == 0x34: o_(O_CHAISE_A, a[0], F(5)[0])
        elif c == 0x2d: o_(O_OBJET, a[0], struct.unpack_from("<i", a, 1)[0])
        elif c in (0x31, 0x32): o_(O_MAIN, a[0], a[1], c - 0x31)
        elif c == 0x2e: o_(O_POSE, a[0], a[1])
        elif c == 0x2f: o_(O_POSE_P, a[0], *F(1, 3))
        elif c == 0x30: o_(O_POSE_A, a[0], *F(1, 3))
        elif c == 0x29: o_(O_BULLE, a[0], a[1], a[2])
        elif c == 0x28: o_(O_BULLE_P, a[0], a[1], *F(3, 3))
        elif c == 0x2b and t: o_(O_HAUT, a[0], *F(1, 3))                 # where the top of this bubble points, beside the head of somebody who lies down. The game does not hear it at the very start of a scene ("Rest on the bed": its first bubble stands upright, the second one lies)
        elif c == 0x2a: o_(O_BULLE_F, a[0])
        elif c in (0x13, 0x14): o_(O_NOIR, c - 0x13, struct.unpack_from("<I", a, 0)[0] >> 1, F(4)[0])
        elif c == 0x1b: o_(O_LIBRE, a[0])
        elif c == 0x38: o_(O_SON, *SONS[a[0]][:2])                       # this voice or this effect
        elif c == 0x3c: o_(O_SON, 10 + a[0], a[1] if a[1] < 4 else a[1] - 32)      # the voice of who plays this part
        elif c == 0x1c: o_(O_MODE, a[0])
        elif c == 0x11: o_(O_ANGLES, *F(0, 3))
    return qui[1], t, L

def conditions(f, noms):
    """event_condition_table.bin: the scenes with a guest, in the order of the page of Play Record; for each its activity, who lives there, who comes (255: anybody), and what both must feel: their moods (0 BAD, 1 GOOD, 2 HAPPY), or (nombres = 1) the number behind each one, from and to"""
    d = open(f, "rb").read(); o = 0; R = {}; S = [k for k, n in enumerate(noms) if "sp_" in n]; S.sort(key=lambda k: (noms[k].startswith("Ex_"), noms[k].startswith("Ex_sp_len"), noms[k]))   # numbered as the scripts, but for the one of Len, the last
    while o + 2 <= len(d):
        n, = struct.unpack_from("<H", d, o)
        if not n: break
        c, a = d[o + 2], d[o + 3:o + 2 + n]; o += 2 + n
        if c == 0x35: R[a[0]] = (S[a[0]], a[1], a[3], 0, a[2], 0, a[4], 0)
        elif c == 0x36: R[a[0]] = (S[a[0]], a[1], a[4], 1, a[2], a[3], a[5], a[6])
    assert sorted(R) == list(range(len(S))), "event_condition_table.bin"; return [R[k] for k in sorted(R)]
def triangles(s):                                       # of a piece of furniture at rest, in the room
    R = []; M = []
    for pa, m, q, pan in s.noeuds:
        if pa >= 0: p = M[pa]; m = [sum(m[4 * i + k] * p[4 * k + j] for k in range(4)) for i in range(4) for j in range(4)]
        M.append(list(m))
    for p in s.pieces:
        d, i, m = p[3], 0, M[p[1]] if p[1] >= 0 else None
        while d and i + 3 <= len(d):
            if not d[i]: i += 1; continue                    # the zeros between two packets
            g, n = d[i] & 0xf8, struct.unpack_from(">H", d, i + 1)[0]; i += 3; v = []
            for k in range(n):
                x = struct.unpack_from(">3f", d, i); i += 24
                v.append(x if m is None else tuple(sum(x[a] * m[4 * a + j] for a in range(3)) + m[12 + j] for j in range(3)))
            R += [v[k:k + 3] for k in range(0, n - 2, 3)] if g == 0x90 else [v[k:k + 3] for k in range(n - 2)] if g == 0x98 else []
    return R
def dessus(T, x, z, bas=0., haut=6.):                      # the highest point under a small square around x, z
    y = bas
    for px, pz in ((x, z), (x - .5, z), (x + .5, z), (x, z - .5), (x, z + .5)):
        for a, b, c in T:
            e = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2])
            if abs(e) < 1e-6: continue
            u = ((px - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (pz - a[2])) / e; v = ((b[0] - a[0]) * (pz - a[2]) - (px - a[0]) * (b[2] - a[2])) / e
            if u >= 0 and v >= 0 and u + v <= 1: h = a[1] + u * (b[1] - a[1]) + v * (c[1] - a[1]); y = max(y, h) if h <= haut else y
    return y
def un(q):
    genre, f, sortie, x = q
    if genre == "m": return ensemble(f, sortie, x)
    s = decor.Scene(f, effets=genre == "b"); n = s.ecrire(sortie); r = None
    if genre == "s": T = triangles(s); r = [dessus(T, *PLACES[i][:2]) for i in x]
    if genre == "o": P = [p for t in triangles(s) for p in t]; r = [f(p[i] for p in P) for i in range(3) for f in (min, max)] if P else None
    if genre == "o" and r and r[1] - r[0] > 7:                            # pieces lost far away (a clock, a cake): the real size is where the points are
        for i in range(3): v = sorted(p[i] for p in P); r[2 * i:2 * i + 2] = v[len(v) // 10], v[-len(v) // 10]
    return genre, sortie, n, r
def ensemble(k, sortie, voulus):
    D, S, nc, nt = sortie; n = ENSEMBLES[k]; b = f"{D}/{n}_body.igb"; corps = danses.ouvrir(b); g = igb.Igb(open(b, "rb").read()); L = [a[2] for a in g.liste(g.objets("igAnimationList")[0])][1:]
    T = [danses.ouvrir(f) for f in sorted(glob.glob(f"{D}/{n}_head*.igb"))]; r = 0
    for i in voulus:
        nom = L[i]; d = corps[nom]; te = {o: h[nom] for o in nt for h in reversed(T) if nom in h and o in h[nom].p}
        bc, bt = danses.images([(0, d.n, danses.tous(d, nc))], nc, nc[1]), danses.images([(0, d.n, te)], nt, None)
        e = struct.pack(">2I", len(nc), len(nt)) + struct.pack(">14I", 0, d.n, *(d.n, 0) * 6) + b"".join(struct.pack(">I", zlib.crc32(o.encode())) for o in nc + nt)
        open(f"{S}/m{k:02d}_{i:02d}.dan", "wb").write(e + bc + bt); r += len(e + bc + bt)
    A = {a[2]: a for a in g.objets("igAnimation")}; S = lambda a: [s for s in (g.ref(p[3]) for p in g.liste(g.ref(a[5])) if p[3] >= 0) if s.classe == "igEnbayaTransformSource"]
    return "m", n, r, [max((g.ref(s[3])[5] for s in S(A[i])), default=0) for i in L]                # how each motion ends, the files say it: 0 it starts over, 1 it stays on its last pose
def convertir(D, C, S, executeur, suivi=lambda: None, nommer=None):
    """D: Diva2ExData, C: Diva2ExScript, S: where to write; suivi: called after each file; nommer: like executeur.submit, with a name first"""
    os.makedirs(S, exist_ok=True); styles = sorted({re.match(r"voc_t(\d\d(?:_[a-z]{3})?)_rom01M", os.path.basename(f))[1] for f in glob.glob(f"{D}/voc_t*_rom01M.igb")}); mouv = {}
    def mouvement(e, k): return mouv.setdefault((e, k), len(mouv))
    A = []
    for c, k, n in SONS:
        with open(f"{D}/{n}.adx", "rb") as f, open(f"{S}/n{c:02d}_{k:02d}.adx" if c >= 0 else f"{S}/ne_{k:02d}.adx", "wb") as g: g.write(f.read())
    for nom in sorted(NOMS, key=lambda n: (("_sp_" in "_" + n), n.startswith("Ex_"), n)):
        f = f"{C}/{nom}.bin"
        if not os.path.exists(f): continue
        qui, duree, L = lire_script(f, mouvement); g = nom.split("_")[-2]; h = 1 << HOTES[g] if g in HOTES else 0x1FF if g not in ("fem", "mal") else 0b111101011 if g == "fem" else 0b10100
        if re.fullmatch(r"mr_(0[89]|1[0-6])", nom): h = 1 << int(nom[3:]) - 8                         # nine scenes of 2nd are each the one of a single character, in their order
        A.append((nom, h, -1 if qui is None else qui, duree, L))
    E = conditions(f"{C}/event_condition_table.bin", [a[0] for a in A])
    for k, h, q, *_ in E: assert A[k][1] == (0x1FF if h == 255 else 1 << h), A[k][0]; A[k] = A[k][:2] + (-2 if q == 255 else q,) + A[k][3:]   # who comes: the scripts of extend do not say it
    nc = danses.noms(f"{D}/skin00_000b.igb"); nt = sorted({p for f in glob.glob(f"{D}/song68_anim_head*.igb") for d in danses.ouvrir(f).values() for p in d.p}); par = {}
    for e, k in mouv: par.setdefault(e, []).append(k)
    objets = [f for f in sorted(glob.glob(f"{D}/voc_*I.igb") + glob.glob(f"{D}/voc_i*.igb")) if not re.search("grid|marker", f)]
    J = [("m", e, (D, S, nc, nt), sorted(k)) for e, k in par.items()] + [("b", f"{D}/effect_event.igb", f"{S}/bulles.dcw", None)]
    J += [("s", f"{D}/voc_t{s}_{m}M.igb", f"{S}/s{i:02d}_{k}.dcw", [p for p, q in enumerate(PLACES) if q[2] == k]) for i, s in enumerate(styles) for k, m in enumerate(MEUBLES)]
    J += [("o", f, f"{S}/o_{i:03d}.dcw", None) for i, f in enumerate(objets)]
    J += [("a", f"{D}/VCI_{k // 20:02d}_{k % 20:02d}I.igb", f"{S}/a_{k:02d}.dcw", None) for k in range(38)]
    J += [("a", f"{D}/voc_t00_{n}.igb", f"{S}/gr_{i}.dcw", None) for i, n in enumerate(("grid_floor", "grid_shelf", "grid_wall", "marker_yellow", "marker_green"))]   # what shows where an object goes
    J.append(("m", CADEAU, (D, S, nc, nt), range(1, 19)))                                       # a present: the joy of each character (1 to 9), then how each one waits for it
    R = {}
    genres = {"m": "motions", "b": "bubbles", "s": "furniture", "o": "object", "a": "accessory"}
    F = [nommer(f"room: {genres[j[0]]} {ENSEMBLES[j[1]] if j[0] == 'm' else os.path.basename(j[1])[:-4]}", un, j) if nommer else executeur.submit(un, j) for j in J]
    for f in cf.as_completed(F): r = f.result(); R[r[1]] = r; suivi()
    # chambre.bin: header, styles (name, height of each place), places, objects (size), motions, activities, orders, conditions of the scenes with a guest
    H = b"".join(struct.pack(f">16s{len(PLACES)}f", NOMS_STYLES.get(s[:2], f"Style {i + 1}").encode()[:15], *(R[f"{S}/s{i:02d}_{q[2]}.dcw"][3][[p for p, z in enumerate(PLACES) if z[2] == q[2]].index(j)] if q[2] >= 0 else float(q[3]) for j, q in enumerate(PLACES))) for i, s in enumerate(styles))
    P = b"".join(struct.pack(">2fif", x, z, k, a) for x, z, k, y, a in PLACES); O = b"".join(struct.pack(">6f24s", *(R[f"{S}/o_{i:03d}.dcw"][3] or [0] * 6), OBJETS[i].encode()[:23]) for i in range(len(objets)))
    M = b"".join(struct.pack(">2H", *k) for k in mouv); a = e = b""; n = 0; m = list(mouv)
    for *_, L in A:
        for t, c, v in L:
            if c == O_MOUV: x, k = m[struct.unpack(">i", v[1])[0]]; v.append(struct.pack(">i", R[ENSEMBLES[x]][3][k]))
    for nom, h, q, du, L in A: a += struct.pack(">32s2i f2I", NOMS[nom].encode()[:31], h, q, du, n, len(L)); n += len(L); e += b"".join(struct.pack(">fi", t, c) + b"".join(v) + bytes(4 * (5 - len(v))) for t, c, v in L)
    tete = struct.pack(">4s7I", b"CHA2", len(styles), len(PLACES), len(objets), len(mouv), len(A), n, len(E)); open(f"{S}/chambre.bin", "wb").write(tete + H + P + O + M + a + e + b"".join(map(bytes, E)))
    return R, A, mouv
if __name__ == "__main__":
    with cf.ProcessPoolExecutor(12) as x: R, A, m = convertir(*sys.argv[1:4], x)
    print(len(R), "fichiers,", len(A), "activites,", len(m), "mouvements,", {g: sum(r[2] for r in R.values() if r[0] == g) >> 20 for g in "msoab"}, "Mo")
    for g in ("s",): print({k[-9:-4]: [round(y, 1) for y in r[3]] for k, r in R.items() if r[0] == g and r[3]})
    print([(k[-7:-4], [round(y, 1) for y in r[3]]) for k, r in R.items() if r[0] == "o" and r[3]])
