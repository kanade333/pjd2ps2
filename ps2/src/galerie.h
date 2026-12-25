// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// The game's gallery ("Visual Library"): the 59 loading screen illustrations, 120 others and 17 posters.
#pragma once
#include "affichage.h"
#include "manette.h"

int galerie_charger(void);
int galerie_avancer(const Manette *m);  // frame by frame; 1: leaving, 2: intro video, 3: credits
void galerie_dessiner(Chaine *c);
void galerie_liberer(void);
