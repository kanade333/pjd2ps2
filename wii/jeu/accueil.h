// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#pragma once
#include <gccore.h>
#include "ecran.h"
f32 temps_menus(void);                                   // seconds, the same clock for all the menus: nothing jumps from one page to the next
extern Image titre_img;
int fond_charger(void);
void fond_vivant(int plus);                              // plus: 1 from further away, camera_base_01 of the menu file (shop, records, PV Gallery: nobody stands there), 2 flames (characters)
extern void (*derriere)(void);                           // draws who stands behind, in the same light as the background
void effet_mode(f32 t);                                  // over the character: she turns into light, then all is white (1.5 s)
void effets_ouvrir(void);                                // the lights of the pages where a character is chosen, 2.5 MB: only there
void effets_fermer(void);
void effet_module(int groupe, f32 t, const f32 *ou);      // one of them at that time, in that place (NULL: the middle); nothing before 0 nor after its end. Then scene_transparents()
int titre_ouvert(void);
void camera_menus(int k, f32 dx);
void camera_pres(f32 z, int perso);                      // from -1, the whole character, to 1, the face; 0 = as usual. perso: the ring of light where the character stands
void fin_ouvrir(void);                                   // what is behind the results: read with the song, so that they come at once after it
void fin_fermer(void);
void fin_dessiner(f32 t, int r, int paire);              // and the camera of this rank, 0 the best, 5 lost, for one character or two
void fin_dessiner2(int rate);                            // the one of 2nd
int titre_ouvrir(void);
void titre_fermer(void);
void titre_dessiner(f32 t);
