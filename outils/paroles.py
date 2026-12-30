# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The lyrics on the screen. The scripts only say when to show line 1, line 2...: the words come from text files that the person fills in, or
else from the program of their image, if it can be read as it is. The tool has none of its own.

  python -I -X utf8 paroles.py      prepares the folder of these files and prints what does not fit (first: convertir.py ... travail=donnees)

The folder: "lyrics", next to the tool. If it exists, convertir.py prepares it too: for each song that has no file, an empty one with the time
of each line, and check.txt, which says what was found and what does not fit.
NN.txt or NN.lrc, in UTF-8: the words of song NN, its place in the list. After a time, [01:02.50], they go to the line shown closest to it;
without any times, each line of the file is a line on the screen, and an empty one shows nothing. Songs 33 to 36 take those of 17 and 18.
"""
import functools
import itertools
import os
import re
import sys
import unicodedata

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # first
import chansons
import interface

LARGEUR = 50        # letters that fit on a line, between the gauge and the judgements; a Japanese sign takes the room of two
ECART = 3           # seconds; a time of the file further than that from every line is not one of the song's
TAILLE = 41         # bytes of a line in the program: 40 letters or 20 Japanese signs, and a zero
SYSDIR = os.path.join(chemins.ISO, "PSP_GAME", "SYSDIR")
SIMPLES = str.maketrans({"‘": "'", "’": "'", "“": '"', "”": '"', "–": "-", "—": "-", "…": "...", "œ": "oe", "Œ": "OE", "æ": "ae", "Æ": "AE", "ß": "ss"})


@functools.lru_cache(None)
def ecrans(k):
    """[(seconds, number)]: the lines that song k shows, in order. They are the same at the three levels"""
    return [(t, p[0]) for t, nom, p in chansons.script(k) if nom == "PAROLES" and p[0] > 0]


# ---- the program of the image ----
def chercher(d):
    """{song: lines} in this program, {} if they are not there. We only know their shape: one table for each song that shows lyrics, one after the
    other in the order of the songs, with as many lines as the script asks for, and starting on a multiple of 4 bytes. One place must fit, and only one"""
    nombres = {b: max(n for _, n in ecrans(b)) for b in range(chansons.BASES) if ecrans(b)}
    motif = b"".join(b"((?:[^\\0].{%d}\\0){%d})\\0{%d}" % (TAILLE - 2, n, -TAILLE * n % 4) for n in nombres.values())
    places = re.findall(motif, d, re.S)
    couper = lambda t: [t[i:i + TAILLE].split(b"\0")[0].decode("cp932", "replace") for i in range(0, len(t), TAILLE)]
    return {b: couper(t) for b, t in zip(nombres, places[0])} if len(places) == 1 else {}


@functools.lru_cache(None)
def programme():
    """The same for the image, or None if its program is encrypted, as on the original disc: then we leave it alone"""
    d = [open(os.path.join(SYSDIR, n), "rb").read() for n in sorted(os.listdir(SYSDIR)) if n.endswith(".BIN")] if os.path.isdir(SYSDIR) else []
    clairs = [x for x in d if x[:4] == b"\x7fELF"]
    return next(filter(None, map(chercher, clairs)), {}) if clairs or not any(x[:4] == b"~PSP" for x in d) else None


# ---- the files of the person ----
def heure(t):
    c = round(100 * t)
    return f"[{c // 6000:02}:{c // 100 % 60:02}.{c % 100:02}]"


@functools.lru_cache(None)
def fichiers():
    """{song: path}; an .lrc goes before a .txt, which may still be empty"""
    noms = os.listdir(chemins.PAROLES) if os.path.isdir(chemins.PAROLES) else []
    return {int(m[1]) - 1: os.path.join(chemins.PAROLES, n) for n in sorted(noms, key=lambda n: n[-3:].lower(), reverse=True)
            if (m := re.fullmatch(r"([0-9]+)\.(txt|lrc)", n, re.I))}


def placer(texte, instants):
    """Text of a file -> the words of each line on the screen, shown at these instants, and how many were far from all of them"""
    simples, dates, heures = [], [], []
    for l in re.sub(r"<[\d:.]+>", "", texte).splitlines():      # <00:12.34>: the time of a word, in some .lrc
        if re.match(r"\s*\[[a-z#]+:", l, re.I):                 # [ti: title], [ar: artist]...
            continue
        tete, mots = re.match(r"((?:\s*\[\d+:[\d.:]+\])*)(.*)", l).groups()
        heures = [60 * int(m) + float(s) for m, s in re.findall(r"(\d+):(\d+(?:\.\d+)?)", tete)] or heures      # none: the words follow the line above
        dates += [(t, mots.strip()) for t in heures]
        simples.append(mots.strip())
    if not dates:
        return simples, 0
    r, loin = [[] for _ in instants], 0
    for t, mots in sorted(dates, key=lambda x: x[0]):
        i = min(range(len(r)), key=lambda i: abs(instants[i] - t))
        r[i].append(mots)
        loin += mots != "" and abs(instants[i] - t) > ECART
    return [" ".join(filter(None, x)) for x in r], loin


def simplifier(s):
    """The font of the game knows English and Japanese: the letters of other languages lose their accents"""
    s = interface.nettoyer(unicodedata.normalize("NFC", s.expandtabs(1)))
    s = s if any(c > "\u3000" for c in s) else s.translate(SIMPLES)

    def nu(c):
        r = "".join(x for x in unicodedata.normalize("NFKD", c) if unicodedata.category(x) not in ("Mn", "Cf"))
        return c if set(r) - set(interface.places()) else r
    return "".join(c if c in interface.places() else nu(c) for c in s)


@functools.lru_cache(None)
def fichier(k):
    """-> the lines that the person wrote for song k, by their numbers in the script ([] if there are none), and what does not fit"""
    if k not in fichiers():
        return [], []
    nom, e, places = os.path.basename(fichiers()[k]), ecrans(k) if 0 <= k < chansons.NOMBRE else [], interface.places()
    if not e:
        return [], [f"{nom}: the game shows no lyrics for a song {k + 1}"]
    try:
        with open(fichiers()[k], encoding="utf-8-sig") as f:
            mots, loin = placer(f.read().rstrip(), [t for t, _ in e])
    except (OSError, UnicodeDecodeError):
        return [], [f"{nom}: it cannot be read; save it as a text file in UTF-8"]
    r, soucis = [""] * max(n for _, n in e), []
    if loin:
        soucis.append(f"{nom}: {loin} lines are far from those of the game; are these the times of another version of the song?")
    if len(mots) > len(e):
        soucis.append(f"{nom}: {len(mots)} lines, but the song only shows {len(e)}")
    for i, ((t, n), x) in enumerate(zip(e, map(simplifier, mots)), 1):
        if absents := sorted(set(x) - set(places)):
            soucis.append(f"{nom}, line {i} {heure(t)}: not in the font of the game: {' '.join(absents)}")
        x = "".join(c if c in places else "?" for c in x)
        tient = sum(l <= LARGEUR for l in itertools.accumulate(places[c][2] for c in x))
        if tient < len(x):
            soucis.append(f"{nom}, line {i} {heure(t)}: too long, the last {len(x) - tient} characters are cut")
        r[n - 1] = x[:tient]
    return r if any(r) else [], soucis


# ---- both ----
def lignes(k):
    """The lyrics of song k, by their numbers in the script: line 1 comes first"""
    b = chansons.base(k)
    return fichier(k)[0] or fichier(b)[0] or (programme() or {}).get(b, [])


def bilan():
    """What was found, and what does not fit in the files of the person"""
    p, ecrites = programme(), [str(k + 1) for k in range(chansons.NOMBRE) if fichier(k)[0]]
    image = "encrypted program: no lyrics" if p is None else f"the lyrics of {len(p)} songs" if p else "no lyrics that can be read"
    return [f"Your files: {'the lyrics of song ' + ', '.join(ecrites) if ecrites else 'no lyrics'}", f"Your image: {image}",
            *(x for k in sorted(fichiers()) for x in fichier(k)[1])]


def preparer():
    """Empty files and check.txt. Written only when they change: fabriquer.py redoes what is older than them"""
    os.makedirs(chemins.PAROLES, exist_ok=True)
    textes = {f"{b + 1:02}.txt": f"[ti:Song {b + 1}]\n[re:{len(ecrans(b))} lines, up to {LARGEUR} letters each. Type the words after the times]\n" +
              "".join(heure(t) + "\n" for t, _ in ecrans(b)) for b in range(chansons.BASES) if b not in fichiers() and ecrans(b)}
    for nom, t in {**textes, "check.txt": "\n".join(bilan()) + "\n"}.items():
        chemin = os.path.join(chemins.PAROLES, nom)
        if not os.path.exists(chemin) or open(chemin, encoding="utf-8", errors="replace").read() != t:
            with open(chemin, "w", encoding="utf-8") as f:
                f.write(t)


if __name__ == "__main__":
    preparer()
    print(*bilan(), chemins.PAROLES, sep="\n")
