// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// What the player has earned, according to the conditions in tables.dat (outils/regles.py)
#pragma once
#include <tamtypes.h>

enum { G_CHANSON, G_DIFFICILE, G_CLIP, G_COSTUME, G_OBJET, G_IMAGE, N_GENRES };  // songs: starting from 0
enum { UNE_COULEUR = -1, CES_DEUX = -2, AVEC_TOUTES = -3 };        // Condition.chanson: otherwise a song, or nothing to do
#define N_STYLES 10       // first G_OBJET entries: the styles of the room, then its items
#define N_LOTS 122        // styles and items
#define N_ATTENTES 59     // loading screen images
#define N_IMAGES 198      // of the gallery, the loading screens included
#define N_TENUES 6        // costumes earned by playing all the songs with another costume

typedef struct {
    u8 ouverts[N_GENRES][25];  // one bit per element
    u8 avec[N_TENUES][32];     // for each: STANDARD ranks obtained per song on NORMAL or HARD with this costume
    u8 duo;                    // one bit per cleared song of the two in a CES_DEUX condition
    u8 nouvelles[25];          // gallery images earned and not looked at yet
    u8 reserve[8];
} Progres;
extern Progres progres;

// in the order to announce them: those of a whole group of songs come before the costume of the song itself
enum { GAIN_DIFFICILE, GAIN_CHANSON, GAIN_CLIP, GAIN_GROUPE, GAIN_COSTUME, GAIN_LOT, GAIN_LOT_2, GAIN_FINI };
typedef struct { u8 genre, n, famille; } Gain;
#define N_GAINS 16
extern Gain gains[N_GAINS];    // those of the last play, in the order to announce them
extern int n_gains;

void progres_debut(void);                       // a new game
void progres_rattraper(void);                   // from the records of a save that did not have the progress yet
void progres_noter(int chanson, int niveau, int costume, int rang);  // after records_noter
void progres_tout(void);                        // everything, as in a complete save; nothing is marked NEW
int progres_ouvert(int genre, int n);
int progres_ouvrir(int genre, int n);           // 1 if it is new
int progres_nouvelle(int image);                // carries the NEW mark in the gallery
void progres_vue(int image);
int progres_costume(void);                      // the one from the options, or the original one if it has not been earned yet
int progres_montree(int costume, int bloc);     // its panel shows this half of its condition
int progres_neuf(int genre, int n);             // song, costume or item of the room: won, and not opened yet
void progres_connu(int genre, int n);
