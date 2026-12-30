// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The settings of the game: accuracy, scores, places of the images on the screen. They come from tables.dat, made by outils/tables.py.
#pragma once
#include "formats.h"

extern const TablesFichier *tables;
int tables_charger(void);  // commun.pak must be there
