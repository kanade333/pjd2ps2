// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#pragma once
#include <gctypes.h>
int musique_deja(const char *nom);                          // this file is in memory from its first to its last second
int musique_finir(void);                                     // read the whole file now, before a song
void musique_avancer(void);                                  // or piece by piece, once per image, while a page waits: musique_finir() then reads the rest
int musique_ouvrir(const char *nom, f32 ou, int secondes);   // part of a song: from the fraction `ou`, for so long (0 = to the end)
void musique_prendre(u8 *d, u32 n);                          // or a whole file, already read, which is freed later
void musique_lancer(int boucle, int montee, int volume);     // montee: images to reach the volume; boucle: 1 = again and again with a short silence between, and the same rise at each turn
void musique_remplir(void);                                  // once per image
void musique_tour(void);                                     // while the disc is read: what is already in memory goes on
void musique_enchainer(const char *nom, int volume);         // the one that plays goes down for a second, a short silence, then this one comes up from its start, again and again
void musique_extrait(const char *nom, f32 de, f32 a, int volume);   // the same with a passage of a song (seconds), which comes up and goes down at each turn
void musique_baisser(f32 s);                                 // goes down for so long, then stops
void musique_couper(f32 apres);                              // stays full so long, then stops at once (a twentieth of a second)
void musique_passage(f32 avant, f32 chute, f32 total);       // for the next musique_enchainer: the one of now stays full, goes down; the other one starts after `total` seconds. Then it is 0, 1, 1 again
int  musique_entiere(void);                                  // the whole file is in memory: it can start again without the disc
int  musique_la(void);                                       // one plays, or waits for its turn
void musique_arreter(void);
void musique_fermer(void);
f32 musique_duree(void);                                 // the silence before a song included
void musique_retard(f32 s);                              // before musique_lancer: so long without a sound first; opening another music forgets it
void musique_pause(int oui);
void musique_aller(f32 t);                                   // continue from there; ASND_GetTimerVoice starts again from 0
void musique_volume(int v);
int  bruits_charger(void *(*lire)(const char *, u32 *));
enum { B_CURSEUR, B_OK, B_RETOUR, B_PAGE, B_NOTE, B_PRIX, B_REFUS, B_LISTE, B_TITRE, B_DEPART, B_ANNEAU, B_ANNEAU2, B_COLONNE, B_ACHAT, B_IMPOSSIBLE, B_NOMBRE, B_RATE, B_POSE, B_ALARME, B_TIC, B_HABIT, B_TENUE, B_ECHANGE, N_BRUITS };
int  bruit_suite(int n, int fois);                              // prepares the same sound so many times in a row, thirty times a second; bruit_suite_jouer() starts it, bruit_suite_finir() stops and frees it
void bruit_suite_jouer(int volume), bruit_suite_finir(void);
// each one where the real menus play it. B_PAGE: another tab; B_PRIX: a good rank, B_RATE: a failed song, B_NOMBRE: the numbers of the results that turn; B_REFUS: closed or already there; B_LISTE: a page or a list comes;
// B_TITRE: START on the title; B_DEPART: she turns into light; B_ANNEAU and B_ANNEAU2, together: the rings of a new module; B_COLONNE: the two characters change places; B_ACHAT: bought; B_IMPOSSIBLE: not enough points; B_POSE, B_ALARME: DIVA Room; B_TIC: the metronome of the editor; B_HABIT: a new costume
void bruit(int n, int volume);
void bruit_note(const char *nom);                              // another sound for the notes; NULL = the usual one
int  voix_prevoir(const char *nom), voix_avancer(u32 blocs);   // asks for it before its time; a piece of the work, between two images. -> 1: more to do
int  voix(const char *nom, int volume);                       // one at a time, over the music
void voix_arreter(void);
enum { N_SONS = 8 };                                          // voices 8 to 15 of the library
int  son_preparer(int n, u8 *d, u32 taille);                  // d is freed
void son_jouer(int n, int volume);
void sons_liberer(void);
