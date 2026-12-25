// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Game files: on the disc, in a folder of a USB stick, or in the PC's folder during tests (host:).
// A pack (.pak) is read in one go; its files are then used in place, without copying.
#pragma once
#include <tamtypes.h>

int fichiers_init(const char *programme);             // where the program was started from; 0: files not found
enum { CHEMIN_MAX = 256 };
void fichier_chemin(char *dest, const char *nom);     // name -> full path
extern void (*fichiers_pendant)(void);                // called during long reads, NULL = nothing
enum { PAQUET_COMMUN, PAQUET_COSTUME, PAQUET_CHANSON, PAQUET_ACTE, N_PAQUETS };
int paquet_charger(int place, const char *nom);       // replaces the one that was there
void paquet_liberer(int place);
void paquet_poser(int place, void *f);                // a pack already read, NULL if it is bad
void *fichier_charger(const char *nom, u32 *taille);  // looks in the packs, then on the disc; aligned on 64 bytes
void *fichier_present(const char *nom, u32 *taille);  // only in the packs, NULL without a message if it is missing
void fichier_liberer(void *f);                        // does nothing for a file from a pack

// Reading a file while the game goes on, one at a time
void fichier_demander(const char *nom);
int fichier_attendu(void);                            // 1: the read is not finished
void *fichier_recu(void);                             // the requested file, or NULL; to be taken once

int fil_lancer(void (*f)(void *), int priorite);      // returns the thread number
