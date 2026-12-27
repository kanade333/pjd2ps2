# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""From a person's disc image to their PS2 ISO, in one go. This is what the fabrique/ window runs; it also works by hand:

  python -I -X utf8 convertir.py game.iso output.iso [travail=folder] [programme=portage.elf] [processus=N] [verifier | verifiee]

Only files that the disc lets anyone read are used: its title sheet (PARAM.SFO), its three archives, its intro video and its icon.
Its program is encrypted there, and left alone. If this image holds it in the clear, the lyrics are read in it, and nothing else (paroles.py).

Writes one line per event, fields separated by tabs:
  etape   controle | lecture | donnees | disque     progress (0 to 1)
  bon     exacte | autre                 (is the image that of the disc, byte for byte?)
  erreur  code      detail               (each code has its sentence in fabrique/Textes.cs; "inattendue": the tool failed, not the image)
  fini    path      bytes     [sans_intro]     (FFmpeg could not be used: the game does without its intro video)
verifier    stops after the check
verifiee    it has just been done: skip it ("verifiee=exacte" if it said so)
travail     folder for the files taken from the game and the converted ones, 3 GB; it is created if needed, and kept. Without it, they
            go to a temporary folder, deleted at the end
programme   the PS2 program, already compiled; ps2/obj/portage.elf by default
processus   how many files are converted at the same time, 61 at most

