// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// A play: script, music, notes, score, life. The values of the rules are in tables.dat (outils/regles.py).
#pragma once
#include "affichage.h"

typedef struct {
    int score, vie, combo, combo_max;
    int chance, chance_serie, chance_points;
    int compte[9];            // per judgement
    int finie, perdue, arretee;     // arretee: failed, nothing more is read nor judged
    int notes, notes_chance, maximum;  // notes judged, including those during Chance Time; score possible so far
    int maxi_serie;
    int demonstration;        // the notes play by themselves: 1 flawless, 2 with mistakes
    int muette;               // without the sound effect of the presses
    int spectacle;            // the PV alone, without notes or interface
    int edition;              // the notes come from niveau_joueur; 2: it is being written, they play by themselves with their sound effect
    u32 fond;                 // PV Viewing: this plain color instead of the set, 0xBBGGRR; 0: none
    int karaoke;              // PV Viewing: without the voice
    s32 avance;               // the picture is drawn this far ahead of what the player hears
} Partie;

extern Partie partie;
#define VEILLE 4             // the song already plays during these frames, while the screen is still white

int partie_charger(int chanson, int niveau, int costume);  // song starting from 1; level 0 to 2
void partie_liberer(void);
void partie_ouvrir_musique(float debut);
void partie_debut(void);
void partie_avancer(s32 t, u16 appuis, u16 tenus);  // up to time t of the song; buttons pressed since the last time, and held down
void partie_aller(s32 t, s32 notes);  // starts all over and jumps to t; only the notes to press from `notes` on will come
void partie_arreter(void);  // the screen goes black
int partie_rang(void);   // 0 MISS x TAKE, 1 CHEAP, 2 STANDARD, 3 GREAT, 4 PERFECT
const char *partie_titre(void);
extern int partie_cale;
void partie_dessiner(Chaine *c, int pause);  // pause: without the notes
void partie_vue(Chaine *c, int notes);  // editor: the clip, with or without the notes, without the interface
void partie_image(void);  // draws and shows a complete frame
