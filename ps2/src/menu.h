// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Title screen and song selection.
#pragma once
#include "affichage.h"
#include "manette.h"

enum { MENU_RIEN, MENU_SUITE, MENU_RETOUR, MENU_COSTUME };

#define COSTUME_CONSEILLE 127
typedef struct { int numero, tempo, etoiles[3], costume; const char *titre; } Chanson;  // imposed costume, -1 = free choice, CONSEILLE + n = n by default

int menu_charger(void);
const Chanson *menu_chanson(int numero);         // by its number, starting from 1
int menu_costume(int numero);                    // the one of this song, or the one from the options

void titre_debut(void);
int titre_avancer(const Manette *m);
void titre_dessiner(Chaine *c, int logo, int invite);  // invite: PRESS START BUTTON

enum { MENU_JEU, MENU_SPECTACLE, MENU_EDITEUR };
void menu_debut(int numero, int niveau, int mode);  // returns to this song; watch mode has no level, the editor has its actions
int menu_avancer(const Manette *m);              // MENU_SUITE: the song is chosen
void menu_dessiner(Chaine *c);
int menu_numero(void);
int menu_niveau(void);
int menu_ecrire(void);                           // editor: 1 write the level, 0 play it
extern const char *const NIVEAUX[3];
