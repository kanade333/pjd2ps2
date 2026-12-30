# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The PS2 disc: which files, in which order and in which folders.

  python -I -X utf8 disque.py output.iso [discret] [logo=PS2_game.iso]      from the files made by fabriquer.py and the program (portage.elf) in
                                                                            donnees/ps2

discret     no text on the screen while the game starts, unless something goes wrong
logo        the PlayStation 2 logo of this game comes first (logo_ps2.py)
"""
import os
import re
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins
import iso_ps2
import logo_ps2
import niveaux
import nom

PROGRAMME = "portage.elf"
MARQUE = b"start-up text hidden: "                 # followed by 0 or 1 in the program (ps2/src/secours.c)
FACULTATIFS = {"INTRO.MUS", "INTRO.M2V"}   # without FFmpeg, no intro video: the game does without it
UNITE = 64 * 1024                           # one sum for each piece of this size (ps2/src/fichiers.h)


def contenu():
    """The edge of the disc reads more than twice as fast as the center: music at the center, data to load at the edge"""
    r = [f"BGM{n:02}.MUS" for n in (*range(39), *range(40, 58))]
    r += ["INTRO.MUS", "INTRO.M2V"]        # read at the same time: side by side
    r += [f"ATT{n:02}.PLN" for n in range(59)] + [f"GAL{n:03}.PLN" for n in range(137)] + [f"OBJ{n:03}.SCN" for n in range(112)]
    r += [x for n in range(10) for x in (f"PIECE{n}.SCN", f"ACTE{n}.PAK")]
    r += ["LOGOS.PAK", "ACCUEIL.PAK", "TUNNEL.SCN"] + [f"TITRE{n}.SCN" for n in range(1, 6)]
    r += [x for n in range(1, 37) for x in (f"CH{n:02}.PAK", f"C1_{n:02}.DAN", f"C2_{n:02}.DAN")]
    r += [f"COST{n:02}.PAK" for n in range(53)]
    ajoutees = sorted(f.upper() for f in os.listdir(chemins.SORTIE) if re.fullmatch(r"per\d\d\.\w+", f) and int(f[3:5]) <= niveaux.AVANT)
    choisis = [f"PER{n:02}" for n in niveaux.numeros()]
    if ajoutees or choisis:      # their dances and their stages
        r += [f"DEC{n:02}.SCN" for n in range(32)] + ["DANSES.DAN", "DANSES0.DAN", "DANSES1.DAN", "DANSES2.DAN"] + ajoutees
    return [x + ".MUS" for x in choisis] + r + [x + ".PAK" for x in choisis] + ["CREDITS.PAK", "CHAMBRE.PAK", "GALERIE.PAK", "COMMUN.PAK"]


# The console's drive only sees the first sector of a folder, about forty files.
# Same folders as fichier_chemin (ps2/src/fichiers.c).
DOSSIERS = [(r"ATT[0-2]", "ATT0"), (r"ATT", "ATT1"), (r"BGM[45]", "BGM1"), (r"BGM", "BGM"), (r"COST[0-2]", "COST0"), (r"COST", "COST1"), (r"C1", "C1"),
            (r"C2", "C2"), (r"CH..\.", "CH"), (r"OBJ0[0-3]", "OBJ0"), (r"OBJ0[4-7]", "OBJ1"), (r"OBJ", "OBJ2"), (r"PIECE|ACTE|TITRE\d", "ROOM"),
            (r"DEC|DANSES", "EDIT"), (r"GAL0[0-3]", "GAL0"), (r"GAL0[4-7]", "GAL1"), (r"GAL0|GAL1[01]", "GAL2"), (r"GAL1", "GAL3")]


def dossier(nom):
    if m := re.match(r"PER(\d\d)", nom):        # PERSO, then PERSO1 to PERSO4 for the levels: two files for each song, sixteen songs in a folder
        return f"PERSO{(int(m[1]) - 1) // 16 or ''}/"
    return next((d + "/" for motif, d in DOSSIERS if re.match(motif, nom)), "")


def somme(d):
    """Of the 32-bit words, the last one completed by zeros"""
    return sum(memoryview(d + bytes(-len(d) % 4)).cast("I")) & 0xFFFFFFFF


def sommes(liste):
    """sommes.dat: how the game knows that a file has really been read (ps2/src/fichiers.c). The musics carry their own sums"""
    table, toutes = b"", []
    for n, chemin in liste:
        h = 0
        for c in n.rsplit("/")[-1].lower().encode("ascii"):
            h = h * 31 + c & 0xFFFFFFFF
        table += struct.pack("<3I", h, os.path.getsize(chemin), len(toutes))
        with open(chemin, "rb") as f:
            while d := f.read(UNITE):
                toutes.append(somme(d))
    table += struct.pack(f"<{len(toutes)}I", *toutes)
    return b"SOM1" + struct.pack("<3I", len(liste), len(toutes), somme(table)) + table


def programme(chemin, discret):
    with open(chemin, "rb") as f:
        d = f.read()
    if d.count(MARQUE + b"0") != 1:
        if discret:
            raise ValueError(f"{chemin} cannot hide its start-up text")
        return d
    return d.replace(MARQUE + b"0", MARQUE + (b"1" if discret else b"0"))


def fichiers(discret=False):
    """-> [(name on the disc, path or contents)], the program first"""
    ici = lambda n: os.path.join(chemins.SORTIE, n.lower())
    manquants = [n for n in contenu() if not os.path.exists(ici(n))]
    if set(manquants) - FACULTATIFS:
        raise FileNotFoundError(f"missing: {', '.join(manquants[:5])} (run outils/fabriquer.py tout)")
    elf = programme(ici(PROGRAMME), discret)
    r = [(nom.DEMARRAGE, elf), (nom.NOM + ".ELF", elf)]             # two names: the second one is launched from a USB stick
    donnees = [(dossier(n) + n, ici(n)) for n in contenu() if n not in manquants]
    return r + donnees + [("SOMMES.DAT", sommes([x for x in donnees if not x[0].endswith(".MUS")]))]


if __name__ == "__main__":
    options = dict(x.partition("=")[::2] for x in sys.argv[2:])
    if len(sys.argv) < 2 or set(options) - {"discret", "logo"}:
        sys.exit(__doc__)
    logo = logo_ps2.lire(options["logo"]) if "logo" in options else (None, "")
    if not logo:
        sys.exit(f"no PlayStation 2 logo in {options['logo']}")
    try:
        print(iso_ps2.fabriquer(sys.argv[1], fichiers("discret" in options), logo=logo[0]))
    except (FileNotFoundError, ValueError) as e:
        sys.exit(e)
