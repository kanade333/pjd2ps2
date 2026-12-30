# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Where the files are. By default in donnees/; the Windows tool (fabrique/) gives its own working folder.

  ISO     files of the PSP game image (extracted by iso_psp.py)
  AFS     contents of its three archives, and liste_*.tsv: rank, size, position and name of each entry (afs.py)
  SORTIE  files made for the PS2
"""
import os
import shutil
import sys

PROJET = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TRAVAIL = os.environ.get("FABRIQUE_TRAVAIL") or os.path.join(PROJET, "donnees")
ISO, AFS = os.path.join(TRAVAIL, "iso"), os.path.join(TRAVAIL, "afs")
MENUS = os.path.join(TRAVAIL, "menus.txt")      # what the menus come from (convertir.py)
SORTIE = os.environ.get("FABRIQUE_SORTIE") or os.path.join(TRAVAIL, "ps2")
DONNEES, SCRIPTS, SONS = (os.path.join(AFS, x) for x in ("DivaDataList", "DivaScriptList", "DivaSoundList"))
# the Windows tool's own, else the computer's, else the small one from fabrique/ffmpeg/compiler.sh, which only reads the game's files and mp3
FFMPEG = os.environ.get("FABRIQUE_FFMPEG") or shutil.which("ffmpeg") or os.path.join(PROJET, "fabrique", "obj", "ffmpeg.exe")
SANS_FENETRE = {"creationflags": 0x08000000} if os.name == "nt" else {}   # for subprocess: no console window flashing up
CHANSONS = os.environ.get("FABRIQUE_CHANSONS") or os.path.join(PROJET, "perso")      # added songs
PAROLES = os.environ.get("FABRIQUE_PAROLES") or os.path.join(PROJET, "lyrics")        # text files of the person (paroles.py)
DLC = os.environ.get("FABRIQUE_DLC") or os.path.join(TRAVAIL, "niveaux")              # levels of the PSP's editor, chosen by the person (dlc.py puts them there)
# lecture/, next to outils/: modules of the same names, which find the menus, the rules and the names in the program of the image when it can be
# read as it is. convertir.py turns them on, for itself and for the processes it starts
OUTILS, LECTURE = os.path.join(PROJET, "outils"), os.path.join(PROJET, "lecture")


def choisir(lecture):
    """lecture/ goes just before outils/ among the folders of modules, or leaves them. The others keep their place: wii/outils/ goes before outils/"""
    def rang(d):
        return next((i for i, x in enumerate(sys.path) if os.path.normcase(os.path.abspath(x)) == os.path.normcase(d)), None)
    os.environ["FABRIQUE_LECTURE"] = str(int(lecture))
    if (i := rang(LECTURE)) is not None:
        del sys.path[i]
    if lecture and os.path.isdir(LECTURE):
        sys.path.insert(rang(OUTILS) or 0, LECTURE)


def reprendre(nom, espace):
    """A module of lecture/ starts as the one of outils/, all of it, in its own namespace; then it replaces some of its values"""
    f = os.path.join(OUTILS, nom + ".py")
    with open(f, encoding="utf-8") as g:
        exec(compile(g.read(), f, "exec"), espace)


choisir(os.environ.get("FABRIQUE_LECTURE") == "1")


def liste(archive):
    """{rank: name} of an archive"""
    r = {}
    for l in open(os.path.join(AFS, f"liste_{archive}.tsv"), encoding="utf-8").read().splitlines()[1:]:
        c = l.split("\t")
        r[int(c[0])] = c[3]
    return r
