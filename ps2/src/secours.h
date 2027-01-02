// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// What is seen when things go wrong on a real console: a text to take a picture of (in English, like the menus).
// In normal times, only "Starting..." before the first frame, or nothing if the disc was made that way. The addresses are read with outils/adresses.sh.
// Nothing here asks the I/O processor for anything: it may be the one that is stuck.
#pragma once

extern const char version[];                    // build date, made by the Makefile

void secours_init(void);                        // catches crashes
void secours_veiller(void);                     // "Starting...", then watches that the game moves on; after aff_reset, which turns interrupts off
void secours_note(const char *format, ...);     // log: what the game is currently doing
void secours_constat(const char *quoi);         // log: what the I/O processor was doing when it stopped answering
extern char secours_console[48];                // version of the console: 0160AC20020207; in test versions, the one of its sound library too
extern char secours_lieu[88];                   // the places it found
void secours_puce(void);                        // log: the registers of the sound chip; only when all is lost
void secours_avance(void);                      // during a long wait of the game: it moves on; nothing during startup
void secours_vivant(void);                      // at every frame; the first one marks the end of startup
void secours_pause(const char *texte);          // this text and the log, until a button is pressed or for two minutes
void secours_arret(const char *format, ...) __attribute__((noreturn));  // final message
