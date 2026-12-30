// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Results screen: the count, the rank, then the choice to retry or quit.
#pragma once
#include "affichage.h"
#include "manette.h"

enum { RES_RIEN, RES_REJOUER, RES_QUITTER, RES_COMPTE };  // COMPTE: the rank is not there yet

int resultats_charger(void);
void resultats_debut(int niveau, int etoiles, int rang);  // reads the rest from `partie`. Level 3: of our editor; 4: of the PSP's one, without stars
int resultats_avancer(const Manette *m, int allumes);      // allumes: the prizes are over, the buttons answer
void resultats_image(void);     // time goes by, nobody can press anything any more
void resultats_dessiner(void);  // between plan_debut and plan_fin
