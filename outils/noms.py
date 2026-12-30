# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Names for the room and its music. The disc only gives them inside its program, where we only look for the lyrics: hence numbers, next to the
thumbnails, and for the songs the title picture from their song data."""
import chemins  # noqa: must come first
import chambre
import chansons
import regles

STYLES = LISTE_STYLES = [f"Room {i + 1}" for i in range(chambre.STYLES)]
OBJETS = [f"{sorte} {i + 1}" for sorte, n in (("Object", chambre.TABLE), ("Wall item", chambre.MUR), ("Floor item", chambre.SOL)) for i in range(n)]

# (title, bgm file number); -1: no music
MUSIQUES = [("No music", -1), ("Room theme", chambre.MUSIQUE_CHAMBRE)]
MUSIQUES += [(chansons.chanson(k)["nom"], k + 1) for k in chansons.ORDRE if k not in chansons.VARIANTES]
MUSIQUES += [(f"Bonus track {i + 1}", chambre.PREMIERE_BONUS + i) for i in range(chambre.MUSIQUES - len(MUSIQUES))]

# Footstep sound of each room style, chosen by looking at its floor: first of the two sounds, in chambre.BRUITS
_METAL, _BOIS, _DUR, _DOUX = 9, 11, 13, 15
PAS = [_DUR, _DUR, _BOIS, _BOIS, _DOUX, _BOIS, _DUR, _METAL, _DUR, _BOIS]

# What the panel of a prize says: the list it is drawn from, and whether it takes a GREAT; -1: there from the start
CONDITIONS = [next(((i, i < 3) for i, t in enumerate(regles.tirages()) if x in t), (-1, 0)) for x in range(regles.LOTS)]
