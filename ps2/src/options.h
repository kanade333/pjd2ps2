// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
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
    u8 deblocage;                 // before version 6 of the save, 0: everything was open
    u8 volumes[2];                // music, sound effects: 0 to 10, + 1; 0 = as in a new game
} Options;
extern Options options;

typedef struct {                  // what came later, at the end of the save
    u8 touches[12];               // buttons of the notes: two for each; 0 = the default ones
    u8 neufs[2][8];               // songs and costumes won and not opened yet
    u8 croix;                     // the D-pad plays the notes too; 0, the default: it is only for the menus
    u8 reserve[3];
    u8 lots[16];                  // the same for the items of the room
} Supplement;
extern Supplement supplement;

#define RETARD(x) ((x) * (SECONDE / 200))  // steps of 5 ms -> script units

void options_appliquer(void);
void options_volumes(int les_siens);    // 0: those of a new game, as on the title screen
u16 options_glissade(int sens);         // the button that a push of the sticks stands for: 0 left, 1 right
// The page of the home screen
enum { O_BGM, O_SE, O_TOUCHES, O_CROIX, O_ECRAN, O_TAILLE, O_SON, O_IMAGE, O_MESURER, N_OPTIONS };
extern int options_ligne;               // the last one looked at
const char *options_nom(int i);
const char *options_valeur(int i);      // NULL: this line opens a screen
const char *options_aide(int i, int l);
int options_regler(int i, int d);       // 1: changed
void options_ouvrir(int i);
int options_avancer(const Manette *m);  // of the screen that is open; 1: finished
void options_dessiner(void);
int options_silence(void);              // 1, once: the delay measurement has cut the music, it must be restarted
