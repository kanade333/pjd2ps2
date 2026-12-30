// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#pragma once
#include <gccore.h>
typedef f32 M44[4][4];                                   // rows, translation in the fourth
typedef struct Scene Scene;
typedef struct { u32 piece, pieces, noeud, noeuds; f32 duree; u32 couche; } Groupe;   // duree: < 0 if it plays once; couche: 0 in the world, 1 fixed to the screen, 2 part of the stage
Scene *scene_ouvrir(u8 *fichier);                        // a .dcw in memory (wii/outils/decor.py); the file stays to the caller
void scene_fermer(Scene *s);
const Groupe *scene_groupe(const Scene *s, int n);       // NULL if there is none
int scene_camera(Scene *s, int numero, f32 t, M44 m, f32 *fov, f32 *pres, f32 *loin);   // 1 if found
void scene_regarder(const M44 camera, f32 fov, f32 pres, f32 loin);   // horizontal degrees; sets projection, view and 3D settings
const f32 *scene_vue(void);                              // the 3 x 4 view of GX
void scene_dessiner(Scene *s, int groupe, f32 t, int devant, f32 opaque);   // devant: 1 moves with the camera, 2 everything waits, in the order of the calls. See-through pieces wait for scene_transparents
void scene_placer(const M44 m);                          // where the next scenes go, until scene_placer(NULL); the matrix stays to the caller
void scene_transparents(int profondeur);
void scene_attendre(const f32 *ou, void (*autre)(void *), void *qui);    // something else, to draw at its rank among them (the lace of a costume)
int scene_en_attente(void);                              // how many see-through pieces wait
void scene_transparents_premiers(int profondeur, int n); // only the n that have waited the longest

void scene_reglages_miku(void);                          // the pieces change these settings
extern u32 scene_pieces, scene_sommets;
