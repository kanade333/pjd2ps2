// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The costumes (body, head and hairstyle): their names, and the pack of the one Miku wears.
#pragma once

#define N_COSTUMES 53

int costume_installer(int n);           // puts this costume in its pack, waiting for the read to finish
const char *costume_nom(int n);
void costume_demander(int n);           // the same without waiting; nobody must be using the pack
int costume_arrive(void);               // 1: nothing is being read any more
int costume_present(void);              // -1: none
