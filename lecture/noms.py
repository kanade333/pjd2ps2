# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The names of the room and of its music, read in the program of the image. Same contents as outils/noms.py."""
import chemins  # noqa: must come first
import chambre
import chansons
import interface
from programme import chaine, lire

i32 = lambda a: lire(a, "i")[0]


def _noms(adresse, n):
    return [interface.signes(chaine(i32(adresse + 4 * i))) for i in range(n)]


STYLES = _noms(0x8B24EDC, chambre.STYLES)                  # among the rewards
LISTE_STYLES = STYLES
OBJETS = _noms(0x8B252B0, chambre.TABLE) + _noms(0x8B255C4, chambre.MUR) + _noms(0x8B257FC, chambre.SOL)


def _musiques():
    r = [(chaine(i32(0x8B25880)), -1), (chaine(i32(0x8B25884)), chambre.MUSIQUE_CHAMBRE)]
    for i in range(chambre.MUSIQUES - 2):
        k = i32(0x8B5BE80 + 16 * i)
        r.append((chaine(i32(0x8B5BE78 + 16 * i)), k + 1 if k < chansons.NOMBRE else chambre.PREMIERE_BONUS + k - chansons.NOMBRE))
    return r


MUSIQUES = _musiques()
ORDRE_MUSIQUES = [0, 1] + [2 + i32(0x8B271C4 + 4 * i) for i in range(chambre.MUSIQUES - 2)]     # that of the list
ORDRE_OBJETS = [i32(0x8B27350 + 4 * i) for i in range(chambre.OBJETS)]     # that of the lists, as numbers of gifts
CONDITIONS = [(i32(0x8B26D64 + 8 * i), i32(0x8B26D68 + 8 * i) != 0) for i in range(chambre.STYLES + chambre.OBJETS)]
PAS = [i32(0x8B73888 + 8 * k) - chambre.BRUITS[0] for k in range(chambre.STYLES)]
