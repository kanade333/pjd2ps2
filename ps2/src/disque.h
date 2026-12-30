// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Storage. Every read goes through one thread, the only one to talk to the disc, the stick or the network behind them: when they no longer
// answer, nothing else is stuck, and the game can say so, then start the I/O processor again and take up the read where it was (panne.c).
#pragma once
#include <tamtypes.h>

// The first argument is the name that fichier_chemin knows, not the path. All of these wait for as long as the storage takes
int disque_ouvrir(const char *nom);              // number of the open file; -1: the storage answers, and it does not have it
u32 disque_taille(int f);
void disque_placer(int f, u32 ou);               // where the next read starts
// Bytes read, fewer only at the end of the file. juste(d, n, a): 0 if this is not what the file contains, NULL: not checked
int disque_lire(int f, void *d, int n, int (*juste)(const void *d, int n, u32 a), u32 a);
void disque_fermer(int f);

#define DISQUE_PATIENCE (4 * 60)                 // vertical blanks before a silence is a failure
extern volatile u32 disque_heure;                // vertical blanks since the start
int disque_silence(void);                        // how many since the operation in progress was asked for; 0: there is none
const char *disque_attendu(void);                // the file it is about, "" if none
void disque_temoin(const char *nom, const void *contenu, u32 taille);  // a small file, known by heart: tells a wrong file from a lying storage
void disque_principal(void);                     // the calling thread is the one that draws: when it waits for too long, it goes through panne_passer.
int disque_est_principal(void);                  // Before that, during the startup, a read that fails is not tried again

// For a new start of the I/O processor, in this order: the thread is stopped wherever it is, then another one does its read again
void disque_arreter(void);
void disque_reprendre(void);

extern float disque_coupe, disque_retour;        // tests: seconds before the storage is lost, 0: never; and before it comes back, 0: never
extern int disque_coupe_genre;                   // how, see disque.c
extern int disque_coupe_hasard;                  // again and again, drawn from this number
int disque_carte_perdue(void);   // the memory card, in the same tests
