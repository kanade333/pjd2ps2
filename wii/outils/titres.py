# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The names of the songs in the small letters of the game (its 12 dots font), as in its lists -> noms.tex, and where each name is in it."""
from PIL import Image
import habillage
E = habillage.E; L, H = 512, 14                              # width of the sheet, height of a line (12 dots, one empty dot above, the shadow below)
NOMS = {1: "ワールドイズマイン", 4: "メルト", 6: "ストロボナイツ", 9: "Packaged", 11: "マージナル", 13: "ミラクルペイント", 16: "荒野と森と魔法の歌", 17: "いのちの歌", 18: "ハト", 19: "moon",
        20: "みくみく菌にご注意♪", 21: "The secret garden", 22: "Dear cocoa girls", 23: "天鵞絨アラベスク", 24: "ラブリスト更新中？", 27: "みくみくにしてあげる♪【してやんよ】", 36: "初めての恋が終わる時",
        37: "こっち向いて Baby", 38: "ファインダー(DSLR remix - re:edit)", 39: "Yellow", 40: "カラフル×メロディ", 41: "初音ミクの激唱", 42: "ロミオとシンデレラ", 43: "magnet", 44: "Dear", 45: "from Y to Y",
        46: "ジェミニ", 47: "愛言葉", 48: "ぽっぴっぽー", 49: "サイハテ", 50: "VOiCE -DIVA  MIX-", 51: "恋色病棟", 52: "巨大少女", 53: "炉心融解", 54: "ココロ", 55: "右肩の蝶", 56: "ダブルラリアット",
        57: "カンタレラ", 58: "Change me", 59: "サウンド", 60: "クローバー・クラブ", 61: "Promise", 62: "ほんとは分かってる", 63: "Innocence", 64: "ハジメテノオト", 65: "Just Be Friends", 67: "初音ミクの消失",
        68: "StargazeR", 69: "金の聖夜霜雪に朽ちて", 70: "右肩の蝶 -39's Giving Day Edition-", 71: "あなたの歌姫", 72: "星屑ユートピア", 73: "えれくとりっく・えんじぇぅ", 74: "タイムリミット", 75: "melody...",
        76: "いろは唄", 77: "カラフル×セクシィ", 78: "SPiCa -39's Giving Day Edition-", 79: "ルカルカ★ナイトフィーバー", 80: "歌に形はないけれど", 81: "裏表ラバーズ", 82: "*ハロー、プラネット。(I.M.PLSE-EDIT)",
        83: "那由他の彼方まで", 84: "孤独の果て", 85: "パズル", 86: "Palette", 87: "千年の独奏歌 (DIVA edit)", 88: "忘却心中", 89: "結んで開いて羅刹と骸", 90: "ローリンガール", 91: "Starduster",
        92: "パラジクロロベンゼン", 93: "番凩", 94: "ねこみみスイッチ", 95: "積乱雲グラフィティ", 96: "リンリンシグナル -Append Mix-", 97: "Ievan Polkka"}
def lettres(taille=12):
    """-> f(character): its picture in the font of the game, 12 or 16 dots high; half as wide for the narrow ones"""
    ou, P = {}, {}                                          # 32 lines of 32 characters in each sheet
    for y, r in enumerate(open(E + "font.txt", "rb").read().split(b"\r\n")):
        x = 0
        for c in r.decode("cp932"): ou.setdefault(c, (x, y)); x += len(c.encode("cp932"))
    def f(c):
        l = taille // 2 * len(c.encode("cp932")); x, y = ou[c]; k = y // 32
        if k not in P: P[k] = Image.open(f"{E}{'font12dot_' if taille == 12 else 'font'}{k + 1:02d}.png").convert("RGBA")
        x, y = x * taille // 2, y % 32 * taille; return P[k].crop((x, y, x + l, y + taille))
    return f
def dessin(f, c, taille=12):
    """the picture of a character, or an empty one as wide if the font of this copy does not have it: the places in the program do not change"""
    try: return f(c)
    except (KeyError, FileNotFoundError): return Image.new("RGBA", (largeur(c, taille), taille), (255, 255, 255, 0))
def largeur(t, taille=12): return len(t.encode("cp932")) * taille // 2
def ligne(t, f=None):
    """a text with its shadow, as the game writes it: one dot lower and to the right, half as strong"""
    f = f or lettres(); im = Image.new("RGBA", (largeur(t) + 1, 13), (255, 255, 255, 0)); x = 0; blanc = Image.new("L", im.size, 0)
    for c in t:
        if c not in " \u3000": blanc.paste(dessin(f, c).getchannel("A"), (x, 0))
        x += largeur(c)
    a = blanc.load(); p = im.load()
    for y in range(13):
        for x in range(im.width):
            o = a[x - 1, y - 1] if x and y else 0; v = a[x, y]
            if v: p[x, y] = 255, 255, 255, v
            elif o: p[x, y] = 0, 0, 0, o // 2
    return im
def feuille(sortie, numeros):
    """noms.tex -> {number: (x0, y0, x1, y1)}"""
    f = lettres(); r, x, y = {}, 0, 0; I = {n: ligne(NOMS[n], f) for n in numeros}; S = Image.new("RGBA", (L, 1024), (255, 255, 255, 0))
    for n in sorted(I, key=lambda n: -I[n].width):          # the widest first: a line takes as many as it can
        for yy, xx in list(LIBRE := {q[1]: max(v[2] + 1 for v in r.values() if v[1] == q[1]) for q in r.values()}.items()):
            if xx + I[n].width + 2 <= L: x, y = xx + 1, yy; break
        else: x, y = 1, (max((q[1] for q in r.values()), default=1 - H) + H)
        S.paste(I[n], (x, y)); r[n] = x, y, x + I[n].width, y + 13
    h = (max(q[3] for q in r.values()) + 4) & ~3; habillage.tex(S.crop((0, 0, L, h)), sortie + "/noms.tex", 2); return r
def feuille16():
    """the same names in the letters of 16 dots, those of the page of a song in the records; they have their own dark edge -> picture, [(number, x, y, width)]"""
    f = lettres(16); r, S, x, y, I = [], Image.new("RGBA", (L, 1024), (255, 255, 255, 0)), 1, 1, {}
    for n, t in NOMS.items():
        I[n] = Image.new("RGBA", (largeur(t, 16), 16), (255, 255, 255, 0)); p = 0
        for c in t: I[n].paste(dessin(f, c, 16), (p, 0)); p += largeur(c, 16)
    reste = sorted(I, key=lambda n: (-I[n].width, n))
    while reste:
        n = next((n for n in reste if x + I[n].width + 1 <= L), None)
        if n is None: x, y = 1, y + 18; continue
        S.paste(I[n], (x, y)); r.append((n, x, y, I[n].width)); x += I[n].width + 2; reste.remove(n)
    return S.crop((0, 0, L, (y + 18 + 3) & ~3)), sorted(r)
if __name__ == "__main__":
    import sys; W = Image.new("RGB", (2 * 260, 39 * 15), (20, 30, 60))
    for i, (n, t) in enumerate(sorted(NOMS.items())): im = ligne(t); W.paste(im, (i // 39 * 260 + 4, i % 39 * 15 + 1), im)
    W.resize((W.width * 2, W.height * 2), Image.NEAREST).save(sys.argv[1])
