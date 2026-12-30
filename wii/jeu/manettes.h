// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Controllers: Wii Remote alone (sideways), with a Nunchuk, Classic Controller, GameCube controller, DualShock 3 by its cable.
#pragma once
#include <gctypes.h>
enum { M_WIIMOTE, M_NUNCHUK, M_CLASSIQUE, M_GAMECUBE, M_DUALSHOCK, N_MANETTES };
#define EN_CLASSIQUE(m) ((m) == M_CLASSIQUE || (m) == M_DUALSHOCK)   // the DualShock 3 is read as a Classic Controller whose buttons have other names: same places, same bits
// what the menus ask for
enum { A_HAUT = 1, A_DROITE = 2, A_BAS = 4, A_GAUCHE = 8, A_OK = 16, A_RETOUR = 32, A_AUTRE = 64, A_AVANT = 128, A_APRES = 256, A_PAUSE = 512, A_QUITTER = 1024, A_EDITER = 2048, A_ESSAI = 4096, A_REMETTRE = 8192, A_STICK = 16384, A_ECOUTER = 32768 };   // A_EDITER and A_ESSAI: only in the level editor; A_REMETTRE: SELECT of the PSP, only where the character can be moved; A_STICK: its sign, for the help bar; A_ECOUTER: the third button of the PSP in the list of the songs
enum { C_NOTE, C_FLECHE = 4, C_AUTRE_FLECHE, N_CHOIX };   // what the player can change: 4 notes (Classic, GameCube, DualShock 3), 2 buttons for the arrows (Wii Remote)
typedef struct {
    int active, branchees;            // the one in use; those which answer (one bit each)
    u32 b, h, r;                      // buttons of the active one: pressed, held, released (its own numbering)
    u32 menu;                         // A_...: pressed, with repeats for the directions
    u32 dir_b, dir_h, dir_r;          // directions, bits 0-3 = up, right, down, left
    u32 face_b, face_h, face_r;       // buttons of the four notes, same bits (Classic, GameCube)
    int fleche_b;                     // button of the arrows (Wii Remote)
    f32 px, py;                       // what moves the character of the menus, -1 to 1: right and up. Right stick, C Stick, stick of the Nunchuk, or the Wii Remote alone tilted while A and B are held
    int perdue;                       // the one in use has just gone, or its extension has changed
    int maison;                       // HOME has just been pressed, or Z and START together on a GameCube controller: which kind of controller it is, + 1. montrer() opens the menu
} Manette;
extern Manette manette;
extern int manettes_perso;            // 1 during the reading of a page where the character can be moved; 2: only its button SELECT is wanted
extern u32 touches_choisies[N_MANETTES][N_CHOIX]; extern u8 touches_secondes[3][4];   // Classic, GameCube, DualShock 3: another button for a note, as the number of its bit + 1; 0 = none
int touche_seconde(int m, int k);                                 // its icon, -1 = none
int manette_seconde(int m, int k, u32 b);                         // 0 refused, 1 done, 2 taken away (it was that one), 3 already the first button of a note
void manettes_debut(void);
void manettes_lire(int voulue);       // -1 = the last one touched
int  manettes_guetter(int tout);       // where nothing else reads them: has HOME just been pressed? tout: at once; otherwise not more than every 8 ms, behind a loading picture
extern int manettes_lues;              // they have been read for the image that is being drawn
typedef struct { int la, a; f32 x, y, angle; } Visee;   // la: this Wii Remote points at the screen, at x, y (points of the picture, up to VISEE_BORD beyond its edges); angle: how the wrist is turned, clockwise; a: its button A has just been pressed
enum { VISEE_BORD = 24 };
void manettes_viser(int oui);          // the Wii Remotes look for the sensor bar from now on, or no longer do: only for the HOME menu, their camera uses the batteries
Visee manette_visee(int i);
void manette_rendre(void);             // the next reading gives HOME to the page, once: what it does there was chosen in the HOME menu
void manettes_defaut(int m);
int  manette_choix(int m, int c);                  // can this one be changed there?
int  manette_changer(int m, int c, u32 b);         // 1 = done, 2 = done, swapped with another one, 0 = refused
int  manette_code(int prendre);        // 1 if the last seven presses were down, down, right, up, up, left, then the button marked A; prendre: they are forgotten
int  touche_de(int m, u32 action);                 // icon T_... of an action of the menus
int  manette_tenue(u32 action);                    // is its button held on the active one?
int  touche_note(int m, int k);                    // icon of a note: 0-3 = up, right, down, left
int  touche_fleche(int m, int k, int i);           // icon of the button to press with the direction; -1 if there is no second one
extern const char *const noms_manettes[N_MANETTES];
