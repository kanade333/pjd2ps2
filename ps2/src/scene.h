// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Scenes of the game (stages, effects, items, notes, cameras): animated nodes and textured pieces.
#pragma once
#include "affichage.h"

typedef struct {
    SceneFichier *f;
    TextureFichier *textures;
    NoeudFichier *noeuds;
    PieceFichier *pieces;
    GroupeFichier *groupes;
    SequenceFichier *couleurs;
    CameraFichier *cameras;
    Mat4 *mondes;
} Scene;

typedef struct {
    int groupe;            // child of the root to draw, -1 = all
    float t;               // seconds
    const float (*monde)[4];  // placement, NULL = as is
    const float *teinte;   // color and opacity multiplied in, NULL = as they are
    int trier;             // keep the transparent pieces for scene_transparents
    u64 sauf;              // bit n: do not draw group n
    float couleurs;        // time of the colors, 0 = the same: those of an effect stop, or start over, with it, while its nodes go on
} Dessin;

int scene_charger(Scene *s, const char *nom);
int scene_ouvrir(Scene *s, void *fichier);  // already read; 0: bad, it is then freed
void scene_liberer(Scene *s);
void scene_ecran(Chaine *c);  // once per frame, before any drawing by the VU1
void scene_oeil(const Mat4 camera);  // camera of the frame, for the billboards that face it
const float *scene_place_oeil(void);
void scene_dessiner(Scene *s, Chaine *c, const Mat4 vp, const Dessin *d);
void scene_transparents(Chaine *c);  // the pieces kept, from the farthest to the nearest
void scene_attendre(const float centre[3], void (*autre)(Chaine *c));  // something else to draw at its rank among them
// matrix of a camera at time t (normalized axes); NULL if it does not exist
const CameraFichier *scene_camera(Scene *s, int numero, float t, Mat4 m);

typedef struct { u32 pieces, ecartees, reprises, polygones, jetes, poser, couper; } MesuresScene;  // the last two in cycles
extern int scene_garder;             // 1: the triangles the PSP throws away are clipped and drawn (our own sets)
void scene_portee(float serrage);    // with the camera: how far a corner may go
extern MesuresScene scene_mesures;
