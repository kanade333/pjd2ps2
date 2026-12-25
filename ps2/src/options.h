// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Player settings (kept on the memory card) and their screen.
#pragma once
#include "affichage.h"
#include "manette.h"

enum { ECRAN_43, ECRAN_169, ECRAN_BANDES, N_ECRANS };

typedef struct {
    u8 ecran;
    u8 retard_son, retard_image;  // of the television or the emulator, in steps of 5 ms
    u8 muet;                      // without the sound effect of the presses
    u8 costume;
    u8 taille;                    // reduced picture, in steps of 2 %: 0 = the whole screen
    u8 piece, objets[5];          // room: style, and items placed + 1 (0 = none)
    u8 musique;                   // of the room + 1, 0 = the original one
    u8 deblocage;                 // 0: everything is unlocked; 1: to be earned by playing
    u8 reserve[2];
} Options;
extern Options options;

#define RETARD(x) ((x) * (SECONDE / 200))  // steps of 5 ms -> script units

void options_appliquer(void);
void options_debut(void);
int options_avancer(const Manette *m);  // 1: finished
void options_dessiner(void);
int options_silence(void);              // 1, once: the delay measurement has cut the music, it must be restarted
