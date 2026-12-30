// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// A level written by the player: its notes, aligned on the grid of the song (grille.dat, outils/grille.py).
#pragma once
#include "records.h"
#include "script.h"

#define NIVEAU_NOTES 1400
#define MESURES_MAX 256
#define DIVISIONS 12       // of a beat: a sixteenth note is worth 3 of them, a triplet eighth note 4
#define N_FIGURES 32

typedef struct {
    u16 temps;             // since the start of the song, in twelfths of a beat
    u8 type, tenue;        // type from notes.h; duration to hold, in twelfths of a beat
    u16 x, y;              // chosen position, in tenths of a pixel; 0: the one given by the figure of its bar
    s16 angle, onde;       // with that position: where it comes from, in tenths of a degree, and its waviness
} NoteNiveau;

typedef struct {
    char magie[4];         // NIV1
    u32 ordre;             // of the save: the more recent of the two copies wins
    u16 chanson;
    u8 etoiles, vol;       // vol: flight time of the notes, in hundredths of that of the song; 0: the same
    Record record;
    u32 n;
    u8 figures[MESURES_MAX];  // per bar; 0: chosen by the game, otherwise its number + 1
    NoteNiveau notes[NIVEAU_NOTES];
} Niveau;

typedef struct {
    int mesures, temps, tempo;  // number of bars, beats per bar, quarter notes per minute
    int divisions;              // per bar
    int fin;                    // first time too late for a note: the play stops with the script
    float vol;                  // flight time of the notes, in seconds, at the tempo of the last bar
    const s32 *debuts;          // date of each bar, and of the end
    const u8 *forces;           // the music at each sixteenth note: bass << 4 | rest
} Grille;

extern Grille grille;
extern Niveau niveau_joueur;    // the one being written or played

int grille_charger(void);       // the one from the song's pack
s32 grille_date(float temps);   // in twelfths of a beat -> 1/100000 s
float grille_temps(s32 date);   // the inverse
float grille_vol(int temps);    // flight time of a note pressed at that time, in seconds

void niveau_vider(int chanson);
void niveau_importer(Script *s);                 // the notes of a level of the game
int niveau_chercher(int temps);                  // index of the first note at or after this time
int niveau_trouver(int temps, int type);         // its index, or -1
int niveau_poser(int temps, int type);           // adds it; -1: no room left, or already there
void niveau_enlever(int i);
int niveau_effacer(int de, int a);               // the notes from time `de` up to `a` (excluded); how many
void niveau_copier(int mesure);
int niveau_copiee(void);                         // 1: a bar has been copied
int niveau_coller(int mesure);                   // in place of the notes of this bar; how many
void niveau_miroir(int mesure);                  // swaps left and right
void niveau_ranger(void);                        // shortens the held notes that overlap another one of the same button
void niveau_photo(void);                         // before a change, to be able to undo it
int niveau_annuler(void);                        // 0: nothing left to undo
int niveau_figure(int mesure);                   // the one in use, from 0 to N_FIGURES - 1
void niveau_figure_nom(char *nom, int figure);
void niveau_place(int i, float *x, float *y, float *angle, int *onde);  // where the note is displayed, in pixels and degrees
void niveau_fixer(int i);                        // its current position becomes a chosen position
int niveau_date_libre(int temps, int type);      // 1: this button is not already held at this time

// During a play: the notes in the order they appear
void niveau_lecture(s32 t);                      // those to press from t on
int niveau_suivante(s32 t, s32 p[7], s32 *date, float *vol);  // the next one that appears at t at the latest, like the NOTE command of a script
