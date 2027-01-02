// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Settings and records, in the own folder of the game in the memory of the console.
#pragma once
#include <gctypes.h>
#include "manettes.h"
enum { TOUT = 128, PERSOS = 9 };
#define N_ELEMENTS(t) ((int)(sizeof(t) / sizeof *(t)))
typedef struct { u32 score; u16 combo; u8 rang, pour_cent; } Marque;                    // rang: 0 never cleared, 1 STANDARD to 4 PERFECT
enum { AVEC_AIDE = 32768 };                                                             // in jouees: the best rank was won with a help item
typedef struct {
    u32 magique, somme;
    s16 calage, voulue;                                                                   // timing in ms; controller: -1 = automatic
    u8 formes, son_musique, son_bruits, niveau, choix, objet, sans_film, libre;                  // son_musique, son_bruits: 0 to 10; formes: 2 = the buttons of the controller on the notes, else the signs of the game; sans_film: 1 = no video when the title waits
    u32 touches[M_DUALSHOCK][N_CHOIX];                                                    // the first four controllers; the DualShock 3 came later, see ds3
    Marque marques[TOUT][4];
    u32 parties, notes;
    struct { u8 meubles[7], objets[9], qui[2][2], musique, tenue, secondes[2][4], reserve[21], generique[5]; } chambre;            // DIVA Room; objects: 0 = none; qui: character + 1, module; secondes: the second buttons of the notes, see manettes.h; reserve: 0 to 9 the room, 10 to 18 the module each character wore last (+ 1, 0 = the usual one); generique: the best score of the staff credits of extend, its lowest byte first; same size as before
    struct { u32 somme; u8 perso, module, partout, moins_large, moins_haut, perso2, module2, sur_dix, tenues[TOUT][2][2]; } accueil;           // Home, added later with a sum of its own (older versions read the rest); perso: + 1, 0 = the usual Miku; perso2: the one with the silver medal, 0 = the usual Rin; partout, tenues: no longer used; moins_large, moins_haut: per cent taken off the picture; sur_dix: 1 = the volumes go up to 10 (they went up to 9)
    struct { u32 somme, points; u8 verrou, ouverte, tout, reserve; u32 modules[PERSOS * 4], styles[2], vus[16]; u8 objets[256], aides[8]; u16 jouees[10]; } boutique;   // the shop, with its own sum too; verrou: 0 = everything open; tout: 1 = the code of the title screen was given, see boutique_tout; vus: things already looked at; objets, aides: how many; jouees: plays with each character
    struct {                                              // added last, with its own sum again
        u32 somme, secondes; u8 bruit, salle, reveil, heure, minute, reserve[3];         // secondes: time played; bruit: button sound of the songs, 1 to 9, 10 = none, 0 = never chosen; salle: the room as it is now, character + 1; reveil: 1 = rings at heure:minute
        u16 cadeaux[PERSOS + 1], reussites[TOUT][4], jouees[TOUT][4]; u32 scenes[8];     // presents to each; clears and plays of each level; activities of the room already seen (bits 0 to 159), then the scenes with a guest that the Play Record has already shown (160 to 253); libre, below: 0 to 8 the mood of each character, 0 = GOOD, 1 = HAPPY, 2 = BAD; 9 to 17 how many modules each one had when their page was last opened; 18 to 26 the signed number behind each mood; 28 to 31 the points earned
        struct { u8 pleine, meubles[7], objets[9], hote[2], reserve; } salles[PERSOS]; u8 libre[32];
    } suite;
    struct { u32 somme, vues[8], choisies[3], eues[3]; u8 reserve[36]; } biblio;                                // the Visual Library, later still: pictures already opened, loading screens the player has chosen, the ones already met; reserve: things of the shop already looked at, see boutique.c
    struct { u32 somme, touches[N_CHOIX]; u8 secondes[4], allumee, reserve[31]; } ds3;                          // the DualShock 3, with its own sum too: the buttons of its notes, 0 = never chosen; allumee: 1 = it is looked for; reserve: the number of this game, and what the player thinks of the saves that were put aside, see sauvegarde.c
} Sauvegarde;
extern Sauvegarde s_;
extern int sauvegarde_la;                                                                // 1 = a game has been read, or written since
extern int sauvegarde_abimee;                                                             // the title says it once. 1: it was damaged, and there is nothing else; 2: its copy was read instead; 3: a part of it begins again; 4: there was only the one put aside; 5: nothing answered; 6: as 1, but an older one was whole; 7: the same, but it did not answer
extern int sauvegarde_muette;                                                             // 1 = nothing answered at the start: there may be a save
extern u32 sauvegarde_autre, sauvegarde_autre_temps;                                      // 0, or how many songs were played with the save that was put aside, and how many seconds: it is whole after all, and the player has to choose
extern int sauvegarde_erreur;                                                             // 0 = fine, else the answer of the console
void sauvegarde_lire(void);
int  sauvegarde_reprendre(void);                                                          // that other one is used from now on, and this one is put aside. 1 = done
void sauvegarde_refuser(void);                                                            // it stays where it is; after the second time it is not spoken of any more
void sauvegarde_neuve(void);                                                              // NEW GAME: only the settings stay (controllers, picture, timing, volumes, video)
u32  sauvegarde_secondes(void);                                                           // time played, this one included
void sauvegarde_ecrire(void);                                                             // only if something has changed; goes on by itself, behind the page
void sauvegarde_attendre(void);                                                           // until it is done: before sauvegarde_erreur is looked at, before the console is left
