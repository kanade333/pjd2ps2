// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The storage no longer answers: a cable, a PC asleep, a stick pulled out, a disc that cannot be read. The picture stays, a window says so,
// the music falls silent; the I/O processor starts again, and the game takes up where it was as soon as its files are back.
#pragma once

void panne_passer(int musique);  // by the thread that draws, between two pictures; back once it is over; musique: and once there is music again
void panne_guetter(void);        // in the loops where this thread waits for another one, which may be waiting for the storage
int panne_en_jeu(void);          // before each picture; 1: there has just been one
