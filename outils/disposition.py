# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Where the pictures and the texts go on the screen, in a frame of 480 x 272 points, y downward: during a song, in the lists and the
menus, before a song and on its results.

Every place was measured on pictures of the screen, by laying over them the pieces of the player's own sheets. The lists follow the order of
the fields (ps2/src/formats.h). A place is the middle of the piece, or its top left corner when the program draws it with COIN; the pieces
start on a whole point, so the middle of one with an odd side falls on a half."""


def partie():
    """During a song. The pictures are held by their middle, the texts by their corner"""
    return [28, 247,                                        # gauge
            461, 9, 430, 260.5,                             # units of the score, whose digits go to the left; word of the judgement
            10.5, 8.5, 21, 2, 82, 253,                      # icon and title of the song; lyrics
            13.5,                                           # from a digit of the score to the next
            2, 5, 12, -28,                                  # the word COMBO, from the units of its number; digits of a gain, and how far above the note
            40.5, 261, 240, 236.5, 239.5, 215,              # Chance Time: its light, the words START and END, the total earned
            -30, -4, 302, 276,                              # its black bands, at the top then at the bottom: where they come from, where they stop
            240, 92]                                        # height of the lyrics under a clip; width of the pause window


def liste():
    """The list of the home screen: the chosen line stays in place, the others go by. Everything is held by its corner"""
    return [0, 32,                                          # name of the page
            0, 62, 0, 134,                                  # first line, four steps above the chosen one; glow of the chosen one
            2, 70, 2, 220, 5, 73, 5, 223,                   # the two arrows, and what stands there at the ends of the list
            20,                                             # from a line to the next
            # from top to bottom: how far each line is from its even place, and its opacity
            [(0, 0), (2, 0), (-2, 51), (-2, 128), (-2, 255), (0, 255), (2, 255), (2, 128), (2, 51), (-2, 0)]]


LETTRES = "ADGILNOW"                                        # pieces of the loading sheet
FOND, CADRE, GREAT, PERFECT, STANDARD = 0, 4, 6, 7, 8       # pieces of menu_common: panel of a song, frame of its picture, medals


def menu():
    """Title screen, loading screen, then the panel of the chosen song"""
    panneau = [(0, 0)] * 9                                  # corners; those left at 0 are not drawn from here
    panneau[FOND], panneau[CADRE] = (288, 45), (296, 41)
    panneau[GREAT], panneau[PERFECT], panneau[STANDARD] = (414, 111), (401, 111), (427, 111)
    return [346, 102, 376, 254, 64, 253,                    # logo, PRESS START, and the same words during a demonstration
            [310 + 16 * i for i in range(3)], [366 + 16 * i for i in range(7)], [LETTRES.index(c) for c in "NOWLOADING"], 249.5,
            panneau, 312, 59,                               # picture of the song, by its corner
            292, 348, 404, 323, 379, 435,                   # the three levels: left sides of the buttons, middles of the names
            208, 214, 375]                                  # tops of the buttons and of the names; middle of the texts


TITRE, INFOS, START, RETURN, ROND, CROIX, CLIP, NIVEAUX, BRUITS = 1, 2, 3, 4, 18, 19, 20, 22, 25     # pieces of pv_start_NN, all alike


def depart():
    """Before a song"""
    lieux = [(0, 0)] * 26                                   # those left at 0 are not drawn at a place of their own
    lieux[TITRE], lieux[INFOS], lieux[CLIP] = (240, 56), (176, 176), (240, 163)
    lieux[NIVEAUX:NIVEAUX + 3] = [(176, 124)] * 3
    lieux[ROND], lieux[START], lieux[CROIX], lieux[RETURN] = (310, 257), (354, 257), (394, 257), (442, 257)
    lieux[BRUITS] = 0, 248                                  # by its corner
    return [lieux, 250, 125,                                # the first star
            251, 151, 307, 178, 307, 207,                   # first digits of the score, of the combo, of the number of clears
            22, 14]                                         # from a star to the next, from a digit to the next


def resultats():
    return [0, 226, 10, 31,                                 # the bar at the bottom and the frame, by their corners
            63.5, 69,                                       # the level
            230, 44, 130, 44,                               # the rank: where it comes from, where it stops
            364.5, 204.5,                                   # CLEAR
            223, 91, 12, 18, 13, 9,                         # units of the first count, by their corner; from a digit to the next, from a line to the next; the same for the score
            163.5, 69.5, 16,                                # the first star, and from a star to the next
            325, 235, 81,                                   # glow of the button on the left, and how far the other one is
            254, 6, 310, 229, 388, 229]                     # title of the song and names of the two buttons, by their corners
