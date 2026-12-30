// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#pragma once
#include "miku.h"
int  pv_charger(int numero, void *(*lire)(const char *, u32 *), const char *costume, const char *costume_b);   // NULL = the one of the song; -1 if something is missing
void pv_liberer(void);
void pv_debut(void);
void pv_avancer(f32 t);
void pv_dessiner(f32 t);
Perso *pv_perso(int i);
int pv_qui(int i);
int pv_double(void);                                             // of 50, 62 and 81: the second one is only the double of the first, there in the clip and nowhere else
int pv_page(void);                                               // of the lesson: the last picture its script asked for, 0 = none                                       // its character: 0 Miku, 1 Rin, 2 Len, 3 Luka, 4 KAITO, 5 MEIKO, 6 Neru, 7 Haku, 8 Sakine Meiko
u8 *pv_danse(int i);
f32 pv_fin(void);
f32 pv_musique(void);                                    // when its script starts the music, in seconds after the first picture
void pv_creation(int oui);                               // from now on, the show is the one of the level editor (creation.c)
extern u32 pv_micros[4];                                 // characters, scenes: how long they take
