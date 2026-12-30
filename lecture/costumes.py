# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The costumes: outils/costumes.py, with the names and the hairstyles read in the program of the image."""
import chemins  # first
from programme import chaine, lire

chemins.reprendre("costumes", globals())

COIFFURES = lire(0x8B24D38, "53i")
NOMS = [chaine(a).replace("Sytle", "Style") for a in lire(0x8B25B68, "53I")]
coiffure = COIFFURES.__getitem__
