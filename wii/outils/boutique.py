# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The shop as in extend, and the help items of 2nd: boutique.bin (what is sold, at what price, after which songs), and the stars of the songs.
Prices, conditions and stars: noted by players (atwiki mikudiva pages 339, 349, 350, 366, 372, 248; hiro-p; Project DIVA Wiki), not read from the program of the game;
then read line after line in the shop of the real game, songs cleared on NORMAL: names, prices and conditions of 311 things out of 368."""
import collections, glob, struct
C = dict(nk=94, so=84, pa=86, sp=78, sd=91, na=83, st=72, tl=74, ut=80, ro=53, el=73, ye=39, se=87, mi=70, an=71, pz=85, bo=88, rr=96, jb=65, me=75, ba=93, cm=40, lu=79, sg=68, ki=69, ir=76, he=82, mu=89, sh=67, pd=92, ur=81, ko=37, ge=41, cs=77, rg=90, sk=95)
# stars: easy, normal, hard, extreme (10 = the red 9)
ETOILES = {37: "2468", 39: "2357", 40: "2468", 41: "257A", 53: "2468", 65: "2468", 67: "2579", 68: "2358", 69: "3578", 70: "2458", 71: "1346", 72: "2357", 73: "1358", 74: "1367", 75: "2457", 76: "3568", 77: "2579", 78: "1357",
    79: "3567", 80: "2456", 81: "1469", 82: "2357", 83: "2467", 84: "2458", 85: "1457", 86: "1457", 87: "2457", 88: "2568", 89: "3568", 90: "2578", 91: "1346", 92: "2469", 93: "2458", 94: "1357", 95: "1457", 96: "3457",
    1: "1357", 4: "2457", 6: "2456", 9: "1356", 11: "2568", 13: "2347", 16: "1356", 17: "1346", 18: "2357", 19: "2357", 20: "2457", 21: "1356", 22: "1357", 23: "2357", 24: "2367", 27: "2456", 36: "1468", 38: "2467", 42: "2367", 43: "2468",
    44: "1357", 45: "2468", 46: "1357", 47: "1357", 48: "2468", 49: "1358", 50: "1357", 51: "2468", 52: "1357", 54: "1357", 55: "1468", 56: "1468", 57: "1468", 58: "1357", 59: "2458", 60: "1357", 61: "2468", 62: "2357", 63: "1357", 64: "2457"}
E, N, H = 0, 1, 2; PUZZLE, MELODY, ROLLING = "sk pz sp ut", "mu me he", "nk rg ur sd"       # "some songs": the groups found by the players
# the shop of the game says « certain songs » for these 15 too, and for each group: it never tells which ones
CACHEES = {(3, 5), (3, 4), (3, 6), (3, 3), (4, 3), (4, 2), (4, 4), (5, 3), (5, 4), (5, 5), (5, 9), (6, 62), (7, 64), (8, 7), (8, 18)}
# costume, name, price, level, songs ("*" = all of extend, "x" = a PERFECT on any extreme, or 100 plays with Miku, "=" = the gift for the data carried over from 2nd)
MODULES = {0: """67 Append|20000|2|ye;81 Sonic Style|20000|1|nk;79 Orbit|20000|1|sp;72 White Eve|20000|1|sd;74 Racing Miku 2010|20000|1|tl;75 Racing Miku 2011|20000|3|x;82 Tyrol|20000|1|ut;80 Patchwork|20000|1|pz;76 Fei-Yen Style|20000|1|me;85 Type 2020|20000|2|cm
73 Hello World.|20000|1|he;78 Demons and the Dead|20000|1|mu;83 Conflicted|20000|1|ur;77 Rolling Girl|20000|1|rg;84 Shiny|20000|1|sk;68 Haruka Style|20000|1|el;69 Miku Christmas|20000|1|ki;70 Snow Miku 2010|20000|1|*;71 Snow Miku 2011|20000|2|*
48 Vintage Dress|15000|1|P;59 Miku Butterfly|15000|1|M;52 Spiritual|15000|1|P;55 Out and About|15000|1|R;46 Little Red|15000|1|R;54 Yellow|15000|1|ye;45 Jersey|15000|1|R;44 Noble|15000|1|R;58 Powder|15000|1|P;51 Natural|15000|1|ko
47 White One-Piece|15000|1|R;42 Aile d'Ange|15000|1|M;43 Spacey Nurse|15000|1|M;60 Miku Cute|15000|1|M;50 Angel|15000|1|M;56 Saihate Miku|15000|1|M;49 Pink Pops|15000|1|P;66 Pink Pops AS|15000|1|P;53 Colorful Gumdrop|15000|1|cm;57 Infinity|15000|1|ge
61 Miku Swimwear B|50000|2|*;3 Meiko Style|10000|0|bo;4 Rin Style|10000|0|ir;5 Space Channel 5|10000|0|me;6 Space Channel 39|10000|0|tl;7 Gallia Squad 7|10000|0|st;16 Cheerleader|10000|0|sg;17 Plug-In|10000|0|an;18 Gothic|10000|0|sh;19 Princess|10000|0|sp
20 Miko|10000|0|ba;21 Kitty Cat|10000|0|nk;22 Sleepy Time|10000|0|sd;23 Heart Hunter|10000|0|mu;24 Vocal|10000|0|ut;25 Punk|10000|0|ur;26 Dancer|10000|0|rr;27 Star|10000|0|sk;28 Fairy|10000|0|he;29 School|10000|0|rg;30 Snow|10000|0|so;31 Arabian|10000|0|pa
32 Miyabi|10000|0|se;33 Chinese|10000|0|mi;34 Magician|10000|0|na;35 White Dress|10000|0|jb;36 Pirate|10000|0|el;37 VN02|10000|0|ge;38 Galaxy|10000|0|ye;40 Miku Swimwear S|30000|1|*;41 Miku Swimwear|30000|1|*;39 Ha2ne Miku|10000|0|pz
14 P-Style PB|10000|0|*;13 P-Style CW|10000|0|*;12 P-Style IS|10000|0|*;8 P-Style RP|10000|0|*;10 P-Style LP|10000|0|*;11 P-Style FB|10000|0|*;9 P-Style MG|10000|0|*;15 P-Style CG|10000|0|*""",
1: """11 Append|20000|1|rr;14 Black Star|20000|1|so;12 Nameless No. 1|20000|2|ro;16 Raspberry|20000|2|rr;15 Heat Haze|20000|1|ir;13 Racing Rin 2010|20000|2|ir;9 Ami Mami Style|20000|2|el;10 School Outfit|20000|1|mi;8 Rin Christmas|20000|1|ki
2 Asymmetric R|15000|1|so rr ir;4 Reactor|15000|1|ro;5 EoE Style|15000|1|so rr ir;3 Rin Cute|15000|1|so rr ir;6 Cheerful Candy|15000|1|cm;7 Rin Swimwear T|50000|2|*;1 Rin Swimwear|30000|1|*""",
2: """8 Append|20000|1|rr;9 Blue Moon|20000|1|na;10 Indigo|20000|2|rr;11 Strange Dark|20000|1|pd;12 Nameless No. 7|20000|2|pd;7 School Outfit|20000|1|mi;6 Len Christmas|20000|1|ki;3 Punkish|15000|1|na mi pd;4 School Jersey|15000|1|na mi pd
2 Asymmetric L|15000|1|na mi pd;5 Len Swimwear WS|50000|2|*;1 Len Swimwear|30000|1|*""",
3: """12 Silence|20000|1|pa;15 Nagisa Repca|20000|1|st;16 Nagisa Repca AS|20000|1|st;14 Cybernation|20000|1|lu;13 Racing Luka 2010|20000|2|lu;11 Fairy Macaron|20000|1|cs;9 Witch Girl Style|20000|2|pa;10 Chihaya Style|20000|2|jb;8 Luka Christmas|20000|1|ki
5 Luka Blossom|15000|1|lu;2 Chiffon Dress|15000|1|jb;4 Fraulein|15000|1|lu;6 Hard Rock|15000|1|lu;3 VF Suit|20000|1|lu;7 Luka Swimwear P|50000|2|*;1 Luka Swimwear|30000|1|*""",
4: """10 Violet|20000|1|se;9 Shigure|20000|1|ba;11 VF Ninja|20000|1|sh;12 VF Ninja AS|20000|1|sh;8 White Blazer|20000|2|se;7 KAITO Christmas|20000|2|ki;3 Classic|15000|1|cs;2 Campus|15000|1|cs;4 Cyber Cat|15000|1|cs
5 KAITO Swimwear V|50000|2|*;6 KAITO Swimwear V AS|50000|2|*;1 KAITO Swimwear|30000|1|*""",
5: """13 Phantom Black Tail|20000|2|nk;16 Lorelei|20000|1|bo;14 Momiji|20000|1|ba;15 Racing Meiko 2010|20000|2|ba;12 Sexy Pudding|20000|1|cs;10 Taisho Nostalgia|20000|2|bo;11 MEIKO Christmas|20000|2|ki;3 Fluffy Coat|15000|1|cs;4 Scarlet|15000|1|cs
5 Modern Girl|15000|1|cs;9 Modern Girl AS|15000|1|cs;6 MEIKO Swimwear B|50000|2|*;2 MEIKO Swimwear|30000|1|*""",
6: "86 School Club Girl|20000|1|an;62 Ethnic|15000|1|sh;63 Neru Swimwear|50000|2|*", 7: "87 Gothic Purple|20000|1|sg;64 Cyber Dive|15000|1|sh;65 Haku Swimwear|50000|2|*",
8: "17 Nostalgia|20000|2|ko;7 Black One-Piece|15000|1|sh;18 Black One-Piece NS|20000|1|sh;8 Sakine Swimwear|50000|2|*"}
PIECES = "1 10000 1 ro;2 10000 1 na;3 10000 1 st;4 10000 1 se;5 10000 1 bo;6 10000 1 an;7 10000 1 me;8 10000 1 jb"
THEMES = "21 20000 1 sd;22 20000 1 ur;23 20000 1 sk;24 20000 1 he;25 20000 1 sh;26 20000 1 el;27 20000 1 cs;16 20000 1 pz;17 20000 1 ba;18 20000 1 mi;19 20000 1 lu;20 20000 1 ko;9 15000 1 ye;10 15000 1 cm;11 15000 1 ge;12 15000 1 pd;13 15000 1 ir;14 15000 1 sp;15 15000 1 rr"
SOL = """4 500 0 -;119 1500 1 sd;120 2000 1 ur;121 2500 1 lu;122 2000 1 sk;123 2000 2 ir;124 2500 0 =;125 2000 1 pz;126 2000 1 tl;127 2000 2 pa;128 2000 2 he;129 2000 1 na;130 1500 1 cm;131 1500 1 pd;132 1500 1 st;133 1500 2 ye;134 1500 2 sh;135 1500 1 mu;136 1500 1 rg
137 1500 1 nk;138 1500 1 mi;139 1500 1 sg;140 1500 2 ba;114 1500 1 ut;115 1500 1 bo;116 1500 1 so;117 1500 1 cs;118 1500 2 se;7 1000 1 an;10 500 0 bo;21 1000 1 el;22 500 1 jb;24 1000 1 ro;27 500 1 ko;28 1000 1 ge;29 500 1 me;30 1000 1 sp;47 1000 1 rr;51 1000 0 ki
53 500 0 rg;101 1500 0 *"""
ETAGERE = """0 500 0 -;146 1500 1 he;147 2500 2 *;148 1500 2 sp;149 2500 2 mu;150 2000 2 ge;151 2000 1 rr;152 2000 1 ba;153 1500 1 pa;154 1500 1 ki;141 1500 1 ko;142 1500 2 bo;143 1500 2 pd;144 1500 1 jb;145 1500 1 se;1 500 0 ki;2 500 0 sh;3 500 0 st;5 500 0 ye;6 1000 0 cs
8 500 0 ro;9 500 0 ut;11 1000 0 mi;12 1000 0 sd;13 1000 0 an;14 500 0 nk;15 500 0 lu;16 500 0 pd;17 1000 0 me;18 1000 0 pz;19 500 0 ur;20 500 0 sg;23 1000 0 tl;25 500 0 ir;26 1000 0 rg;31 500 0 cm;32 1000 0 el;33 500 0 he;34 500 0 so;35 500 0 na;36 1000 0 mu
37 500 0 ko;38 500 0 sk;39 500 1 sd;40 1000 1 ir;41 500 1 st;42 500 1 pz;43 1000 1 ye;44 500 1 sk;45 1000 0 ba;46 1000 1 ro;48 500 1 ge;49 1000 1 sh;50 1000 1 me;52 500 1 mi;54 500 1 tl;55 2500 1 *;56 2500 1 *;57 2500 1 *;58 2500 1 *;59 2500 1 *;60 2500 1 *;61 2500 1 *
62 2500 1 *;100 2500 1 *"""
MUR = """63 500 0 -;160 2000 2 lu;161 2000 2 sk;162 2000 2 so;163 1500 2 an;164 1500 2 ro;165 2000 0 @0;166 2000 0 @1;167 2000 0 @3;168 2000 0 @4;169 2000 0 @5;170 2000 0 @7;171 2000 0 @6;172 2000 0 @8;173 1500 2 me;174 1500 2 el;175 1500 2 na;176 2500 1 *;177 2500 1 *;155 1500 2 ur
156 1500 1 cs;157 1500 1 ir;158 1500 2 sg;159 1500 1 ba;64 500 0 ko;65 1000 1 el;66 500 0 ge;67 500 0 ut;68 1000 0 tl;69 1000 0 he;70 1000 0 sd;71 500 0 cm;72 500 0 se;73 500 0 mu;74 1000 0 ur;75 1000 0 ba;76 1000 0 sp;77 500 1 se;78 500 0 rg;79 1000 0 ki;80 500 0 pd
81 500 0 pa;82 500 0 mi;83 1000 0 jb;84 500 0 rr;85 500 0 nk;86 500 0 st;87 500 0 sh;88 1000 0 ye;89 1000 1 ki;90 1500 0 so;91 500 0 na;92 1000 1 tl;93 500 0 bo;94 1000 0 sg;95 1000 1 pz;96 1000 1 sp;97 500 1 rr;98 500 0 me;99 1000 0 lu;102 1000 1 an;103 1000 1 ut
104 1000 1 ye;105 1000 1 ro;106 1000 1 ge;107 1000 2 jb;108 1000 1 cm;109 1000 1 he;110 1000 1 ko;111 1000 1 sh;112 1000 1 rg;113 1000 0 cs"""
AIDES = "1 1000 0 -;2 1500 0 -;3 2000 0 -;4 3000 0 -;5 5000 0 -"
AIDES2 = "6 1000 0 -;7 1000 0 -;8 1500 0 -;9 3000 0 -;10 1000 0 -;11 1500 0 -"           # the ones of 2nd, after all the rest: a thing keeps its place in the table, the save counts on it
NOMS_AIDES = ("", "[HELP] Play Assist", "[HELP] Combo Guard", "[HELP] Recovery", "[CHALLENGE] COOL & FINE", "[CHALLENGE] Survival",
              "Assist System", "Combo Support System", "Combo Follow System", "Combo Guard System", "Rescue System", "Recovery System")
def ecrire(sortie, objets, styles, modules):
    """objets, styles: names in the order of our files; modules: {(character, number)} of the game. 40 bytes for each thing: shelf, kind, key, price, condition, level, 4 songs, name"""
    L = []
    def met(rayon, genre, cle, prix, niveau, ch, nom):
        ch = {"P": PUZZLE, "M": MELODY, "R": ROLLING}.get(ch, ch); c, s = 1, []
        if ch == "-": c = 0
        elif ch == "*": c = 2
        elif ch == "x": c = 4
        elif ch == "=": c = 6
        elif ch[0] == "@": c, s = 3, [int(ch[1:])]
        else: s = [C[x] for x in ch.split()]; c = 5 if len(s) > 1 or (genre == 0 and (rayon, cle & 127) in CACHEES) else 1
        assert len(nom.encode()) < 28, nom; L.append(struct.pack(">BBHHBB4s28s", rayon, genre, cle, prix, c, niveau, bytes(s), nom.encode()))
    for q, t in MODULES.items():
        for x in t.replace("\n", ";").split(";"): n, r = x.split(" ", 1); nom, prix, niv, ch = r.split("|"); met(q, 0, q * 128 + int(n), int(prix), int(niv), ch, nom)
    for rayon, genre, t, noms in (9, 2, PIECES, styles), (10, 2, THEMES, styles), (11, 1, SOL, objets), (12, 1, ETAGERE, objets), (13, 1, MUR, objets), (14, 3, AIDES, NOMS_AIDES), (15, 3, AIDES2, NOMS_AIDES):
        for x in t.replace("\n", ";").split(";"): k, prix, niv, ch = x.split(); met(rayon, genre, int(k), int(prix), int(niv), ch, noms[int(k)] + (" room" if rayon == 9 else ""))
    v = [struct.unpack_from(">BBH", x) for x in L]; assert len(set(v)) == len(v); g = lambda n: sorted(c for _, q, c in v if q == n)
    usuels = {0, 128, 256, 384, 512, 641, 770, 897, 1024}; assert g(1) == list(range(len(objets))) and g(2) == list(range(1, len(styles))), "things missing"
    m = {q * 128 + n for q, n in modules} - usuels; assert set(g(0)) == m, sorted(set(g(0)) ^ m); open(sortie, "wb").write(struct.pack(">I", len(L)) + bytes(sorted(C.values())).ljust(40, b"\0") + b"".join(L)); return len(L)
def allure(f, pas):
    """the four numbers of stars, and the speed of the song: a note always flies during four beats"""
    c = collections.Counter()
    for x in f:
        d = open(x, "rb").read(); w = struct.unpack(f"<{len(d) // 4}i", d[:len(d) // 4 * 4]); i = 0
        while i < len(w) and w[i]:
            if w[i] == 6 and w[i + 10] > 0: c[w[i + 10]] += 1
            i += 1 + pas[w[i]]
    return round(240000 / c.most_common(1)[0][0])
TEMPOS = {77: 220, 86: 180, 72: 240, 53: 165, 39: 127, 71: 89, 65: 128, 93: 102, 40: 185, 82: 150, 89: 127, 37: 185,                    # what the pages of the two games show when it is not that speed (extend, then 2nd)
          45: 98, 24: 90, 17: 80, 58: 135, 57: 144, 16: 140, 52: 135, 44: 135, 46: 90, 50: 135, 1: 165, 13: 215, 19: 150, 4: 170, 38: 165, 61: 138, 64: 100, 49: 165, 43: 108, 47: 136}
def etoiles(n, bpm): bpm = TEMPOS.get(n, bpm); r = [int(x, 16) for x in ETOILES[n]]; return r[0] << 28 | r[1] << 24 | r[2] << 20 | r[3] << 16 | bpm
