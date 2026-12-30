// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// View + projection, down to the coordinates of the microcode (the 4096 x 4096 area of the GS goes from -1 to 1).
// fov: horizontal angle, in radians. The visible width is always that of the
// original game; on a 4:3 screen you therefore see higher and lower.
#pragma once
#include "maths.h"
#include "tables.h"

#define FOV_JEU (tables->notes.fov * 0.017453293f)  // the default camera of the game
#define PRES_JEU tables->notes.pres
#define LOIN_JEU tables->notes.loin
#define ASPECT_JEU (480 / 272.0f)

extern int ecran_cadre;                 // 1: always show exactly the original 16:9 frame, between two bars
extern float ecran_aspect;             // width / height of the picture: 4/3 or ASPECT_JEU

// camera: its axes (x, y, z backward) and its position
void camera_matrice(Mat4 vp, const Mat4 camera, float fov, float pres, float loin);
void camera_regard(Mat4 camera, const float *oeil, const float *cible, float roulis);
void camera_droite(Mat4 camera, const float *oeil, const float *cible, const float *haut);  // haut: what must point up
void camera_vp(Mat4 vp, const float *oeil, const float *cible, float roulis, float fov);
