// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#pragma once
// Every list of the menus goes and comes as on the PSP: the box on the right goes first, then the list; the new title comes with the new list and its sound, the box last. She never stops moving meanwhile, and nothing is heard from the buttons.
enum { MENU_PAGE, MENU_BLANC, MENU_QUESTION, MENU_CLAIR, MENU_OPTIONS };       // to another list; to a page behind a white; to a question; to a question over a page that keeps its light; from the options back to Home
void menu_part(int r, int genre, int bruit);                     // a line is chosen: the page goes on drawing itself...
int  menu_parti(void);                                           // ...until this gives r, once; -1 meanwhile and the rest of the time
void menu_arrive(int bruit);                                     // a page begins, or is there again. It comes out of white if the screen is white or shows a loading picture. bruit: with the sound of the lists
void menu_retour(void);                                          // its list comes back after a « no »
void menu_message(const char *l1);                       // the same window, with nothing to answer
int  menu_question(const char *l1, const char *l2, const char *claire);   // 1 = yes. claire: NULL, or the text under the title of a page that keeps its light
void menu_depart(int garder);                                    // she turns into light, then a loading picture; the music ends. garder: she stays as she is turned
int menu_lire(void);         // first of all, then the pictures, then menus_charger()
int menus_charger(void);
void logos_debut(int debut); // the companies of the game, one after another, by the clock, also while the disc is read. debut: at the start of the game, with the notice before them and black after them, not white
void logos_fin(void);        // until the last one is over
void page_sauvegarde(void);  // then how the game saves; ends all white
int page_titre(void);        // -1 = leave the game
int page_accueil(void);      // -1 = back to the title
int choisir_module(char *costume, const char *usuel);   // 1 = chosen; "" = the usual one
void edition(void);          // level editor (editeur.c)
int edition_niveau(int k, int regarder);   // a level of the first game (dlc.h), from the list of the songs: from a loading picture to another one. -1 = it cannot be read
Perso *hote_menus(void);     // the character of the menus
void liste_psp(const char *const *noms, int n, int c, f32 *vu, int gx, int gy, int px, int py);   // the list of extend: names and one icon
void fenetre(const char *titre, f32 large, f32 bas);
extern const char *page_sortie;   // the question that these three ask before they are left; NULL: none
void page_clips(void);       // PV Gallery, Music Box, Picture Library: called behind a white, they end behind a white
void page_musique(void);
void page_images(void);      // galerie.c
extern void (*page_dessous)(void);   // what a page keeps on the screen under a question; NULL: nothing
void menu_image(void);       // begins an image of a page
int  menu_bouger(int v, int n, u32 moins, u32 plus);   // the cursor of a list, with its sound
u32  menu_boutons(int defaut);   // what was pressed, where a button also has the role of the third one of the PSP, or of START (defaut)
u32  menu_start(void);       // the button that stands for START there
void menu_chargement(void);  // a loading picture, while the disc works; the music ends
void menu_chargement_doux(void);                                 // the same, and the music goes down over it (the library of extend)
void menu_perdu(const char *l);                                   // what a page could not read: Home says it
int  image_au_hasard(void);  // which one (galerie.c)
int  images_ouvertes(void);  // how much of the Visual Library is open, per cent (galerie.c)
void hote_attendre(void);    // the same, waiting in the middle of the page
int modules_combien(void); void module_joueur(char *c) /* the one of the player, who dances */; void module_code(int i, char *c);            // all the modules, by character: « 00_000 »
void hote_debut(void);       // begins each image of a page where the stick moves it: music, controllers, camera
void hote_remettre(void);    // it is back in its place, the camera too
void chambre(void);          // DIVA Room
void chambre_aller(int qui); // before it: the room of this character, as it was left
typedef struct { char nom[32], dit[2][32]; u8 vu, neuf; } Vecu;   // a scene of the room with a guest: its name, the moods it wants, already seen, not yet shown by the page of the records
int  chambre_scenes(Vecu **v);                       // how many, in the order of the game
void chambre_scenes_montrees(void);                  // no more NEW
