# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The texts of the menus, and what the home screen needs: places, camera, excerpts of the songs, pages of the gallery -> accueil.dat
(AccueilFichier in ps2/src/formats.h).

  python -I -X utf8 accueil.py              prints the texts and the excerpts
  python -I -X utf8 accueil.py output.dat

The program of the game is not read: these texts are ours, and say what our own program does; the places were measured on pictures of the
screen; the rest is chosen by us, or comes from the files of the disc that can be read: camera, music, notes.
"""
import functools
import os
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # first: it sets where the modules come from
import chambre
import chansons
import costumes
import exporter_ps2
import igb
import interface
import mat
import musique
import regles

# ---- the places ----
# Middle of the piece or of the text, or its corner when the program draws it with COIN (ps2/src/habillage.c, accueil.c)
LIEUX = [(63, 0), (0, 0), (0, 8), (0, 0),                   # the four pieces of the banner at the top
         (288, 45), (306, 116),                             # help: its panel; left side and middle height of its text
         (320, 26), (327, 33),                              # ACHIEVEMENT; its number, when it has three digits
         *[(0, 0)] * 5,                                     # not read by the program
         (329, 41), (344, 59),                              # costume, or item of the room: frame and picture
         (337, 208), (331, 206), (375, 214),                # large button: its plate, its glow; middle and top of its name
         (0, 0),                                            # not read
         (142, 213), (165, 236)]                            # title screen: NEW GAME, LOAD GAME

# ---- the texts ----
COULEURS = ["pink", "blue", "orange", "yellow", "light blue", "white"]                      # of the song icons, in the order of their numbers
ACCUEIL = [                                                 # the pages, as the main menu lists them, and what they are for
    ("Play a Song", "Choose a song, then a", "level, and press the", "buttons to the beat."),
    ("Costumes", "Change Miku's outfit.", "You win new ones by", "playing songs."),
    ("Miku's Room", "Watch Miku at home and", "furnish her room with", "what you have won."),
    ("Level Editor", "Write your own notes", "for the songs, then", "play them."),
    ("Save", "Save your game on the", "memory card.", "Triangle: delete your", "scores and prizes."),
    ("Options", "Sound, screen, buttons", "and delays."),
    ("Gallery", "Look at the pictures", "you have won, or watch", "the intro video."),
    ("Title Screen", "Go back to the first", "screen of the game.")]
OPTIONS = [("Music Volume", "How loud the songs", "are, from 0 to 10."), ("Sound Volume", "How loud the buttons", "and the menus are.")]
MODES = [("New Level", "Write the notes of a song from scratch."),                          # of the editor
         ("Edit a Level", "Change or finish one of your levels."),
         ("Play a Level", "Play a song with the notes that you have written."),
         ("Watch a Clip", "Sit back and enjoy the show of a song.")]
GAINS = ["New song!", "Hard level unlocked!", "Clip unlocked!", "New costume!", "New item for the room!"]
VUES, ATTENTES, IMAGES = 0x270, 59, 137                     # of the gallery: first file, how many loading pictures, how many others
N_VUES = 2 + ATTENTES + IMAGES                              # with the intro video and the credits


def poster(i):
    """The number of picture i of the gallery among the posters, that only the name of its file tells, or 0"""
    nom = chansons.DONNEES[VUES + 2 * (i - 2 - ATTENTES)] if i >= 2 + ATTENTES else ""
    return int(nom[7:9]) + 1 if nom.startswith("poster_") else 0


def quatre(lignes):
    return [*lignes, "", "", "", ""][:4]


# In the order of the numbers T_ of ps2/src/habillage.h. The program never cuts a line: each group says how many letters it has room for
GROUPES = [
    (24, [nom for nom, *_ in ACCUEIL]), (22, [x for _, *aide in ACCUEIL for x in quatre(aide)]), (24, ["Main Menu"]),
    (40, ["Go to Miku's room?", "Open the level editor?", "Open the gallery?"]),
    (40, ["Go back to the title screen?", "What you have won is saved", "after each song."]),
    (15, [nom for nom, *_ in OPTIONS]), (22, [x for _, *aide in OPTIONS for x in aide]),
    (25, ["%d BPM"]), (9, ["Easy", "Normal", "Hard"]), (18, ["Best Score %d"]),
    (12, ["Watch"]),                                        # large button, for the clip
    (40, ["Play this song?", "Watch the clip?"]),           # under the title
    (25, ["Play on to find out!", "And something more..."]),        # a costume that does not say yet what it asks for
    (25, ["in this costume"]),
    (12, ["Select"]),                                       # large button, for a costume or an item of the room
    (24, ["Locked", "Arrange the Room"]),
    (25, ["Won after a song", "Very rare", "Rare", "Common"]),      # where an item comes from, then its chances
    (24, ["Room Style", "First Object", "Second Object", "Third Object", "Wall", "Floor"]),
    (24, ["Room Music", "Songs", "Nothing"]),
    (20, ["Resume", "Restart", "Quit", "Back to the Editor"]),
    (40, GAINS),
    (5, ["Again"]), (6, ["Finish"]),                        # buttons of the results: in their middle with exactly these lengths
    (24, ["Page %d/%d"]), (40, ["Watch the credits?", "Go back to the main menu?"]),
    (24, [nom for nom, _ in MODES] + [""]), (24, ["Level Editor"]), (51, [aide for _, aide in MODES] + [""]),     # longer, it goes by from right to left
    (0, [""] * 6),                                          # not read by the program
    (40, ["Leave the level editor?", "Your levels are saved."]),
    (24, ["Choose a Song"]), (51, ["Square plays the song before you choose it."]),
    (30, ["Intro Video", "Credits", *(f"Poster {poster(i)}" if poster(i) else f"Picture {i - 1}" for i in range(2, N_VUES))]),
    (30, [""] * N_VUES),                                    # their authors, that no file tells
    (25, ["with a GREAT"]),                                 # an item that asks for this rank
    (34, ["Please note:"]), (10, ['"%s"']),
    (2, [str(len(x) // 2 + 1) for x in GAINS])]             # width of the window that announces a prize, two letters at a time
TEXTES = [x for _, groupe in GROUPES for x in groupe]
assert all(len(x) <= n for n, groupe in GROUPES for x in groupe)


# ---- what the costumes ask for ----
def condition(c):
    """The two halves of the line that says it, from a condition of regles.py; a group of songs has one line for each"""
    _, _, niveau, genre, valeur = c
    if genre == regles.RANG:
        return ("STANDARD " if valeur == regles.STANDARD else "GREAT "), "on " + ("Hard" if niveau == regles.HARD else "Normal")
    return {regles.REUSSITES: ("Clear one level ", "twice" if valeur == 2 else f"{valeur} times"), regles.COMBO: ("Combo of ", str(valeur)), regles.SCORE: ("Score of ", str(valeur))}[genre]


@functools.lru_cache(None)
def conditions():
    """[((half, half), (half, half))] of each costume: 25 letters for a line; nothing for those given at the start"""
    r = [tuple(condition(c) if c[0] >= 0 else ("", "") for c in deux) for deux in regles.gains()[2]]
    *par_couleur, tout_normal, tout_hard = regles.gains()[4]
    for n, couleur in zip(par_couleur, COULEURS):
        r[n] = (f"All {couleur} songs:", "GREAT on Normal"), ("", "")
    r[tout_normal] = ("All songs:", "GREAT on Normal"), ("", "")
    r[tout_hard] = ("All songs:", "GREAT on Hard"), ("", "")
    return r


def tous():
    """Every text, for the font"""
    return [*TEXTES, *(x for deux in conditions() for moities in deux for x in moities)]


# ---- the camera ----
CAMERA = 0x54                                               # fmc00_00_01.igb


def camera():
    """The one of the home screen: where it is, what it looks at, its angle in degrees, the nearest and the farthest it sees"""
    g, places, nom = igb.ouvrir(chambre.fichier(CAMERA)), {}, "camera_base_00"

    def visite(o, monde):
        if not isinstance(o, igb.Objet):
            return
        if o.est("igTransform"):
            monde = mat.mul(o[8], monde)
            places[o[2]] = monde[12:15]
        if o.est("igGroup"):
            for x in g.liste(g.ref(o[7])):
                visite(x, monde)

    visite(g.ref(g.objets("igSceneInfo")[0][5]), mat.IDENTITE)
    objectif = next(o for o in g.objets("igCamera") if nom in o[2])
    return [*places[nom], *places[nom + "_aim"], objectif[8], objectif[9], objectif[10]]


# ---- the excerpts ----
DUREE = 20                                                  # seconds
CASES = 10                                                  # of a second: how finely the loudness is looked at


def force(h, x):
    """Loudness of a track, CASES times a second, 1 on average: the scale of its ADX blocks says it without decoding them"""
    pas, cases = 18 * h["voies"], h["cadence"] / 32 / CASES
    e = [((x[i] << 8 | x[i + 1]) & 0x1FFF) ** 2 for i in range(0, len(x) - 1, pas)]
    r = [sum(e[int(i * cases):int((i + 1) * cases)]) for i in range(int(len(e) / cases))]
    moyenne = sum(r) / len(r) or 1
    return [v / moyenne for v in r]


def extrait(k):
    """Start and length of what is heard of song k in the list: where the music and the voice are loud and the notes numerous, starting when
    the singer takes a breath"""
    pistes = [force(*p) for p in musique.pistes_aix(os.path.join(chemins.SONS, chansons.chanson(k)["son"]))]
    fin = min(map(len, pistes)) - DUREE * CASES
    if fin <= 0:
        return 0, DUREE
    frappes = [0] * (fin + DUREE * CASES + 1)
    for t, _ in chansons.notes(chansons.base(k), "hard")[0]:
        frappes[min(int(t * CASES), len(frappes) - 1)] += 1
    total = lambda l, i: sum(l[i:i + DUREE * CASES])
    debut = max(range(fin), key=lambda i: sum(total(p, i) for p in pistes) * total(frappes, i))
    voix = pistes[-1]
    debut = min(range(max(0, debut - 2 * CASES), min(fin, debut + CASES)), key=lambda i: voix[i])
    return debut / CASES, DUREE


# ---- the gallery ----
def galerie():
    """Its 10 pages of 24: the video, the credits and the loading pictures; the illustrations; the posters, 12 a page. None may be empty"""
    premier, r = next(i for i in range(N_VUES) if poster(i)), []
    for debut, fin, n in (0, 2 + ATTENTES, 24), (2 + ATTENTES, premier, 24), (premier, N_VUES, 12):
        for i in range(debut, fin, n):
            page = range(i, min(i + n, fin))
            r += [*page, *[N_VUES] * (24 - len(page))]      # N_VUES: nothing there
    return r


# ---- the file ----
def fichier(sortie):
    t = exporter_ps2.Tampon()
    gains, places = regles.gains(), {}
    entete = [x for l in LIEUX for x in l] + camera() + [x for k in range(chansons.NOMBRE) for x in extrait(k)]
    entiers = [*galerie(), *gains[3], *range(costumes.NOMBRE)]
    n = 4 * costumes.NOMBRE + len(TEXTES)
    forme = f"<4s3I{len(entete)}f{len(entiers)}i{n}I"
    t.ajouter(bytes(struct.calcsize(forme)))

    def adresse(texte):                                     # the same text is written only once
        if texte not in places:
            places[texte] = t.ajouter(interface.texte_exact(texte) + b"\0", 4)
        return places[texte]

    adresses = [adresse(x) for x in (*(x for deux in conditions() for moities in deux for x in moities), *TEXTES)]
    t.aligner(64)
    struct.pack_into(forme, t.d, 0, b"ACC1", len(t.d), len(LIEUX), len(TEXTES), *entete, *entiers, *adresses)
    with open(sortie, "wb") as f:
        f.write(t.d)
    print(f"{os.path.basename(sortie)}: {len(t.d)} bytes, {len(TEXTES)} texts")


if __name__ == "__main__":
    if len(sys.argv) > 1:
        fichier(sys.argv[1])
    else:
        print(*(f"{i} {x}" for i, x in enumerate(TEXTES) if x), sep="\n")
        print(*(f"costume {n + 1}: {c}" for n, c in enumerate(conditions())), sep="\n")
        print("camera", camera())
        for k in range(chansons.NOMBRE):
            print("song", k + 1, *extrait(k))
