# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The data of each song, mostly deduced from the readable files of the disc: their names, and what they contain. A few facts that they
do not tell were noted while studying the game (the costumes of the guests, the order of the voices of the results).

chansons.py: prints everything. As a module: chanson(k) -> dictionary with the file names (k starting from 0).
"""
import collections
import functools
import os
import re
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # first
import dsc
import igb
import interface
import mat
import scene

DONNEES, SCRIPTS, SONS = map(chemins.liste, ("DivaDataList", "DivaScriptList", "DivaSoundList"))
RANGS = {nom: rang for rang, nom in reversed(DONNEES.items())}
NOMBRE = sum(bool(re.fullmatch(r"pv_start_\d\d\.png", n)) for n in DONNEES.values())

# "BGM_17_2" music: song 17 sung by a guest, who has her own costume. -> (base song, imposed costume)
INVITES = {"2": 40, "3": 41}
CHANTEES = sorted((m[2], int(m[1]) - 1, rang) for rang, n in SONS.items() if (m := re.fullmatch(r"BGM_(\d\d)_(\d)\.aix", n)))
BASES = NOMBRE - len(CHANTEES)
VARIANTES = {BASES + i: (base, INVITES[voix]) for i, (voix, base, _) in enumerate(CHANTEES)}
ORDRE = list(range(NOMBRE))
CLICS = ["EDIT_002.adx"]                                                          # the sound of a successful note: the same for all songs
# The sounds of the menus, in the order of son.h: cursor, OK, back, count of the results, good rank, other ranks. Recognized by listening to the game
BRUITS = ["se_sy_07.adx", "se_sy_01.adx", "se_sy_08.adx", "se_sy_20.adx", "se_sy_19.adx", "se_sy_27.adx"]
BRUITS += [f"SEGA_{n:03}.adx" for n in (10, 9, 8, 7, 6)]                          # the voices of the results, from the failed song to the perfect one

# Three corrections to the rules below, made by looking at the pictures (songs starting from 0, effects from 1)
UNE_FOIS = {(18, 13)}                                                             # a sun flare that stayed over the white of the end
A_L_ECRAN = {(18, 9), (24, 11)}                                                   # a sun flare and petals, lost in the scene
INVISIBLES = {(3, 14), (14, 2)}                                                   # a glow and a grey veil, that the game never shows
# The stages of song 15 exist by day and in the evening: the evening for the title, which has its own, and for these three
SOIR = {1: "obj_map_yugata_titl", 2: "obj_map_yugata.igb", 3: "obj_map_yugata.igb", 7: "obj_map_yugata.igb"}


def base(k):
    return VARIANTES.get(k, (k,))[0]


def script(k, niveau="easy"):
    t, r = 0, []
    for nom, p in dsc.lire(open(os.path.join(chemins.SCRIPTS, f"pv_{base(k) + 1:02}_{niveau}.dsc"), "rb").read())[0]:
        if nom == "TEMPS":
            t = p[0] / 100000
        else:
            r.append((t, nom, p))
    return r


def vues(k):
    """How many views of its second camera file the script of this song asks for: none for the songs that show pictures instead of Miku"""
    return max((p[1] for _, nom, p in script(k) if nom == "CAMERA_DONNEES" and p[0] == 1), default=1) - 1


def repartir(songs, choix, ecart):
    """What the names do not tell. Each choice goes to one song: in their order, the closest of those still free -> {song: choice}"""
    r = {}
    for k in songs:
        r[k] = min((x for x in choix if x not in r.values()), key=lambda x: ecart(k, x))
    return r


@functools.lru_cache(None)
def cameras():
    """{song: start of the names of its two camera files}: as many views as its script asks for, and the length of the song"""
    lus, ouvrir = {}, lambda n: igb.ouvrir(os.path.join(chemins.DONNEES, n))
    for n in sorted({n[:-5] for n in RANGS if n.startswith("wsc")}):
        lus[n] = len(ouvrir(n + "1.igb").objets("igCamera")), max(s[18] for s in ouvrir(n + "0.igb").objets("igTransformSequence1_5")) / 1e9
    return repartir(filter(vues, range(BASES)), lus, lambda k, n: 3 * abs(lus[n][0] - vues(k)) + abs(lus[n][1] - script(k)[-1][0]))


@functools.lru_cache(None)
def concerts():
    """{song without a stage of its own: concert stage}: the one its effects borrow pictures from; the last ones, that no song names, in order"""
    songs = [k for k in range(BASES) if vues(k) and f"field_pv_{k + 1:02}.igb" not in RANGS]
    effets = {k: open(os.path.join(chemins.DONNEES, f"pve_{k + 1:02}.igb"), "rb").read() for k in songs}
    scenes = sorted(n for n in RANGS if re.fullmatch(r"fst(_?\d\d){3}\.igb", n))
    return repartir(songs, scenes, lambda k, n: sum(-99 if x == k else 1 for x in songs if f"/{n[:-4]}/".encode() in effets[x]))


@functools.lru_cache(None)
def dessins():
    """{illustrated song: its series of pictures}: as many as its script shows; those that have as many are on the disc in the order of the songs"""
    series = collections.Counter(n[:5] for n in RANGS if re.fullmatch(r"SGI\d\d_99_\d\d\.png", n))
    montrees = lambda k: max(p[0] for _, nom, p in script(k) if nom == "DECOR")
    ordre = sorted(series, key=lambda s: RANGS[s + "_99_00.png"])
    return repartir([k for k in range(BASES) if not vues(k)], ordre, lambda k, s: abs(series[s] - montrees(k)))


@functools.lru_cache(None)
def laisses(k):
    """{effect, from 1: how long the script leaves it, at most, in seconds}: until it ends the number given to it, or until the end of the song"""
    s, r = script(k), {}
    for j, (debut, nom, p) in enumerate(s):
        if nom == "EFFET":
            # the next time that this number comes: it can also be given to another effect, and this one stays
            suite, t = next(((x, t) for t, x, q in s[j + 1:] if x == "EFFET" and q[4] == p[4] or x == "EFFET_FIN" and q[0] == p[4]), ("", 0))
            r[p[0]] = max(r.get(p[0], 0), (t if suite == "EFFET_FIN" else s[-1][0]) - debut)
    return r


@functools.lru_cache(None)
def notes(k, niveau):
    """[(time of the press, button)] and tempo written in the script"""
    vol, bpm, r = 2, 0, []
    for t, nom, p in script(k, niveau):
        if nom == "MESURE":
            vol, bpm = 60 / p[0] * (p[1] + 1), bpm or p[0]
        elif nom == "NOTE":
            r.append((t + vol, p[0]))
    return r, bpm


def tempo(k):
    """The tempo the notes fall on: some scripts write a slower one, so that the notes fly longer"""
    r, bpm = notes(k, "hard")
    juste = lambda x: sum(abs((t * x / 5 + .5) % 1 - .5) < .1 for t, _ in r)     # to a twelfth of a beat
    return round(bpm * 5 / 4) if juste(bpm * 5 / 4) > .9 * len(r) > juste(bpm) else bpm


def etoiles(k):
    """Difficulty of the three levels, from 1 to 7, from the number of notes per second: on average, and in the busiest 8 seconds"""
    s = []
    for niveau in ("easy", "normal", "hard"):
        r, _ = notes(k, niveau)
        d = sorted({round(t, 3) for t, _ in r})
        pointe = max(sum(x <= y < x + 8 for y in d) for x in d) / 8
        s.append(max(1, min(7, round(.6 * (len(d) / (d[-1] - d[0]) + pointe)) + (len({b for _, b in r}) > 3))))
    return s


def parties(fichier):
    """Parts of a scene, which the script shows one by one: [{duration, pumps (color animations), blinks (its colors change, not its opacity),
    what starts over by itself (movement, texture), nodes, number of pieces, points, solid ones}]"""
    g = igb.ouvrir(os.path.join(chemins.DONNEES, fichier))
    info = next(o for o in g.liste(g.ref(g.racine)) if isinstance(o, igb.Objet) and o.est("igSceneInfo"))
    pompes = {}
    for k, i in enumerate(g.infos("igDataPumpInfo")):
        for p in g.liste(g.ref(i[5])):
            pompes.setdefault(p[2], []).append((k, g.ref(g.ref(p[6])[3])))

    def visite(o, m, opaque, r, vus):
        if not isinstance(o, igb.Objet):
            return
        r["noeuds"].append(o[2] or "")
        if o.est("igTransform"):
            s, l = g.ref(o[10]), o[8]
            if s is not None and s.est("igTransformSequence1_5") and s[11] >= 0 and scene._temps(g, s[11]):
                vus.append(s[18])                        # its duration, as the file gives it
                if not s[8]:
                    r["boucles"].add("texture" if o[9] == scene.CIBLE_TEXTURE else "movement")
                l = list(scene.IDENTITE)                 # its size and place at the middle of the animation
                for champ, bit, ou in (4, 8, (0, 5, 10)), (2, 1, (12, 13, 14)):
                    v = scene._suite(g, s[champ], 3) if s[15] & bit else ()
                    for x, y in zip(ou, v[len(v) // 2] if v else ()):
                        l[x] = y
            if o[9] != scene.CIBLE_TEXTURE:
                m = mat.mul(l, m)
        if o.est("igAttrSet"):
            for a in g.liste(g.ref(o[8])):
                if not isinstance(a, igb.Objet):
                    continue
                for k, s in pompes.get(a.index, ()):
                    r["pompes"].add(k)
                    vus += [s[3]] if s is not None else []
                if a.classe == "igBlendStateAttr":
                    opaque = not a[4]
                elif a.est("igGeometryAttr1_5"):
                    va = g.ref(a[4])
                    ptr = struct.unpack("<20i", g.ref(va[2]).donnees)
                    points = [[x * m[i] + y * m[4 + i] + z * m[8 + i] + m[12 + i] for i in range(3)]
                              for x, y, z in struct.iter_unpack("<3f", g.ref(ptr[0]).donnees[:12 * va[3]])]
                    r["pieces"] += 1
                    r["points"] += points
                    r["pleins"] += points if opaque else []
        if o.est("igGroup"):
            for x in g.liste(g.ref(o[7])):
                visite(x, m, opaque, r, vus)

    enfants = g.liste(g.ref(g.ref(info[5])[7]))
    assemblage = all(e[2] == "sceneGraph" for e in enfants)      # several scenes gathered in one file, or only one
    resultat = []
    for groupe in [[e] for e in enfants] if assemblage else [enfants]:
        r, vus = {"pompes": set(), "boucles": set(), "noeuds": [], "pieces": 0, "points": [], "pleins": []}, [0]
        for e in groupe:
            visite(e, scene.IDENTITE, True, r, vus)
        r["duree"] = max(vus) / 1e9
        r["pompes"] = (*sorted(r["pompes"]), -1, -1)[:2]
        teintes = [scene._suite(g, s[7], 4) for s in scene.couleurs_de(g, set(r["pompes"]))]
        change = lambda quoi: any(abs(x - y) > .02 for v in teintes for t in v for x, y in zip(t[quoi], v[0][quoi]))
        r["clignote"] = change(slice(3)) and not change(slice(3, 4))
        resultat.append(r)
    return resultat


def couche(p):
    """(fixed to the screen, drawn with the stage): just in front of the origin, within what a camera sees, it is made for the screen;
    wider than the scene, or with solid pieces over a large part of it, it is part of the stage"""
    axes = list(zip(*p["points"])) or [(0,)] * 3
    x, y, z = (sorted(a)[len(a) // 2] for a in axes)
    if max(axes[2]) < 1 and -14 < z and max(abs(x), abs(y)) <= abs(z) + .3:
        return 1, 0
    large = lambda points: max((max(a) - min(a) for a in zip(*points)), default=0)
    return 0, int(large(p["pleins"]) > 19 or large(p["points"]) > 130)


def fin(k, i, p, place):
    """What effect i (from 1) does at the end of its duration: 1 it goes away, 2 it waits for the script, its colors stopped, 3 they start over"""
    trop = laisses(k).get(i, 0) - p["duree"]             # how long the script leaves it after that
    fixe = p["pompes"][0] < 0                            # no animated colors: nothing fades it out
    if (k, i) in UNE_FOIS | INVISIBLES:
        return 1
    if place == (1, 0) and fixe and p["pieces"] == 1 and "texture" in p["boucles"] and trop > .01:
        return 1                                         # a veil, that would come back over the scene; snow and petals have several pieces
    if p["duree"] and .05 < trop < 1 and ("movement" in p["boucles"] or fixe and place == (0, 0)):
        return 1                                         # just too long, by more than an image: it would start again, or stay in the scene
    return 3 if p["clignote"] and trop > p["duree"] else 2      # 3: lights that stay on much longer than their duration


def objet(k, decor, noeud, fichier=None):
    """A node named after a file (ef_candle00: ef_candle.igb) expects that object"""
    m = re.fullmatch(r"((ef|obj)_\w+?)_?(\d\d)?", noeud)
    if not m:
        return None
    f = fichier or next((x for x in (noeud + ".igb", m[1] + ".igb", m[1] + "AB"[int(m[3] or 0) // 2 % 2] + ".igb") if x in RANGS), None)
    if m[1] == "obj_map":
        f = SOIR.get(decor, f)
    face = re.match("ef_(light(?!line)|pointlight)|obj_sun", noeud)     # a round glow faces the eye, a candle turns on its base
    return f and {"decor": decor, "fichier": f, "noeud": noeud, "panneau": 3 if face else 0 if m[2] == "ef" else None,
                  "hasard": "candle" in noeud or "kertain" in noeud}


@functools.lru_cache(None)
def chanson(k):
    b = base(k)
    n = f"{b + 1:02}"
    son = next(r for r, x in SONS.items() if x == f"BGM_{n}.aix") if k == b else CHANTEES[k - BASES][2]
    fond = f"field_pv_{n}.igb" if f"field_pv_{n}.igb" in RANGS else None
    danse = f"song{n}_anim_bod" if f"song{n}_anim_bod" in RANGS else "songSG_anim_bod"
    if b in dessins():
        prises = ["sgc00_00_00.igb", None]
        decors = [x for x in DONNEES.values() if re.fullmatch(dessins()[b] + r"_99_\d\d\.png", x)]
    else:
        prises = [f"{cameras()[b]}{i}.igb" for i in (0, 1)]
        decors = [] if fond else [concerts()[b]]
    fichier = fond or next((x for x in decors if x.endswith(".igb")), None)
    d = parties(fichier) if fichier else []
    if len(d) == 1:
        fond, decors = None, [fichier]
    objets = [o for i, p in enumerate(d) for n0 in p["noeuds"] if (o := objet(b, i if fond else 0, n0))]
    effets = []
    for i, p in enumerate(parties(f"pve_{n}.igb"), 1):
        place = (1, 0) if (b, i) in A_L_ECRAN else couche(p)
        effets.append((fin(b, i, p, place), *place, *p["pompes"], 0 if (b, i) in INVISIBLES else p["duree"]))
    return {"nom": interface.nom_en_image(k), "tempo": tempo(b), "son": SONS[son], "fond": fond,
            "fonds": [(*p["pompes"], p["duree"]) for p in d] if fond else [], "decors": decors,
            "clic": CLICS[0], "costume": VARIANTES[k][1] if k in VARIANTES else 0, "danse": danse, "danse_no": RANGS[danse],
            "cameras": prises, "script": f"pv_{n}_easy.dsc", "effets": effets, "objets": objets, "etoiles": etoiles(b)}


def paroles(k):
    """Its lyrics, by their numbers in the script, if the person or their image gives them"""
    import paroles      # which needs this module
    return paroles.lignes(k)


if __name__ == "__main__":
    for k in range(NOMBRE):
        c = chanson(k)
        print(k + 1, *(f"{x}={c[x]}" for x in ("tempo", "son", "script", "danse", "cameras", "fond", "etoiles")), *c["decors"][:1],
              len(c["effets"]), "effects", [(o["decor"], o["noeud"], o["fichier"]) for o in c["objets"][:6]])
