// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#pragma once
enum { N_FILMS = 4 };
int film_jouer(int n);                                   // film_N.vid and film_N.adx; 0 = to the end, 1 = stopped by a button, below 0 = cannot be read; from a white screen it begins at once, and it ends on white
void film_avancer(int n);                                // its first images are read, a little at each call, while the white comes over the page
void film_oublier(void); void film_prevoir(int n);                                // its sound is read before its time, while the screen still shows something else
extern int film_vu;                                      // the last one
