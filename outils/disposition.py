# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""Where the pictures and the texts go on the screen, in a frame of 480 x 272 points, y downward: during a song, in the lists and the
menus, before a song and on its results.

In the menus each piece is placed by its ink, the part you can see, measured in the pictures of the player's own disc: texts and sizes
change from one version of the game to another. The lists follow the order of the fields (ps2/src/formats.h); a place is the middle of the
piece, or its corner when the program draws it with COIN. The numbers written here are margins and gaps, chosen by eye."""
import functools
import math
import os

import chemins  # noqa: must come first
import interface
import png

L, H = 480, 272
BORD = 12                                                   # left and right margin: a television can hide about ten points on each side
PIXEL = L / 640                                             # one dot of the picture the PS2 outputs
LETTRE = 6, 12                                              # of a text written by the program: width, height


# ---- measuring ----
def tailles(nom):
    """[(width, height)] of the pieces of a sheet, in the order of their numbers (at the top of interface.c and fenetre.c)"""
    return [m[2:] for m in interface.lire_decoupe(os.path.join(chemins.DONNEES, nom + "_log.txt"))]


@functools.lru_cache(None)
def planche(nom, decoupe=".txt"):
    """-> width of the image, its RGBA pixels, pieces (x, y, width, height)"""
    nom = os.path.join(chemins.DONNEES, nom)
    l, _, px = png.lire(nom + ".png")
    return l, px, interface.lire_decoupe(nom + decoupe)


VERT, OPACITE = 1, 3                                        # of an RGBA pixel; green makes up almost all of the lightness


def lignes(p, n, quoi=OPACITE):
    """The opacities of piece n, row by row"""
    large, px, m = p
    x, y, l, h = m[n]
    return [px[((y + j) * large + x) * 4 + quoi:((y + j) * large + x + l) * 4:4] for j in range(h)]


def bandes(v, *parts, seuil=40):
    """[(start, end)] of the bands of rows that have ink; if there are not as many as `parts`, a split following these sizes"""
    vus = [i for i, x in enumerate(v) if max(x) > seuil]
    r = list(zip([i for i in vus if i - 1 not in vus], [i + 1 for i in vus if i + 1 not in vus]))
    if r and len(parts) in (0, len(r)):
        return r
    parts = parts or (1,)
    bords = [len(v) * sum(parts[:i]) // sum(parts) for i in range(len(parts) + 1)]
    return list(zip(bords, bords[1:]))


def encre(p, n):
    """Left, top, right, bottom of what you see of piece n, from its corner"""
    v = lignes(p, n)
    x, y = bandes(list(zip(*v))), bandes(v)
    return x[0][0], y[0][0], x[-1][1], y[-1][1]


def taille(p, n):
    """Width and height of what you see of piece n"""
    g, h, d, b = encre(p, n)
    return d - g, b - h


def poser(p, n, x, y, cote=.5, coin=False):
    """Where to draw piece n so that its ink has its middle at height y and, in x, its middle, its left (cote 0) or its right (1)"""
    g, h, d, b = encre(p, n)
    _, _, l, t = p[2][n]
    x, y = x - g - (d - g) * cote, y - (h + b) / 2
    return [x, y] if coin else [x + l / 2, y + t / 2]


# ---- during a song ----
def partie():
    """The pictures are held by their middle, the texts by their corner"""
    hud, chiffres = tailles("pv_sprite01"), tailles("pv_num")
    haut, sol, icone = hud[0][1], H - hud[1][1], hud[30][0]     # end of the top banner, start of the bottom one; icon of the title
    milieu = lambda debut, fin: (debut + fin) / 2           # of a slot drawn on a banner, from its rows
    rond, fin_rond = (28, sol + 29), 60                     # circle of the gauge, and the column where its frame ends
    pas = 17 * PIXEL                                        # between two digits, 2 of them blank; unless it is a whole number, some are blurrier
    unites = L - BORD - 5                                   # without its shadow, a digit is ten points wide
    jugement = unites - 3 * pas, sol + milieu(33, 54)       # in the dark slot, below the fourth of the seven digits of the score
    paroles = sol + milieu(33, 50) - 6                      # lyrics: letters twelve points high
    (l, h), h_gain = chiffres[42], chiffres[20][1]          # bands CHANCE TIME START and END; digits of the total earned
    mots = 182.5, 178.5                                     # middle of these words on their band: a little to the left of its own
    x, y = L / 2 + l / 2 - sum(mots) / 2, H * 2 / 5         # at these moments, few targets pass at this height
    demi, dehors = 26, 9                                    # black bands: half height (interface.c), and enough to hide them even in 4:3
    return [rond,
            unites, milieu(2, 16),                          # score
            jugement,
            BORD + icone / 2, milieu(0, 16),
            BORD + icone + 4, milieu(0, 16) - 5,            # title: capitals ten points high, as tall as the icon
            fin_rond + BORD, paroles,
            pas,
            3, 2,                                           # the word COMBO follows the units by three points, and the number rests on its line
            pas, 32 - 22,                                   # a gain rises by 32 (interface.c) up to the place of the combo, 22 above the note
            jugement,                                       # the CHANCE TIME light replaces the judgement
            x, y,
            x - l / 2 + mots[1], y + (h + h_gain) / 2 + 3,  # total earned: under the words
            -dehors - demi, haut - demi,                    # the black bands end at the height of the top banner
            H + dehors + demi, H - haut + demi,
            paroles, L / 3.75]                              # under a clip, on the same line; the pause window: a little over a quarter of the screen


# ---- lists ----
def liste():
    """Scrolling lists, seven lines at a time. Everything is held by its corner"""
    (_, h_lame), (l_ligne, h_ligne) = tailles("menu_basic")[:2]
    barre = tailles("menu_basic04")
    (_, h_lueur), (l, h), (l_bout, h_bout) = barre[3], barre[12], barre[14]
    pas = h_ligne + 7                                       # the glow of the chosen one goes past its plate: seven points keep it off its neighbors
    angle = math.radians(90 / 6)                            # the lines turn on a cylinder, seven in a quarter turn: they get closer to each other
    place = lambda k: pas * math.sin(k * angle) / math.sin(angle)       # of line k, counted from the chosen one
    plaques = [51, 200, 130, 40, 0, 0]                      # opacity depending on k; that of the text is five times stronger: full down to 51
    titre, milieu = BORD, H / 2
    ecart = (place(3) + h_ligne / 2 + milieu - titre - h_lame) / 2      # the arrows: between the first line and the title, and as far below
    fleches = [((l_ligne - 9 - l) / 2, milieu + s * ecart - h / 2) for s in (-1, 1)]    # a line fades out nine points before the end of its image
    return [0, titre,
            0, milieu - h_ligne / 2 - 4 * pas,              # the chosen one is the fifth place
            0, milieu - (h_lueur - 1) / 2,                  # the glow is half a point too high on its image
            fleches, [(x + (l - l_bout) / 2, y + (h - h_bout) / 2) for x, y in fleches],
            pas, [(place(k) - k * pas, plaques[abs(k)]) for k in range(-5, 5)]]


# ---- title screen, loading, choice of the song ----
PRESSER, LOGO = 6, 8                                        # pieces of title
LETTRES = "ADGILNOW"                                        # of loading
FOND, CADRE, VICTOIRE, COURONNE, ETOILE, BOUTON = 0, 4, 6, 7, 8, 13     # of menu_common
ACCUEIL = 190, 108                                          # the window open on the title screen (jeu.c): its right side, its middle
CLIP = 236                                                  # where a clip with black bands ends at the bottom, on a 4:3 screen
IMAGE, BOUTONS = 100, 214                                   # heights of the picture frame and of the buttons, around the texts (menu.c: 176)


def menu():
    # the logo beside the welcome window; PRESS START below it, halfway to the bottom of the screen
    titre = planche("title", "_log.txt")
    x, y = (ACCUEIL[0] + L - BORD) / 2, ACCUEIL[1]
    r = [poser(titre, LOGO, x, y), poser(titre, PRESSER, x, (y + taille(titre, LOGO)[1] / 2 + H) / 2)]
    invite = planche("start", "_log.txt")                   # during a demonstration, 4 points above that edge
    r += [poser(invite, 0, L / 2, CLIP - 4 - taille(invite, 0)[1] / 2)]

    # NOW LOADING, from right to left starting at the bottom right corner; the outlines of two neighboring letters overlap by one point
    lettres = planche("loading", "_log.txt")
    case = lettres[2][0][2]
    x, places = L - BORD, []
    for mot in ("LOADING", "NOW"):
        for n in map(LETTRES.index, reversed(mot)):
            places.insert(0, (poser(lettres, n, x, 0, 1)[0], n))
            x -= taille(lettres, n)[0] - 1
        x -= 1 + case / 2                                   # between the words, half a letter
    r += [*zip(*places), H - BORD - lettres[2][0][3] / 2]

    # the chosen song: everything is centered on its picture, whose frame touches the right margin
    libre = planche("menu_common", "_log.tx")
    l, h = planche("free_thum1", "_log.txt")[2][0][2:]
    cadre = poser(libre, CADRE, L - BORD, IMAGE, 1, True)
    v = lignes(libre, CADRE)                                # this frame is a glow under the picture, and a thin line that sticks out on the right
    lueur = [max(bandes(b), key=lambda b: b[1] - b[0]) for b in (list(zip(v[len(v) // 2])), [r[len(r) // 2:][:1] for r in v])]
    x, y = (c + (a + b - t) / 2 for c, (a, b), t in zip(cadre, lueur, (l, h)))
    milieu = x + l / 2
    lieux = [[0, 0] for _ in range(9)]
    lieux[FOND], lieux[CADRE] = poser(libre, FOND, milieu, H / 2, coin=True), cadre
    medaille, bouton = 4, 6                                 # gap from one medal to the next and to the corner of the picture; from one button to the next
    for i, n in enumerate((ETOILE, VICTOIRE, COURONNE)):
        dx, dy = libre[2][n][2:]
        lieux[n] = [x + medaille + (dx + medaille) * i, y + h - medaille - dy]
    centres = [milieu + (taille(libre, BOUTON)[0] + bouton) * i for i in (-1, 0, 1)]
    coins = [poser(libre, BOUTON, c, BOUTONS, coin=True) for c in centres]
    return r + [lieux, x, y, [c[0] for c in coins], centres, coins[0][1], BOUTONS - LETTRE[1] / 2, milieu]


# ---- before a song ----
TITRE, INFOS, START, RETURN, CHIFFRES, VIDE, ROND, CROIX, NIVEAUX, BRUITS = 1, 2, 3, 4, 5, 15, 18, 19, 22, 25   # of pv_start_NN, all alike


def depart():
    p = planche("pv_start_01")
    lieux = [[0, 0] for _ in range(26)]
    lieux[TITRE] = [L / 2, BORD + p[2][TITRE][3] / 2]

    # the background has a light line in each half. Between them, four rows: the level and its stars, then the three lines of INFOS; the names on
    # the left, the numbers on the right
    clarte = [sum(v) for v in lignes(p, FOND, VERT)]
    claires = [max(range(a, a + H // 2), key=clarte.__getitem__) for a in (0, H // 2)]
    infos = bandes(lignes(p, INFOS), 1, 1, 1)
    majuscule = min(b - a for a, b in infos)                # a letter that goes below the line does not count
    pas = (infos[2][0] - infos[0][0]) / 2
    rangs = [sum(claires) / 2 + pas * (i - 1.5) for i in range(4)]
    case = p[2][CHIFFRES][2]                                # from one digit or star to the next
    ecart = 1.5 * case                                      # from the names to the numbers
    noms = max(taille(p, n)[0] for n in (INFOS, NIVEAUX, NIVEAUX + 1, NIVEAUX + 2))
    nombres = 6 * case + taille(p, CHIFFRES)[0]             # the score has seven digits
    x = (L - noms - ecart - nombres) / 2 + noms
    lieux[INFOS] = [poser(p, INFOS, x, 0, 1)[0], rangs[1] - infos[0][0] - majuscule / 2 + p[2][INFOS][3] / 2]
    for n in range(NIVEAUX, NIVEAUX + 3):
        lieux[n] = poser(p, n, x, rangs[0], 1)
    r = [poser(p, VIDE, x + ecart, rangs[0], 0)] + [poser(p, CHIFFRES, x + ecart, y, 0) for y in rangs[1:]]

    # at the bottom, evenly spaced: the button sounds, then START and RETURN, each after its button
    entre, colle = 32, 5                                    # from one group to the next; from a button to its word
    groupes = [BRUITS], [ROND, START], [CROIX, RETURN]
    x = (L - sum(taille(p, n)[0] for g in groupes for n in g) - 2 * entre - 2 * colle) / 2
    for g in groupes:
        for n in g:
            lieux[n] = poser(p, n, x, H - BORD - taille(p, ROND)[1] / 2, 0, n == BRUITS)
            x += taille(p, n)[0] + colle
        x += entre - colle
    return [lieux, r, case, case]


# ---- results ----
ENTETE, PIED, LUEUR, GRANDS, NIVEAU, BANDE, PLEINE, PETITS = 0, 1, 2, 14, 24, 27, 30, 32        # of menu_result
MARGE = 16                                                  # inside the frame, on both sides: the labels start there


def resultats():
    p, fond = planche("menu_result"), planche("result_win_nm")
    l, h = fond[2][0][2:]
    x, y = BORD, (p[2][ENTETE][3] + H - BORD - h) / 2       # the frame, between the banner and the edge of the screen
    cases = bandes(lignes(fond, 0), 1, 1, 6, 1)             # the level, the rank, the seven counts, the score
    niveau, rang, comptes, score = (y + (a + b) / 2 for a, b in cases)
    milieu, droite = x + l / 2, x + l - MARGE
    pas = (cases[2][1] - cases[2][0] - 8) / 7               # from one count to the next; their box has a margin of 4 points above and below
    (petit, haut), (grand, tres_haut), (etoile, _) = (p[2][n][2:] for n in (PETITS, GRANDS, PLEINE))
    premier = comptes - 3 * pas - haut / 2

    # at the top of the banner, a light line starts or ends the "Results" label
    etiquette = bandes(list(zip(lignes(p, ENTETE)[2])), 1, 2, seuil=200)[1][0]

    # the footer has two unlit buttons: the glow and the words go on them, the CLEAR band 8 points higher
    pied = H - p[2][PIED][3]
    a, b = bandes(lignes(p, PIED))[0]
    bouton = pied + (a + b) / 2
    boutons = [(c + d) / 2 for c, d in bandes(list(zip(*lignes(p, PIED)[a:b])), 1, 1)]
    mot = 5 * LETTRE[0]                                     # Again, Songs
    return [0, pied, x, y, poser(p, NIVEAU + 1, x + MARGE, niveau, 0),
            milieu, rang - 10, milieu, rang,                # the rank drops into place
            poser(p, BANDE, sum(boutons) / 2, pied - 8 - taille(p, BANDE)[1] / 2),
            droite - petit, premier, petit + 1, pas,        # the numbers, from right to left, one point between two digits
            grand + 1, score - tres_haut / 2 - premier - 7 * pas,
            droite - etoile / 2 - 4 * (etoile + 2), niveau, etoile + 2,     # five stars, two points between them
            poser(p, LUEUR, boutons[0], bouton), boutons[1] - boutons[0],
            etiquette + LETTRE[0], 6,                       # the title, on the same line as the label
            [(c - mot / 2, bouton - LETTRE[1] / 2) for c in boutons]]
