// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The HOME menu: its button opens it over any page, a song or a video included, and everything goes on afterwards from where it was (temps.h).
#pragma once
#include <gctypes.h>
void maison_debut(void);                                         // its four sounds are put in order once for all when the game starts
int  maison_prete(void);                                         // it can be shown: its letters and its signs have been read
void maison_ouvrir(void);                                        // over the picture that photo_prendre() has just kept; comes back when it closes
extern int maison_titre;                                         // the title screen is there: nothing to go back to
extern u32 maison_reprise[4];                                    // a mark, then 1 if this menu has started the program again: straight to the title; then what dualshock_fin has said
