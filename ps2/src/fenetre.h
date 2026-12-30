// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Elements shared by the menus: windows, selection bar, font, choice in a small window, lists.
#pragma once
#include "manette.h"
#include "planche.h"

extern Planche fen_cadre, fen_barre, fen_police, fen_grande;  // menu_basic, menu_basic04, 12-point font (the one of all the menus), 16-point font (lyrics)

enum { FEN_COTES = 32, FEN_HAUTS = 42, FEN_PAS = 20 };  // a window is its text plus this, and its lines are that far apart
#define BATTEMENT 1.5f                   // seconds, for what glows

int fenetre_charger(void);
void fen_boite(float x, float y, float l, float h);
void fen_lueur(float x, float y, float l, float s);  // selection bar; s: seconds, for the pulse
float fen_pulsation(float s, float periode);         // 1 -> 0 -> 1
void fen_texte(float x, float y, u32 couleur, u32 ombre, const char *texte);
void fen_texte_centre(float x, float y, u32 couleur, u32 ombre, const char *texte);
enum { FEN_COUPE = 84 };                 // bytes of a line, at most: the titles of the PSP's editor have 40, and a character may take twice as many here
int fen_couper(const Planche *police, const char *texte, float large, char lignes[][FEN_COUPE], int maxi);  // in lines at most that wide. -> how many

#define GLISSE 0.33f                     // seconds, for a line or the name of the page to slide
float fen_glisser(float l, float reste);             // how far something l points wide is from its place, that many seconds before it gets there

// Window that opens and closes; s: seconds, from closed to open. Any of these buttons ends the movement at once
#define FEN_PASSER (PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT | PAD_TRIANGLE | PAD_CIRCLE | PAD_CROSS | PAD_SQUARE | PAD_L1 | PAD_R1)
float fen_ouverte(float s, float x, float y, float l, float h);      // draws it around (x, y); returns the opacity of what is inside

// A choice window, which opens and closes
typedef struct {
    const char *const *lignes;
    int n, choix, ouverte, tenue, tenue_page;
    float t, ouverture;       // seconds
    const char *message[2];   // above the choices
    float x, y, l, h;         // center of the window: that of the screen, unless changed
} Choix;
void choix_debut(Choix *f, const char *const *lignes, int n, int l);  // l: smallest width of the window
void choix_message(Choix *f, const char *a, const char *b);
int choix_avancer(Choix *f, const Manette *m);  // -1: nothing; -2: canceled; otherwise the chosen line
void choix_fermer(Choix *f);
void choix_dessiner(const Choix *f);

// A question answered by yes or no, or a message. It closes by itself
enum { Q_MESSAGE, Q_OUI_NON };
typedef struct {
    const char *lignes[4];
    int n, genre, ouverte, oui, claire, reste;   // oui: the answer, once closed; claire: the rest is not darkened; reste: images since it is closed
    float ouverture, l, h;
} Question;
void question_debut(Question *q, int genre, int n, const char *const *lignes);
void question_largeur(Question *q, float l);          // of its text, instead of the longest line
void question_editeur(Question *q);                   // the look it has in the editor
int question_avancer(Question *q, const Manette *m);  // 1: yes, -1: no
int question_finie(const Question *q);                // it is closed
void question_dessiner(const Question *q);            // with the veil that darkens the rest

// The list of the home screen: it slides in, then out
enum { L_ENTRE, L_PANNEAU_VIENT, L_PRETE, L_PANNEAU_PART, L_SORT, L_PARTIE };
typedef struct {
    const char *titre;
    int n, choix, tenue, tenue_page, phase;
    float t, battement, gonfle, depuis, defile;  // gonfle: since the bar lit up, depuis: since the line changed; defile: position of the chosen line, which slides toward its place
    const char *(*nom)(int);
    int (*icone)(int);                   // before the line: piece of hab_icones, -1 = none
    const char *(*valeur)(int);          // between two arrows, for a setting; NULL = none
    int figee;                           // the choice goes on elsewhere: only the chosen line stays readable
    float fige;
} Liste;
void liste_debut(Liste *l, const char *titre, int n, int choix, const char *(*nom)(int));
void liste_image(Liste *l, const Manette *m);         // at each frame
int liste_avancer(Liste *l, const Manette *m);        // 1: the choice has changed
void liste_figer(Liste *l, int figee);               // the choice goes on elsewhere, or comes back
void liste_sortir(Liste *l, int panneau);           // panneau: the one on the right is there and fades out first
int liste_prete(const Liste *l);                      // it is in place, and so is its panel
int liste_partie(const Liste *l);
float liste_panneau(const Liste *l);                  // opacity of the panel that goes with it
void liste_dessiner(const Liste *l);

// The list in a frame, with its slider
typedef struct {
    float x, y, l, h;        // h: what its lines need, unless changed
    int visibles, n, choix, haut, tenue, tenue_page, porte, figee;  // haut: first visible line; porte: the line that carries SET, -1 = none
    const char *(*nom)(int);
    int (*neuf)(int);        // 1: this line carries NEW, unless it carries SET
} Cadre;
void cadre_debut(Cadre *l, float x, float y, float large, int visibles, int n, int choix, const char *(*nom)(int));
int cadre_avancer(Cadre *l, const Manette *m);        // 1: the choice has changed
void cadre_dessiner(const Cadre *l);
void cadre_opacite(float a);    // of the framed lists drawn from now on, and of their tabs
void cadre_onglet(float x, float y, float l, const char *titre, int gauche, int droite);  // its category, with an arrow on each side
