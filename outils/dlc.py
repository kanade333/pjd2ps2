# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The levels made with the editor of the PSP game ("Custom DLC"): saves of the console, named ULJM05472EDIT00 to EDIT89, and an MP3 beside them.

  python -I -X utf8 dlc.py lire path [path ...]       what these paths hold, for the window (fabrique/); @list.txt: paths written in a file, one per line,
                                                       "path<tab>seen" for the MP3 of a search before
  python -I -X utf8 dlc.py script level output.dsc    the script the game would make of a level, to look at it with dsc.py
  python -I -X utf8 dlc.py preparer list.txt folder   puts the levels of this list, and nothing else, in the working folder (donnees/niveaux)

path: the folder of a level, PSP, SAVEDATA, a whole memory card, a folder that holds some of these, SECURE.BIN or PARAM.SFO of a level, a .zip of
any of that, the image (.iso) of an add-on pack, an .mp3. Nothing is ever written. A .zip or an .iso is read where it is: what it holds then has a
path that goes on inside it (C:\\x\\levels.zip\\PSP\\SAVEDATA\\ULJM05472EDIT01), and every function here understands such a path.

"lire" writes one line per event, in UTF-8, fields separated by tabs:
  niveau   state  slot  title  edit_name  path  music  seconds  notes  digest  detail
  musique  path  title  seconds     each MP3 that was found, for the choice by hand
  ferme    kind  path               a "folder" that Windows does not let anyone read, an "archive" that is not read here
  fini     how many levels, "rien" not counted
With "lire garde=file ...", what each MP3 was found to be is kept in this file: the next search does not read them all again.
slot: 0 to 89, -1 if nothing tells it. seconds, notes: 0 if unknown. digest: of SECURE.BIN, 8 hexadecimal digits; the same level has the same one.
state:  pret       everything is there                         detail: a remark, or nothing
        musique    a good level, but its music must be chosen  detail: why
        chiffre    encrypted by the console: nothing here opens it. The window then does it (save-manager/, Opener) and gives the readable copy
        abime      damaged or incomplete                       detail: what is wrong
        autre_jeu  a level of another game                     detail: which one
        rien       no level at this path                       detail: why
The game itself does not say which MP3 goes with a level, the player picks it: here it is the one with the same title, or the only one when there is
only one level (distribuer): on the memory card of the level first. All the paths of one call are looked at together: an MP3 given with a level can be
its music.

