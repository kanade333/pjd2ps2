// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The character: costume, skeletons, face, shadow. Only one at a time.
#pragma once
#include "danse.h"
#include "modele.h"
#include "visage.h"

typedef struct {
    const DanseFichier *corps, *tete;  // tete: NULL for short hair
    int mouvement;
    float s;                           // seconds since its start
    int avant;                         // motion being left, still visible as long as melange < 1
    float s_avant, melange;
    float place[3], angle;
    int ombre, cachee;
    float hauteur;                     // of the shadow
    void (*accroches)(Chaine *c, const Mat4 vp, int apres);  // draws what she wears, before then after her; NULL = nothing
    int fuite;                         // in a level of the PSP's editor, neither she nor her shadow is shown to a camera too close to her
} Attitude;

extern Modele miku_corps, miku_tete;
extern Visage miku_visage;
extern Mat4 miku_os[OS_MAX];           // the bones of the body, in the stage, since the last drawing
enum { OS_DOS = 3, OS_TETE = 5 };      // their axes, at rest, are those of the stage (31 bones, the same in all the dances)

int miku_init(void);
int miku_habiller(void);               // takes the costume from the pack; 0: missing
void miku_deshabiller(void);
// The order of the PSP: the stage and her, solid; what is transparent in the stage (scene_transparents), so in front of her too; her shadow
int miku_dessiner(Chaine *c, const Mat4 vp, const Attitude *a, s32 t);  // t: clock of the face; 1: drawn
void miku_ombre(Chaine *c, const Mat4 vp);                              // the shadow of the last drawing
