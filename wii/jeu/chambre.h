// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// What the DIVA Room and the level editor share: a question over a page, the way to a white screen, a loading picture, the lists of their pages.
#pragma once
#include <gctypes.h>
extern int demander_sombre;                                      // 1: after a yes the page stays dark until the window of the question is gone
extern f32 demander_large;                                      // the width of the next question of three lines, 0 = the usual one
extern void (*demander_dessus)(void);                            // drawn over the shade of the next questions, under their texts
extern int demander_clair;                                        // 1: the page keeps its light under the next question
int  demander(void (*page_)(void), int oui, const char *l1, const char *l2, const char *l3);   // page_: draws what is behind. oui: 1 a question, 1 = yes; 0 a message
int  taper(void (*page_)(void), char *t, int maxi);        // the letters of t, one by one; maxi: how many, 39 at most. 1 = changed
void blanchir(void (*page_)(void));                       // the page goes to white and the screen stays so: sortir_du_blanc() for the next one
void illustration(void);                                  // one of the pictures of the game while the disc works, until the next image
typedef struct { int n, c, h; } Liste;                    // how many lines, the chosen one, the first one on the screen
int  liste_bouger(Liste *q, int vues);                    // vues: how many lines are seen at once; 1 = another line. An arrow that is held stops at the ends, a new press goes round
void liste_dessiner(const Liste *q, f32 y0, f32 L, int vues, const char *tete, int fleches, void (*ligne)(int i, f32 y, int choisie));   // y0: the middle of its title; L: its width; tete: NULL if there is none; fleches: 1 a tab before, 2 a tab after; ligne: writes the line i, its middle on y