convertir.py (dlc=list.txt) calls preparer: the levels of the list ("level<tab>music", one per line, in the order of the menu), checked again, are
copied into the working folder with their music. niveaux.py then makes the files of the game from there (choisis). A line can go on with the digest and
the title that the person has seen ("<tab>digest<tab>title"): a level that is not the same any more is then refused. A fifth field is the name that the
person gave to the level, to be shown in the games instead of its own title.
"""
import bisect
import collections
import contextlib
import functools
import itertools
import math
import os
import re
import struct
import sys
import unicodedata
import zlib

JEU = "ULJM05472"
AUTRES = {"ULJM05681": "Project DIVA 2nd", "NPJH50465": "Project DIVA Extend"}
PLACES = 90                                 # EDIT00 to EDIT89: the only names that the game looks for
MAX = 64                                    # how many levels a disc holds (N_DLC, ps2/src/records.h)
CLAIR, CHIFFRE = 0x8BF4, 0x8BF4 + 16        # size of a readable level; the console adds 16 bytes when it encrypts
DECOR, AFFICHAGE, DANSE, CAMERA, VISAGE, NOTE = range(6)
LISTES = ("stage", 6), ("display", 4), ("motion", 11), ("camera", 22), ("face", 5), ("note", 10)       # name, numbers in each command
PAS = {0: 2, 1: 4, 2: 6, 3: 8}              # half-beats in a bar: (never seen), 2/4, 3/4, 4/4
MESURES, MOTS_MAX = 200, 8000               # bars of a level, numbers of a script
OEIL, CIBLE = (0, 6000, 15000), (0, 6000, 0)            # the editor's own camera, before any command
DEBITS = {3: (0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320),
          2: (0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160)}
HERTZ = {3: (44100, 48000, 32000), 2: (22050, 24000, 16000), 0: (11025, 12000, 8000)}
PETIT, GROS, SON = 1 << 16, 1 << 20, 1 << 26            # the largest PARAM.SFO, SECURE.BIN and MP3 that are read
HEURES = 16                                 # of levels on one disc: with more, it would not be a DVD, nor a file for a USB stick (FAT32)
DOSSIERS_MAX, ARCHIVES_MAX, MP3_MAX = 20000, 500, 2000  # how far one search goes
FERMEES = (".7z", ".rar")                               # archives that are not read here
AUTRES_SONS = (".wav", ".wma", ".m4a", ".aac", ".ogg", ".opus", ".flac", ".aif", ".aiff", ".at3")       # music, but not for this game


class Abime(Exception):
    """What is wrong, in words for the person"""


# ---------------------------------------------------------------- files, on the disk or inside a .zip

def vrai(c):
    """For Windows: with this prefix, a path can have more than 260 characters"""
    c = os.path.abspath(c)
    if os.name != "nt" or c.startswith("\\\\?\\"):
        return c
    return "\\\\?\\UNC" + c[1:] if c.startswith("\\\\") else "\\\\?\\" + c


def fendre(chemin):
    """-> (file of the disk, what is left inside it): the path of something in an archive goes on after the name of the archive"""
    c, reste = chemin, []
    while not os.path.lexists(vrai(c)):
        c, n = os.path.split(c)
        if not n:
            return chemin, ""
        reste.insert(0, n)
    return (c, "/".join(reste)) if reste and os.path.isfile(vrai(c)) else (chemin, "")


class Zip:
    """The list of what an archive holds, then each file when it is asked for. Names that would lead out of it are left aside"""
    def __init__(self, chemin):
        self.chemin, self.entrees = chemin, {}
        with open(vrai(chemin), "rb") as f:
            taille = f.seek(0, 2)
            la = f.seek(max(0, taille - 65557 - 76))
            fin = f.read()
            i = fin.rfind(b"PK\5\6")
            if i < 0 or len(fin) < i + 22:
                raise Abime("this archive is damaged or cut")
            longueur, debut = struct.unpack_from("<II", fin, i + 12)
            if fin[max(0, i - 20):i].startswith(b"PK\6\7"):         # zip64: the true end, with longer numbers, comes before
                i = fin.rfind(b"PK\6\6", 0, i)
                if i < 0:
                    raise Abime("this archive is damaged or cut")
                longueur, debut = struct.unpack_from("<QQ", fin, i + 40)
            if longueur > 1 << 24:
                raise Abime("this archive is too big to be read here: extract it first")
            decale = la + i - longueur - debut              # not 0 when something was put before the archive
            f.seek(max(0, la + i - longueur))
            d, p = f.read(longueur), 0
        while d[p:p + 4] == b"PK\1\2" and len(d) >= p + 46:
            drapeaux, methode, somme, serre, entier, a, b, c, ou = struct.unpack_from("<2H4x3I3H8xI", d, p + 8)
            entier, serre, ou = self.longs(d[p + 46 + a:p + 46 + a + b], entier, serre, ou)
            morceaux = self.nom(d[p + 46:p + 46 + a], drapeaux, d[p + 46 + a:p + 46 + a + b]).replace("\\", "/").split("/")
            if morceaux[-1] and not any(x in ("", ".", "..") or ":" in x for x in morceaux) and morceaux[0] != "__MACOSX":
                self.entrees["/".join(morceaux)] = drapeaux, methode, somme, serre, entier, max(0, min(ou + decale, taille))
            p += 46 + a + b + c

    @staticmethod
    def longs(plus, *nombres):
        """zip64: the numbers that do not fit in 32 bits are written after the name"""
        while len(plus) >= 4:
            genre, n = struct.unpack_from("<2H", plus)
            if genre == 1:
                suite = iter(struct.unpack_from(f"<{min(n, len(plus) - 4) // 8}Q", plus, 4))
                return [next(suite, x) if x == 0xFFFFFFFF else x for x in nombres]
            plus = plus[4 + n:]
        return nombres

    @staticmethod
    def nom(d, drapeaux, plus=b""):
        while len(plus) >= 4:                                       # Info-ZIP puts the true name there when it has other letters than ours
            genre, n = struct.unpack_from("<2H", plus)
            if genre == 0x7075 and n > 5 and plus[5:9] == struct.pack("<I", zlib.crc32(d)):
                return plus[9:4 + n].decode("utf-8", "replace")
            plus = plus[4 + n:]
        for code in ("utf-8",) if drapeaux & 0x800 else ("utf-8", "cp932"):
            try:
                return d.decode(code)
            except UnicodeDecodeError:
                pass
        return d.decode("cp437")

    def taille(self, nom):
        return self.entrees[nom][4]

    def lire(self, nom):
        drapeaux, methode, somme, serre, entier, ou = self.entrees[nom]
        if drapeaux & 1:
            raise Abime(f"{nom.rsplit('/')[-1]} is in an archive with a password: extract it first")
        if methode not in (0, 8):
            raise Abime(f"{nom.rsplit('/')[-1]} is in an archive of a kind that is not read here: extract it first")
        with open(vrai(self.chemin), "rb") as f:
            f.seek(ou)
            t = f.read(30)
            if t[:4] != b"PK\3\4" or len(t) < 30:
                raise Abime(f"{nom.rsplit('/')[-1]} is damaged in this archive")
            f.seek(sum(struct.unpack_from("<2H", t, 26)), 1)
            d = f.read(min(serre, entier + entier // 100 + 1024))           # nothing true is longer than that once compressed
        try:
            d = zlib.decompressobj(-15).decompress(d, entier + 1) if methode else d
        except zlib.error:
            d = b""
        if len(d) != entier or zlib.crc32(d) != somme:
            raise Abime(f"{nom.rsplit('/')[-1]} is damaged in this archive")
        return d


SECTEUR = 2048


def image(chemin):
    """Is this file the image of a disc?"""
    with open(vrai(chemin), "rb") as f:
        f.seek(16 * SECTEUR)
        return f.read(6) == b"\1CD001"


class Pack:
    """The image of an add-on pack ("Deluxe Pack"), a program of its own that puts its levels and their music on the memory card of the console. They are
    plain files there: .../edit/data0.dat, the same thing as a SECURE.BIN, goes with .../music/song1.mp3. Shown as an archive with one folder per level.
    Nothing else of the image is read, least of all its program"""
    SUITE = {"": 0, "rl/": 9, "l/": 18}                 # the number that the pack gives to its first level: 9 levels in the first one, 18 in the second one

    def __init__(self, chemin):
        self.chemin, self.entrees = chemin, {}
        with open(vrai(chemin), "rb") as f:
            la = lambda ou, n: (f.seek(ou * SECTEUR), f.read(n))[1]
            d = la(16, SECTEUR)
            fichiers, reste, vus = {}, [("", *struct.unpack_from("<I4xI", d, 158))], set()
            while reste and len(vus) < 2000:
                nom, ou, taille = reste.pop()
                if ou in vus:
                    continue
                vus.add(ou)
                d, p = la(ou, min(taille, 1 << 20)), 0
                while p < len(d):
                    e = d[p:p + d[p]]
                    if len(e) < 34:                     # the end of this sector: an entry is never cut in two
                        p = (p // SECTEUR + 1) * SECTEUR
                        continue
                    p += len(e)
                    ici, (a, t) = e[33:33 + e[32]].split(b";")[0], struct.unpack_from("<I4xI", e, 2)
                    if ici in (b"\0", b"\1", b""):
                        continue
                    c = nom + ici.decode("cp932", "replace").replace("/", "_").replace("\\", "_")
                    if e[25] & 2:
                        reste.append((c + "/", a, t))
                    else:
                        fichiers[c.lower()] = a, t
            niveaux = []
            for c, (a, t) in fichiers.items():
                m = re.fullmatch(r"(?:.*/)?((?:[^/]+/)?)edit/((?:[^/]+/)?)data(\d+)\.dat", c)
                if m and t == CLAIR:
                    niveaux.append((self.SUITE.get(m[2], 27) + int(m[3]), a, t, fichiers.get(f"{c[:m.start(2) - 5]}music/{m[2]}song{int(m[3]) + 1}.mp3")))
            for n, a, t, son in sorted(niveaux, key=lambda x: x[:2]):
                try:
                    titre = niveau(la(a, t))["titre"]
                except Abime:
                    titre = ""
                titre = re.sub(r'[\\/:*?"<>|\0-\x1f]', "_", titre).strip(". ") or f"level {n + 1}"
                d = f"{JEU}EDIT{n:02} {titre}/" if n < PLACES else f"{titre} ({n})/"
                self.entrees[d + "SECURE.BIN"] = a, t
                if son:
                    self.entrees[d + titre + ".mp3"] = son
        if not self.entrees:
            raise Abime("this is the image of a disc, and there is no level in it")

    def taille(self, nom):
        return self.entrees[nom][1]

    def lire(self, nom):
        with open(vrai(self.chemin), "rb") as f:
            f.seek(self.entrees[nom][0] * SECTEUR)
            d = f.read(self.entrees[nom][1])
        if len(d) != self.entrees[nom][1]:
            raise Abime("this image is cut")
        return d


@functools.lru_cache(16)
def archive(chemin):
    return Pack(chemin) if image(chemin) else Zip(chemin)


def lire(chemin, limite):
    """The whole file"""
    nom = os.path.basename(chemin)
    c, dedans = fendre(chemin)
    try:
        if dedans and dedans not in archive(c).entrees:
            raise FileNotFoundError(chemin)
        taille = archive(c).taille(dedans) if dedans else os.path.getsize(vrai(c))
        if taille > limite:
            raise Abime(f"{nom} is too big ({limite >> 20} MB at most)" if limite == SON else f"{nom} is far too big ({taille} bytes)")
        if dedans:
            return archive(c).lire(dedans)
        with open(vrai(c), "rb") as f:
            return f.read()
    except FileNotFoundError:
        raise Abime(f"{nom} is not there any more") from None
    except OSError as e:
        raise Abime(f"{nom} cannot be read ({e.strerror or e})") from e


def lister(depart):
    """-> ({folder: names of its files}, for everything under a folder or inside a .zip; the folders that cannot be read; True if it was cut short)"""
    c, dedans = fendre(depart)
    if not dedans and os.path.isdir(vrai(c)):
        r, fermes, racine = {}, [], vrai(c)
        reel = lambda x: os.path.join(os.path.normcase(os.path.realpath(x)), "")
        reste, vus = [(racine, False)], [reel(racine)]
        while reste:
            a, tant_pis = reste.pop()
            if len(r) >= DOSSIERS_MAX:
                return r, fermes, True
            try:
                with os.scandir(a) as l:
                    l = [(x, x.is_dir()) for x in sorted(l, key=lambda x: x.name)]
            except OSError:
                if a == racine:
                    raise
                if not tant_pis:
                    fermes.append(os.path.normpath(depart + a[len(racine):]))
                continue
            r[os.path.normpath(depart + a[len(racine):])] = [x.name for x, dossier in l if not dossier]
            for x in [x for x, dossier in reversed(l) if dossier]:
                if lien := x.is_symlink() or x.is_junction():           # followed once, and never to where the search already goes, or comes from
                    but = reel(x.path)
                    if any(but.startswith(y) or y.startswith(but) for y in vus):
                        continue
                    vus.append(but)
                # Windows keeps some folders for itself, and has links to old places that lead nowhere: no one misses them
                reste.append((x.path, lien or x.stat(follow_symlinks=False).st_file_attributes & 4))
        return r, fermes, False
    r = collections.defaultdict(list)
    for nom in sorted(archive(c).entrees):
        if not dedans or nom.startswith(dedans + "/"):
            r[os.path.join(c, *nom.split("/")[:-1])].append(nom.rsplit("/", 1)[-1])
    return dict(r), [], False


# ---------------------------------------------------------------- PARAM.SFO: how the console shows a save

def sfo(o):
    """Its fields: {name: text, number or bytes}"""
    try:
        magie, _, cles, donnees, nombre = struct.unpack_from("<4sIIII", o)
        if magie != b"\0PSF" or nombre > 64:
            raise Abime("PARAM.SFO is not a file of that kind")
        champs = {}
        for i in range(nombre):
            cle, _, genre, taille, _, place = struct.unpack_from("<HBBIII", o, 20 + 16 * i)
            nom = o[cles + cle:o.index(b"\0", cles + cle)].decode("ascii")
            brut = o[donnees + place:donnees + place + taille]
            if len(brut) != taille:
                raise Abime("PARAM.SFO is cut")
            champs[nom] = (brut.split(b"\0")[0].decode("utf-8", "replace") if genre == 2 else
                           struct.unpack("<i", brut)[0] if genre == 4 and taille == 4 else brut)
        return champs
    except (struct.error, ValueError):
        raise Abime("PARAM.SFO is cut or damaged") from None


def propre(t):
    """What can be shown of a title: on one line, without control characters, and cut when no game could have written it"""
    t = " ".join("".join(c for c in t if c.isspace() or unicodedata.category(c)[0] != "C").split())
    return t if len(t) <= 64 else t[:63] + "\u2026"


def titres(champs):
    """(title, edit name): lines 2 and 4 of the text that the console shows, as the game writes it"""
    l = str(champs.get("SAVEDATA_DETAIL", "")).replace("\r\n", "\n").split("\n")
    return (l[1].strip(), l[3].strip()) if len(l) >= 4 else (" ".join(l).strip(), "")


# ---------------------------------------------------------------- SECURE.BIN: the level

def entropie(o):
    n = len(o)
    return -sum(k / n * math.log2(k / n) for k in collections.Counter(o).values()) if n else 0.0


def chiffre(o):
    """True if the console encrypted it, False if it can be read; anything else is refused"""
    e = entropie(o)
    if len(o) == CLAIR:
        if e > 7.5:
            raise Abime("SECURE.BIN has the right size, but no level in it")
        return False
    if len(o) == CHIFFRE and e > 7.9:
        return True
    raise Abime("SECURE.BIN is empty" if not o else f"SECURE.BIN is {'cut' if len(o) < CLAIR else 'too long'}: {len(o)} bytes instead of {CLAIR}")


def empreinte(o):
    """What tells a level from another, wherever it is; never 0"""
    return zlib.crc32(o) or 1


def court(titre):
    """What the game writes during a song and with its results: the first 34 bytes of a title of 38 or more, and three dots. A wide character across that
    place: the first 37, without the dots"""
    fins = list(itertools.accumulate(len(c.encode("cp932", "replace")) for c in titre))
    if not fins or fins[-1] < 38:
        return titre
    return titre[:fins.index(34) + 1] + "\u2026" if 34 in fins else titre[:sum(x <= 37 for x in fins)]


def niveau(o):
    """A readable level: its settings, and its six lists of commands, each a tuple of numbers. Whatever the game could not have written is refused:
    nothing else is checked after this, neither here nor on the PS2"""
    if chiffre(o):
        raise Abime("this level is encrypted")

    def faux(quoi):
        return Abime(f"SECURE.BIN is damaged ({quoi})")

    def entiers(place, n):
        return struct.unpack_from(f"<{n}i", o, place)

    def texte(place):
        n, = entiers(place + 40, 1)
        if not 0 <= n <= 40:
            raise faux(f"length of a text: {n}")
        # the private characters of Unicode are taken: interface.py draws titles with them
        return re.sub("[\ue000-\uf8ff]", "?", o[place:place + n].split(b"\0")[0].decode("cp932", "replace")).strip()

    def changements(place, bornes, nom):
        r = []
        for m, v in zip(entiers(place, 200), entiers(place + 800, 200)):
            if m == -1:
                break
            if not (0 <= m < 1000 and bornes[0] <= v <= bornes[1]) or r and m <= r[-1][0]:
                raise faux(f"{nom} of bar {m + 1}: {v}")
            r.append((m, v))
        if not r or r[0][0]:
            raise faux(f"no {nom} for the first bar")
        return r

    tailles, debuts = entiers(0x7D18, 6), entiers(0x7D30, 6)
    mots, place, listes = entiers(0, 8000), 0, []
    for (nom, cout), taille, debut in zip(LISTES, tailles, debuts):
        if taille < 0 or taille % cout or debut != place or place + taille > 8000:
            raise faux(f"list of {nom} commands")
        listes.append([mots[i:i + cout] for i in range(place, place + taille, cout)])
        place += taille
    grand = lambda v: all(-10 ** 8 <= x <= 10 ** 8 for x in v)
    modeles = (lambda c: c[2:5] == (15, -1, 14) and 1 <= c[5] <= 20,
               lambda c: c[2] == 4 and c[3] in (0, 1),
               lambda c: c[2] == 27 and 0 <= c[3] < 30 and 0 <= c[4] <= 100000 and c[5:7] == (20, 0) and c[8:10] == (20, 1) and 0 <= min(c[7], c[10]) and max(c[7], c[10]) < 9,
               lambda c: c[2] == 31 and 0 <= c[3] <= 10000 and grand(c[4:]),
               lambda c: c[2] == 30 and 0 <= c[3] <= 14 and 0 <= c[4] <= 6,
               lambda c: c[2] == 6 and 0 <= c[3] <= 3 and all(abs(x) <= 2000000 for x in c[4:]))
    for (nom, _), l, modele in zip(LISTES, listes, modeles):
        avant = -1
        for i, c in enumerate(l):
            if c[0] != 1 or c[1] <= avant or not modele(c):
                raise faux(f"{nom} command {i + 1}")
            avant = c[1]
    (fin, module), decors, danses = entiers(0x89C8, 2), entiers(0x89D0, 20), entiers(0x8A20, 30)
    if not 1 <= fin <= MESURES or not 0 <= module <= 53 or any(not -1 <= x < 228 for x in decors) or any(not -1 <= x < 73 for x in danses):
        raise faux("length, outfit, stage or dance")
    bruit, decalage = entiers(0x8A98, 1)[0], struct.unpack_from("<f", o, 0x8AF8)[0]
    n = dict(listes=listes, fin=fin, module=module, decors=decors, danses=danses, bruit=bruit if 0 <= bruit <= 42 else 0,      # as the game does
             artiste=texte(0x8AA0), titre=texte(0x8ACC), decalage=decalage, tempos=changements(0x7D48, (1, 999), "tempo"),
             signatures=changements(0x8388, (0, 3), "time signature"), empreinte=empreinte(o))
    if not math.isfinite(decalage) or abs(decalage) > 600:
        raise faux("start of the music")
    pas, t, n["mesures"] = 0, 0.0, []           # of each bar, one more at the end: first step, first instant, length of a step
    for m in range(fin + 1):
        n["mesures"].append((pas, t, 30 / valeur(n["tempos"], m)))
        pas, t = pas + PAS[valeur(n["signatures"], m)], t + PAS[valeur(n["signatures"], m)] * n["mesures"][-1][2]
    n["duree"] = n["mesures"][fin][1] + .125
    n["notes"] = [c for c in listes[NOTE] if c[1] < n["mesures"][fin][0]]       # what comes after the end is not played
    if n["duree"] > 3600:
        raise Abime("this level lasts more than an hour: this is too long for the disc")
    if len(script(n)) > MOTS_MAX:
        raise faux("too many commands")
    return n


def valeur(liste, m):
    """What the last change at or before bar m says"""
    return [v for k, v in liste if k <= m][-1]


# ---------------------------------------------------------------- what the game makes of a level before it plays it

def f32(x):
    """The PSP computes in single precision: its truncated instants depend on it"""
    return struct.unpack("<f", struct.pack("<f", x))[0]


def instants(n):
    """-> function: step -> seconds, in single precision, bar after bar"""
    pas, debuts = [0], [0.0]                    # first step and first instant of each bar, as far as they were needed

    def bouger(m, k):                           # k steps after the start of bar m
        return f32(debuts[m] + f32(k * f32(f32(60.0 / valeur(n["tempos"], m)) * .5)))

    def instant(p):
        while pas[-1] < p:
            m, nb = len(pas) - 1, PAS[valeur(n["signatures"], len(pas) - 1)]
            debuts.append(bouger(m, nb))
            pas.append(pas[m] + nb)
        m = bisect.bisect_left(pas, p)
        return debuts[m] if pas[m] == p else bouger(m - 1, p - pas[m - 1])
    return instant


def script(n):
    """The words of an ordinary song script: the same ones as in the game"""
    quand, dernier = instants(n), n["mesures"][n["fin"]][0]
    signature, bpm = n["signatures"][0][1], n["tempos"][0][1]
    par_pas = {}
    for genre in (DECOR, AFFICHAGE, DANSE, CAMERA, VISAGE):
        for c in n["listes"][genre]:
            if c[1] < dernier:
                par_pas.setdefault(c[1], {})[genre] = list(c[2:])
    depart = [28, bpm, signature, 2, 0, 0, 0, 3, 0, 4, 0, 12, *OEIL, *CIBLE]
    t_musique = max(0.0, -n["decalage"])
    if not t_musique:
        depart.append(25)
    suite = []
    for pas in sorted({0, *par_pas}):
        ici, mots = par_pas.get(pas, {}), depart if pas == 0 else []
        for genre in (DECOR, AFFICHAGE, CAMERA, VISAGE, DANSE) if pas == 0 else (DECOR, AFFICHAGE, DANSE, CAMERA, VISAGE):
            if genre in ici:
                c = ici[genre]
                if genre == CAMERA:             # its duration, from steps to milliseconds
                    c = [c[0], int(f32(f32(quand(pas + c[1]) - quand(pas)) * 1000.0)), *c[2:]]
                mots = mots + c
        suite.append((int(f32(quand(pas) * 100000.0)), 0, mots))
    if t_musique:
        suite.append((int(f32(t_musique * 100000.0)), 0, [25]))
    avance = PAS[signature] * int(f32(f32(f32(60.0 / bpm) * .5) * 100000.0))        # a note flies for one bar, the first one
    suite += [(int(f32(quand(c[1]) * 100000.0)) - avance, 1, list(c[2:])) for c in n["listes"][NOTE] if c[1] < dernier]
    r = []
    for t, _, mots in sorted(suite, key=lambda x: x[:2]):       # at the same instant, the staging first
        r += [1, t, *mots]
    return r + [1, int(f32(quand(dernier) * 100000.0)) + 12500, 32, 0]


def vol(n):
    """Flight of the notes, in seconds"""
    return n["mesures"][1][1]


# ---------------------------------------------------------------- the music

def trames(o):
    """The frames of an MP3, one after the other: (where it is, its size, how many seconds it lasts)"""
    p, avant = 0, False
    if o[:3] == b"ID3" and len(o) > 10:
        p = 10 + (o[6] << 21 | o[7] << 14 | o[8] << 7 | o[9])

    def trame(p):
        if p + 4 > len(o) or o[p] != 0xFF or o[p + 1] & 0xE0 != 0xE0:
            return None
        v, couche, d, h = o[p + 1] >> 3 & 3, o[p + 1] >> 1 & 3, o[p + 2] >> 4, o[p + 2] >> 2 & 3
        if v == 1 or couche != 1 or d in (0, 15) or h == 3:
            return None
        n, hz = 1152 if v == 3 else 576, HERTZ[v][h]
        return n // 8 * DEBITS[3 if v == 3 else 2][d] * 1000 // hz + (o[p + 2] >> 1 & 1), n / hz

    while p < len(o):
        t = trame(p)
        if t and (trame(p + t[0]) or avant and p + t[0] >= len(o)):
            yield p, *t
            avant, p = True, p + t[0]
        else:
            p = o.find(b"\xff", p + 1)
            if p < 0:
                break


def mp3(o):
    """Its length in seconds, from the frames themselves"""
    l = [t for _, _, t in trames(o)]
    if len(l) < 10:
        raise Abime("not an MP3 that can be read")
    return sum(l)


def comme_la_console(o):
    """The same MP3, whose first frame no longer says that it only describes the others. The game has the console play it with the rest: 26 ms of silence.
    ffmpeg leaves it out, and the 25 ms of silence of some encoders with it: the music would come too early on the notes. It also leaves out a first frame
    whose header does not end like those of the next ones, as some encoders write it (stereo mode, "original"): it gets theirs, there is no sound in it"""
    p, *suite = (x for x, _, _ in itertools.islice(trames(o), 2))
    for q in (p + 13, p + 21, p + 36):
        if o[q:q + 4] in (b"Xing", b"Info", b"VBRI"):
            o = o[:q] + bytes(4) + o[q + 4:]
            fin = o[suite[0] + 3] if suite else o[p + 3]
            return o[:p + 3] + bytes([fin]) + o[p + 4:] if (fin >> 6 == 3) == (o[p + 3] >> 6 == 3) else o        # 3: one voice only, and then its frame is not made the same way
    return o


CARNET, ENTENDUS = "", {}                   # "garde=file", and what it says: {path: [size, date, seconds, why it cannot be used]}, one line for each


def reprendre(fichier):
    """What the searches before have heard. A line that makes no sense is left aside: the file is only read again"""
    global CARNET
    CARNET = fichier
    with contextlib.suppress(OSError):
        with open(vrai(fichier), encoding="utf-8", errors="replace") as f:
            ENTENDUS.update({l[0]: l[1:] for l in (x.rstrip("\n").split("\t") for x in f) if len(l) == 5 and re.fullmatch(r"\d+(\.\d+)?", l[3])})


def ecouter(chemin):
    """-> (length in seconds of an MP3 file, ""), or (0, why it cannot be used)"""
    nom = os.path.basename(chemin)
    try:
        s = os.stat(vrai(fendre(chemin)[0]))
    except OSError:
        return 0, f"{nom} is not there any more"
    marque = [str(s.st_size), str(s.st_mtime_ns)]
    if ENTENDUS.get(chemin, [])[:2] != marque:
        try:
            r = repr(mp3(lire(chemin, SON))), ""
        except Abime as e:
            if e.__cause__:                     # another program has it open, or something like that: nothing to remember
                return 0, str(e)
            r = "0", str(e)
        ENTENDUS[chemin] = [*marque, *r]
        with contextlib.suppress(OSError):              # without it, the next search only takes longer
            if CARNET:
                with open(vrai(CARNET), "a", encoding="utf-8", errors="replace") as f:
                    f.write("\t".join([chemin, *ENTENDUS[chemin]]) + "\n")
    return float(ENTENDUS[chemin][2]), ENTENDUS[chemin][3] and f"{nom} is {ENTENDUS[chemin][3].removeprefix(f'{nom} is ')}"


@functools.lru_cache(None)
def secondes(chemin):
    """Length of an MP3 file; 0 if it cannot be used"""
    return ecouter(chemin)[0]


def nom_de(chemin):
    """The name of a file, without its extension. "#U3010": what some programs write for a character that they cannot write in a name"""
    signe = lambda m: chr(int(m[1], 16)) if 0xA0 <= int(m[1], 16) < 0xD800 or int(m[1], 16) >= 0xE000 else m[0]
    return re.sub("#U([0-9a-fA-F]{4})", signe, os.path.splitext(os.path.basename(chemin))[0])


@functools.lru_cache(None)
def cles(t):
    """A title, from what is written to what is left of it when others write it: the whole; without what a file name cannot have; its letters; its letters
    without what comes between brackets. Capitals and full-width letters are like the others"""
    t = " ".join(unicodedata.normalize("NFKC", t).casefold().split())
    return t, re.sub(r'[\\/:*?"<>|_ ]+', "", t), *(re.sub(r"[\W_]+", "", x) for x in (t, re.sub(r"[(\[\u3010].*?([)\]\u3011]|$)", "", t)))


def rapprocher(ou, sons, niveaux):
    """r[ou][how close, 0 to 3] of each of these levels: the files that have its title, but for those that are closer to another one of them.
    r[ou][4]: the file, if there is only one level and only one file. -> the files that have the title of none of them"""
    chez, libres = collections.defaultdict(list), set()
    for r in niveaux:
        r[ou] = [[] for _ in range(5)]
        for cle in enumerate(cles(r["titre"])):
            chez[cle].append(r)
    for f in sons:
        n, siens = next(((n, chez[n, c]) for n, c in enumerate(cles(nom_de(f))) if c and (n, c) in chez), (4, niveaux if len(niveaux) == len(sons) == 1 else []))
        for r in siens:
            r[ou][n].append(f)
        if n == 4:
            libres.add(f)
    return libres


def distribuer(vus, tous, donnes=()):
    """Gives its MP3 to each level seen by examiner (r["son"]), or says why it has none (r["pourquoi"]). r["sons"]: those in its folder, those of its
    memory card; tous: all of them; donnes: those that the person has just given one by one. First what is in its own folder, then on its card, the closest
    title first, then the only file for the only level. Two levels can have the same title and not the same music: a file from elsewhere comes last, and
    not when there is one on its card that could be its own. When there is a doubt, the person chooses"""
    cartes = collections.defaultdict(list)
    for r in vus:
        cartes[os.path.normcase(racine_de(r["dossier"]))].append(r)
    for l in cartes.values():
        libres = rapprocher("carte", dict.fromkeys(f for r in l for x in r["sons"] for f in x), l)
        for r in l:
            r["dedans"] = [[f for f in x if f in r["sons"][0]] for x in r["carte"][:4]] + [r["sons"][0] if len(r["sons"][0]) == 1 and r["sons"][0][0] in libres else []]
            r["restes"] = bool(libres)
            if sum(map(bool, r["carte"][:4])) > 1 and sum(cles(x["titre"])[0] == cles(r["titre"])[0] for x in l) > 1:        # two levels with one title: one file each?
                r["carte"][:4] = [[], [], [], sum(r["carte"][:4], [])]
    libres, pris = rapprocher("partout", tous, vus), {f for r in vus for x in r["carte"] for f in x}
    version = lambda t: cles(t)[2] != cles(t)[3]                    # does it say something between brackets?

    def choisir(r, l, sur=True):
        """Takes the first of these lists where there is something, but only if it leaves no doubt"""
        n, bons = next((x for x in l if x[1]), (4, []))
        if sur and bons and not (n == 3 and version(r["titre"]) and all(version(nom_de(f)) for f in bons)) and pareils(bons):       # "(short)" and "(full)": not the same music
            r["son"], r["pourquoi"] = bons[0], ""
        elif bons and not r["pourquoi"]:
            r["pourquoi"] = (f"{len(bons)} music files {'have this title' if n < 3 else 'could be the right one'}" if len(bons) > 1 else
                             f"{os.path.basename(bons[0])} could be the right one")

    for r in vus:
        r["son"] = r["pourquoi"] = ""
        choisir(r, [*enumerate(r["dedans"]), *enumerate(r["carte"])])
        if not r["son"]:
            ailleurs = [*enumerate(r["partout"])]
            if r["pourquoi"] or r["restes"]:                        # then only one that has its title, that was given for it, and that no other level has
                choisir(r, [(n, [f for f in x if f in donnes and f not in pris]) for n, x in ailleurs[:3]])
                choisir(r, ailleurs[:3], False)
            else:
                choisir(r, [(n, [f for f in x if n < 3 or f not in pris]) for n, x in ailleurs])
        if not r["son"] and not r["pourquoi"]:
            r["pourquoi"] = ("no music file beside it" if not tous else f"{len(tous)} music files, none with this title" if len(tous) > 1 else
                             "one music file here for several levels" if libres else "the music file beside it has another title")


def pareils(fichiers):
    """Is it one file, or copies of the same one?"""
    try:
        return len(fichiers) == 1 or len({zlib.crc32(lire(f, SON)) for f in fichiers}) == 1
    except Abime:
        return False


# ---------------------------------------------------------------- folders

est_mp3 = lambda f: f.lower().endswith(".mp3") and not f.startswith("._")
MARQUES = {"PARAM.SFO", "SECURE.BIN"}


def racine_de(d):
    """The folder that plays the part of the memory card for this level: where MUSIC is"""
    p = os.path.dirname(d)
    if os.path.basename(p).upper() == "SAVEDATA" and os.path.basename(os.path.dirname(p)).upper() == "PSP":
        return os.path.dirname(os.path.dirname(p))
    return p


def contenu(d):
    """-> (names of its folders, names of its files), for a folder of the disk or of an archive"""
    c, dedans = fendre(d)
    if not dedans and not os.path.isfile(vrai(c)):
        with os.scandir(vrai(c)) as l:
            l = [[x.name] + [""] * x.is_dir() for x in l]
    else:
        avant = dedans and dedans + "/"
        l = [x[len(avant):].split("/") for x in archive(c).entrees if x.startswith(avant)]
    return sorted({x[0] for x in l if len(x) > 1}), sorted({x[0] for x in l if len(x) == 1})


def ici(d):
    """Names of the files of one folder"""
    try:
        return contenu(d)[1]
    except OSError as e:
        raise Abime(f"the folder {os.path.basename(d)} {'is not there any more' if isinstance(e, FileNotFoundError) else 'cannot be read'}") from None


def dossier(d, *noms):
    """The folder found from d by these names, as they are really written: a memory card makes no difference between capitals and small letters"""
    for nom in noms:
        with contextlib.suppress(Abime, OSError):
            nom = next((x for x in contenu(d)[0] if x.upper() == nom), nom)
        d = os.path.join(d, nom)
    return d


@functools.lru_cache(None)
def sons_ici(d, partout, fins=(".mp3",)):
    """The MP3 files of a folder, and of those inside it if `partout`"""
    try:
        return [os.path.join(a, f) for a, l in (lister(d)[0] if partout else {d: ici(d)}).items() for f in l if f.lower().endswith(fins)]
    except (Abime, OSError):
        return []


def sons_de(d, *fins):
    """The MP3 files beside the level of folder d: in it, then on its memory card (MUSIC, PSP/MUSIC, or next to them)"""
    r = racine_de(d)
    return sons_ici(d, False, *fins), sum((sons_ici(x, partout, *fins) for x, partout in ((r, False), (dossier(r, "MUSIC"), True), (dossier(r, "PSP", "MUSIC"), True))), [])


def examiner(d):
    """What the folder of a level holds, but for its music: {'etat', 'place', 'titre', 'artiste', 'niveau', 'empreinte', 'detail'}"""
    r = dict(dossier=d, etat="abime", place=-1, titre="", artiste="", niveau=None, empreinte="", detail="")
    try:
        nom, fichiers = os.path.basename(d), {x.upper(): os.path.join(d, x) for x in ici(d)}
    except Abime as e:
        return {**r, "detail": str(e)}
    c, dedans = fendre(d)
    champs, faux = {}, "" if dedans and isinstance(archive(c), Pack) else "PARAM.SFO is missing"           # a pack only makes this file on the console
    if "PARAM.SFO" in fichiers:
        try:
            champs, faux = sfo(lire(fichiers["PARAM.SFO"], PETIT)), ""
            r["titre"], r["artiste"] = titres(champs)
        except Abime as e:
            faux = str(e)
    codes = [m for x in (nom, str(champs.get("SAVEDATA_DIRECTORY", ""))) if (m := re.fullmatch(r"([A-Z]{4}\d{5})(EDIT(\d+))?.*", x.upper()))]
    autre = next((m[1] for m in codes if m[1] != JEU), "")
    if autre:
        return {**r, "etat": "autre_jeu", "detail": f"made for {AUTRES.get(autre, 'another game')} ({autre})"}
    r["place"] = next((int(m[3]) for m in codes if m[3] and int(m[3]) < PLACES), -1)
    try:
        if "SECURE.BIN" not in fichiers:
            raise Abime("SECURE.BIN is missing: there is no level here")
        o = lire(fichiers["SECURE.BIN"], GROS)
        r["empreinte"] = f"{empreinte(o):08x}"
        if chiffre(o):
            return {**r, "etat": "chiffre"}
        r["niveau"] = n = niveau(o)
        r["titre"], r["artiste"] = n["titre"] or r["titre"], n["artiste"] or r["artiste"]
        if faux:
            raise Abime(faux)
        r["etat"] = "pret"
    except Abime as e:
        r["detail"] = str(e)
        r["empreinte"] = ""                     # it says nothing about what the level was
    return r


def est_niveau(d, noms):
    """Is this folder worth a line? The saves of the other games are left aside, but not their levels"""
    if re.fullmatch(r"[A-Z]{4}\d{5}EDIT\d+", os.path.basename(d).upper()):
        return True
    noms = {x.upper(): x for x in noms}
    if "SECURE.BIN" not in noms or re.fullmatch(r"[A-Z]{4}\d{5}\w*", os.path.basename(d).upper()):
        return False
    if "PARAM.SFO" not in noms:
        return True
    try:
        return "EDIT" in str(sfo(lire(os.path.join(d, noms["PARAM.SFO"]), PETIT)).get("SAVEDATA_DIRECTORY", "EDIT"))
    except Abime:
        return True


def ouvrir(depart):
    """-> (folders of levels, MP3 files, folders and archives that could not be opened, why there is no level or "")"""
    c, dedans = fendre(depart)
    if not os.path.lexists(vrai(c)):
        return [], [], [], "this path does not exist"
    if not dedans and os.path.isfile(vrai(c)):
        with open(vrai(c), "rb") as f:
            tete = f.read(8)
        if est_mp3(c):
            nom, (dure, pourquoi) = os.path.basename(c), ecouter(c)
            return [], [c] * bool(dure), [], pourquoi.removeprefix(f"{nom} ").removeprefix("is ")
        if tete[:4] not in (b"PK\3\4", b"PK\5\6") and not image(c):
            d = os.path.dirname(c)
            if MARQUES & {x.upper() for x in ici(d)}:               # any file of a level stands for it
                return [d], [], [], ""
            if tete[:6] == b"7z\xbc\xaf\x27\x1c" or tete[:4] == b"Rar!" or c.lower().endswith(FERMEES):
                return [], [], [], "this kind of archive is not read here: extract it first, then add the folder"
            return [], [], [], "the music must be an .mp3 file" if c.lower().endswith(AUTRES_SONS) else "not a level, a folder, a .zip, the image of a pack or an .mp3"
    elif dedans in (archive(c).entrees if dedans else ()):           # a file inside an archive
        return ([], [depart], [], "") if est_mp3(depart) else ([os.path.dirname(depart)], [], [], "")
    tout, fermes, trop = lister(depart)
    niveaux = [d for d, l in tout.items() if est_niveau(d, l)]
    sons = [os.path.join(d, f) for d, l in tout.items() for f in l if est_mp3(f)]
    disque = os.path.isdir(vrai(c))
    for i, x in enumerate([os.path.join(d, f) for d, l in tout.items() for f in l if f.lower().endswith((".zip", ".iso", *FERMEES))]):
        try:
            if not disque or i >= ARCHIVES_MAX or not x.lower().endswith((".zip", ".iso")):
                raise Abime("not opened")
            d, s, f, pourquoi = ouvrir(x)
            niveaux, sons, fermes = niveaux + d, sons + s, fermes + f          # f: the archives that are in it
            if pourquoi and not pourquoi.startswith("no level here") or d == [os.path.dirname(x)]:         # not a .zip, in spite of its name
                raise Abime(pourquoi)
        except (Abime, OSError):
            fermes += [x] * (not x.lower().endswith(".iso"))       # the image of a game has no level in it: nothing to say about it
    if trop:
        return niveaux, sons, fermes, f"too many folders here (more than {DOSSIERS_MAX}): choose the one that holds the levels"
    if not niveaux and not disque and any(f.lower().endswith((".iso", ".cso")) for l in tout.values() for f in l):
        return [], sons, fermes, "a disc image in there: extract it first, then add it"
    return niveaux, sons, fermes, "" if niveaux else "no level here, only music" if sons else "no level here"


def analyser(chemins, faire, connus=()):
    """The events of "lire" (top of the file). faire(*fields): what to do with each. connus: the MP3 of a search before, among these paths"""
    dire = lambda *x: faire(*(str(y).translate({9: " ", 10: " ", 13: " "}) for y in x))
    dossiers, sons, fermes, donnes, vides = {}, {}, {}, {}, []  # by their path without capitals: the same thing given twice counts once
    for donne in chemins:
        x = os.path.normpath(os.path.abspath(donne))
        try:
            d, s, f, pourquoi = ouvrir(x)
        except (Abime, OSError) as e:
            d, s, f, pourquoi = [], [], [], str(e) if isinstance(e, Abime) else f"cannot be read ({e.strerror or e})"
        for liste, l in ((dossiers, d), (sons, s), (fermes, f), (donnes, s if est_mp3(x) and donne not in connus else [])):
            for y in l:
                liste.setdefault(os.path.normcase(y), y)
        if pourquoi:
            vides.append((x, pourquoi))
    vus = [examiner(d) for d in dossiers.values()]
    for r in vus:
        r["sons"] = [[sons.setdefault(os.path.normcase(y), y) for y in l] for l in sons_de(r["dossier"])]
    tous = list(sons.values())
    distribuer(vus, tous, {sons[y] for y in donnes})
    for r in vus:
        n, son = r["niveau"], ""
        if r["etat"] in ("pret", "chiffre"):
            son, pourquoi = r["son"], r["pourquoi"]
            if son and not secondes(son):
                son, pourquoi = "", ecouter(son)[1]
            elif not son:
                autres = sum(sons_de(r["dossier"], AUTRES_SONS), [])
                siens = [y for y in autres if any(a and a == b for a, b in zip(cles(nom_de(y)), cles(r["titre"])))]
                if siens or autres and not tous:
                    pourquoi = f"{os.path.basename((siens or autres)[0])} cannot be used, the music must be an .mp3 file"
            if r["etat"] == "pret" and not son:
                r["etat"], r["detail"] = "musique", pourquoi
        if r["etat"] == "pret":
            court = n["duree"] - (secondes(son) - n["decalage"])
            r["detail"] = "; ".join([f"the music ends {court:.0f} s before the level"] * (court >= 1) + ["no notes in it"] * (not n["notes"]))
        dire("niveau", r["etat"], r["place"], propre(r["titre"]), propre(r["artiste"]), r["dossier"], son, f"{n['duree']:.1f}" if n else 0, len(n["notes"]) if n else 0, r["empreinte"], r["detail"])
    for x, pourquoi in vides:
        dire("niveau", "rien", -1, "", "", x, "", 0, 0, "", pourquoi)
    for y in tous[:MP3_MAX]:
        if secondes(y):
            dire("musique", y, nom_de(y), f"{secondes(y):.1f}")
    for y in fermes.values():
        dire("ferme", "archive" if y.lower().endswith((".zip", *FERMEES)) and not os.path.isdir(vrai(y)) else "folder", y)
    dire("fini", len(vus))


# ---------------------------------------------------------------- the levels of a disc

def lignes(fichier):
    """The list given to convertir.py -> [(level, music, digest, title, name)], in the order of the menu. What a line does not say is \"\""""
    with open(vrai(fichier), encoding="utf-8-sig") as f:
        return [tuple((x + "\t\t\t\t").split("\t")[:5]) for x in f.read().split("\n") if x.strip()]


