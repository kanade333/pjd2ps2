// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Game files: on the disc, in a folder of a USB stick or of an SD card (MX4SIO adapter), or in the PC's folder during tests (host:).
// A pack (.pak) is read in one go; its files are then used in place, without copying.
#pragma once
#include <tamtypes.h>

void iop_neuf(void);                                  // principal.c
int iop_suite(void);                                  // after it, before the game has begun: what was already loaded; 0: the files did not come back
int fichiers_init(const char *programme);             // where the program was started from; 0: files not found
int fichiers_sd(void);                                // 1: on an SD card, whose adapter takes the second memory card slot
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

// The sums of the files, made with the disc (sommes.dat): Open PS2 Loader says that a read went well even when nothing came
#define UNITE (64 * 1024)                             // one for each piece of this size
void sommes_charger(void);
const u32 *fichier_sommes(const char *nom, u32 taille);        // that of its first piece; NULL: unknown, or of another version of this file
int fichier_juste(const void *d, int n, u32 sommes);           // for disque_lire; sommes: address of that of the first piece read
u32 fichier_somme(const void *d, int n);

// After a new start of the I/O processor
void fichiers_relancer(void);
int fichiers_revenus(void);                           // waits for them, 25 s at most, before the game has begun
void fichiers_ailleurs(void);                         // the stick may have come back under another number: tries the next one
int console(void);                                    // 0: in PCSX2

// Reading a file while the game goes on, one at a time
void fichier_demander(const char *nom);
int fichier_attendu(void);                            // 1: the read is not finished
void *fichier_recu(void);                             // the requested file, or NULL; to be taken once

int fil_lancer(void (*f)(void *), int priorite);      // returns the thread number

// Module of the I/O processor that comes with the program (IRX in the Makefile); 0: it did not start
#define PILOTE(nom) ({extern unsigned char nom##_irx[]; extern unsigned int size_##nom##_irx; pilote_lancer(nom##_irx, size_##nom##_irx);})
int pilote_lancer(void *module, u32 taille);
