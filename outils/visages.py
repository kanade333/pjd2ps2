# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Our faces and our results scene, composed while looking at the models (TablesClip in ps2/src/formats.h)."""
import math

import chemins  # noqa: must come first
import dsc
import regles

# ---- the thirteen expressions ----
# The face: 0 eyelids a little lowered, 1 eyes closed in an arc, 2 eyes squeezed shut, 3 wide open, 4 wink, 5 determined, then 12 eyes closed.
# The eyebrows: 0 raised in the middle, 1 lower, 2 frowning, 3 arched, 4 lowered mostly on the side of the wink; a negative weight does
# the opposite. Too high, they sink into the forehead; frowning too much, they pass over the hair: a negative weight on the arch (3)
# brings them back toward the nose. A closed eye is closed to 1.1: at exactly 1, it shows through the eyelids as soon as the camera moves
# away (the depth only has 16 bits).
EXPRESSIONS = [
    ((.8, 0, 0, 0, 0, 0, 0), (1, 0, -.7, .3, 0)),           # 0 worried
    ((0, 1.1, 0, 0, 0, 0, .05), (0, -.4, -.4, 1, 0)),       # 1 joy
    ((0, 0, 1.1, 0, 0, 0, 0), (0, .8, 1.1, -.6, 0)),        # 2 eyes squeezed very tight
    ((0, 0, 0, 1.4, 0, 0, 0), (0, -.5, -.5, 1.3, 0)),       # 3 surprise
    ((0, 0, 0, .15, 1.1, 0, 0), (-.6, 0, -.2, .9, 1.1)),    # 4 wink
    ((0, 0, 0, 0, 0, 1, 0), (0, .5, 1.2, -.6, 0)),          # 5 determined
    ((.2, .25, 0, 0, 0, 0, 0), (0, -.2, -.3, .9, 0)),       # 6 gentle
    ((.9, 0, 0, 0, 0, 0, .05), (.6, .4, .4, -.3, 0)),       # 7 calm
    ((.7, 0, 0, 0, 0, 0, .3), (.9, 0, -.4, 0, 0)),          # 8 melancholy
    ((1, 0, 0, 0, 0, 0, .2), (0, -.3, -.4, 1, 0)),          # 9 dreamy
    ((.7, 0, 0, 0, 0, .4, 0), (0, .6, .6, -.2, 0)),         # 10 serious
    ((.2, .1, 0, 0, 0, 0, 0), (.4, 0, -.5, .7, 0)),         # 11 tender
    ((0, 0, 0, .5, 0, 0, 0), (0, .9, .2, 0, 0)),            # 12 attentive
]


# ---- the results scene ----
PLACE = 480 * 3 / 4, 272 * 3 / 8                            # the panel covers the left half: the middle of the other one, a little above the rank
OUVERTE, POING, DEMI, INDEX = 0, 1, 5, 6                    # hand poses: open, fist, half open, index finger (the V, 3, is in pv.c)
I, RIRE, E = 1, 3, 5                                        # mouths
BAS, COTE, HAUT, REPOS = 1, 2, 5, -1                        # gaze: toward the ground, toward her right (the panel), up toward her left, at rest
# Per rank: the point of the scene shown at PLACE, seen from what distance, from how many degrees toward Miku's left and above her;
# left and right hands; expression, mouth, gaze; seconds the mouth and the gaze take to get there, strength of the gaze.
# The tallest hairstyles fit in the picture, in 4:3 and in 16:9; a failure is seen from low enough, or the glow of the ceiling would hide them.
RANGS = [
    ((0, 2, 2.8), 14.4, 50, 8, (OUVERTE, OUVERTE), (0, E, BAS), (.3, .5, 1)),           # she collapses under a spotlight, seen from the side
    ((-.1, 6.1, -.6), 8.2, -22, 4, (DEMI, DEMI), (0, I, COTE), (.5, 1, 1)),             # hands behind her back, she sways, a little embarrassed
    ((.6, 6.8, -.3), 12.2, 5, 8, (OUVERTE, OUVERTE), (1, RIRE, HAUT), (0, 0, .7)),      # she jumps for joy; a little up, the iris spares the eyelids
    ((.85, 7, .6), 9.4, 24, -13, (POING, INDEX), (5, RIRE, REPOS), (1.4, 0, 1)),        # a full turn, then an arm to the sky
    ((-.1, 6.4, .4), 6.65, 30, -12, (OUVERTE, OUVERTE), (4, RIRE, REPOS), (1.4, 0, 1)), # a full turn, then the V next to her wink
]
ANIMATIONS = 2.1, 1.6, 1.6, 1.6, 1.8                        # seconds; the pose stays in view for one more second before the panel


def camera(point, loin, tour, dessus):
    """The eye and the target that show this point of the scene at PLACE in the picture (480 x 272)"""
    t, d, demi = math.radians(tour), math.radians(dessus), math.tan(math.radians(regles.CAMERA[0] / 2))
    vers = -math.sin(t) * math.cos(d), -math.sin(d), -math.cos(t) * math.cos(d)
    droite = math.cos(t), 0, -math.sin(t)
    haut = -math.sin(t) * math.sin(d), math.cos(d), -math.cos(t) * math.sin(d)
    x, y = ((p - c) / 240 * demi * loin for p, c in zip(PLACE, (240, 136)))
    oeil = [p - loin * v - x * a + y * h for p, v, a, h in zip(point, vers, droite, haut)]
    return oeil, [o + loin * v for o, v in zip(oeil, vers)]


def clip():
    faces, sourcils = zip(*EXPRESSIONS)
    return [dsc.parametres(), faces, sourcils,
            [(camera(*vue), mains, visage, durees) for *vue, mains, visage, durees in RANGS],
            (0, -.6, 11.1), (0, -.6, 0),                    # the backdrop, straight ahead: 10% of its height goes past the edges
            4.2,                                            # a failure: the camera takes her standing, then goes down with her; higher, the ceiling would show
            1.18,                                           # PERFECT: the hand makes the V while her head and her hair hide it
            [a + 1 for a in ANIMATIONS],
            .1,                                             # her shadow: just enough above the floor not to blink through it
            -1, 0, 0, 0]                                    # every costume makes the poses of the scripts
