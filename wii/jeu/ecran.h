// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// 2D drawing (480 x 272, as on the PSP), files, text, help bar.
#pragma once
#include <gccore.h>
#include "habillage.h"
typedef struct { GXTexObj o; f32 l, h; } Image;
typedef struct { u32 action; const char *texte; } Aide;
extern Image poireau, medailles, fiche_img, fond, sprites, chiffres, notes_img, cadres, rangs, logo, police, touches_img, manettes_img, bilan, resultat, icones, modules_img, petits, vitrine, home_img, sombres, noms_img, signes_img, fiche2_img, fiche3_img;
extern int cadence;                                              // images per second: 60, or 50 on a console set so
#define IM(n) ((n) * cadence / 60)                                // so many images of the real game, which shows 60
extern int pas60;                                                // how many images of the real game the last one of ours was: 1, and 2 now and then at 50 per second. What is counted in images goes on by so much
#define PASSE(k, n) ((k) >= (n) && (k) - pas60 < (n))              // the count k has just reached n
extern GXRModeObj *mode; extern void *ecran[2]; extern int tampon;
extern u32 retards, travail_max; extern u64 depart, derniere; extern int fondu;   // fondu: the next images come out of black
enum { BLANC = 26 };                                             // how many images a page takes to turn white, and to come out of it
extern int fondu_blanc; extern f32 blanc;                        // fondu_blanc: the next images come out of white, for so many; blanc: how white all of them are
void sortir_du_blanc(int plein, int n);                          // still white for so many images, then n to come out of it
extern f32 vu_liste, vu_boite; extern int vu_sous, ombre_texte;               // while a page comes or goes: how visible its list is, the box on its right, and whether the text under its title is there
void opacite(f32 a);                                             // of everything that is drawn next; 1 = as usual
void video(void);
void ecran_profondeur(f32 l);                                    // the part of the depth in use, from the nearest: 1 everything
void ecran_taille(void);                                         // the part of the screen in use, from the settings
void ecran_couper(f32 y, f32 h);                                 // nothing is drawn above y nor under y + h; 0, 272: everything
void a_plat(void);
void montrer(void);
void montrer_seule(void);                                        // for the HOME menu: the picture that has just been drawn, and nothing more
void photo_prendre(void), photo_poser(void), photo_rendre(void);   // for the HOME menu: keeps the picture of the page, draws it, forgets it
const char *aide_de(u32 action);                                 // what the help bar of this image says of an action, NULL = nothing
void boutons_console(void);                                      // Power and Reset work from now on: the game saves, then leaves
void boutons_voir(void);                                         // looks at them: montrer() and every wait for the disc do it; for a loop without them
void quitter_console(int ou);                                    // saves and leaves: SYS_RETURNTOMENU or SYS_POWEROFF
void attente(Image *im);                                         // a loading screen: the picture (NULL: black) and its dots, which move until the next montrer()
void attente_tour(void);                                         // called often during the work
void attente_points(void);                                       // the same without the music, for the music itself: only the buttons of the console, and the dots
void attente_tenir(f32 s);                                       // it stays at least so long, from its beginning
extern void (*pendant)(void);                                    // without a loading screen: draws an image while the disc is read, so that nothing stops moving
void attente_fondre(int n, int plein);                           // this one takes n images to go to white instead of BLANC, and stays white for so many
void attente_venir(int n);                                       // the next one comes out of the white in n images
int  attente_la(void);                                           // a loading screen is on
void *charger(const char *nom, u32 *t);
int  image(Image *i, const char *nom);
void image_prevoir(const char *nom); int image_avancer(void); int image_prevue(Image *i);   // the next loading picture: asked for before its time, a piece of it at each image, then put in the place of i (0 = it is there)
int  image_relire(Image *i, const char *nom);                    // same place as before (same size)
void image_rendre(Image *i);                                      // gives its memory back: a picture that a single page uses
int  images_charger(void);
void poser(Image *i, f32 sx, f32 sy, f32 sl, f32 sh, f32 x, f32 y, f32 l, f32 h, u32 c);   // part of an image, centred on x, y
void poser_forme(Image *i, f32 sx, f32 sy, f32 sl, f32 sh, f32 x, f32 y, f32 l, f32 h, u32 c);   // only its shape, in one colour: a dark word has no pale edge
void poser_tourne(Image *i, f32 sx, f32 sy, f32 sl, f32 sh, f32 x, f32 y, f32 l, f32 h, f32 angle, u32 c);   // the same, turned clockwise
void ruban(const f32 (*p)[2], int n, f32 large, f32 cote, u32 c0, u32 c1);   // along the n points; cote: beside them, more in the middle; from colour c0 to c1
typedef struct { f32 x, y, u, v; u32 c; } Point;
void bandeau(Image *i, const Point *p, int n);                      // a strip of n points with a picture on it; u, v in pixels of the picture
void rectangle(f32 x, f32 y, f32 l, f32 h, u32 c);
void arc(f32 x, f32 y, f32 r, f32 part, f32 large, u32 c);
void nombre(int v, int cases, f32 x, f32 y, int petit);
void chiffres_jeu(int genre, int v, f32 x, f32 y, u32 c);               // left edge on x, top on y. genre: 0 combo, 1 bonus of the Chance Time, 2 « +N » above a note
void tranches(int sx, int sy, int sl, int sh, int bx, int by, f32 x, f32 y, f32 l, f32 h, u32 c);
void cadre(int sx, int sy, const u8 *a, const u8 *b, f32 x, f32 y, f32 l, f32 h, u32 c);   // the same with uneven slices: a across, b down
void sans_ombre(Image *i, int sx, int sy, int l, int h, f32 x, f32 y, f32 L, f32 H, u32 c);
f32  ecrire(int gras, f32 x, f32 y, f32 h, int cale, u32 c, const char *f, ...) __attribute__((format(printf, 7, 8)));   // gras: 0 letters of the menus, 1 titles of the pages, 2 screen before a song, 3 its small line, 4 records of a song; cale: 0 left, 1 centre, 2 right; h: size (0 only); returns the width
void touche(int t, f32 x, f32 y, f32 c);                         // icon of a button, c wide
void touche_teinte(int t, f32 x, f32 y, f32 c, u32 teinte);
void page(const char *titre);                                    // background and title bar
void page_avec(const char *titre, int plus);                       // plus: see fond_vivant; titre NULL: the same page as before
void page_dessus(void);                                          // the band at the top with the title and the points, alone
extern int page_hote, page_points, page_nue_;                    // the character was on it; so were the points; page_nue_: page_avec() draws the background alone, page_dessus() comes later
void bande_titre(f32 l, f32 y);                                  // y: 25 in Rhythm Game and on the pages of the characters, 24 on the others
void sous_titre(const char *t);
void sous_titre_jeu(const char *t);                              // the one of Rhythm Game and of the characters, a little further
void texte_lignes(f32 x, f32 y, f32 h, f32 pas, u32 c, const char *t);   // a text of several lines
void texte_aide(const char *t);                          // the box on the right of the menus and its text
f32  touche_jeu(int genre, int t, f32 x, f32 y, u32 c);                // a button as in the game, its left and its top. genre: 0 white (help bar), 1 blue (windows), 2 metal, 3 the pieces P_ of the screen before a song; T_POINTS: the two dots after it, for 0 and 1
void aide(const Aide *a, int n);                                 // bottom bar, with the buttons of the controller in use
void aide_part(const Aide *a, int n, f32 s);                     // the bar goes down and its text fades, s seconds after the press
void aide_nue(const Aide *a, int n);                             // without the picture of the bar
f32  aide_debut(const Aide *a, int n);                         // where its first sign begins
void aide_fond(void);                                            // the picture alone
extern Image *barre_autre; extern int barre_y;                   // the level editor has another picture for it: its sheet and its line there; NULL = the usual one
void aide_encore(void);                                          // the same help as on the last image
void aide_neuve(void); void aide_meme(void); void aide_vite(const Aide *a, int n);                                           // the next help comes like the one of a new page, even if it says the same
typedef struct { u64 d; int ferme, clair; f32 l; int serre; } Fenetre;   // the window of the questions and of the messages; d: when it began to open, or to close; clair: the page keeps its light; l: its width, 0 = from its text; serre: no empty line between three lines of text and yes and no
void fenetre_fermer(Fenetre *f);
int  fenetre_prete(const Fenetre *f);                            // open: it can be answered
f32  fenetre_cadre(const Fenetre *f, f32 large, int rangs, f32 *y);
void oui_non(int rangs, f32 a, const char *oui, const char *non);
#define FERME "\x7f\x7f\x7f\x7f\x7f"                                      // the name of what is still closed, everywhere
void panneau(f32 x, f32 y, f32 l, f32 h);
f32  panneau_temps(f32 l, f32 h);                                       // how long a window of this size takes to open
f32  panneau_ouvre(f32 x, f32 y, f32 l, f32 h, f32 s);              // the same, s seconds after it began to open like a window: a line, then the frame unfolds. How much of it is there
void coin(Image *i, int sx, int sy, int l, int h, f32 x, f32 y, u32 c);   // part of an image at its own size, left corner on x, y
void petit_nombre(int v, int cases, f32 x, f32 y, int grand, u32 c);   // right edge on x
void points_titre(u32 points);                                    // in the title bar
void curseur(f32 x, f32 y, f32 l); void curseur_haut(f32 x, f32 y, f32 l, f32 h);