LISTE = "liste.txt"                         # the digests of the levels of the folder, and the names given to them: its date is that of the last change
NOM = 40                                    # letters in a name: as many as the editor of the game allows in a title


def donne(nom):
    """A name given by the person, as the games can show it"""
    return re.sub("[\ue000-\uf8ff]", "?", propre(nom)).strip()[:NOM].strip()


def preparer(fichier, but):
    """Checks every level of the list, then copies them and their music into the folder `but`: from then on, nobody can take them away.
    fichier: None = no level. -> how many"""
    l = lignes(fichier) if fichier else []
    if len(l) > MAX:
        raise Abime(f"{len(l)} levels, and there is room for {MAX}")
    if l:
        os.makedirs(but, exist_ok=True)
    elif not os.path.isdir(but):
        return 0
    noms, vus, duree = set(), {}, 0
    for i, (d, son, marque, titre, _) in enumerate(l, 1):
        r = examiner(os.path.normpath(os.path.abspath(d)))
        qui = titre or propre(r["titre"]) or os.path.basename(d)
        if r["etat"] != "pret":
            raise Abime(f"{qui}: " + (r["detail"] or "this level is encrypted"))
        if marque not in ("", r["empreinte"]):
            raise Abime(f"{qui}: its files have changed since it was added")
        if r["empreinte"] in vus:
            raise Abime(f"{qui}: the same level twice (numbers {vus[r['empreinte']]} and {i})")
        vus[r["empreinte"]] = i
        duree += r["niveau"]["duree"]
        if duree > 3600 * HEURES:
            raise Abime(f"{qui}: these levels last more than {HEURES} hours in all, which is too much for one disc")
        if not son:
            raise Abime(f"{qui}: no music was chosen for it")
        son = os.path.normpath(os.path.abspath(son))
        dure, pourquoi = ecouter(son)
        if not dure:
            raise Abime(f"{qui}: {pourquoi}")
        musique = comme_la_console(lire(son, SON))
        for nom, o in ((f"{i:02}.bin", lire(next(os.path.join(d, x) for x in ici(d) if x.upper() == "SECURE.BIN"), GROS)), (f"{i:02}.mp3", musique)):
            noms.add(nom)
            c = os.path.join(but, nom)
            if not os.path.exists(c) or os.path.getsize(c) != len(o) or open(c, "rb").read() != o:     # unchanged: what was made from it is still good
                with open(c, "wb") as f:
                    f.write(o)
    for x in set(os.listdir(but)) - noms:
        if re.fullmatch(r"\d\d\.(bin|mp3)", x):
            os.remove(os.path.join(but, x))
    c, texte = os.path.join(but, LISTE), "\n".join(e + "\t" * bool(x) + x for e, x in zip(vus, (donne(x[4]) for x in l)))
    if not os.path.exists(c) or open(c, encoding="utf-8").read() != texte:
        with open(c, "w", encoding="utf-8", newline="\n") as f:
            f.write(texte)
    return len(l)


