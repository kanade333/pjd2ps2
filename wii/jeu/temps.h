// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The clock of the game: the one of the console without the time spent in the HOME menu. While that menu is open it stands still, so a song, a video or a page goes on afterwards from where it was.
#pragma once
#include <ogc/lwp_watchdog.h>
extern u64 maison_depuis, maison_passe;                          // since when the menu is open, 0 = it is not; how long it has been open in all
static inline u64 heure_vraie(void) { return gettime(); }
static inline u64 heure_du_jeu(void) { return (maison_depuis ? maison_depuis : gettime()) - maison_passe; }
#define gettime() heure_du_jeu()
