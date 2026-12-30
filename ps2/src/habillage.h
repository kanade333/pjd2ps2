// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// What surrounds the menus: banner at the top, name of the page, button hints at the bottom. And the texts and places read from the game
// (accueil.dat, outils/accueil.py).
#pragma once
#include "formats.h"
#include "planche.h"

extern Planche hab_icones, hab_libre, hab_absente;           // menu_basic03; menu_common: panels, medals, buttons; NO IMAGE, wide then square
enum { LIBRE_PANNEAU, LIBRE_GRAND, LIBRE_GRAND_LUEUR, LIBRE_VIGNETTE = 4, LIBRE_TENUE, LIBRE_GREAT, LIBRE_PERFECT, LIBRE_ETOILE, LIBRE_AIDE, LIBRE_HORLOGE,
       LIBRE_CHOISI, LIBRE_CHOISI_LUEUR, LIBRE_AUTRE };
enum { ICONE_PORTE = 1, ICONE_NOUVEAU = 4, ICONE_COULEUR = 16, ICONE_PART = 22 };  // pieces of hab_icones: SET, NEW, colors, ACHIEVEMENT

int hab_charger(void);
void hab_bandeau(const Planche *p);                          // the four pieces of a menu_title
void hab_lame(const char *titre, float x, float a);          // the name of the page, which can slide, or NULL; a: opacity of the text
float hab_milieu(const char *s);                             // where a line of the panel on the right starts
void hab_vignette(const Planche *p, int n, Lieu l, u32 c, float s);  // its picture, which grows; s: seconds since it changed
void hab_part(int pour_cent, float a);                       // ACHIEVEMENT
void hab_bouton(const char *nom, float s, float a);          // the large button of a panel; s: seconds, for its glow
int hab_ouverts(int genre, int premier, int n);              // out of 100: those the player has won
int hab_pour_cent(int v, int n);
void hab_lame_entre(const char *titre, float s);             // slides in; s: seconds since the page opened
void hab_defilant(const char *texte);                        // help of the editor, on the right of the name of the page, to draw before it; NULL: none, the next one starts afresh

void hab_image(void);                                        // at each frame, drawn or not
float hab_temps(void);                                       // seconds, for the background and the hints
// Button hints. The bar slides toward its new place when they change
enum {
    AIDE_OK = 0, AIDE_RETOUR = 2, AIDE_AMENAGER = 5, AIDE_APERCU, AIDE_INFOS = 8, AIDE_DEZOOM = 12, AIDE_EFFACER = 14, AIDE_ECOUTER = 7, AIDE_ZOOM = 17,
    AIDE_CLIP = 19, AIDE_MUSIQUE = 20, AIDE_BOUGER = 24, AIDE_MONTER = 27, AIDE_REGLER = 30, AIDE_PAGE = 33, AIDE_BANDE = 41
};
void hab_aides(int n, const u8 *actions);                    // n = 0: the bar leaves
void hab_aides_absentes(void);                               // it will come from the edge
void hab_aides_page(void);                                 // another page: the hints of the previous one vanish at once
void hab_aides_posees(void);                                 // it will be in place at once
float hab_aides_opacite(void);                               // of the line at the bottom: 0 when the bar is away

// Texts, in the order of TEXTES in accueil.py
enum {
    T_ACCUEIL = 0, T_AIDE = 8, T_MENU = 40, T_QUESTION = 41, T_OPTIONS = 47, T_OPTIONS_AIDE = 49, T_BPM = 53, T_NIVEAUX = 54, T_SCORE = 57, T_ENJOY = 58,
    T_JOUER = 59, T_CONDITION = 61, T_DECIDE = 64, T_FERME = 65, T_AMENAGER = 66, T_LOT = 67, T_PLACES = 71, T_MUSIQUE = 77, T_RIEN = 79, T_PAUSE = 80,
    T_GAINS = 84, T_RESULTATS = 89, T_PAGE = 91, T_GENERIQUE = 92, T_RETOUR = 93, T_MODES = 94, T_MODES_AIDE = 99, T_EDITEUR = 105, T_QUITTER = 111,
    T_CHOISIR = 113, T_GALERIE = 115, T_AUTEURS = 313, T_GREAT = 511, T_ATTENTION = 512, T_CROCHETS = 513, T_LARGEURS = 514
};
extern const AccueilFichier *hab_donnees;
const char *hab_texte(int n);
#define FERME hab_texte(T_FERME)                             // in place of the name of what has not been won yet
