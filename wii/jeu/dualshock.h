// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// DualShock 3, by its USB cable.
#pragma once
#include <gctypes.h>
enum { DS3_ETEINTE, DS3_SANS, DS3_CHERCHE, DS3_REVEIL, DS3_LA };   // off; the IOS of the console has no way for it; on, none is plugged in; one is, it says nothing yet; it answers
void dualshock_regler(int oui);        // off, the console is not asked anything
int  dualshock_etat(void);
int  dualshock_lire(u32 *b, f32 *g, f32 *d);   // 1 if it is there. Its buttons, as those of a Classic Controller at the same place; its sticks, -1 to 1, right and up
u32  dualshock_fin(void);              // before the program leaves its place in memory: nothing must come from the console any more
void dualshock_connue(u32 n);          // after it has been started again: what the function above has said. The console may not name a second time a pad that has not moved
