// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#pragma once
#include <gctypes.h>
typedef struct { u32 ordre[8]; volatile s32 etat; u32 libre[7]; } Demande;                // aligned on 32 bytes, and it stays where it is until the answer has come
int disque_ouvrir(void); void disque_fermer(void);
int disque_lire(void *ou, u32 taille, u64 depuis);                                       // buffer and size: multiples of 32, disc offset: multiple of 4. The page and the music go on while it waits
void disque_demander(Demande *d, void *ou, u32 taille, u64 depuis);                      // the same without waiting; nothing else may touch the buffer until it is there
int disque_venu(const Demande *d);                                                       // 1 it is there, 0 not yet, -1 failed
int disque_tenir(const Demande *d);                                                      // waits for it while the page and the music go on, -> 1 or -1
void disque_attendre(const Demande *d);                                                  // the same, and nothing else goes on
int disque_occupe(void);                                                                 // one is still on its way: another one would wait for it
int disque_trouver(const char *nom, u64 *depuis, u32 *taille);                           // name alone, whatever the folder
