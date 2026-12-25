// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Best results, per song and per level.
#pragma once
#include <tamtypes.h>

typedef struct {
    u32 score;
    u16 combo, reussites;
    s16 rang;       // best rank + 1, 0 = never played
    u16 reserve;
} Record;

#define N_CHANSONS 36
#define PERSO 100    // the songs added to the game are numbered PERSO + 1 to PERSO + N_PERSO
#define N_PERSO 16
extern Record records[N_CHANSONS][3];  // song starting from 0, level
extern Record records_perso[N_PERSO][3];

Record *records_de(int numero);                                             // the three levels of this song, numbered from 1
int records_noter(Record *r, int score, int combo, int rang);                // 1 if the score is beaten
int records_rang(int numero, int niveau);                                   // level -1: the best of the three; -1 = never played
