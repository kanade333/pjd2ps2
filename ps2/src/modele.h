// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Skinned model: textures, VIF1 batches, morph targets.
#pragma once
#include "affichage.h"

#define LOTS_MAX 24
#define CIBLES_MAX 16

typedef struct {
    ModeleFichier *f;
    TextureFichier *textures;
    LotFichier *lots;
    const u8 (*matrices)[2];             // (bone, skin matrix), 255 = none
    u8 *copie[LOTS_MAX][2];              // deformable batches: one copy per frame in progress
    float poids[LOTS_MAX][CIBLES_MAX];   // wanted
    float faits[LOTS_MAX][2][CIBLES_MAX];
} Modele;

int modele_charger(Modele *m, const char *nom);
void modele_liberer(Modele *m);
int modele_lot(const Modele *m, const char *nom);  // batch number, -1 if missing
// matrices: one final matrix (all the way to the screen) per entry of m->matrices
void modele_dessiner(Modele *m, Chaine *c, const Mat4 *matrices);
// the see-through batches, left aside by modele_dessiner
int modele_voile(const Modele *m, float centre[3]);  // 1: there are some; their middle at rest
void modele_voiles(Modele *m, Chaine *c, const Mat4 *matrices);
