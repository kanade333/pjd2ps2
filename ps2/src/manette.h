// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#pragma once
#include <libpad.h>
#include <tamtypes.h>

typedef struct {
    int branchee;
    u16 boutons;       // held down (PAD_* masks)
    u16 appuis;        // pressed since the last read
    float gx, gy, dx, dy;  // left and right sticks, -1..1
} Manette;

int manette_init(void);           // 0: its modules did not come
int manette_tenus(void);          // the buttons held down at the very start: a second at most, nothing is sent to it
void manette_prudente(void);      // from now on, the modules of the kit instead of those of the console
int manette_partagee(void);       // 1: an SD card driver uses the same bus, the memory card needs the modules of the kit too
int manette_adaptateur(void);     // 1: an MX4SIO adapter is in the second memory card slot
void manette_lire(Manette *m);
int manette_repete(const Manette *m, int *tenue, int moins, int plus);  // -1, 0, 1; repeats while held down