@functools.lru_cache(None)
def choisis():
    """The levels of the working folder, in the order of the menu -> [what niveau() says, with the path of its music]"""
    import chemins
    r, noms = [], {}
    if os.path.exists(c := os.path.join(chemins.DLC, LISTE)):
        with open(c, encoding="utf-8") as f:
            noms = dict(x.split("\t", 1) for x in f.read().split("\n") if "\t" in x)
    while os.path.exists(c := os.path.join(chemins.DLC, f"{len(r) + 1:02}.bin")):
        with open(c, "rb") as f:
            n = niveau(f.read())
        r.append({**n, "titre": noms.get(f"{n['empreinte']:08x}") or n["titre"], "musique": c[:-4] + ".mp3", "fichier": c})
    return r


if __name__ == "__main__":
    if sys.argv[1:2] == ["lire"] and len(sys.argv) > 2:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        if sys.argv[2].startswith("garde="):
            reprendre(sys.argv.pop(2)[6:])
        l = [y for x in sys.argv[2:] for y in (lignes(x[1:]) if x[0] == "@" else [(x, "")])]
        analyser([x[0] for x in l], lambda *x: print(*x, sep="\t", flush=True), {x[0] for x in l if x[1] == "seen"})
    elif sys.argv[1:2] == ["script"] and len(sys.argv) == 4:
        try:
            mots = script(niveau(lire(os.path.join(sys.argv[2], "SECURE.BIN"), GROS)))
        except Abime as e:
            sys.exit(str(e))
        with open(sys.argv[3], "wb") as f:
            f.write(struct.pack(f"<{len(mots)}i", *mots))
    elif sys.argv[1:2] == ["preparer"] and len(sys.argv) == 4:
        try:
            print(preparer(sys.argv[2], sys.argv[3]), "levels")
        except Abime as e:
            sys.exit(str(e))
    else:
        sys.exit(__doc__)
