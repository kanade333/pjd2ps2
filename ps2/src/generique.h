// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// The credits ("Staff Credits"): the names scroll by, Hachune Miku walks, runs and jumps, pushing them.
#pragma once
#include "affichage.h"
#include "manette.h"

int generique_charger(void);
void generique_debut(float saut);        // saut: where to start, in seconds (tests)
int generique_avancer(const Manette *m, float dt);  // 1: it is over
float generique_instant(void);          // seconds since the start
void generique_dessiner(Chaine *c);
void generique_liberer(void);
