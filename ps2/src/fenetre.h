// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Elements shared by the menus: windows, selection bar, font, choice in a small window.
#pragma once
#include "manette.h"
#include "planche.h"

extern Planche fen_cadre, fen_barre, fen_police;  // menu_basic, menu_basic04, 12-point font (the one of all the menus)

enum { FEN_BORD = 22, FEN_LIGNE = 21 };  // margin of a window, spacing of its lines
#define BATTEMENT 1.5f                   // seconds, for what glows

int fenetre_charger(void);
void fen_boite(float x, float y, float l, float h);
void fen_lueur(float x, float y, float l, float s);  // selection bar; s: seconds, for the pulse
float fen_ligne(float y, int i);                      // where to write line i of a window that starts at y
void fen_choisie(float x, float y, float l, int i, float s);  // the selection bar on this line
float fen_pulsation(float s, float periode);         // 1 -> 0 -> 1
void fen_texte(float x, float y, u32 couleur, u32 ombre, const char *texte);
void fen_texte_centre(float x, float y, u32 couleur, u32 ombre, const char *texte);

// Window that opens and closes; o: open fraction, 0 to 1
float fen_ouverture(float o, int ouverte);  // the open fraction at the next frame
int fen_centree(float o, float x, float y, float l, float h);  // draws it around (x, y); 1 if it is fully open

// A choice window, which opens and closes
typedef struct {
    const char *const *lignes;
    int n, l, choix, ouverte;
    float t, ouverture;       // seconds, and open fraction
    const char *message[2];   // above the choices
    float x, y;               // center of the window: that of the screen, unless changed
} Choix;
void choix_debut(Choix *f, const char *const *lignes, int n, int l);  // l: width of the window
void choix_message(Choix *f, const char *a, const char *b);
int choix_avancer(Choix *f, const Manette *m);  // -1: nothing; -2: canceled; otherwise the chosen line
void choix_fermer(Choix *f);
void choix_dessiner(const Choix *f);

#define FERME "-----"  // in place of the name of what has not been won yet

// The scrolling list, on the left of the screen
typedef struct {
    int n, choix, images, tenue;
    float defile;                // pixels
    const char *(*nom)(int);
} Liste;
void liste_debut(Liste *l, int n, int choix, const char *(*nom)(int));
void liste_defiler(Liste *l);                         // at each frame
int liste_avancer(Liste *l, const Manette *m);        // up, down, L1, R1; 1: the choice has changed
void liste_dessiner(const Liste *l, const char *titre, int figee);  // figee: only the chosen line stays readable

// Button hints, at the bottom right
enum { AIDE_OK = 0, AIDE_RETOUR = 2, AIDE_BANDE = 41, AIDE_DEZOOM = 12, AIDE_ZOOM = 17, AIDE_BOUGER = 24, AIDE_CHANGER = 30 };
void fen_aide(int action);
void fen_aides(int n, const u8 *actions);  // these ones, packed to the right
