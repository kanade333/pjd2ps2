// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Face and hands: expressions, mouth, eyes (with blinks), gaze. Everything comes from the script commands.
#pragma once
#include "modele.h"
#include "script.h"

typedef struct {
    int face, oeil, sourcils, mains[2];  // deformable batches, -1 if missing
    int expression, main[2];
    struct { int actif, ferme, vers, clignements; s32 debut; float duree; s32 repos; } yeux;
    struct { int cible; s32 debut; float duree, avant[6]; } bouche;
    struct { int actifs; s32 debut; float duree, force, avant[4]; int numero; } regard;
} Visage;

void visage_lier(Visage *v, const Modele *corps, const Modele *tete);
void visage_debut(Visage *v);
int visage_commande(Visage *v, int code, const s32 *p, s32 date);  // 1 = the command was for the face
void visage_poser(Visage *v, Modele *corps, Modele *tete, s32 t);   // computes the weights at time t
