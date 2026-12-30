// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The clip of a song: Miku, stages, effects and cameras, driven by the script.
#pragma once
#include "affichage.h"
#include "script.h"

#define SECONDE 100000  // time unit of the scripts

int pv_init(void);  // what every song uses
int pv_charger(const ChansonFichier *chanson, int numero);  // reads the files of the song's pack
// an added song, which may have its own effects, wings and stages; the clip must stay in memory. psp: a level of the PSP's editor, shown as there
int pv_clip(const ClipFichier *c, const ChansonFichier *chanson, int psp);
void pv_trajet(Mat4 m, const float de[9], const float vers[9], float part);  // view from a moving camera, part from 0 to 1
void pv_liberer(void);
void pv_debut(void);
extern int pv_uni;      // on a plain background: neither set, effects nor shadow
void pv_commande(int code, const s32 *p, s32 date);  // one script command, at its date
void pv_dessiner(Chaine *c, s32 t);

// Ending scene: Miku celebrates the result (or not). Rank from 0 (MISS x TAKE) to 4 (PERFECT)
void pv_fin(int rang);
void pv_fin_dessiner(Chaine *c, s32 t);  // t: time since the start of the pose

// She floats in the air, eyes closed: the home screen (with no song loaded)
int pv_flotter(int montrer);  // 1: takes the costume from the pack; 0: gives it back
void pv_flotter_dessiner(Chaine *c, const Mat4 vp, s32 t);
void pv_portrait(Chaine *c, s32 t, const s32 v[5]);  // tests: her face up close; expression, mouth, gaze, left hand, right hand
