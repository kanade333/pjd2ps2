// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Animation of a skeleton: one key every 1/30 s, interpolated.
#pragma once
#include "formats.h"
#include "maths.h"

#define OS_MAX 64

DanseFichier *danse_charger(const char *nom);
const MouvementFichier *danse_mouvement(const DanseFichier *d, int numero);  // NULL if it does not exist
// world matrices of each bone, `s` seconds after the start; `racine`: parent matrix of the first bone (NULL = none)
void danse_pose(const DanseFichier *d, const MouvementFichier *m, float s, const Mat4 *racine, Mat4 *monde);
// the same thing coming from another motion: share of m, 0 to 1 (avant: NULL = none)
void danse_pose_melee(const DanseFichier *d, const MouvementFichier *m, float s, const MouvementFichier *avant, float s_avant, float part,
                      const Mat4 *racine, Mat4 *monde);
// final matrices of a model (bone, skin matrix) -> screen; d may be NULL for a model without skin
void danse_matrices(const DanseFichier *d, const Mat4 *monde, const u8 (*table)[2], int n, const Mat4 vp, Mat4 *finales);
