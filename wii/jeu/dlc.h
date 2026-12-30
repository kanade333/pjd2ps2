// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The levels of the editor of the first game that came with the disc (« Custom DLC », made by wii/outils/dlc_wii.py). Each one is a creation: they are the last lines of Free Play,
// and they stand with the creations of the disc in Edit Play, Edit Viewing and the editor. Their records follow the level itself, whatever its place on the disc.
#pragma once
#include "creation.h"
enum { DLC_PREMIER = 8, N_DLC = DU_DISQUE - DLC_PREMIER };           // place of the first one among the creations of the disc; how many at the most
typedef struct { u16 x, y, l; } Ecrit;                              // a text in dlc.tex; l: how wide, 0 = there is none
typedef struct { Ecrit titre, court, edition; u16 notes; u32 empreinte; f32 de, a; Air air; } Dlc;   // court: the title as it is shown during a play and with the results; de, a: the passage heard from the list, in seconds
extern int n_dlc; extern const Dlc *dlc; extern Image dlc_fond;     // dlc_fond: the picture beside them in the list
#define DLC_CHANSON(k) (n_chansons + 1 + (k))                       // their numbers among the songs, for the titles and the lists: after the lesson...
#define DLC_RANG(i) ((i) - n_chansons - 1)                          // ... and back; < 0: a song
void dlc_lire(void);                                                // once, with the menus
int  dlc_de(u32 empreinte);                                         // -1 = it is not on this disc
void dlc_ecrit(const Ecrit *t, f32 x, f32 y, f32 large, int cale, u32 c, f32 z);   // like titre_de()
void creation_nom(const char *titre, u32 lien, int court, f32 x, f32 y, f32 large, int cale, u32 c, f32 z);   // the name of a creation: its own, or the title of the level that it comes from
Marque dlc_marque(int k); u32 dlc_notees(int k);                     // its record, and for which notes
int  dlc_garder(int k, const Marque *m, u32 notees);                // 0 = kept in the console
void dlc_oublier(void);                                             // all the records of the levels, even of those that are not on this disc
