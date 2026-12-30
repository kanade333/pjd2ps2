// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Miku's room: she keeps herself busy there; you turn around her, you change the room, the items and the music.
#pragma once
#include "affichage.h"
#include "manette.h"

typedef struct { int acte, geste, suite; } EssaiChambre;  // imposed, + 1; 0 = random. suite: the activity after that, without waiting
extern EssaiChambre chambre_essai;

int chambre_charger(void);
void chambre_debut(void);                 // frame by frame afterwards
int chambre_avancer(const Manette *m);    // 1: leaving
void chambre_dessiner(Chaine *c);
void chambre_liberer(void);
