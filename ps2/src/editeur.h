// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Level editor of the port: the clip at the top, the chart at the bottom, scrolling under a playhead.
#pragma once
#include "affichage.h"
#include "manette.h"

enum { EDITEUR_RIEN, EDITEUR_ESSAI, EDITEUR_QUITTER };

int editeur_charger(void);               // its artwork, at startup
void editeur_debut(int nouveau);         // the song and niveau_joueur are ready; nouveau: ask what to start from
void editeur_retour(void);               // comes back from a test
int editeur_avancer(const Manette *m);
void editeur_dessiner(Chaine *c);
extern int editeur_recalage;
float editeur_depart(void);              // second where the test starts
