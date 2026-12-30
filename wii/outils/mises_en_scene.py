# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Mise en scene de chaque chanson -> N.pv : ordres du script, cameras, decor, effets. Usage : python -X utf8 wii/outils/mises_en_scene.py wii/obj/chansons [numeros]
Structures : wii/jeu/pv.c"""
import concurrent.futures as cf, glob, math, os, struct, sys, tempfile
sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "outils")]
from danses import J, P, DUOS, tailles
import decor
CODES = dict(x.split(":") for x in """37:KMB 39:YEL 40:CFM 41:HMG 53:RSY 65:JBF 67:HMS 68:STG 69:KSY 70:M39 71:UTA 72:HKU 73:ETE 74:TIL 75:MLD 76:IRH 77:CFS 78:SPC 79:LNF 80:UKN 81:UOL 82:HPN 83:NNK 84:KNH
85:PZL 86:PLT 87:SDK 88:BSJ 89:MHR 90:LLG 91:STD 92:PKB 93:TGK 94:NMS 95:SRG 96:RRS 36:HKO 38:FDR 42:RTS 43:MGN 44:DER 45:FYY 46:GMN 47:AKB 48:PPP 49:SIH 50:VIC 51:KIB 52:KDS 54:KKR 55:MKT 56:DBR 57:KTR 58:CHM 59:SND
60:CLC 61:PMS 62:HTW 63:INC 64:HMO 97:HMS""".split())
ANCIENNES = dict(zip("01 04 06 09 11 13 16 17 18 19 20 21 22 23 24 27".split(), "00_00_1 00_00_4 00_01_1 00_01_4 00_02_1 00_02_4 00_03_0 00_03_4 00_03_2 00_03_3 00_03_1 00_04_0 00_04_1 00_04_2 00_04_3 00_05_1".split()))
# who dances, read on the pictures of the song list: 0 Miku 1 Rin 2 Len 3 Luka 4 Neru 5 Haku 6 Kaito 7 Meiko
QUI = {**{n: (1,) for n in "53 54 76".split()}, **{n: (2,) for n in "55 92".split()}, **{n: (3,) for n in "56 65 72 79 86".split()}, "87": (6,), "58": (7,), "88": (7,), "40": (0, 1), "43": (0, 3), "46": (1, 2), "50": (0, 0), "57": (6, 0),
       "61": (1, 0), "62": (0, 0), "70": (2, 1), "77": (3, 7), "81": (0, 0), "83": (2, 1), "84": (1, 2), "93": (7, 6), "96": (1, 2), "97": (-1, -1)}                          # 97: the lesson of the game, only its blackboard; it has no camera of its own
# what the characters hold (order 47): song -> number of the object -> file; else a microphone, for the left hand or the right one
OBJETS = {**{n: {1: "EDI_00_01_01E", 2: "EDI_00_01_00E"} for n in ("20", "24", "27")}, "21": {1: "EDI_00_00_01E"}, "44": {1: "PVI_00_00_00E"}, "59": {1: "PVI_00_01_00E"}, "62": {1: "PVI_00_02_00E"}, "80": {1: "PVI_00_05_00E", 2: "PVI_00_06_00E"}, "82": {1: "PVI_00_09_00E", 2: "PVI_00_10_00E"}, "83": {2: "PVI_00_13_00E"},
          "84": {1: "PVI_00_12_00E"}, "85": {1: "PVI_00_11_00E"}, "93": {1: "PVI_00_03_00E", 2: "PVI_00_04_00E"},
          "40": {1: "EDI_01_00_01E", 2: "EDI_01_00_00E", 3: "EDI_01_00_03E", 4: "EDI_01_00_02E"}, **{n: {1: f"EDI_01_{k:02d}_01E"} for n, k in (("47", 1), ("68", 1), ("78", 1), ("49", 2), ("52", 3), ("65", 4), ("63", 5))}}
# the leeks are those of the level editor: as long as MJI_00_01I and MJI_01_01I, with a stem .62 times as wide, and already where the real game shows them in the hand (nine pictures of 20, 24 and 27)
# effects that belong to the stage although they are as small as those fixed to the screen
AU_DECOR = {"45": {14}, "46": {9}, "79": {2}, "80": {6, 27}, "84": {3}, "86": {2, 3}, "90": {2}, "91": {11, 19, 20, 23, 24}, "95": {5}}
# and the other way round: rays of light and a title fixed to the screen, although they lie as far as the stage
# the PSP drops the big triangles that pass right next to the eye: in this shot of 43, the partition that would hide both faces
GRANDS = {"54": {3, 4, 6, 7}, "83": {9}, "86": {15}, "87": {8}, "88": {19, 20}}   # small ones that the real game sorts with the stage all the same
PRES = {("43", 25): 4.0}
# pieces the real game never shows: the pink cheeks of the octopus that crosses the screen in 56, painted before the face that covers them (its own film, 29.8 to 30.1 s); the small octopus of the stage has its own
CACHEES = {"56": {3: 1}}                                                      # song -> effect -> how many of its first pieces to leave out
# the columns of little lights of 54 always face the camera (43 real pictures); every other effect was tried too: none
FACE = {"54": {6, 7}}
# an effect with the title of the song plays once (negative length); every other one starts over (about 330 moments compared with the real games, 78 and 89 for the titles)
A_L_ECRAN = {"09": {1}, "18": {9}, "24": {11}, "62": {2}, "80": {11}, "89": {9}, "44": {8, 9}, "45": {2, 4}, "52": {7}, "59": {4, 5}, "69": {2, 5}, "23": {1, 2}, "72": {1}, "74": {6, 10, 11, 13}, "75": {19, 20, 21}, "82": {16}, "91": {29}, "93": {10}, "94": {5}}
# lights that stay as they are at the end of the effect instead of starting over, while what moves goes on (418 pictures of the 17 songs whose effects outlast their length)
FIGES = {"84": {10}, "89": {6}}
# effects whose clock stops with them and goes on at the next launch, instead of starting again: the lamps of 84, launched four times (34 flashes timed in the real game, right to 0.01 s; one picture is lost at each stop)
SUIVIS = {"84": {19}}
def danseurs(n): return (*QUI.get(n, (0,)), -1)[:2]                           # the first one and the second one, -1 = nobody; the same one twice: a double
def cameras(D, n):
    if n in ANCIENNES: return f"{D}wsc{ANCIENNES[n]}0.igb", f"{D}wsc{ANCIENNES[n]}1.igb"
    c = CODES[n]; return f"{D}{c}_00_c00_00C.igb", next(f for f in (f"{D}{c}_00_c01_00C.igb" if n == "62" else "", f"{D}{c}_00_c00_01C.igb") if os.path.exists(f))
def un(q):
    j, n, S = q; D, X = J[j]; d = open(f"{X}pv_{n}_easy.dsc", "rb").read(); v = struct.unpack(f"<{len(d)//4}i", d[:len(d)//4*4]); i, t, fin, C, son = 0, 0, 0, [], None
    while i < len(v) and v[i]:
        a = v[i+1:i+1+P[v[i]]]
        if v[i] == 1: t = math.ceil(a[0] * 3 / 1e4 - .1) / 30           # the PSP draws thirty pictures a second: an order is seen on the first one that follows it
        elif v[i] == 32: fin = t; break                            # nothing after the end counts (18 has some)
        elif v[i] == 25 and son is None: son = t                   # the music may start later than the picture: 63 2nd, 75, 76, 80, 83, 85 extend
        elif v[i] in (2, 3, 4, 5, 13, 14, 17, 18, 19, 20, 21, 22, 29, 47): C.append((t, v[i], *a, *(0,) * (5 - len(a))))
        elif v[i] == 9: C.append((t, 9, a[1], 5 if (n, a[1]) == ("78", 19) else a[5], 0, 0, 0))      # the light sticks of 78 stay to the end although another effect comes to their place, 4, at 192.5 s; nobody uses the place 5
        i += 1 + P[v[i]]
    for e in SUIVIS.get(n, ()):
        vu, de, ici = 0, None, None
        for k, x in enumerate(C):
            if x[1] == 9 and de is not None and x[3] == ici: vu += (x[0] - de) / 1.001 - 1 / 30; de = None
            if x[1] == 9 and x[2] == e: C[k] = (*x[:4], round(vu * 1000), 0, 0); de, ici = x[0], x[3]
    if n == "01": C.append((3.5, 9, -1, 1, 0, 0, 0)); C.sort(key=lambda x: x[0])     # its title plays once; nothing in the script takes it away
    fin = fin or t + 3; m = lambda k, c=None: max((x[2 + (k == 13)] for x in C if x[1] == k and (c is None or x[2] == c)), default=0); F = cameras(D, n); al = []
    fi = next((f for f in (f"{D}field_pv_{n}.igb",) if os.path.exists(f)), None); pv = next((f for f in (f"{D}pve_{n}.igb", f"{D}pve_{n}_M_M.igb") if os.path.exists(f)), None) if n != "97" else None; parts, info = [], []
    paires = [(f"{D}pve_{n}_{a}_{b}.igb", "effets", f"{S}/{n}_{a}{b}.dcw") for a in "MSL" for b in "MSL"] if pv and "_M_M" in pv else []      # 77, 83, 84: a file for each pair of sizes
    for f, k, *seul in ((F[0], "cam0"), (F[1], "cam1"), (fi, "decor"), (None if paires else pv, "effets"), *paires):
        if not f: parts.append(b""); al += [] if paires and k == "effets" else ["sans " + k]; continue
        s = decor.Scene(f, effets=k == "effets", un_seul=k.startswith("cam"), cameras=k.startswith("cam"), face=FACE.get(n, ()) if k == "effets" else ()); x = tempfile.mktemp(suffix=n)
        for c in {p[2] for i in FIGES.get(n, ()) if k == "effets" for p in s.pieces[s.groupes[i - 1][0]:s.groupes[i - 1][0] + s.groupes[i - 1][1]] if p[2] >= 0}: s.couleurs[c] = (*s.couleurs[c][:2], 1, *s.couleurs[c][3:])
        _ = [s.groupes.__setitem__(i - 1, (*s.groupes[i - 1][:5], c)) for T, c in ((AU_DECOR, 0), (GRANDS, 2), (A_L_ECRAN, 1)) for i in T.get(n, ()) if k == "effets"]; _ = [s.groupes.__setitem__(i, (*G[:4], -G[4], G[5])) for i, G in enumerate(s.groupes) if k == "effets" and any("title" in (s.images[p[0]][1][22] or "").lower() for p in s.pieces[G[0]:G[0] + G[1]] if p[0] >= 0)]; _ = [s.groupes.__setitem__(i - 1, (s.groupes[i - 1][0] + q, s.groupes[i - 1][1] - q, *s.groupes[i - 1][2:])) for i, q in CACHEES.get(n, {}).items() if k == "effets"]; s.cameras = [(*c[:3], PRES.get((n, c[1]), c[3]), *c[4:]) if k == "cam1" else c for c in s.cameras]; s.ecrire(*seul or [x]); parts += [] if seul else [open(x, "rb").read()]; seul or os.remove(x); al += s.alertes[:3]
        if k.startswith("cam"): info.append((len(s.cameras), max((c[1] for c in s.cameras), default=0), round(s.duree, 1)))
        else: info.append((len(s.groupes), len(s.pieces), sum(p[4] for p in s.pieces), (os.path.getsize(*seul) if seul else len(parts[-1])) >> 10))
    r = bytearray(64); cmd = len(r); r += b"".join(struct.pack(">f6i", *x) for x in C); o = []
    for x in parts: r += bytes(-len(r) % 32); o.append(len(r) if x else 0); r += x
    tenus = sorted({(int(x[4]), int(x[3])) for x in C if x[1] == 47 and x[4] > 0}); T = []
    for num, main in tenus:
        x = tempfile.mktemp(suffix=n); f = OBJETS.get(n, {}).get(num) or f"MJI_{main:02d}_00I"; decor.Scene(f"{D}{f}.igb").ecrire(x); r += bytes(-len(r) % 32); T.append((num, len(r))); r += open(x, "rb").read(); os.remove(x)
    r += bytes(-len(r) % 32); ot = len(r); r += b"".join(struct.pack(">2I", *x) for x in T); a, b = danseurs(n); double = a == b >= 0; struct.pack_into(">3If", r, 44, len(T), ot, (tailles(D, n) != "M") + 2 * bool(paires) + 4 * double, son or 0)     # 50, 62, 81: the second one is the double of the first, nobody chooses him
    qui = a, -1 if double else b; struct.pack_into(">4s7I2if", r, 0, b"PV01", len(r), len(C), cmd, *o, *qui, fin); open(f"{S}/{n}.pv", "wb").write(r)
    ok = info[1][1] >= m(13, 1) and (not fi or len(info) < 3 or info[2][0] >= m(14)) and (not pv or info[-1][0] >= m(9))
    return n, ok, "fin", round(fin, 1), "plans", m(13, 1), "decors", m(14), "effets", m(9), info, al
if __name__ == "__main__":
    S = sys.argv[1]; L = [os.path.basename(f)[:-4] for f in sorted(glob.glob(S + "/*.niv"))]; L = [n for n in L if not sys.argv[2:] or n in sys.argv[2:]]
    with cf.ProcessPoolExecutor(14) as x: R = list(x.map(un, [("extend" if os.path.exists(f"{J['extend'][1]}pv_{n}_easy.dsc") else "2nd", n, S) for n in L]))
    for r in R:
        if not r[1] or r[-1] or r[0] in ANCIENNES or len(L) < 5: print(*r)
    print(len(R), "mises en scene,", sum(os.path.getsize(f"{S}/{n}.pv") for n in L) >> 20, "Mo, la plus grosse", max(os.path.getsize(f"{S}/{n}.pv") for n in L) >> 10, "Ko")
