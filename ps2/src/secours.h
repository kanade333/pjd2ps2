// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// What is seen when things go wrong on a real console: a text to take a picture of (in English, like the menus).
// Nothing is displayed in normal times. The addresses are read with outils/adresses.sh.
#pragma once

extern const char version[];                    // build date, made by the Makefile

void secours_init(void);                        // catches crashes
void secours_veiller(void);                     // watches that the game moves on; after aff_reset, which turns interrupts off
void secours_note(const char *format, ...);     // log: what the game is currently doing
void secours_vivant(void);                      // at every frame; the first one marks the end of startup
void secours_arret(const char *format, ...) __attribute__((noreturn));  // final message
