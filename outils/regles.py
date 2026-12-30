# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Our rules: required accuracy, scoring, gauge, pace, and what opens up over the course of a new game ("To unlock" option).

The lists follow the field order of TablesNotes, TablesGains and TablesRythme (ps2/src/formats.h)."""
import chemins  # noqa: must come first
import chambre
import chansons
import costumes
import dsc

# ---- playing ----
# One judgement per rank: COOL, FINE, SAFE, SAD, the same ones with the wrong button, and the missed note
FENETRES = [n / 60 for n in (2.5, 5, 7, 9)]                 # seconds before or after the exact time: 2.5 frames, 5, 7, 9
POINTS = [1000, 600, 300, 100, 300, 200, 100, 50, 0]
VIE = [3, 2, 0, -3, -2, -3, -4, -5, -6]                     # out of 100, starting from half: nine missed notes in a row and it is over
IMAGES = [0, 2, 4, 5, 1, 3, 4, 5, 6]                        # words of the sheet: COOL!, red COOL!, FINE, dimmed FINE, SAFE, SAD, WORST
TRAINEES = [0x78FFBE, 0xFF5A6E, 0x6EBEFF, 0xFF8CE6]         # green, red, blue, pink: triangle, circle, cross, square
# Angle in degrees: the widest round one at which the fades of the disc, drawn right in front of the camera, still cover the whole screen, in
# 16:9 and in 4:3 (the smallest cover 55.5). Then the nearest and the farthest visible: the effects fixed to the screen start at .18
CAMERA = 55, .15, 10000


def notes():
    return [CAMERA, FENETRES, 32, [(c >> d & 255) / 255 for c in TRAINEES for d in (16, 8, 0)], dsc.trajectoire(), POINTS, VIE, IMAGES,
            50, 100,                                        # gauge at the start, and full
            .55, .75, .7, 20,                               # share of the possible score for STANDARD and GREAT; GREAT after 20 Chance Time notes
            80, 6, 120, 25, 4]                              # combo: 80 more points per ten notes, up to 6 tens; Chance Time: 120 per note, up to 25


def rythme():
    """In seconds, except the third line: a share, then units per second"""
    return [.6, .6, 1.5, .7,                                # start of a song: the white veil, START, the banners; the banners of a Chance Time
            1.5, 0, 1, 1.1, .35,                            # a judgement word; burst of the combo: only every ten notes; end of a song; the rank
            .6, *chambre.allure(),                          # the veil of the pause; the walk in the room, as its animation has it
            .4, .8,                                         # from one activity to the next, twice as slow after a rare one
            .8, 1.2]                                        # the bands of a Chance Time; a failure: the camera goes down with her


# ---- earning ----
NORMAL, HARD, PEU_IMPORTE = 1, 2, -99
STANDARD, GREAT = 2, 3
RANG, REUSSITES, SCORE, COMBO = 0, 1, 3, 4
RIEN = (-99, -1, PEU_IMPORTE, RANG, 0)
AU_DEPART = 8                                               # songs of a new game; each one then opens the eighth one after it
DEMONSTRATION = [2, 7, 13, 19, 22, 24]                      # six stages that look nothing like each other


def tenue(n):
    """Two conditions on the same song: a rank, and either perseverance, a long combo or a high score"""
    if n < 4 or n >= costumes.NOMBRE - 8:                   # given for free, or earned by groups of songs
        return [RIEN, RIEN]
    chanson, niveau = n * 5 % 32, HARD if n > 32 else NORMAL
    plus = [(REUSSITES, 2), (COMBO, 40 + 2 * n), (SCORE, 100000 + 2000 * n)][n % 3]
    return [(chanson, -1, niveau, RANG, STANDARD + n % 2), (chanson, -1, PEU_IMPORTE, *plus)]


LOTS = chambre.STYLES + chambre.OBJETS                       # for the room
OFFERTS = {0, chambre.STYLES, chambre.STYLES + chambre.TABLE, chambre.STYLES + chambre.TABLE + chambre.MUR}    # one room style and three items


def tirages():
    """The other prizes for the room, in the five lists they are drawn from: three for a GREAT, the rarest one first, then two for any clear"""
    reste = [x for x in range(LOTS) if x not in OFFERTS]
    return [reste[i::5] for i in range(5)]


def gains():
    suites = [(k, 0, k + AU_DEPART) for k in range(chansons.NOMBRE - AU_DEPART)]
    groupes = list(range(costumes.NOMBRE - 8, costumes.NOMBRE))   # six groups of six songs, then all of them on NORMAL, all of them on HARD
    images, part = 137, 28                                  # the gallery ones after the loading screens: five songs each open a share of them
    debut = 2 + 59
    cinq = [(5 + 7 * i, debut + part * i, min(debut + part * (i + 1), debut + images)) for i in range(5)]
    return [len(suites), [suites + [(0, 0, 0)] * (40 - len(suites))], [tenue(n) for n in range(costumes.NOMBRE)],
            [k // 6 + 1 for k in range(chansons.NOMBRE)], groupes, 0, 1,
            [(len(t), t, [0] * (28 - len(t))) for t in tirages()], 40, 65, 90, 50,
            0, 0, debut + 120,                              # no item gives a gallery picture; the last 17 ones show posters
            cinq, DEMONSTRATION,
            [int(k < AU_DEPART) for k in range(chansons.NOMBRE)], [int(x in OFFERTS) for x in range(LOTS)],
            [int(n < 4) for n in range(costumes.NOMBRE)], 0, [int(n < debut and n != 1) for n in range(198)], 0, 0]
