// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Choice of the costume (body, head and hairstyle), with a 3D preview.
#pragma once
#include "affichage.h"
#include "manette.h"

#define N_COSTUMES 53

int costume_installer(int n);           // puts this costume in its pack, waiting for the read to finish
const char *costume_nom(int n);
void costume_debut(void);
int costume_avancer(const Manette *m);  // 1: done; the choice is in options.costume
void costume_dessiner(Chaine *c);
void costume_fin(void);
