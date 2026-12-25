// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Results screen: the count, the rank, then the choice to retry or quit.
#pragma once
#include "affichage.h"
#include "manette.h"

enum { RES_RIEN, RES_REJOUER, RES_QUITTER };

int resultats_charger(void);
void resultats_debut(int niveau, int etoiles, int rang);  // reads the rest from `partie`
int resultats_avancer(const Manette *m);
void resultats_dessiner(void);  // between plan_debut and plan_fin
