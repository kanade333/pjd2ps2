# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""The PS2 disc: which files, in which order and in which folders.

  python -I -X utf8 disque.py output.iso      from the files made by fabriquer.py and the program (portage.elf) in donnees/ps2
"""
import os
import re
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins
import iso_ps2
import nom

PROGRAMME = "portage.elf"
FACULTATIFS = {"INTRO.MUS", "INTRO.M2V"}   # without FFmpeg, no intro video: the game does without it


def contenu():
    """The edge of the disc reads more than twice as fast as the center: music at the center, data to load at the edge"""
    r = [f"BGM{n:02}.MUS" for n in (*range(39), *range(40, 55))]
    r += ["INTRO.MUS", "INTRO.M2V"]        # read at the same time: side by side
    r += [f"ATT{n:02}.PLN" for n in range(59)] + [f"GAL{n:03}.PLN" for n in range(137)] + [f"OBJ{n:03}.SCN" for n in range(112)]
    r += [x for n in range(10) for x in (f"PIECE{n}.SCN", f"ACTE{n}.PAK")]
    r += [x for n in range(1, 37) for x in (f"CH{n:02}.PAK", f"C1_{n:02}.DAN", f"C2_{n:02}.DAN")]
    r += [f"COST{n:02}.PAK" for n in range(53)]
    ajoutees = sorted(f.upper() for f in os.listdir(chemins.SORTIE) if re.fullmatch(r"per\d\d\.\w+", f))
    if ajoutees:      # their dances and their stages
        r += [f"DEC{n:02}.SCN" for n in range(32)] + ["DANSES.DAN", "DANSES0.DAN", "DANSES1.DAN", "DANSES2.DAN"] + ajoutees
    return r + ["CREDITS.PAK", "CHAMBRE.PAK", "GALERIE.PAK", "COMMUN.PAK"]


# The console's drive only sees the first sector of a folder, about forty files.
# Same folders as fichier_chemin (ps2/src/fichiers.c).
DOSSIERS = [(r"ATT[0-2]", "ATT0"), (r"ATT", "ATT1"), (r"BGM[45]", "BGM1"), (r"BGM", "BGM"), (r"COST[0-2]", "COST0"), (r"COST", "COST1"), (r"C1", "C1"),
            (r"C2", "C2"), (r"CH..\.", "CH"), (r"OBJ0[0-3]", "OBJ0"), (r"OBJ0[4-7]", "OBJ1"), (r"OBJ", "OBJ2"), (r"PIECE|ACTE", "ROOM"),
            (r"DEC|DANSES", "EDIT"), (r"PER", "PERSO"), (r"GAL0[0-3]", "GAL0"), (r"GAL0[4-7]", "GAL1"), (r"GAL0|GAL1[01]", "GAL2"), (r"GAL1", "GAL3")]


def dossier(nom):
    return next((d + "/" for motif, d in DOSSIERS if re.match(motif, nom)), "")


def fichiers():
    """-> [(name on the disc, path)], the program first"""
    ici = lambda n: os.path.join(chemins.SORTIE, n.lower())
    manquants = [n for n in contenu() if not os.path.exists(ici(n))]
    if set(manquants) - FACULTATIFS:
        raise FileNotFoundError(f"missing: {', '.join(manquants[:5])} (run outils/fabriquer.py tout)")
    r = [(nom.DEMARRAGE, ici(PROGRAMME)), (nom.NOM + ".ELF", ici(PROGRAMME))]   # two names: the second one is launched from a USB stick
    return r + [(dossier(n) + n, ici(n)) for n in contenu() if n not in manquants]


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    try:
        print(iso_ps2.fabriquer(sys.argv[1], fichiers()))
    except FileNotFoundError as e:
        sys.exit(e)
