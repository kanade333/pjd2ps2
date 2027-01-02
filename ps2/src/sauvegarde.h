// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Scores and settings on the memory card. Accesses are done in a separate thread, the game goes on meanwhile.
#pragma once
#include <tamtypes.h>

enum { CARTE_ABSENTE, CARTE_VIERGE, CARTE_PRETE, CARTE_PLEINE, CARTE_ERREUR, CARTE_SANS_DLC };  // the last one: all is saved but the scores of the added levels

extern int sauvegarde_sans, sauvegarde_essai_bloque;  // test versions: R2 held at the start, no card at all; tests: so many times, its modules never answer
int sauvegarde_init(void);          // prepares the card and reads the save (waits for the end); returns the state of the card
void sauvegarde_ecrire(void);       // requests a write, without waiting
void sauvegarde_regarder(void);     // a card may have been inserted or changed: read it, without waiting
void sauvegarde_formater(void);     // formats the blank card, then writes
void sauvegarde_image(void);        // at each frame
int sauvegarde_occupee(void);       // 1: do not remove the card
int sauvegarde_en_cours(void);      // 1: it is being used
int sauvegarde_silence(void);       // since when the card has been asked for something, in 1/60 s
// Around a new start of the I/O processor. What was in progress is done again from the beginning
void sauvegarde_arreter(int muette);   // muette: because the card did not answer; the second time in a row, the game does without it
void sauvegarde_relancer(void);
int sauvegarde_carte(void);         // state at the last access
int sauvegarde_perdue(void);        // 1: the card never answered, or no longer does: the game goes on without it
int sauvegarde_presente(void);      // 1: a save has been read or written

// The player's levels: one per song. Without a card, the last one written stays in memory until power-off.
int sauvegarde_niveau_existe(int chanson);
int sauvegarde_niveau_lire(int chanson);     // into niveau_joueur; waits for the end; 0: there is none; -1: it cannot be read from the card
int sauvegarde_niveau_illisible(void);       // song of the last failed read, or 0
void sauvegarde_niveau_ecrire(void);         // niveau_joueur, without waiting
void sauvegarde_niveau_effacer(int chanson);

extern int sauvegarde_chanson, sauvegarde_niveau;  // last song chosen
