// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#pragma once
#include <gccore.h>
typedef struct Perso Perso;
Perso *perso_charger(const char *costume, void *(*lire)(const char *, u32 *));      // "00_000" -> s00_000.per
void perso_liberer(Perso *p);
void perso_danser(Perso *p, u8 *choregraphie, int partie, int boucle);              // N.dan: 0 the song, 1-5 success, 6 failure
void perso_fondre(Perso *p, f32 duree);                                            // before perso_danser: the pose of now leaves little by little
void perso_visage_debut(Perso *p);
int  perso_ordre(Perso *p, int code, const s32 *a, f32 date);                       // eyes, mouth, hands, gaze, expression of the scripts; a[0] = character
void perso_formes(Perso *p, const u8 *f);                                           // Hachune Miku: one shape of the face, of the eyebrows, of the right hand and of the left one; 255 = as the model is
void perso_placer(Perso *p, const f32 *place, f32 angle);                          // degrees
void perso_poser(Perso *p, f32 danse, f32 temps);                                  // skeleton and face at that time
void perso_viser(Perso *p, const f32 *oeil, f32 part);                             // the head and the eyes go to this point: 0 not at all, 1 as much as they can
void perso_grandir(Perso *p, f32 k);                                              // after perso_placer: her size
void perso_dessiner(Perso *p);                                                      // after scene_regarder
void perso_voile(u32 couleur);                                                       // over the characters that are drawn next, as much as its alpha says; 0: none
void perso_ombre(Perso *p, f32 sol);                                                // sol: height of the ground
const f32 *perso_racine(const Perso *p);                                            // where its hips are
void perso_joues(Perso *p, const u8 *f);                                           // e_joues.dat, the red cheeks of the editor; NULL: none
void perso_taille(Perso *p, f32 g);                                                // 1; the small ones and the tall ones are drawn at their size, around their hips: in the menus, the results, and the duets that have a dance for each size
int perso_carrure(int qui);                                                       // of a character: 0 as tall as Miku, 1 smaller, 2 taller
extern const f32 GRANDEURS[3];                                                    // and how much
const f32 *perso_os(const Perso *p, const char *nom);                              // its 4 x 4 matrix, or NULL
void perso_cadrer(f32 dx, f32 haut, f32 loin);                                      // the same one, that does not move: the character walks through it
void perso_suivre(Perso *p, f32 decale, f32 haut, f32 loin, int debut);             // our own camera for the menus
