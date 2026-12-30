// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// A creation of the level editor: its notes and its show, played by the same engine as the songs of the game.
#pragma once
#include "jeu.h"
#include "sauvegarde.h"
enum { TIC = 12, MAX_E = 3200, MESURES = 600, CAPACITE = 6000, PLACEMENT = 30000, N_FICHIERS = 40, DU_DISQUE = 8 + 64 };   // TIC: per beat; the limits are those of the PSP. DU_DISQUE: creations that came with the disc, ours then the levels of the first game (dlc.h)
// Tracks. Those of a character are twice there: PISTE(c, E_...)
enum { E_TEMPO, E_CHANCE, E_NOTE, E_CAMERA, E_DECOR, E_EFFET, E_PAROLES, E_PLACE, E_DANSE, E_OBJET, E_VISAGE, E_BOUCHE, E_REGARD, E_CLIGNE, E_VISIBLE, E_OMBRE, E_MARQUE = E_PLACE + 18, E_JOUES, N_PISTES = E_JOUES + 2 };   // E_JOUES: came later, the creations of before keep their numbers
#define PISTE(c, p) ((p) == E_JOUES ? E_JOUES + (c) : (p) + 9 * (c))
#define DE_PERSO(p) (((p) >= E_PLACE && (p) < E_MARQUE) || (p) >= E_JOUES)              // the track of a character...
#define GENRE(p) ((p) >= E_JOUES ? E_JOUES : (p) >= E_PLACE + 9 && (p) < E_MARQUE ? (p) - 9 : (p))   // ... whichever it is
/* What v holds. TEMPO: bpm x 10, beats of a bar (at the start of a bar). NOTE: type 0-11, x, y (0 = placed by the game), angle x 10.
   CAMERA: aimed point x y z (x 100), turn and height (degrees x 10), distance (x 100), the same six at the end, then where and how much it speeds up (per cent; where from 1000: the acceleration of extend, 1000 + its point, 0 to 59, and -100 to 100).
   DECOR: number, -1 black, -2 white. EFFET: number (-1 none), speed. PAROLES: colour, then 26 letters. PLACE: x y z (x 100), angle (x 10), the same four at the end.
   With Element.libre = 1 a camera is one of the first game: it moves as there, and the last two numbers are its tilt at both ends (degrees x 10).
   DANSE: number, speed, where it starts (hundredths of a second), blend (tics), then 1 + the shape of the left hand and of the right one, 0 = the usual one. OBJET: number (-1 none), hand. VISAGE, BOUCHE, REGARD: number (REGARD: 9 = the camera; force, then 1 + the number that it comes from while it lasts, 0 = none). CLIGNE: 0 by itself, 1 never, 2 closed. VISIBLE, OMBRE, JOUES: 0 or 1. DANSE -1: standing still.
   MARQUE: a sign for the player alone, 1 red, 2 blue, 3 yellow, 4 orange, 5 pink, 6 green. */
