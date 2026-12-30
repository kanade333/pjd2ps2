# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The end credits: outils/generique.py, with the layout, the speeds and the gestures read in the program of the image."""
import chemins  # noqa: must come first
from programme import ADDIU, SB, entier, mot, reel
from programme import lire as lire_programme

chemins.reprendre("generique", globals())

HAUT, LIGNE, LIGNE_FOULE = entier(0x8AD1D38), LETTRE + entier(0x8AD1D2C), LETTRE
COLONNES = reel(0x8AD1C84), reel(0x8AD1C98)

REGLAGES = {
    "vitesse": reel(0x8ACF47C), "entree": reel(0x8AD0C2C), "sortie": reel(0x8AD0C34),
    "rappel": reel(0x8AD2C94), "boite": (reel(0x8AD2BF0), reel(0x8AD2BFC)),
    "bords": (reel(0x8AD10D4), reel(0x8AD10A4)), "tour": reel(0x8AD10BC),
    "marche": (reel(0x8AD1228), reel(0x8AD125C), reel(0x8AD1258, 0x8AD1274)),
    "course": (reel(0x8AD11FC), reel(0x8AD11D4), reel(0x8AD11D0, 0x8AD11EC)),
    "ralenti": reel(0x8AD12E0), "arret": reel(0x8AD1360),
    "cap": reel(0x8AD16E8), "cap_pas": reel(0x8AD16D8), "cap_pente": reel(0x8AD16E4), "milieu": -reel(0x8AD16B0),
    "sauts": entier(0x8AD0F00), "saut": reel(0x8AD0F90), "saut_depart": reel(0x8AD0F14), "saut_vitesse": reel(0x8AD0F48),
    "vrille": reel(0x8AD15C8),
    "eclaircir": reel(0x8AD01AC), "remercier": lire_programme(0x8B1EA24, "i")[0],
    "fondu": lire_programme(0x8B1EA20, "i")[0], "tenue": reel(0x8AD3EE4), "quitter": reel(0x8AD3CC8),
}


GESTES = [entier(0x8AD0318), *range(1, entier(0x8AD2980) + 2),
          *(entier(a) + 1 for a in (0x8AD2A4C, 0x8AD2A5C, 0x8AD2A90, 0x8AD2AA0, 0x8AD2B54, 0x8AD2B64))]


def _formes(debut=0x8AD2760, place=0x104, n=13):
    """The table that a function fills byte by byte: face, eyebrows, right hand, left hand"""
    registres, octets, a = {0: 0}, {}, debut
    while len(octets) < 4 * n:
        m = mot(a)
        if m >> 26 == ADDIU:
            registres[m >> 16 & 31] = m & 0xFFFF
        elif m >> 26 == SB:                                          # sb
            octets[(m & 0xFFFF) - place] = registres[m >> 16 & 31]
        a += 4
    return [tuple(octets[4 * i + k] for k in range(4)) for i in range(n)]


FORMES = [(entier(0x8ACF928), AUCUNE, AUCUNE, AUCUNE), *_formes()]   # au depart, f_8acf760 ne regle que le visage
