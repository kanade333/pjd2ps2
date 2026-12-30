// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Notes: flight, targets, trails, judgement of the presses and hit effects.
// On top of the four buttons: chords (notes with the same date), held notes and slide notes.
#pragma once
#include "affichage.h"

enum { COOL, FINE, SAFE, SAD, COOL_FAUX, FINE_FAUX, SAFE_FAUX, SAD_FAUX, WORST, AUCUN };
enum { EFFET_COMBO = 5, EFFET_GLISSE_G, EFFET_GLISSE_D };
enum { GLISSE_G = 4, GLISSE_D };  // note types, after triangle, circle, cross, square
#define NOTES_TOUCHES PAD_TRIANGLE | PAD_UP, PAD_CIRCLE | PAD_RIGHT, PAD_CROSS | PAD_DOWN, PAD_SQUARE | PAD_LEFT, \
                      PAD_L1 | PAD_L2 | PAD_LEFT, PAD_R1 | PAD_R2 | PAD_RIGHT  // buttons of each type, unless the player changes them

typedef struct { int code; float x, y; int glisse, maximum; } Jugement;  // position of the judged note (middle of a chord), 480 x 272 coordinates
typedef struct { int points, finies, menees, total; float x, y; } GainTenue;

int notes_charger(void);
void notes_touches(const u16 *t);               // the six masks
u16 notes_toutes(void);                         // the buttons of the four plain notes
void notes_debut(int libre);                    // libre: without the limit of the disc's levels on the number of notes in flight
void notes_ajouter(const s32 *p, s32 date, float vol, int chance);  // NOTE command; vol in seconds; p[0]: type + duration to hold (ms) << 8
Jugement notes_juger(s32 t, u16 appuis);        // appuis: PAD_* masks
GainTenue notes_tenir(s32 t, u16 tenus);             // points of the held notes since the last time; finies: how many stop, their total
u16 notes_demonstration(s32 t, int maladroite); // buttons to press now (flawless, or with mistakes)
u16 notes_a_tenir(void);                        // buttons of the held notes in progress
void notes_effet(int type, float x, float y, s32 date);
void notes_dessiner(Chaine *c, s32 t, int effets_seuls);  // effets_seuls: during a pause, the notes are hidden

typedef struct { int type, temps, tenue; float x, y; } NotePosee;
void notes_chemin(Chaine *c, const NotePosee *l, int n);  // editor: the line that connects these notes, in order
