// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The list of songs, one play, the results.
#pragma once
#include "ecran.h"
#include "pv.h"
#ifndef ROBOT
#define ROBOT 0                                                   // 2: plays the songs of TOUR by itself, in real time; 3: pictures of the songs
#endif
#ifdef JOURNAL
#define DIRE(...) SYS_Report("JEU " __VA_ARGS__)                  // for the tests of the controllers
#else
#define DIRE(...) do { } while (0)
#endif
typedef struct { u32 numero, jeu; u16 x0, y0, x1, y1; u32 auteurs, libre, notes[4]; s8 qui[2]; u16 rien; u32 etoiles; } Chanson;   // x0..y1: its name in noms.tex; auteurs: where they begin in its big picture; libre: the passage of the list; qui: who sings, -1 = nobody;   // etoiles: four bits for each level (10 = the red nine), then the speed in 16 bits
enum { O_RIEN, O_AIDE, O_COMBO, O_VIE, O_COOL_FINE, O_SURVIE, O2_AIDE, O2_COMBO3, O2_COMBO5, O2_COMBO10, O2_MOITIE, O2_VIE, N_OBJETS };   // the five items of extend, then the six of 2nd, for its songs
#define OBJETS_DE(deux) ((deux) ? O2_AIDE : O_AIDE)               // the first one of a game
#define OBJETS_N(deux) ((deux) ? N_OBJETS - O2_AIDE : O2_AIDE - O_AIDE)   // and how many it has
#ifndef AUTO
#define AUTO 0                                                    // 1: the creations play by themselves (to film them)
#endif
enum { LECON = 97 };                                              // number of the lesson of the game: after the others, not counted with them
void bruit_chanson(int oui);                                      // the button sound chosen for the songs, or the usual one again
typedef struct { int chanson, niveau, objet, regarder, robot, creation; f32 depart; char costume[2][8]; } Partie;      // regarder: the show alone; costume "" = the one of the song
extern Chanson *chansons; extern int n_chansons; extern Image *titres, *vignettes;
enum { H_CADEAU = 10 }; void humeur_suit(int q, int gain);          // the mood of a character goes up or down: H_CADEAU for a present
extern int clip_suite;                                            // a playlist of the PV Gallery: 1 another clip comes after this one, 2 there was one before; partie() then gives 3 for the next one, 4 for the one before
extern int partie_essai;                                          // 1: a test of the editor: it ends in white, not in black, and no result follows
extern Partie jeu; extern int bilan_rang;                         // of the last song played to its end or lost: -1 none yet, 0 not cleared, 1 STANDARD to 4 PERFECT
extern const char *const noms_objets[N_OBJETS], *const textes_objets[N_OBJETS];   // what each one does, in lines of 27 letters at most
const char *objet_ligne(int o);                                   // how its line is written in a list: a format for its name
void objet_compte(f32 x, f32 y, u32 c, int n);                    // how many of them are left: its right edge on x
int  objet_effet(int o);                                          // the one of extend that does the same: the ones of 2nd differ by how many times, or how much
void objet_mettre(int i);                                         // the item of the next song: on, or off if it is there already. Refused if there is none left
// The three volumes of the settings go from 0 to 10, 7 to begin with. How loud each thing is at the same setting was measured in the real games.
#define SON_MENUS (s_.libre ? s_.libre - 1 : s_.son_musique)   // s_.libre, a spare byte of the save: the volume of the menus + 1; 0, in an older save: the one of the songs, as before
#define V_MENUS (SON_MENUS * 181 / 7)
#define V_FILM 252                                                // the videos do not follow the settings
#define V_TIC (s_.son_bruits * 18)
#define V_CHANSON (s_.son_musique * 181 / 7)
#define V_VOIX (s_.son_bruits * 181 / 7)
#define V_BRUITS (s_.son_bruits * 89 / 7)
#define V_NOTES (s_.son_bruits * 89 / 7)
#define V_NOMBRES (s_.son_bruits * 25 / 2)
void son_bruit(int n);
extern int bilan_rate;                                           // the last song was lost
void son_sortie(const char *nom, int ms);                       // behind a loading picture or a full white: this one is read now, and starts so many ms after the white begins to go
void son_sortir(void), son_attendre(void);                      // the white goes (montrer() says it); waits for the end of a cut
void son_musique(const char *nom);                                // menus: loops, does nothing if it already plays; else the one of now goes down first. NULL: the next one starts from its beginning, even if it is the same
void lire_manettes(void);
void titre_chanson(int i, f32 x, f32 y, f32 large, int cale, u32 c);
void titre_de(int i, f32 x, f32 y, f32 large, int cale, u32 c, f32 z); // x: its left, its middle (1) or its right (2). i: a song, or a level of the first game (dlc.h)
void mots_image(Image *m, int sx, int sy, int l, int h, f32 x, f32 y, f32 large, int cale, u32 c, f32 z);   // the same for any text that is a picture
int  partie_charger(void);
int  partie_creation(void);                                       // the same for the one of the level editor
int  partie(void);                                                // 0 stopped, 1 finished, 2 again. It begins behind a white or a loading picture and ends all white, or all black if it is finished; a creation never ends white
int  resultats(void);                                             // 0 back to the list, 2 again; all white, except for a creation
void demonstration_prevoir(void); void demonstration_oublier(void);   // what the next one needs, a little at each call; or not any more
int demonstration(void);                                          // from the title, which waits for too long: half a minute of a song, without its notes. All white at the end, the title is closed. 1 = stopped by a button
int  notes_charger(void);                                         // the signs and the effects of the notes, once for all
void dessiner_note(int type, int cible, f32 x, f32 y, f32 c);     // with the button of the controller in use
void dessiner_aiguille(f32 x, f32 y, f32 p);                      // on a target: p from 0 to 1, how near the note is
void horloge_aller(f32 t); f32 horloge(void);                     // the music from there, and where it is
void saluer(Perso *p, f32 s, f32 dx);
void saluer_pres(Perso *p, f32 s);                                // closer, in the middle, as in the menus of extend
