// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The shop of extend: what is sold, its price, the songs to clear first, the points earned by playing. Its table comes from outils/boutique.py.
#pragma once
#include <gctypes.h>
#include "jeu.h"
enum { G_MODULES, G_OBJETS, G_STYLES, G_AIDES, N_GENRES };       // keys: a module is character * 128 + number, a help item its O_ number, the others their place in our files
enum { C_RIEN, C_CHANSONS, C_TOUTES, C_JOUEE, C_EXTREME, C_CERTAINES, C_REPRISE };   // conditions: none; these songs; all the songs of extend; 20 plays of a character; one extreme or 100 plays of Miku; these songs, but the game does not say which ones; the gift for the data of 2nd
#define CLE_MODULE(perso, numero) ((perso) * 128 + (numero))
typedef struct { u8 rayon, genre; u16 cle, prix; u8 condition, niveau, chansons[4]; char nom[28]; } Article;   // rayon: 0 to 8 the characters, 9 rooms, 10 themes, 11 floor, 12 shelf, 13 wall, 14 help, 15 the help items of 2nd
extern Article *articles; extern int n_articles;
void boutique_cadeau(void);                               // the thing that comes with the data of 2nd, once
int  boutique_preparer(void);                             // reads the table, once the save is read, and boutique_ouvrir(). 0 = fine
void boutique_ouvrir(void);                               // after another save was read: the first time, the old records give points
Article *boutique_article(int genre, int cle);            // NULL: not sold, theirs from the start
const char *boutique_module(const char *costume);         // its name
extern const char *const originaux[];                       // the one of the outfit that everybody has from the start
int  boutique_nombre(int genre, int cle);                 // how many they have; of an object, without the ones that stand in the rooms
int  boutique_connu(int genre, int cle);                  // they had it once, even if none is left
int  boutique_libre(int genre, int cle);                  // can be used: known, or everything is open
int  boutique_max(const Article *a);
int  boutique_remplie(const Article *a);                  // its songs are cleared
int  boutique_montree(const Article *a);                  // the shop shows its name: the same, or everything is open
int  boutique_reussie(int n, int niveau);                 // this song counts as cleared
int  boutique_epuise(void);                               // what they give away is gone from their shelf
void boutique_tout(void);                                 // the code of the title screen: everything owned and seen, as after clearing it all; the scores, the ranks and the points stay as they are
int  boutique_acheter(const Article *a);                  // 1 = done
void boutique_donner(int objet);                          // one less, for good
void boutique_prendre(int aide);                          // a help item has been used
int  boutique_nouveau(const Article *a);                  // its songs are cleared and it was never bought: the sign NEW
int  boutique_frais(const Article *a);                    // bought, and its line in the room, or in Module Convert, was not chosen since: the sign NEW there
void boutique_regarder(const Article *a);                 // its line has just been chosen, in the shop or in the room: no more NEW
void condition(const Article *a);                         // menus.c: the text of its box, how it is won
int  boutique_annoncer(void);                             // at the entrance of the shop: how many things have opened since the last visit
int  points_gain(const Chanson *c, int niveau, int issue, int objet);   // issue: 0 MISS x TAKE, 1 CHEAP, 2 STANDARD to 5 PERFECT
void points_ajouter(int n);
u32  points_gagnes(void);                                 // since the beginning, what was spent too
void boutique_compter(const char *quand);                 // for the tests
