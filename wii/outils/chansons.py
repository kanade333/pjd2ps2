# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Toutes les chansons d'Extend et de 2nd pour le jeu Wii : N.adx (blocs ADX d'origine), N.niv (4 niveaux), menu.bin (liste, titres, vignettes).
Usage : python -X utf8 wii/outils/chansons.py dossier_sortie"""
import concurrent.futures as cf, glob, os, re, struct, sys
import boutique, titres
from PIL import Image
S = sys.argv[1] if __name__ == "__main__" else ""; J = {"extend": ("donnees/wii/extend/Diva2ExData/", "donnees/wii/extend/Diva2ExScript/", "donnees/wii/extend/Diva2ExSound/"), "2nd": ("donnees/wii/2nd/Diva2Data/", "donnees/wii/2nd/Diva2Script/", "donnees/wii/2nd/Diva2Sound/")}
P = {0:0,1:1,2:4,3:2,4:2,5:2,6:11,7:3,8:2,9:6,13:2,14:1,17:2,18:3,19:4,20:3,21:4,22:2,24:1,25:0,26:2,29:2,32:0,33:3,46:3,47:3}
def niveaux(j, n):
    corps, tete, nb, ch = b"", b"", [], b""
    for niv in ("easy", "normal", "hard", "extreme"):
        d = open(f"{J[j][1]}pv_{n}_{niv}.dsc", "rb").read(); v = struct.unpack(f"<{len(d)//4}i", d[:len(d)//4*4]); i, t, fin, l, c = 0, 0, 0, [], [0, 0]; k = ("easy", "normal", "hard", "extreme").index(niv)
        while i < len(v) and v[i]:
            a = v[i+1:i+1+P[v[i]]]
            if v[i] == 1: t = a[0] / 100000
            elif v[i] == 32: fin = t
            elif v[i] == 26 and a[0] == k: c[a[1] == 3] = t                       # chance time : debut, fin
            elif v[i] == 6: l.append((t + a[9] / 1000, a[9] / 1000, a[0], max(a[1], 0) / 100000, int(a[2] == 1), a[3] / 1000, a[4] / 1000, a[5] / 1000, a[7] / 1000, a[8] / 1000 * 23.33, a[6]))
            i += 1 + P[v[i]]
        l.sort(key=lambda x: x[0]); tete += struct.pack(">IIf", 80 + len(corps), len(l), fin or t + 3); nb.append(len(l)); ch += struct.pack(">2f", *(c if c[1] > c[0] else (0, 0)))
        for x in l: corps += struct.pack(">ffififfffff", *x)
    open(f"{S}/{n}.niv", "wb").write(tete + ch + corps); return nb
def blocs(f):
    """AIX (several sounds woven together) -> the ADX blocks of the first one, without header nor end mark"""
    d = f if isinstance(f, bytes) else open(f, "rb").read(); r = bytearray(); o = 8 + struct.unpack_from(">I", d, 4)[0]; vu = 0
    while d[o:o + 4] == b"AIXP":
        n, i, _, t = struct.unpack_from(">IBBH", d, o + 4)
        if i == 0:
            if vu == 0: assert d[o + 16:o + 18] == b"\x80\0" and struct.unpack_from(">BBBBI", d, o + 20) == (3, 18, 4, 2, 44100), "ADX"
            else: r += d[o + 16:o + 16 + t]
            vu = 1
        o += 8 + n
    q = len(r) // 36 * 36
    while q >= 36 and r[q - 36] & 128: q -= 36
    return bytes(r[:q])
def son(j, n):
    q = f"{S}/{n}.adx"
    if not os.path.exists(q): open(q, "wb").write(blocs(f"{J[j][2]}BGM_PV_{n}.aix"))
    return os.path.getsize(q)
def tuiles(L, H, *octets):
    """the two bytes of each pixel, row by row -> tiles of 4 x 4 pixels"""
    r = bytearray(2 * L * H)
    for k, q in enumerate(octets):
        for j in range(4):
            x = b"".join(q[L * y:L * y + L] for y in range(j, H, 4))
            for i in range(4): r[k + 2 * (4 * j + i)::32] = x[i::4]
    return bytes(r)
def ia8(im): im = im.convert("RGBA"); p = im.tobytes(); return tuiles(*im.size, p[3::4], bytes(map(max, p[::4], p[1::4], p[2::4])))
def rgb565(im): im = im.convert("RGB"); p = im.tobytes(); return tuiles(*im.size, bytes(a & 0xF8 | b >> 5 for a, b in zip(p[::3], p[1::3])), bytes((b >> 2 & 7) << 5 | c >> 3 for b, c in zip(p[1::3], p[2::3])))
def vignettes(j):
    r = {}
    for f in sorted(glob.glob(J[j][0] + "rtmg_thum_*_log.txt")):
        im = Image.open(f.replace("_log.txt", ".png")).convert("RGB")
        for m in re.finditer(r"(\d+)[^\s/\\]*\.png\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)", open(f, encoding="cp932", errors="replace").read()):
            k, x, y, l, h = map(int, m.groups())
            if h == 64 and l == 128: r[k] = im.crop((x, y, x + l, y + h))
    return r
TUTO = "extend", 97                                        # the lesson, after the others in menu.bin and not counted with them
NIVEAUX = "easy", "normal", "hard", "extreme"
ORDRE = {"extend": [94, 84, 86, 78, 91, 83, 72, 74, 80, 53, 73, 39, 87, 70, 71, 85, 88, 96, 65, 75, 93, 40, 79, 68, 69, 76, 82, 89, 67, 92, 81, 37, 41, 77, 90, 95],   # the lists of the two games, from top to bottom
         "2nd": [42, 43, 47, 59, 54, 9, 55, 11, 21, 65, 6, 60, 45, 24, 39, 17, 58, 48, 57, 36, 16, 22, 52, 44, 46, 50, 1, 13, 19, 23, 63, 53, 62, 4, 51, 38, 61, 20, 64, 18, 49, 37, 40, 56, 27, 41]}
EXTRAITS = {37: (51, 82), 39: (63, 83), 40: (53, 75), 41: (81, 104), 53: (50.5, 80.5), 65: (64, 101), 67: (0, 22), 68: (87, 114), 69: (86, 112), 70: (78, 97), 71: (69, 95), 72: (57, 80), 73: (39, 56), 74: (63, 94), 75: (46, 79), 77: (45, 74.8),   # what the list plays, in seconds: heard in the two games
            76: (53, 79), 78: (77, 102), 79: (50, 79), 80: (94, 118), 81: (78, 95), 82: (75, 104), 83: (61, 84), 84: (49, 75), 85: (75, 104), 86: (70, 108), 87: (83, 105.5), 88: (66, 102), 89: (66.5, 93), 90: (80, 103.5), 91: (96, 129), 92: (5, 38.5),
            93: (122, 142), 94: (39, 67.5), 95: (36.5, 66.3), 96: (63.5, 98.5), 1: (67, 97), 4: (133, 167), 6: (104, 146), 9: (0, 37), 11: (70, 100), 13: (52, 75), 16: (67, 102), 17: (68, 92), 18: (73, 101), 19: (81, 112), 20: (58.5, 84.5), 21: (70.5, 108.5), 22: (75, 103),
            23: (79, 103), 24: (61, 84), 27: (34, 62), 36: (79, 112), 38: (67, 114), 42: (67, 103), 43: (61, 89), 44: (72, 110), 45: (95, 122), 46: (88, 115), 47: (54, 91), 48: (69, 99), 49: (52, 86), 50: (76, 99), 51: (37, 65), 52: (72, 106), 54: (93, 128),
            55: (76, 96), 56: (59, 82), 57: (40, 61), 58: (63, 100), 59: (55, 80), 60: (67, 99), 61: (66, 92), 62: (54, 90), 63: (47, 84), 64: (85, 129)}
def extrait(n, taille):
    """two numbers of 16 bits, in tenths of a second; taille: of its .adx, for a song that would not be in the list: a third of the way through, 24 seconds"""
    d = taille / 36 / 1378.125 * .35; a, b = EXTRAITS.get(n, (d, d + 24)); return round(a * 10) << 16 | round(b * 10)
def selection():
    """-> [(game, number)]: the songs of Extend, then the ones that only 2nd has, both in the order of their own lists"""
    dispo = {j: sorted(int(re.findall(r"pv_(\d+)_easy", p)[0]) for p in glob.glob(J[j][1] + "pv_*_easy.dsc")) for j in J}
    liste = [("extend", n) for n in dispo["extend"] if n != 97] + [("2nd", n) for n in dispo["2nd"] if n not in dispo["extend"] and n != 66]   # 97 = 66 = tutorial
    liste.sort(key=lambda q: (q[0] != "extend", ORDRE[q[0]].index(q[1]) if q[1] in ORDRE[q[0]] else 99))   # sort keeps the order of the numbers for a song that would not be in the list
    return [(j, n) for j, n in liste if all(os.path.exists(p) for p in (f"{J[j][0]}pv_start_{n:02d}.png", *(f"{J[j][1]}pv_{n:02d}_{x}.dsc" for x in NIVEAUX)))]
def menu(sortie, bon, tailles, musiques):
    """N.niv, menu.bin; tailles: of each .adx; musiques: {game: numbers of its BGM_PV}, whose order is that of the thumbnails"""
    global S; import mises_en_scene; S = sortie; V = {j: vignettes(j) for j in J}; V = {j: {n: V[j][i] for i, n in enumerate(sorted(musiques[j])) if i in V[j]} for j in J}; e, t, v = b"", b"", b""; ou = titres.feuille(sortie, [n for _, n in [*bon, TUTO]])
    for (j, n), taille in zip([*bon, TUTO], tailles):
        nb = niveaux(j, f"{n:02d}"); im = Image.open(f"{J[j][0]}pv_start_{n:02d}.png").convert("RGBA").crop((0, 272, 480, 360)); a = im.getchannel("A")
        bas = next((y for y in range(12, 60) if a.crop((0, y, 480, y + 5)).getextrema()[1] < 16 and a.crop((0, 0, 480, y)).getextrema()[1] > 100), 40)    # under the big name, the authors
        a, b = mises_en_scene.danseurs(f"{n:02d}"); e += struct.pack(">2I4H6I2b2xI", n, j == "2nd", *ou[n], bas, extrait(n, taille), *nb, a, -1 if a == b else b, boutique.etoiles(n, boutique.allure([f"{J[j][1]}pv_{n:02d}_{x}.dsc" for x in NIVEAUX], P)) if n != 97 else 119); t += ia8(im); v += rgb565(V[j].get(n) or Image.new("RGB", (128, 64), (20, 30, 70)))
        if not V[j].get(n): print(j, n, taille, "vignette absente")
    e = struct.pack(">8I", len(bon), 1, 0, 0, 0, 0, 0, 0) + e; e += b"\0" * (-len(e) % 32); open(S + "/menu.bin", "wb").write(e + t + v)
if __name__ == "__main__":
    os.makedirs(S, exist_ok=True); bon = selection()
    if sys.argv[2:] == ["niveaux"]: print({n: niveaux(j, f"{n:02d}") for j, n in bon}); sys.exit()
    with cf.ThreadPoolExecutor(10) as x: tailles = list(x.map(lambda q: son(q[0], f"{q[1]:02d}"), bon))
    tailles.append(son(TUTO[0], f"{TUTO[1]:02d}")); menu(S, bon, tailles, {j: [int(re.findall(r"BGM_PV_(\d+)", p)[0]) for p in glob.glob(J[j][2] + "BGM_PV_*.aix")] for j in J}); print(len(bon), "chansons, musiques", sum(tailles) >> 20, "Mo")
