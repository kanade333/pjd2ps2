// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Game interface: banners, life gauge, score, judgements, combo, Chance Time, title and lyrics.
// Everything is a function of the event dates: nothing advances by itself, except the score counter.
#pragma once
#include "affichage.h"

int interface_charger(void);
void interface_debut(const char *titre, int spectacle);  // spectacle: the lyrics alone, large
void interface_fin(s32 date);  // no more title, lyrics nor flashing lights, and nothing moves any more
void interface_glisser(s32 date, float duree, int montrer);  // makes the banners enter or leave
void interface_jugement(int code, s32 date);
Lieu interface_combo(int n, float x, float y, s32 date);  // x, y: the note; returns the place of the number
void interface_bonus(int points, float x, float y, s32 date);
void interface_chance(int debut, int points, s32 date);
void interface_vie(int vie, s32 date);
void interface_score(int score);
void interface_paroles(const char *texte);  // NULL = none
void interface_dessiner(Chaine *c, s32 t);
