# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Songs added to the game: a text sheet in perso/ becomes a music file, three levels and a staging.

  python -I -X utf8 perso.py [name]   checks the sheets and sums up their levels
  python -I -X utf8 editeur.py        the numbers of the dances and of the stages, with the names of their files
The files for the PS2 (perNN.pak, perNN.mus) are made with fabriquer.py perso:NN son:NN.

The sheet: lines "field value", then parts. "#" starts a comment. Its words are French; their meaning is given here.
Fields: numero (1 to 16, its own), titre (title), artiste (artist), musique (audio file), bpm, mesures (number of bars), etoiles (stars of the three
  levels); if needed, debut (seconds removed from the start of the audio file, for the first beat to fall at zero), volume (in decibels),
  fin BAR.BEAT (where the screen goes dark), and those explained further down.
  [scene]   bar[.beat] decor N, or NAME of a stage of ours | image N of the gallery | danse N [temps T: beats per turn, or vitesse X: speed]
            | visage N [MOUTH]: 0 sad, 1 laughing eyes, 2 eyes squeezed shut, 3 surprised, 4 wink, 5 angry, 13 at rest, 14 eyes closed,
              shades between 6 and 12 | miku cache or montre (hidden, shown) | chance debut or fin (start or end of the Chance Time)
            | bouche, then eight half-beats: A I U E vowels, R laugh, C upset, N closed, . same (after visage: one letter, or 0 to 6)
            | camera libre EYE TARGET [puis EYE TARGET] [penche A [B]] [doux] [tourne [DEGREES]] [N temps]
              three numbers per point; Miku at 0 0 0, 7.3 tall, turned toward +z; puis: where the view goes, in N beats or until the next camera;
              penche: tilted, by A then B degrees; doux: starts and stops gently; tourne: in an arc around the target, the shortest way or by
              so many degrees (positive: toward Miku's left)
            | ailes ouvre, bat, repos, ferme or cache (wings: open, beat, rest, close, hide) | aureole montre or cache (halo)
            | effet NAME [X Y Z] or effet NAME fin (end) | envol HEIGHT [N temps] [fixe] (she takes off; fixe: the camera does not follow her)
              (ailes bat and repos wait for the end of the movement under way, 4 beats in flight, 8 at rest: write them a beat or two ahead)
            | ombre cache or montre (her shadow)      (stages of ours, effects and wings: not in the open version)
  [easy] [normal] [hard]   bar, then four groups of four sixteenth notes, then a figure
     o circle, x cross, t triangle, c square, . nothing. Example: 5 o... o... o.o. o... bas-d>
     chords: a triangle and square, b circle and cross, v triangle and cross, h square and circle, q all four
     < slide to the left, > to the right (shoulder buttons, arrows or stick); - hold what has just started
"decale BAR[.BEAT] N, ...": from there on, everything falls N sixteenth notes later (a piece cut again by hand).
"vol 6 5 4": beats between the arrival of a note on the screen and its press, for easy, normal and hard (4 everywhere otherwise).
"costume 28": her outfit, as long as the player keeps the original one (numbers: outils/costumes.py).
"base NAME" takes over the sheet NAME.txt: music, staging and fields, except what is written here.
Figures: bas haut milieu (lines at the bottom, at the top, in the middle), monte descend (diagonals, up and down), arc bol (half circles),
  zig (zigzag); -g or -d: left or right half of the screen; > or <: direction. 48 pixels per beat, as in the levels of the game.
Pictures: NAME.png (128 x 64) is its thumbnail, NAME_titre.png (480 x 80) its title. With a complete FFmpeg, the thumbnail can have any size,
  and the missing pictures are written with the fonts of Windows. The small FFmpeg of the tool only reads mp3 files.
"""
import math
import os
import struct
import subprocess
import sys
import tempfile

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins
import chambre
import dsc
import editeur
import exporter_ps2
import interface
import musique
import png
import polices
try:
    import magie
except ImportError:     # no stages, effects or wings of ours in this version: only what comes from the disc
    class magie:
        PREMIER, DECORS = 1000, {}
        continu = staticmethod(lambda nom: False)

DOSSIER = os.environ.get("FABRIQUE_CHANSONS") or os.path.join(chemins.PROJET, "perso")
NIVEAUX = ["easy", "normal", "hard"]
BOUTONS = "toxc<>"                 # triangle, circle, cross, square, slides: order of the scripts
ACCORDS = {"a": [(0, 0, -23), (3, 0, 23)], "b": [(1, 0, -23), (2, 0, 23)], "v": [(0, 0, -30), (2, 0, 30)], "h": [(3, -23, 0), (1, 23, 0)],
           "q": [(0, 0, -31), (1, 31, 0), (2, 0, 31), (3, -31, 0)]}   # button, offset from the place in the figure
BOUCHES = [*"AIURCEN"]             # in the order of the numbers
MONTRE = {"cache": 0, "montre": 1}
NOTES_MAX = 24                     # on the screen, to stay readable (48 in notes.c)
PIXELS, VOL = 48, 4                # per beat; flight of the notes, in beats, when the sheet does not say
F_DECOR, F_MIKU, F_CAMERA, F_VISAGE, F_DANSE = range(5)     # at the same time, the script gives them in this order
DECORS_MAX, DANSES_MAX = 20, 30    # per song (formats.h)
SECONDE = 100000
DISTANCE, AMPLITUDE, ONDULATIONS = dsc.trajectoire()     # flight of the notes, the same as in the game's songs


# ---- reading ----
def lire(chemin):
    f = {"nom": os.path.splitext(os.path.basename(chemin))[0], "scene": [], "niveaux": [[], [], []], "fiches": [chemin]}  # fiches: this one and its bases
    f["image"] = f["nom"]
    partie = None
    for i, l in enumerate(open(chemin, encoding="utf-8").read().splitlines(), 1):
        mots = l.split("#")[0].split()
        if not mots:
            continue
        try:
            if mots[0].startswith("["):
                partie = mots[0].strip("[]")
                assert partie == "scene" or partie in NIVEAUX, "unknown part"
            elif mots[0] == "base":
                b = lire(os.path.join(os.path.dirname(chemin), mots[1] + ".txt"))
                f = {**b, "nom": f["nom"], "niveaux": f["niveaux"], "fiches": f["fiches"] + b["fiches"]}
            elif partie is None:
                f[mots[0]] = " ".join(mots[1:])
            elif partie == "scene":
                m, _, t = mots[0].partition(".")
                f["scene"].append((int(m), float(t or 1) - 1, mots[1], mots[2:]))
            else:
                cases = "".join(mots[1:5])
                assert len(cases) == 16 and all(c in BOUTONS + ".-" or c in ACCORDS for c in cases), "four groups of four characters are needed"
                f["niveaux"][NIVEAUX.index(partie)].append((int(mots[0]), cases, mots[5] if len(mots) > 5 else "bas-d>"))
        except (AssertionError, ValueError, IndexError) as e:
            raise SystemExit(f"{chemin}, line {i}: {e}\n  {l}")
    f["numero"], f["bpm"], f["mesures"] = int(f["numero"]), int(f["bpm"]), int(f["mesures"])
    if isinstance(f.get("decale", ""), str):
        sauts = [x.split() for x in f.get("decale", "").split(",") if x.strip()]
        f["decale"] = [(4 * int(m.partition(".")[0]) - 5 + int(m.partition(".")[2] or 1), int(n)) for m, n in sauts]  # (beat, sixteenth notes)
    if isinstance(f["etoiles"], str):
        f["etoiles"] = [int(x) for x in f["etoiles"].split()]
    if not isinstance(f.get("vol"), list):
        f["vol"] = [int(x) for x in f.get("vol", f"{VOL} {VOL} {VOL}").split()]
    return f


def fiches():
    """All the added songs, by number"""
    noms = [n for n in os.listdir(DOSSIER) if n.endswith(".txt")] if os.path.isdir(DOSSIER) else []
    r = sorted((lire(os.path.join(DOSSIER, n)) for n in noms), key=lambda f: f["numero"])
    assert len({f["numero"] for f in r}) == len(r), "two added songs have the same number"
    return r


def fiche(numero):
    return next(f for f in fiches() if f["numero"] == numero)


def secondes(f, t):
    """Time of beat t of the music (0: start of bar 1)"""
    return (t + sum(n / 4 for d, n in f["decale"] if t >= d)) * 60 / f["bpm"]


# ---- notes ----
def figure(nom, t):
    """Place of a note t beats after the start of its bar -> x, y, angle (where it comes from, 0 = from above), wave"""
    forme, sens = nom[:-1].split("-")
    s = 1 if nom[-1] == ">" else -1
    onde = ONDULATIONS * s
    gauche = {"g": 0, "d": 192}[sens]
    droit = lambda pas: gauche + (60 + pas * t if s > 0 else 228 - pas * t)
    if forme in ("bas", "milieu", "haut"):
        y = {"bas": 192, "milieu": 144, "haut": 52}[forme]
        return droit(PIXELS), y, (-12 if y > 136 else -168) * s, onde
    if forme in ("monte", "descend"):
        k = 1 if forme == "monte" else -1
        return droit(41.6) + 8 * s, 136 + k * (46 - 24 * t), -50 * s * k, onde
    if forme in ("arc", "bol"):
        a = PIXELS * t / 61.1
        x, h = gauche + 144 - s * 61.1 * math.cos(a), 61.1 * math.sin(a)
        return x, 118 - h if forme == "arc" else 134 + h, (-168 if forme == "arc" else -12) * s, onde
    if forme == "zig":
        k = t % 2
        return droit(41.6) + 8 * s, 192 - 24 * (k if k < 1 else 2 - k), -12 * s, onde
    raise SystemExit(f"unknown figure: {nom}")


def notes(f, niveau):
    """[(beat since the start, button, x, y, angle, wave, beats to hold)]; the notes of a chord follow each other"""
    r, dernieres = [], []
    for m, cases, nom in sorted(f["niveaux"][niveau]):
        for i, c in enumerate(cases):
            if c == "-":
                assert dernieres, f"{f['nom']}, bar {m}: nothing to hold"
                for n in dernieres:
                    n[6] += 1 / 4
                continue
            dernieres, t = [], 4 * (m - 1) + i / 4
            if c == ".":
                continue
            suivante = next((j - i for j in range(i + 1, 16) if cases[j] not in ".-"), 16)
            x, y, angle, onde = figure(nom, i / 4 + (.7 if c == "q" and suivante >= 8 else 0))  # the four of them take some room
            if c == "q" and suivante < 8:       # what follows comes soon: they stand beside the line
                y += -55 if y > 136 else 55
            if c in "<>":           # it comes in horizontally, away from the line of the notes
                dernieres = [[t, BOUTONS.index(c), x, y + (-42 if y > 136 else 42), 90 if c == "<" else -90, 0, 0]]
            elif c in ACCORDS:      # the notes fly in formation
                haut = max(-dy for _, _, dy in ACCORDS[c])
                cote = max(dx for _, dx, _ in ACCORDS[c])
                x, y = min(max(x, 25 + cote), 455 - cote), min(max(y, 29 + haut), 227 - haut)
                dernieres = [[t, b, x + dx, y + dy, angle, onde, 0] for b, dx, dy in ACCORDS[c]]
            else:
                dernieres = [[t, BOUTONS.index(c), x, y, angle, onde, 0]]
            r += dernieres
    return [tuple(n) for n in r]


def verifier(f):
    """Sums up each level and points out what could not be played"""
    for k, nom in enumerate(NIVEAUX):
        n, vol = notes(f, k), f["vol"][k]
        if not n:
            print(f"   {nom}: empty")
            continue
        soucis = [f"bar {int(n[0][0] / 4) + 1}: no time to see it coming"] if n[0][0] < vol else []
        if n[-1][0] > 4 * f["mesures"]:
            soucis.append("a note after the end")
        pire = 0
        for i, a in enumerate(n):
            vues = [b for b in n[i + 1:] if b[0] - a[0] < vol]
            pire = max(pire, len(vues) + 1)
            mesure = int(a[0] / 4) + 1
            for b in vues:
                if b[0] > a[0] and math.hypot(a[2] - b[2], a[3] - b[3]) < min(20, 47 * (b[0] - a[0])):
                    soucis.append(f"bars {mesure} and {int(b[0] / 4) + 1}: two notes on top of each other")
                if b[1] == a[1] and a[0] < b[0] < a[0] + a[6] + .2:
                    soucis.append(f"bar {mesure}: the same button is still held")
            if not (24 <= a[2] <= 456 and 28 <= a[3] <= 228):
                soucis.append(f"bar {mesure}: out of the screen")
        if pire > NOTES_MAX:
            soucis.append(f"{pire} notes on the screen")
        dates = [x[0] for x in n]
        accords = len({t for t in dates if dates.count(t) > 1})
        print(f"   {nom:6}: {len(n)} notes, {len(set(dates)) / f['mesures']:.1f} presses per bar, {pire} on the screen at most, "
              f"{' '.join(f'{b}:{sum(x[1] == i for x in n)}' for i, b in enumerate(BOUTONS))}, {accords} chords, "
              f"{len({x[0] for x in n if x[6]})} held")
        for s in dict.fromkeys(soucis):
            print("      !", s)


def chemin(a, n):
    """A free camera for n half-beats -> [(half-beat, duration, start, end)]: a single line, or one per beat if it turns or eases"""
    a, angle, mou = list(a), None, "doux" in a
    if mou:
        a.remove("doux")
    if "tourne" in a:
        i = a.index("tourne")
        angle = 0
        if i + 1 < len(a) and a[i + 1] != "penche":
            angle = float(a.pop(i + 1))
        a.pop(i)
    _, de, vers = libre(a)
    if (angle is None and not mou) or n < 2:
        return [(0, n, de, vers)]
    polaire = lambda v: (math.atan2(v[0] - v[3], v[2] - v[5]), math.hypot(v[0] - v[3], v[2] - v[5]))
    (a0, r0), (a1, r1) = polaire(de), polaire(vers)
    a1 = a0 + math.radians(angle) if angle else a0 + (a1 - a0 + math.pi) % (2 * math.pi) - math.pi
    def vue(p):
        p = p * p * (3 - 2 * p) if mou else p
        v = [x + (y - x) * p for x, y in zip(de, vers)]
        if angle is not None:
            t, r = a0 + (a1 - a0) * p, r0 + (r1 - r0) * p
            v[0], v[2] = v[3] + r * math.sin(t), v[5] + r * math.cos(t)
        return tuple(v)
    pas = 2 if n > 6 else 1
    bouts = [*range(0, n, pas), n]
    return [(x, y - x, vue(x / n), vue(y / n)) for x, y in zip(bouts, bouts[1:])]


def libre(a):
    """EYE TARGET [puis EYE TARGET] [penche A [B]] -> duration, 9 floats for the start, 9 for the end (eye, target, up)"""
    roulis = [0, 0]
    if "penche" in a:
        i = a.index("penche")
        roulis = [float(x) for x in a[i + 1:]]
        roulis, a = [roulis[0], roulis[-1]], a[:i]
    i = a.index("puis") if "puis" in a else len(a)
    de = [float(x) for x in a[:i]]
    vers = [float(x) for x in a[i + 1:]] or de
    assert len(de) == len(vers) == 6, "camera libre: six numbers per view"
    def haut(v, r):                             # tilted by r degrees around the axis of the view
        z = [v[k] - v[3 + k] for k in range(3)]
        n = math.hypot(z[0], z[2]) or 1
        x = [z[2] / n, 0, -z[0] / n]
        r = math.radians(r)
        return [x[k] * math.sin(r) + (k == 1) * math.cos(r) for k in range(3)]
    return 0, tuple(de + haut(de, roulis[0])), tuple(vers + haut(vers, roulis[1]))


# ---- staging ----
class Clip:
    def __init__(self, f):
        self.f = f
        self.demi = 30 / f["bpm"]               # half a beat, the step of the staging
        self.decors, self.danses = [], [0]      # what the clip loads; the script names them by their place (dance 0: at rest)
        self.familles = [{} for _ in range(5)]  # {half-beat: words of the script}
        self.hors = []                          # (beat, rank, words): what is not stored by half-beats
        self.effets, self.continus, self.ailes = [], [], False     # effects, in the order of their first start; those to be stopped
        self.ligne = None
        try:
            self.composer(f)
        except (AssertionError, IndexError, KeyError, ValueError, ZeroDivisionError) as e:
            if not self.ligne:                  # not the fault of the sheet
                raise
            m, _, quoi, a = self.ligne
            raise SystemExit(f"{f['nom']}, bar {m}, {' '.join([quoi, *a])}: badly written, see the top of perso.py ({e})")

    def composer(self, f):
        """The lines of [scene], in the order of the music"""
        cameras = editeur.cameras()
        duree_danse = exporter_ps2.durees_danses(os.path.join(chemins.SORTIE, "danses.dan"))
        suite = sorted((s for s in f["scene"] if s[2] == "camera"), key=lambda s: s[:2])
        arretes = {" ".join(s[3][:-1]) for s in f["scene"] if s[2] == "effet" and s[3][-1:] == ["fin"]}
        tetes, levres = {}, {}                  # half-beat -> expression, mouth
        def numero(chose, mot, premier, fin, autre=""):
            if fin <= premier:
                raise SystemExit(f"{f['nom']}, bar {m}, {chose} {mot}: no numbers here, write it with \"{chose} libre\" (see the top of perso.py)")
            if not mot.isdecimal() or not premier <= int(mot) < fin:
                raise SystemExit(f"{f['nom']}, bar {m}, {chose} {mot}: a number from {premier} to {fin - 1} is needed{autre} (list: editeur.py)")
            return int(mot)
        for s in sorted(f["scene"], key=lambda s: s[:2]):
            self.ligne = m, t, quoi, a = s
            cas = round(8 * (m - 1) + 2 * t)
            if quoi in ("decor", "image"):
                nom = " ".join(a)
                if quoi == "image":
                    n = editeur.DECORS_3D - 1 + numero(quoi, nom, 1, editeur.N_DECORS - editeur.DECORS_3D + 1)
                elif nom in magie.DECORS:
                    n = magie.PREMIER + list(magie.DECORS).index(nom)
                else:
                    n = numero(quoi, nom, 0, editeur.DECORS_3D, ", or the name of a stage of magie.py")
                self.poser(F_DECOR, cas, 15, -1, 14, self.place(self.decors, n) + 1)
            elif quoi == "danse":
                vitesse, par = 1, None
                if len(a) > 2 and a[-2] in ("temps", "vitesse"):
                    vitesse, par, a = float(a[-1]), a[-2], a[:-2]
                n = numero(quoi, " ".join(a), 0, editeur.N_DANSES)
                if par == "temps":              # so many beats of the music per turn of the dance
                    vitesse = duree_danse[n] / (vitesse * 60 / f["bpm"])
                main_g, main_d = editeur.mains(n)
                self.poser(F_DANSE, cas, 27, self.place(self.danses, n), int(vitesse * 1000), 20, 0, main_g, 20, 1, main_d)
            elif quoi == "camera":
                fin = [round(8 * (s2[0] - 1) + 2 * s2[1]) for s2 in suite if s2[:2] > s[:2]]
                n = (fin[0] if fin else 8 * f["mesures"]) - cas
                if len(a) > 2 and a[-1] == "temps":
                    n = min(n, round(2 * float(a[-2])))
                    a = a[:-2]
                for debut, duree, de, vers in chemin(a[1:], n) if a[0] == "libre" else [(0, n, *cameras[numero(quoi, " ".join(a), 0, len(cameras))][2:])]:
                    self.poser(F_CAMERA, cas + debut, 31, int(duree * self.demi * 1000), *(int(x * 1000) for x in de + vers))
            elif quoi == "visage":
                tetes[cas] = numero(quoi, a[0], 0, editeur.EXPRESSIONS)
                if len(a) > 1:
                    levres.setdefault(cas, BOUCHES.index(a[1]) if a[1] in BOUCHES else
                                      numero("bouche", a[1], 0, editeur.BOUCHES, f", or a letter of {''.join(BOUCHES)}"))
            elif quoi == "bouche":
                assert {*"".join(a)} <= {*BOUCHES, "."}, f"the letters are {''.join(BOUCHES)}, and the dot"
                levres.update((cas + i, BOUCHES.index(c)) for i, c in enumerate("".join(a)) if c != ".")
            elif quoi == "miku":
                self.poser(F_MIKU, cas, 4, MONTRE[a[0]])
            elif quoi == "chance":
                self.hors.append((4 * (m - 1) + t, 5, (26, {"debut": 1, "fin": 3}[a[0]])))
            elif quoi in ("ailes", "aureole"):
                self.ailes = True
                mots = (34, {"cache": 0, "ouvre": 1, "repos": 1, "bat": 2, "ferme": 3}[a[0]], -1) if quoi == "ailes" else (34, -1, MONTRE[a[0]])
                self.hors.append((4 * (m - 1) + t, 2, mots))
            elif quoi == "effet":
                fin, place = a[-1] == "fin", [float(x) for x in a[-3:]] if len(a) > 3 else [0, 0, 0]
                nom = " ".join(a[:-1] if fin else a[:-3] if len(a) > 3 else a)
                i, poignee = self.place(self.effets, nom) + 1, 0
                if nom in arretes or magie.continu(nom):
                    poignee = self.place(self.continus, nom) + 1
                    assert poignee <= 8, "eight effects to stop at most"
                self.hors.append((4 * (m - 1) + t, 1 if fin else 2, (11, poignee) if fin else (9, i, *(round(1000 * x) for x in place), poignee)))
            elif quoi == "envol":
                n = float(a[a.index("temps") - 1]) if "temps" in a else 0
                self.hors.append((4 * (m - 1) + t, 2, (35, round(1000 * float(a[0])), round(n * 60000 / f["bpm"]), int("fixe" not in a))))
            elif quoi == "ombre":
                self.hors.append((4 * (m - 1) + t, 2, (5, MONTRE[a[0]])))
            else:
                raise ValueError("unknown word")
        tete, bouche = 13, BOUCHES.index("N")   # the face at rest
        for cas in sorted({*tetes, *levres}):
            tete, bouche = tetes.get(cas, tete), levres.get(cas, bouche)
            self.poser(F_VISAGE, cas, 30, tete, bouche)

    def place(self, liste, n):
        if n not in liste:
            liste.append(n)
        return liste.index(n)

    def poser(self, famille, cas, *mots):
        self.familles[famille][cas] = mots

    def fichier(self):
        """clip.dat: ClipFichier (ps2/src/formats.h)"""
        if len(self.decors) > DECORS_MAX or len(self.danses) > DANSES_MAX:
            raise SystemExit(f"{self.f['nom']}: {len(self.decors)} stages and {len(self.danses) - 1} dances, for {DECORS_MAX} and {DANSES_MAX - 1} at most")
        places = (self.decors + [-1] * DECORS_MAX)[:DECORS_MAX] + (self.danses + [-1] * DANSES_MAX)[:DANSES_MAX]
        return struct.pack(f"<4sI{len(places)}h", b"CLP1", 8 + 2 * len(places), *places)

    def script(self, notes, vol=VOL):
        """The staging and these notes, in the format of the songs of the game"""
        date = lambda temps: round(secondes(self.f, temps) * SECONDE)
        depart = min([0] + [date(n[0]) - round(vol * 60 / self.f["bpm"] * SECONDE) for n in notes])      # the flight time is read before the first note
        r = [(depart, -2, (28, self.f["bpm"], vol - 1)), (0, -1, (25,))]      # the rest of the start is set by pv_debut (pv.c)
        r += [(date(cas / 2), rang, mots) for rang, x in enumerate(self.familles) for cas, mots in x.items()]
        for t, bouton, x, y, angle, onde, tenue in notes:
            duree = round(tenue * 60 / self.f["bpm"] * 1000)
            r.append((date(t) - round(vol * 60 / self.f["bpm"] * SECONDE), 9, (6, bouton | duree << 8, round(x * 1000), round(y * 1000),
                                                                             round(angle * 1000), DISTANCE, AMPLITUDE if onde else 0, onde)))
        r += [(date(t), rang, mots) for t, rang, mots in self.hors]
        m, t = map(int, self.f.get("fin", f"{self.f['mesures'] + 1}.1").split("."))
        r.append((date(4 * (m - 1) + t - 1), 10, (32, 0)))
        s, avant = [], None
        for t, _, mots in sorted(r, key=lambda e: e[:2]):
            if t != avant:
                s += [1, t]
                avant = t
            s += mots
        return struct.pack(f"<{len(s)}i", *s)


# ---- images ----
GRASSES = ["seguibli.ttf", "YuGothB.ttc", "meiryob.ttc", "msgothic.ttc"]  # Segoe UI Black, then Japanese fonts


def masque(texte, corps, l, h, contour=0):
    """Text drawn in the middle of l x h, smaller if it does not fit -> how much of each point is covered, 0 to 255 (complete ffmpeg)"""
    r = polices.morceaux(texte, GRASSES)
    large = sum(x[2] for x in r)
    corps = int(min(corps, (l - 14) / large))
    x, y, filtre = (l - large * corps) / 2, h / 2 + .36 * corps, []
    with tempfile.TemporaryDirectory() as d:
        for i, (police, t, pas) in enumerate(r):
            with open(os.path.join(d, f"t{i}.txt"), "w", encoding="utf-8") as sortie:
                sortie.write(t)
            police = os.path.join(polices.DOSSIER, police).replace("\\", "/").replace(":", "\\:")
            filtre.append(f"drawtext=fontfile='{police}':textfile=t{i}.txt:expansion=none:fontsize={corps}:fontcolor=white:borderw={contour}:"
                          f"bordercolor=white:x={x:.0f}:y={y:.0f}:y_align=baseline")
            x += pas * corps
        filtre = ",".join(filtre)
        subprocess.run([chemins.FFMPEG, "-v", "error", "-f", "lavfi", "-i", f"color=black:s={l}x{h}", "-vf", filtre, "-frames:v", "1", "-pix_fmt", "rgba",
                        "-y", "t.png"], cwd=d, check=True, **chemins.SANS_FENETRE)
        return png.lire(os.path.join(d, "t.png"))[2][::4]


def poser(px, l, x0, y0, lm, m, couleur):
    """Paints a mask; couleur(x, y) -> RGB. On transparent points, the color is laid as it is"""
    for i, a in enumerate(m):
        if not a:
            continue
        x, y = i % lm, i // lm
        o = 4 * ((y0 + y) * l + x0 + x)
        if not 0 <= x0 + x < l or not 0 <= o < len(px):
            continue
        c, b = couleur(x, y), px[o + 3]
        f = a + b * (255 - a) // 255
        for k in range(3):
            px[o + k] = min(255, (c[k] * a * 255 + px[o + k] * b * (255 - a)) // (255 * f))
        px[o + 3] = f


def bandeau(f):
    """Title and artist, 480 x 80 on a transparent background: NAME_titre.png if it exists, because the tool's small ffmpeg cannot write text"""
    image = os.path.join(DOSSIER, f["nom"] + "_titre.png")
    if os.path.exists(image):
        return png.lire(image)[2]
    px, titre = bytearray(4 * 480 * 80), f["titre"]
    poser(px, 480, 3, 3 - 5, 480, masque(titre, 52, 480, 66, 3), lambda x, y: (40, 6, 40))
    poser(px, 480, 0, -5, 480, masque(titre, 52, 480, 66, 3), lambda x, y: (236, 48, 132))
    poser(px, 480, 0, -5, 480, masque(titre, 52, 480, 66), lambda x, y: (255, 255 - y, 255 - y // 3))
    poser(px, 480, 1, 59, 480, masque(f["artiste"], 15, 480, 20), lambda x, y: (40, 6, 40))
    poser(px, 480, 0, 58, 480, masque(f["artiste"], 15, 480, 20), lambda x, y: (255, 255, 255))
    return px


def carte(numero, sortie):
    """depart.pln: the start screen the game gives to the songs of the player, in our colors and with our title"""
    f = fiche(numero)
    l, h, px = png.lire(chambre.fichier(1067))
    px = bytearray(px)
    haut, bas = ((70, 30, 90), (225, 60, 130))   # from purple to pink
    for y in range(272):
        for x in range(480):
            o = 4 * (y * l + x)
            v = min(255, sum(px[o:o + 3]) * 5 // 6)
            t = (x + 2 * y) / (480 + 544)
            px[o:o + 3] = bytes(min(255, 24 + v * int(a + (b - a) * t) // 190) for a, b in zip(haut, bas))
    b = bandeau(f)                              # in place of the original title
    for y in range(80):
        px[4 * l * (272 + y):4 * (l * (272 + y) + 480)] = b[4 * 480 * y:4 * 480 * (y + 1)]
    ind, pal = exporter_ps2.reduire(bytes(px))
    interface.ecrire(sortie, l, h, ind, pal, interface.lire_decoupe(chambre.fichier(1066)))


def vignettes(sortie):
    """vignette3.pln: one 128 x 64 picture per added song, stored by number; perso/NAME.png if it exists"""
    f = fiches()
    n = max([x["numero"] for x in f], default=1)
    px = bytearray(b"\x28\x10\x30\xff" * (128 * 64 * n))
    for x in f:
        image = os.path.join(DOSSIER, x["image"] + ".png")
        if os.path.exists(image) and png.lire(image)[:2] == (128, 64):
            px[4 * 128 * 64 * (x["numero"] - 1):4 * 128 * 64 * x["numero"]] = png.lire(image)[2]
        elif os.path.exists(image):
            with tempfile.TemporaryDirectory() as d:
                subprocess.run([chemins.FFMPEG, "-v", "error", "-i", image, "-vf", "scale=128:64:force_original_aspect_ratio=increase:flags=area,crop=128:64",
                                "-pix_fmt", "rgba", "-y", os.path.join(d, "v.png")], check=True, **chemins.SANS_FENETRE)
                v = png.lire(os.path.join(d, "v.png"))[2]
            px[4 * 128 * 64 * (x["numero"] - 1):4 * 128 * 64 * x["numero"]] = v
        else:
            poser(px, 128, 0, 64 * (x["numero"] - 1), 128, masque(x["titre"], 26, 128, 64), lambda *_: (255, 255, 255))
    ind, pal = exporter_ps2.reduire(bytes(px))
    interface.ecrire(sortie, 128, 64 * n, ind, pal, [(0, 64 * i, 128, 64) for i in range(n)])


# ---- files of the pack ----
def donnees(numero, sortie):
    """chanson.dat"""
    f, t = fiche(numero), exporter_ps2.Tampon()
    t.ajouter(bytes(48))
    titre = t.ajouter(interface.texte(f["titre"]) + b"\0")
    t.aligner(64)
    noms = Clip(f).effets
    e = t.ajouter(b"".join(magie.regle(n, f["bpm"]) for n in noms)) if noms else titre
    t.aligner(64)
    t.d[:40] = struct.pack("<4s6Ii2I", b"CHA1", len(t.d), titre, 0, titre, len(noms), e, -1, 0, int(f.get("bruit", 0)))
    open(sortie, "wb").write(t.d)


def mise_en_scene(numero, sortie):
    """clip.dat"""
    open(sortie, "wb").write(Clip(fiche(numero)).fichier())


def fichiers_de_scene(numero):
    """What its staging needs that we draw ourselves (outils/magie.py): [(file, function, arguments)]"""
    f = fiche(numero)
    c, noms = Clip(f), list(magie.DECORS)
    r = [(f"mag{n - magie.PREMIER:02}.scn", magie.decor, noms[n - magie.PREMIER], f["bpm"]) for n in c.decors if n >= magie.PREMIER]
    r += [("effets.scn", magie.effets, c.effets, f["bpm"])] if c.effets else []
    return r + ([("ailes.scn", magie.ailes, f["bpm"])] if c.ailes else [])


def script(numero, niveau, sortie):
    f = fiche(numero)
    open(sortie, "wb").write(Clip(f).script(notes(f, niveau), f["vol"][niveau]))


def son(numero, sortie):
    f = fiche(numero)
    musique.morceau(os.path.join(DOSSIER, f["musique"]), sortie, float(f.get("debut", 0)), float(f.get("volume", 0)))


if __name__ == "__main__":
    for f in fiches():
        if len(sys.argv) > 1 and f["nom"] != sys.argv[1]:
            continue
        c = Clip(f)
        c.fichier()                             # enough room for its stages and its dances?
        print(f"{f['numero']:02} {f['titre']}: {f['bpm']} BPM, {f['mesures']} bars, {len(c.decors)} stages, {len(c.danses) - 1} dances, "
              f"{sum(map(len, c.familles))} events")
        verifier(f)