typedef struct { u16 t, duree; u8 piste, libre; s16 v[14]; } Element;
enum { G_DANSE, G_OBJET, G_DECOR, G_EFFET, N_RES };
enum { DEUX_MAINS = 68, ILLUS = 127, FOND_BLANC = ILLUS + 32, FOND_NOIR };   // among the items: the leeks of both hands, which are those of the right one and of the left one; among the stages: the pictures of the loading screens, then the white and the black
typedef struct {
    char magie[4]; u32 somme, ordre;
    char titre[32], auteur[24], module[2][8];
    u8 musique, etoiles, bruit /* of the notes: 0 = none */, n[N_RES], libre;               // musique: its number in airs; libre: 1 = the first bar holds what the show begins with, 2 = everyone has the same size, 4 = made since "bruit" can be none, 8 = a level of the first game: its notes fly for the length of the first bar, it ends .125 s later, and a camera that is too near hides the character
    s16 decalage; u16 fin; u32 notees; Marque record;             // decalage: where the first bar is in the music, in ms; fin: tic of the end
    u8 liste[N_RES][32];                                       // the things chosen for this creation
    u32 combien; Element e[MAX_E];
} Creation;
enum { DU_NIVEAU = 8 };
#define LIEN(c) (*(u32 *)((c)->liste[G_EFFET] + 28))               // the end of a list is never used: the digest of the level of the first game whose music this is (dlc.h), 0 = another music
typedef struct { char nom[32]; u16 bpm; s16 decalage; u32 duree; char fichier[16]; } Air;    // bpm x 10; duree in ms
typedef struct { u32 n[N_RES], airs; } Catalogue;                                            // airs: how many of the editor
enum { DU_JEU = 100 };                                             // airs[DU_JEU + number]: the songs of the game; bpm 0 = not there
extern Creation *cr; extern Catalogue *catalogue; extern Air *airs; extern int airs_dlc /* the musics of the levels of the first game begin there, up to catalogue->airs */; extern const int maxis[N_RES];
int  creation_preparer(void);                                     // once, before the first use
const char *catalogue_nom(int genre, int i);
extern int n_ordre[N_RES]; extern const u8 *ordre_[N_RES];         // the list of the game: their numbers, in its order
extern int n_sons; extern const u8 *ordre_sons; const char *nom_son(int i);   // of the buttons: the lines of the game, the file of each one, their names
void creation_vider(int air);
void creation_lier(void);                                         // after a change of its music: see LIEN
void creation_regler(void);                                       // after a change of the tempo
f32  creation_date(f32 tic); f32 creation_tic(f32 s);
int  creation_debut(int tic);                                     // where the bar of this moment begins, for the end: never the first bar
int  mesure_de(int tic); int mesure_debut(int m); int mesure_temps(int m); f32 mesure_bpm(int m);
int  element_dernier(int piste, int tic);                         // the last one that has begun, -1
int  element_ici(int piste, int tic);
Element *element_poser(const Element *e);                         // takes the place of the one of the same track and time; NULL: full
void element_oter(int i);
int  effacer(int piste, int de, int a);                           // piste -1: every track but the tempo
int  creation_cout(void); int element_cout(int piste);             // what the beginning shows at once is free
void creation_photo(void); int creation_annuler(void); void creation_photos_vider(void);
void note_place(const Element *e, f32 *x, f32 *y, f32 *angle);
int  note_libre(int tic, int duree, int sauf);                    // the engine follows one note at a time
void *creation_niveaux(void);                                     // the same block as N.niv
u32  creation_somme_notes(void);
// files: 0 to 39 in the console, then those that came on the disc (they can be opened, not written over)
int  garde_lire(const char *nom, void *d, u32 n); int garde_ecrire(const char *nom, const void *d, u32 n); int garde_effacer(const char *nom);   // any file of the console, 12 letters at most; d: at the start of a line of 32 bytes. -> how many bytes were read, 0 = written; < 0: a problem
extern int creation_perdus;                                       // what the last creation that was read uses, and that this disc does not have
int  creation_lire(int n, Creation *c, int entete); int creation_ecrire(int n); int creation_effacer(int n);
// the show
int  ressource_cout(int genre, int id); int ressource_poids(int genre, int id); int module_cout(const char *code); int creation_chargement(void); int creation_poids(void); int clip_charger(void); void clip_liberer(void); int clip_pret(void); void res_nom(char *f, int genre, int id);   // clip_pret: the characters in memory are those of the creation
void fond_peint(int id, Image *im); void clip_change(void); void clip_dessiner(f32 s); void clip_paroles(f32 s); Perso *clip_perso(int c); int clip_qui(int c); u8 *clip_fin_danse(void);
void camera_base(s16 *v); int clip_vue_decor(f32 t, f32 *v); void camera_voir(const f32 *v);         // the six values of a camera
void clip_place(int c, f32 tic, f32 *q);                         // where a character is: x, y, z, angle
extern f32 clip_arret; extern int clip_debout; extern const char *clip_exemple; enum { TIENT = 5 };   // clip_arret: the show is stopped, its animations go on by themselves: for how long since the last image; < 0: they follow the music. clip_debout: 1 + the character that stands still, whatever its motion. clip_exemple: what is shown for lyrics that have no word yet, NULL = nothing. TIENT: the shape of a hand that holds an item
extern f32 clip_camera[6]; extern int clip_libre, clip_haut; extern void (*clip_sol)(void);   // clip_libre: the editor moves the camera itself; clip_haut: the lyrics are over the strip of a page; clip_sol: what it puts on the ground, under the characters
f32  clip_danse_duree(int id);                                    // of a motion that is loaded, in seconds
