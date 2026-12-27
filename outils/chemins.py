# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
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
SORTIE = os.environ.get("FABRIQUE_SORTIE") or os.path.join(TRAVAIL, "ps2")
DONNEES, SCRIPTS, SONS = (os.path.join(AFS, x) for x in ("DivaDataList", "DivaScriptList", "DivaSoundList"))
# the Windows tool's own, else the computer's, else the small one from fabrique/ffmpeg/compiler.sh, which only reads the game's files and mp3
FFMPEG = os.environ.get("FABRIQUE_FFMPEG") or shutil.which("ffmpeg") or os.path.join(PROJET, "fabrique", "obj", "ffmpeg.exe")
SANS_FENETRE = {"creationflags": 0x08000000} if os.name == "nt" else {}   # for subprocess: no console window flashing up
CHANSONS = os.environ.get("FABRIQUE_CHANSONS") or os.path.join(PROJET, "perso")      # added songs
PAROLES = os.environ.get("FABRIQUE_PAROLES") or os.path.join(PROJET, "lyrics")        # text files of the person (paroles.py)
_d = os.path.join(PROJET, "outils")
sys.path[:] = [_d] + [x for x in sys.path if x != _d]


def liste(archive):
    """{rank: name} of an archive"""
    r = {}
    for l in open(os.path.join(AFS, f"liste_{archive}.tsv"), encoding="utf-8").read().splitlines()[1:]:
        c = l.split("\t")
        r[int(c[0])] = c[3]
    return r
