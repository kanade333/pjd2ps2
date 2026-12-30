// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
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
#define DLC (PERSO + N_PERSO)   // then come the levels of the PSP's editor: DLC + 1 to DLC + N_DLC. They have only one level, 0
#define N_DLC 64
extern Record records[N_CHANSONS][3];  // song starting from 0, level
extern Record records_perso[N_PERSO][3];

// Those of the levels of the PSP's editor follow the level itself, not its number: another disc may have others, in another order
enum { N_RECORDS_DLC = 128 };
typedef struct { u32 empreinte; Record record; } RecordDlc;   // empreinte: DlcFiche; 0 = free
extern RecordDlc records_dlc[N_RECORDS_DLC];                  // the last one played first; then the free ones

const Record *records_de(int numero);                                       // the three levels of this song, numbered from 1
Record *records_place(int numero, int niveau);                              // the one to write in, for records_noter
void records_dlc_joindre(const RecordDlc *autres);                          // keeps the best of both tables
int records_noter(Record *r, int score, int combo, int rang);                // 1 if the score is beaten
void records_joindre(Record *a, const Record *b);                            // keeps the best of both
int records_rang(int numero, int niveau);                                   // level -1: the best of the three; -1 = never played
void records_vider(void);
