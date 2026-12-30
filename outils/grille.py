# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The grid of the level editor: start of each bar of a song, and strength of the music at each step.

  python -I -X utf8 grille.py [numbers]     summary (songs 1 to 36)
The notes of the original levels all fall on the exact tempo, counted from the start of the script: the grid is deduced from it.
File grille.dat: GRI1, bars, beats per bar, tempo, flight of a note in 1/100000 s, then the starts of the bars (one extra)
and one byte per sixteenth note: bass (4 high bits), rest of the music (4 low bits).
"""
import array
import collections
import math
import operator
import os
import struct
import subprocess
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins
import chansons
import dsc
import musique

SECONDE = 100000
SCRIPTS, SONS = chemins.SCRIPTS, chemins.SONS
VALSES = {12}         # songs (starting from 0) in triple time
PERSO = 100
CADENCE = 11025
SAUT = CADENCE // 175


def niveaux(k):
    """The three scripts of a song -> [(script time, code, parameters)]"""
    r = []
    for x in ("_easy", "_normal", "_hard"):
        t, l = 0, []
        for nom, p in dsc.lire(open(os.path.join(SCRIPTS, chansons.chanson(k)["script"].replace("_easy", x)), "rb").read())[0]:
            if nom == "TEMPS":
                t = p[0]
            else:
                l.append((t, nom, p))
        r.append(l)
    return r


def frappes(script):
    """Times of the notes, in seconds, and flight time"""
    vol, r = 2, []
    for t, nom, p in script:
        if nom == "MESURE" and p[0] > 0:
            vol = 60 / p[0] * (p[1] + 1)
        elif nom == "NOTE":
            r.append(t / SECONDE + vol)
    return r, vol


def segments(k):
    """[(start, quarter notes per minute)]: the tempo, and the places where the grid shifts"""
    s = niveaux(k)
    ecrits = [(t / SECONDE, p[0]) for t, nom, p in s[2] if nom == "MESURE"]
    menu = chansons.chanson(k)["tempo"]
    r = [(0.0, ecrits[0][1] if ecrits[0][1] == 2 * menu else menu)]
    dates = sorted({round(x, 5) for l in s for x in frappes(l)[0]})
    debuts = [t for t, _ in ecrits[1:]] + [1e9]
    bpm, suite = r[0][1], []
    for x in dates:
        if x > debuts[0] + 2.5:       # new tempo written in the script: the notes already in flight keep the old one
            bpm = ecrits[len(ecrits) - len(debuts) + 1][1]
            debuts.pop(0)
            suite = []
            r.append((None, bpm))
        t0 = r[-1][0]
        phase = lambda y, o: ((y - o) * bpm / 5 + .5) % 1 - .5      # in twelfths of a quarter note
        if t0 is not None and abs(phase(x, t0)) < .08:
            suite = []
            continue
        suite = [y for y in suite if abs(phase(y, x)) < .08] + [x]
        if len(suite) >= 12:          # the grid has really shifted
            y = suite[0]
            if t0 is None:
                r[-1] = (y, bpm)
            else:
                r.append((y, bpm))
            suite = []
    return r


def mesures(k, fin):
    """Start times of the bars, in seconds, until after the end; number of beats per bar"""
    temps = 3 if k in VALSES else 4
    seg, faciles = segments(k), [frappes(l)[0] for l in niveaux(k)]
    r = [0.0]
    for i, (t0, bpm) in enumerate(seg):
        noire = 60 / bpm
        limite = seg[i + 1][0] if i + 1 < len(seg) else fin
        if i:
            attendu = r[-1] + temps * 60 / seg[i - 1][1]       # the bar that would have followed
            if bpm == seg[i - 1][1]:                           # simple shift: the closest bar
                b = t0 + round((attendu - t0) / noire) * noire
            else:                                              # new tempo: the first beat is the one carrying the most notes
                poids = collections.Counter()
                for l in faciles:
                    for x in l:
                        if t0 - .01 <= x < limite and abs(((x - t0) / noire + .5) % 1 - .5) < .05:
                            poids[round((x - t0) / noire) % temps] += 1
                b = t0 + max(range(temps), key=lambda j: poids[j]) * noire
                while b - temps * noire > r[-1] + .5 * temps * noire:
                    b -= temps * noire
            r.append(b)
        while r[-1] + temps * noire < limite - (.5 * temps * noire if i + 1 < len(seg) else 0):
            r.append(r[-1] + temps * noire)
    r.append(r[-1] + temps * 60 / seg[-1][1])
    return r, temps, seg


# ---- the music ----
def echantillons(entree, brut=None):
    """Mono, at CADENCE"""
    p = subprocess.run([chemins.FFMPEG, "-v", "error", *(("-f", "adx", "-i", "-") if brut else ("-i", entree)), "-ac", "1", "-ar", str(CADENCE), "-f", "s16le", "-"],
                       input=brut, capture_output=True, check=True, **chemins.SANS_FENETRE)
    e = array.array("h")
    e.frombytes(p.stdout[:len(p.stdout) & ~1])
    return e


def energies(e):
    """Bass and rest of the music, every SAUT samples"""
    a = 1 - math.exp(-2 * math.pi * 170 / CADENCE)
    grave, r = 0.0, ([], [])
    for i in range(0, len(e) - SAUT, SAUT):
        b = h = 0.0
        for x in e[i:i + SAUT]:
            grave += a * (x - grave)
            x -= grave
            b += grave * grave
            h += x * x
        r[0].append(math.log1p(math.sqrt(b / SAUT) / 40))
        r[1].append(math.log1p(math.sqrt(h / SAUT) / 40))
    return r


def forces(bandes, debuts, temps):
    """How much energy each sixteenth note gains over the moment before, from 0 to 15"""
    pas, r = 4 * temps, []
    for l in bandes:
        f = []
        for a, b in zip(debuts, debuts[1:]):
            for p in range(pas):
                i = round((a + (b - a) * p / pas) * CADENCE / SAUT)
                ici, avant = l[max(0, i - 1):i + 8] or [0], l[max(0, i - 12):max(1, i - 2)] or [0]
                f.append(max(0, max(ici) - sum(avant) / len(avant)))
        haut = sorted(f)[int(len(f) * .96)] or 1
        r.append([min(15, round(15 * x / haut)) for x in f])
    return bytes(b << 4 | h for b, h in zip(*r))


def donnees(n):
    """-> starts of the bars, beats per bar, tempo, flight in seconds, strengths"""
    if n > PERSO:
        import perso
        f = perso.fiche(n - PERSO)
        debuts = [perso.secondes(f, 4 * i) for i in range(f["mesures"] + 2)]
        e, k = echantillons(os.path.join(perso.DOSSIER, f["musique"])), round(float(f.get("debut", 0)) * CADENCE)
        e = e[k:] if k >= 0 else array.array("h", bytes(-2 * k)) + e
        return debuts, 4, f["bpm"], f["vol"][2] * 60 / f["bpm"], forces(energies(e), debuts, 4)
    k = n - 1
    pistes = musique.pistes_adx(os.path.join(SONS, chansons.chanson(k)["son"]))
    try:
        sons = [echantillons(None, x) for x in pistes]
    except (OSError, subprocess.CalledProcessError):      # no ffmpeg: the bars anyway, without the strength of the music
        t = musique.entete_adx(pistes[0])
        sons = [array.array("h", bytes(2 * (t["total"] * CADENCE // t["cadence"])))]
    e = sons[0]
    if len(sons) > 1:
        e = list(map(operator.add, *sons[:2]))
        if e and (max(e) > 32767 or min(e) < -32768):
            e = [max(-32768, min(32767, x)) for x in e]
        e = array.array("h", e)
    debuts, temps, seg = mesures(k, len(e) / CADENCE)
    return debuts, temps, chansons.chanson(k)["tempo"], frappes(niveaux(k)[2])[1], forces(energies(e), debuts, temps)


def grille(n, sortie):
    debuts, temps, tempo, vol, f = donnees(n)
    d = struct.pack("<4s4I", b"GRI1", len(debuts) - 1, temps, tempo, round(vol * SECONDE)) + struct.pack(f"<{len(debuts)}i", *(round(x * SECONDE) for x in debuts)) + f
    open(sortie, "wb").write(d.ljust(-(-len(d) // 16) * 16, b"\0"))


if __name__ == "__main__":
    for n in map(int, sys.argv[1:]) if sys.argv[1:] else range(1, 37):
        d, temps, seg = mesures(n - 1, 200)
        tous = sorted({round(x, 5) for l in niveaux(n - 1) for x in frappes(l)[0]})
        pire = 0
        for x in tous:
            i = max(j for j in range(len(d) - 1) if d[j] <= x + .001) if x < d[-1] else None
            if i is not None:
                p = (x - d[i]) / (d[i + 1] - d[i]) * 12 * temps
                pire = max(pire, abs(p - round(p)) * (d[i + 1] - d[i]) / 12 / temps * 1000)
        q = [collections.Counter(round((x - seg[0][0]) * seg[0][1] / 60) % m for x in frappes(niveaux(n - 1)[0])[0]) for m in (3, 4)]
        print(n, [(round(a, 3), b) for a, b in seg], temps, "beats; worst deviation", round(pire), "ms;", [[c[i] for i in range(m)] for c, m in zip(q, (3, 4))])
