// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Files of the game in the memory of the console, or on the card or the disk that a loader puts in its place. Each one is there twice: NAME, and a copy with the same name that ends in .bak. They are
// written over themselves, one after the other, and never before the other one has been read again: whatever is cut, pulled out or damaged, one of the two is whole, and the game goes on with it.
#pragma once
#include <gccore.h>
enum { G_ICI, G_DOUBLE, G_HIER, G_COTE, N_SORTES = G_COTE, N_COTES = 9, G_FIN = G_COTE + N_SORTES * N_COTES };      // where it may be: in its place; its copy, .bak; as it was when the game was started, .old, for the save only. Then the same three once more in old/, old2/ ... old9/: put aside, because they were damaged, did not answer, or came from another game
enum { G_RIEN = -106, G_ABIMEE = -1000, G_COURTE = -1001, G_FAUSSE = -1002, G_MUETTE = -1003 };   // there is none; read, but damaged; not written to its end; not read as it was written; it did not answer
enum { G_FOIS = 5, G_LONGTEMPS = 8 };                              // how many tries: 0.6 s, 5 s
enum { G_ABIME = 1, G_SAUVE = 2, G_SAUVE_DOUBLE = 4, G_ABIME_DOUBLE = 8, G_RATE = 16, G_AUTRE = 32 };      // what has to be known before a new one is written: the file is damaged, it goes aside if it can; it did not answer, and it may be whole: it goes aside, or nothing is written; the same for its copy; its copy is damaged, and the file is not there or damaged too; it was being written, and that failed: nothing is kept of it; its copy is another game, and more was played with it: it goes aside, or it stays there and the file is written alone
typedef int (*Bonne)(const void *d, s32 n);                        // is this one whole? n: how many bytes were read
typedef u32 (*Valeur)(const void *d);                              // which one of several is the best: the greatest. NULL: the last one that was put aside
typedef struct { s32 n; u32 h; } Etat;                             // what a file holds: its size, and a sum
typedef struct { Etat su; int va; } Suivi;                         // what is known of a file from one time to the next. su: what it held when it was last read or written, and it was whole: if it holds something else, it has been damaged since; {0}: nobody knows. va: G_ABIME...
enum { ENSEIGNE = 0x72A0 };                                        // how many bytes banner.bin has: what the Wii Menu shows of the save, one icon
void garde_proteger(int la);                                       // banner.bin is there, were it empty, if something was saved (la: it is known). As soon as the save has been read, and when the game is left
void garde_enseigne(const void *d);                                // once the disc is read, and nothing is being written: what banner.bin has to hold, NULL: something plain
int garde_ouvrir(void);                                            // before all the others: 0, or the answer of the console
int garde_refusee(s32 r);                                          // this answer says that the file belongs to somebody else: nothing is written over it
int garde_muette(s32 r);                                           // this one, that it did not answer
int garde_pleine(s32 r);                                           // this one, that there is no room left
// nom: 12 letters at most, and a dot. d: at the start of a line of 32 bytes, and whole lines. -> how many bytes were read, 0 = done; < 0: a problem
s32 garde_copie(int ou, const char *nom, void *d, u32 n, Bonne bonne, int fois);   // this one, and no other
s32 garde_lire(const char *nom, void *d, u32 n, Bonne bonne, Valeur valeur, Suivi *s);   // the file, or its copy, whichever is whole; the other one is then made again. If both are damaged: the best one that was put aside
s32 garde_de_cote(const char *nom, void *d, u32 n, Bonne bonne, Valeur valeur);    // the best one that was put aside, and is whole
int garde_ecrire(const char *nom, const void *d, u32 n, Suivi *s);                 // the file, then its copy. 1 = only one of the two is written
void garde_vue(Suivi *s, const void *d, s32 n);                                    // this was just read in the file, and it is whole
int garde_doubler(const char *nom, int de, int ou, Suivi *s);                      // ou, its copy or G_HIER, holds what de holds, the file or its copy, if that one still holds what garde_vue was given
int garde_ecarter(const char *nom, int ou);                                        // one of the three is put aside, where there is nothing yet. -> where; G_RIEN: it is not there, and nothing happens
int garde_mettre(const char *nom, const void *d, u32 n, int sauf);                 // this is put aside, in a new file. -> where. sauf: if all the places are taken, not in the place of this one
int garde_libre(const char *nom);                                                  // 1 = there is neither the file nor its copy, for sure
int garde_rendre(const char *nom, int ou);                                         // its copy, or G_HIER, gives its room: only if the file and its copy hold the same. 1 = done
int garde_ceder(const char *nom);                                                  // no room left to save this file: the copy of another one gives its own, see creation.c. 1 = done
int garde_effacer(const char *nom);                                                // with its copy: else it would come back
