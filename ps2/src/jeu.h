// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Flow: title, choice of the song or the costume, loading, play, pause, results. One step per frame (1/60 s).
#pragma once
#include "manette.h"

enum { J_TITRE, J_MENU, J_CHARGE, J_DEPART, J_PARTIE, J_PAUSE, J_FIN, J_RESULTATS, J_COSTUME, J_CHAMBRE, J_GALERIE, J_VIDEO, J_GENERIQUE, J_EDITEUR };

typedef struct {
    int muet;       // without music, the clock advances by 1/60 s per frame
    float saut;     // time at which to start the songs
    int rang;       // forced rank + 1, 0 = the real one
    int manette;    // a prewritten controller sequence goes through the screens
    int carte;      // with that controller, still uses the memory card
    int costume;    // forced costume + 1, 0 = the one from the options
    int chambre;    // goes straight to the room
    int generique;  // goes straight to the credits, at this second + 1
    int deblocage;  // everything has to be earned, even if the options say otherwise
    int ecran;      // picture format + 1, whatever the options say
    int editeur;    // goes straight to the level editor; 2: with notes everywhere
    int clip;       // PV Viewing of the song, without going through the menu
} EssaiJeu;
extern EssaiJeu jeu_essai;

int jeu_charger(void);
void jeu_debut(int chanson, int niveau);  // song 0: title screen; otherwise goes straight to that song
void jeu_avancer(const Manette *m);
void jeu_image(void);
int jeu_etat(void);
s32 jeu_temps(void);  // position in the song
void jeu_horloge(s32 t);  // it starts again from there
void jeu_musique(const char *nom);  // looped; NULL = silence
