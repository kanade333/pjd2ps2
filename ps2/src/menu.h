// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The songs, and the title screen.
#pragma once
#include "affichage.h"
#include "formats.h"
#include "manette.h"
#include "records.h"

#define N_CHANSONS_MAX (N_CHANSONS + N_PERSO + N_DLC)
#define COSTUME_CONSEILLE 127
typedef struct { int numero, tempo, etoiles[3], costume; const char *titre; } Chanson;  // imposed costume, -1 = free choice, CONSEILLE + n = n by default

int menu_charger(void);
const Chanson *menu_chanson(int numero);         // by its number, starting from 1
int menu_nombre(void);
const Chanson *menu_rang(int i);                 // in the order of the lists
int menu_costume(int numero);                    // the one of this song, or the one from the options
const DlcFiche *menu_dlc(int numero);            // what is specific to the levels of the PSP's editor
const char *menu_edition(int numero);            // their name of edition

enum { TITRE_RIEN, TITRE_BOUGE, TITRE_NOUVEAU, TITRE_CHARGER };  // RIEN: nobody is there yet
void titre_debut(void);
void titre_fermer(void);
int titre_avancer(const Manette *m);
void titre_image(void);                          // time goes by, nobody can press anything any more
void titre_reprendre(void);                      // after a message on black: the background starts again
void titre_dessiner(Chaine *c, int devant);      // devant: with the logo