Until it is complete, the disc is called output.iso.partiel. In the meantime travail/partiel.txt contains its path: whoever stops this script
by force (fabrique/Travail.cs) then knows what to delete.
"""
import contextlib
import io
import os
import struct
import sys
import tempfile
import traceback
import zlib
from concurrent.futures import BrokenExecutor

JEU, VERSION = "ULJM-05472", "1.01"
OCTETS, EMPREINTE = 1402929152, "098758b6d50c584b874e032b15e5b68aa97e5a16"      # SHA-1 of the disc image (redump.org)
AUTRES = True                      # also proceed with an image of the same game that is not exactly that of the disc, after saying so
ARCHIVES = ["DivaDataList", "DivaScriptList", "DivaSoundList"]
SEULS = ["PSP_GAME/ICON0.PNG", "PSP_GAME/USRDIR/media/movie/Opening.pmf"]
PROGRAMME = ["PSP_GAME/SYSDIR/EBOOT.BIN", "PSP_GAME/SYSDIR/BOOT.BIN"]
PARTS = {"lecture": .12, "donnees": .76, "disque": .12}   # of the total time, roughly


class Refus(Exception):
    """What the person can do something about: code, detail"""


def dire(*champs):
    if sys.stdout:
        print(*(str(x).translate({9: " ", 10: " ", 13: " "}) for x in champs), sep="\t", flush=True)


class Avance:
    """Progress of a step, written every two hundredths"""
    def __init__(self, etape, total):
        self.etape, self.total, self.faits, self.dit = etape, max(1, total), 0, -1

    def __call__(self, n=1):
        self.faits += n
        p = int(50 * self.faits / self.total)
        if p != self.dit:
            self.dit = p
            debut, part = 0, 1                  # the check is counted separately
            if self.etape in PARTS:
                noms = list(PARTS)
                debut, part = sum(PARTS[k] for k in noms[:noms.index(self.etape)]), PARTS[self.etape]
            dire("etape", self.etape, f"{debut + part * min(1, self.faits / self.total):.3f}")


# ---- images ----
class Source(io.BufferedReader):
    """The game image: an error when reading it must not be mistaken for one of the files being written"""
    def read(self, n=-1):
        try:
            return super().read(n)
        except OSError as e:
            raise Refus("image", os.path.basename(self.name)) from e


class Cso:
    """CISO / CSO image (blocks compressed with deflate), read like an ordinary file"""
    def __init__(self, f):
        self.f, self.pos, self.garde = f, 0, (-1, b"")
        _, entete, self.taille, self.bloc, version, self.decalage = struct.unpack("<4sIQI2B", f.read(22))
        n = (self.taille + self.bloc - 1) // self.bloc if self.bloc else 0
        if version > 1 or not 2048 <= self.bloc <= 1 << 20 or n > 1 << 24:
            raise Refus("format", "CSO")
        f.seek(24)
        d = f.read(4 * n + 4)
        if len(d) != 4 * n + 4:
            raise Refus("coupe")
        self.index = struct.unpack(f"<{n + 1}I", d)

    def seek(self, pos):
        self.pos = pos

    def un(self, n):
        if self.garde[0] != n:
            a, b = self.index[n], self.index[n + 1]
            debut, fin = (a & 0x7FFFFFFF) << self.decalage, (b & 0x7FFFFFFF) << self.decalage
            voulu = min(self.bloc, self.taille - n * self.bloc)
            self.f.seek(debut)
            d = self.f.read(voulu if a >> 31 else fin - debut)
            if not a >> 31:
                try:
                    d = zlib.decompressobj(-15).decompress(d, voulu)
                except zlib.error:
                    raise Refus("abime")
            if len(d) != voulu:
                raise Refus("coupe")
            self.garde = n, d
        return self.garde[1]

    def read(self, n):
        n, r = max(0, min(n, self.taille - self.pos)), bytearray()
        while len(r) < n:
            b, dedans = divmod(self.pos, self.bloc)
            x = self.un(b)[dedans:dedans + n - len(r)]
            r += x
            self.pos += len(x)
        return bytes(r)


def ouvrir(chemin):
    """-> (file, image)"""
    try:
        f = Source(io.FileIO(chemin))
    except OSError as e:
        raise Refus("image", os.path.basename(chemin)) from e
    tete = f.read(16)
    f.seek(0)
    if tete[:4] == b"CISO":
        return f, Cso(f)
    if tete[:8] in (b"MComprHD",) or tete[:4] in (b"ZISO", b"JISO", b"DAX\0", b"Rar!", b"PK\3\4") or tete[:6] == b"7z\xbc\xaf\x27\x1c":
        raise Refus("compresse", tete[:4].decode("latin-1").strip("\0"))
    return f, f


def fiche(d):
    """PARAM.SFO -> {key: value}"""
    r, (cles, valeurs, n) = {}, struct.unpack_from("<3I", d, 8)
    for i in range(min(n, 100)):
        cle, genre, taille, _, ou = struct.unpack_from("<2H3I", d, 20 + 16 * i)
        v = d[valeurs + ou:valeurs + ou + taille]
        r[d[cles + cle:].split(b"\0")[0].decode("ascii", "replace")] = v.split(b"\0")[0].decode("utf-8", "replace") if genre == 0x204 else v
    return r


def reconnaitre(image):
    """-> {path: (sector, size)}, function that reads a file; raises Refus if it is not the right game"""
    import iso_psp
    image.seek(16 * iso_psp.SECTEUR)
    if image.read(6)[1:] != b"CD001":
        raise Refus("pas_iso")
    fichiers = {c: (s, t) for c, s, t, dossier in iso_psp.entrees(image) if not dossier}

    def lire(c):
        s, t = fichiers[c]
        image.seek(s * iso_psp.SECTEUR)
        d = image.read(t)
        if len(d) != t:
            raise Refus("coupe")
        return d
    if "PSP_GAME/PARAM.SFO" not in fichiers:
        raise Refus("pas_psp")
    f = fiche(lire("PSP_GAME/PARAM.SFO"))
    numero = str(f.get("DISC_ID", "")).replace("-", "")
    if numero != JEU.replace("-", ""):
        titre = f.get("TITLE")
        raise Refus("autre_jeu", f"{titre} ({numero})" if titre and numero else titre or numero or "untitled")
    manquants = [c for c in SEULS + [f"PSP_GAME/USRDIR/media/afs/{a}.afs" for a in ARCHIVES] if c not in fichiers]
    if manquants:
        raise Refus("incomplet", ", ".join(c.rsplit("/", 1)[-1] for c in manquants))
    if f.get("DISC_VERSION") != VERSION:
        raise Refus("version", str(f.get("DISC_VERSION")))
    for c, (s, t) in fichiers.items():      # is everything really inside the image?
        if c.endswith(".afs"):
            image.seek(s * iso_psp.SECTEUR + t - 1)
            if len(image.read(1)) != 1:
                raise Refus("coupe")
    return fichiers, lire


def exacte(image, octets):
    """Is the image that of the disc? Reads everything"""
    import hashlib
    if octets != OCTETS:
        return False
    h, a = hashlib.sha1(), Avance("controle", octets)
    image.seek(0)
    while d := image.read(1 << 22):
        h.update(d)
        a(len(d))
    return h.hexdigest() == EMPREINTE


# ---- steps ----
def extraire(image, fichiers, lire):
    import afs
    import chemins
    import iso_psp
    a = Avance("lecture", sum(fichiers[f"PSP_GAME/USRDIR/media/afs/{x}.afs"][1] for x in ARCHIVES))

    def garder(c):
        but = os.path.join(chemins.ISO, *c.split("/"))
        os.makedirs(os.path.dirname(but), exist_ok=True)
        with open(but, "wb") as s:
            s.write(lire(c))
    try:
        for c in SEULS:
            garder(c)
        for x in ARCHIVES:
            afs.extraire(image, os.path.join(chemins.AFS, x), fichiers[f"PSP_GAME/USRDIR/media/afs/{x}.afs"][0] * iso_psp.SECTEUR, a)
    except (ValueError, MemoryError) as e:      # out of memory: the image announces absurd sizes
        raise Refus("abime", repr(e)) from e
    for c in PROGRAMME:
        with contextlib.suppress(Refus, KeyError, MemoryError):     # damaged or missing: the game does without lyrics
            garder(c)
    import paroles                              # not before: it needs the lists of the archives
    if os.path.isdir(chemins.PAROLES):
        with contextlib.suppress(OSError):      # a folder that nobody can write to
            paroles.preparer()
    print(*paroles.bilan(), sep="\n", file=sys.stderr)


def silence():
    """In the worker processes: nothing to print, and make way for other programs"""
    sys.stdout = open(os.devnull, "w", encoding="utf-8")


def plein(e):
    """No room left on the drive?"""
    return isinstance(e, OSError) and (e.errno == 28 or getattr(e, "winerror", 0) in (112, 39))


def lecteur(chemin):
    return os.path.splitdrive(chemin)[0].removeprefix("\\\\?\\") or chemin


def accident(e):
    """Did the computer get in the way (a program stopped by another one, no memory left...)? The image has nothing to do with it"""
    return isinstance(e, (OSError, MemoryError, ImportError, BrokenExecutor)) and not isinstance(e, FileNotFoundError)


def ffmpeg():
    """Does it start, and read the added songs? The game does without it and without them, but it is better to know"""
    import subprocess
    import chemins

    def marche(*a):
        try:
            r = subprocess.run([chemins.FFMPEG, *a], stdin=subprocess.DEVNULL, capture_output=True, **chemins.SANS_FENETRE)
            return not r.returncode and r.stdout
        except OSError:
            return False
    if not marche("-version"):
        print("FFmpeg could not start: no intro video, and the level editor will not know where the music is loud.", file=sys.stderr)
    sons = [f for f in os.listdir(chemins.CHANSONS) if f.endswith(".mp3")] if os.path.isdir(chemins.CHANSONS) else []
    if not all(marche("-v", "error", "-t", "1", "-i", os.path.join(chemins.CHANSONS, f), "-af", "volume=0dB", "-f", "s16le", "-") for f in sons):
        print("This FFmpeg cannot read the added songs: the disc is made without them.", file=sys.stderr)
        os.environ["FABRIQUE_CHANSONS"] = chemins.CHANSONS = os.path.join(chemins.TRAVAIL, "without_songs")      # a folder that does not exist


def donnees(processus):
    import fabriquer
    sortie, sys.stdout = sys.stdout, open(os.devnull, "w", encoding="utf-8")     # the scripts report what they are doing
    try:
        a = None

        def suivi(nom, faits, total):
            nonlocal a, sortie
            a = a or Avance("donnees", total)
            sys.stdout, muet = sortie, sys.stdout
            a()
            sys.stdout = muet
        erreurs = fabriquer.fabriquer(fabriquer.tout(), processus, suivi, silence)
    finally:
        sys.stdout = sortie
    graves = [x for x in erreurs if not x[0].startswith("intro:")]
    if graves:
        nom, e = max(graves, key=lambda x: 2 * plein(x[1]) + accident(x[1]))      # the most telling one
        print(f"{len(graves)} files failed, including {nom}", file=sys.stderr)
        if accident(e):
            raise e
        raise RuntimeError(repr(e)) from e
    for x in erreurs:
        print(*x, file=sys.stderr)
    return not erreurs


@contextlib.contextmanager
def vers(sortie):
    """What goes wrong inside comes from the place where the disc is saved"""
    try:
        yield
    except OSError as e:
        raise Refus("place", lecteur(sortie)) if plein(e) else Refus("sortie", os.path.basename(sortie)) from e


@contextlib.contextmanager
def reserver(sortie):
    """-> output.iso.partiel, open: until it is closed, Windows lets no one delete it, so no one else can make the same disc"""
    import chemins
    nom, note = sortie + ".partiel", os.path.join(chemins.TRAVAIL, "partiel.txt")
    os.makedirs(chemins.TRAVAIL, exist_ok=True)
    with vers(sortie):
        try:
            if os.path.exists(nom):
                os.remove(nom)          # what is left of a conversion stopped by force
            f = open(nom, "xb")
        except OSError as e:
            if isinstance(e, FileExistsError) or getattr(e, "winerror", 0) == 32:
                raise Refus("occupe") from e
            raise
    try:
        with open(note, "w", encoding="utf-8") as g:
            g.write(nom)
        yield f
    finally:
        f.close()
        with contextlib.suppress(OSError):
            if os.path.exists(nom):
                os.remove(nom)
            os.remove(note)


def disque(p, sortie, elf):
    import shutil
    import chemins
    import disque as d
    import iso_ps2
    shutil.copyfile(elf, os.path.join(chemins.SORTIE, d.PROGRAMME))
    liste = d.fichiers()
    a = Avance("disque", sum(os.path.getsize(c) for _, c in liste))
    with vers(sortie):
        iso_ps2.fabriquer(p.name, liste, a)
        p.close()
        os.replace(p.name, sortie)              # the ISO appears all at once, complete


def controler(f, image, options):
    """-> {path: (sector, size)}, function that reads a file. options["verifiee"] then says whether the image is exactly that of the disc"""
    try:
        fichiers, lire = reconnaitre(image)
        if "verifiee" not in options:
            pareille = exacte(image, image.taille if image is not f else f.seek(0, 2))
            if not pareille and not AUTRES:
                raise Refus("autre_image")
            options["verifiee"] = "exacte" if pareille else "autre"
            dire("bon", options["verifiee"])
    except MemoryError as e:                    # absurd sizes, here too
        raise Refus("abime", repr(e)) from e
    return fichiers, lire


def convertir(f, image, sortie, options):
    import chemins
    programme = options.get("programme") or os.path.join(chemins.PROJET, "ps2", "obj", "portage.elf")
    # what would stop everything at the end: better to know it now
    if not os.path.isfile(programme):
        sys.exit(f"The PS2 program is missing: {programme}. Compile it first (docs/ps2.md), or say where it is with programme=")
    with vers(sortie):
        if os.path.exists(sortie):
            if os.path.samefile(f.name, sortie):
                raise Refus("memes")
            open(sortie, "r+b").close()
            os.rename(sortie, sortie)
    fichiers, lire = controler(f, image, options)
    ffmpeg()
    with reserver(sortie) as p:
        extraire(image, fichiers, lire)
        intro = donnees(int(options.get("processus", min(24, os.cpu_count() or 4))))
        disque(p, sortie, programme)
    dire("fini", sortie, os.path.getsize(sortie), *([] if intro else ["sans_intro"]))


def complet(chemin):
    """Full path. Beyond 260 characters, most computers only accept it with this prefix"""
    r = os.path.abspath(chemin)
    if os.name != "nt" or len(r) < 250 or r.startswith("\\\\?\\"):
        return r
    return "\\\\?\\UNC" + r[1:] if r.startswith("\\\\") else "\\\\?\\" + r


def expliquer(code, detail=""):
    """By hand: the sentence that the window would display. It comes from its source code, which is not next to this script inside the tool"""
    import re
    textes = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "fabrique", "Textes.cs")
    if os.path.exists(textes):
        with open(textes, encoding="utf-8") as f:
            if m := re.search(f'"e_{code}", "(.*)"}}', f.read()):
                print(m[1].replace("{0}", str(detail)), file=sys.stderr)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    jeu, sortie = map(complet, sys.argv[1:3])
    options = dict(x.partition("=")[::2] for x in sys.argv[3:])
    if set(options) - {"travail", "programme", "processus", "verifier", "verifiee"} or options.get("processus", "1") not in map(str, range(1, 62)):
        sys.exit(__doc__)
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    if options.get("travail"):
        os.environ["FABRIQUE_TRAVAIL"] = os.path.abspath(options["travail"])
    try:
        f, image = ouvrir(jeu)
        if "verifier" in options:
            controler(f, image, options)
        elif os.environ.get("FABRIQUE_TRAVAIL"):
            convertir(f, image, sortie, options)
        else:
            with tempfile.TemporaryDirectory(prefix="pjd2ps2_", ignore_cleanup_errors=True) as d:
                os.environ["FABRIQUE_TRAVAIL"] = d
                convertir(f, image, sortie, options)
    except (Refus, OSError):
        raise
    except Exception as e:
        if options.get("verifiee") == "exacte" or accident(e):
            raise                               # the image is not to blame
        traceback.print_exc()
        raise Refus("abime", repr(e)[:500])


if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        if not isinstance(e, Refus):
            traceback.print_exc()
            e = Refus("place", lecteur(os.environ.get("FABRIQUE_TRAVAIL", ""))) if plein(e) else Refus("inattendue", repr(e)[:500])
        elif e.__cause__:
            print(repr(e.__cause__), file=sys.stderr)
        dire("erreur", *e.args)
        expliquer(*e.args)
        sys.exit(4 if e.args[0] == "inattendue" else 2)
