// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Sound: streamed music (instrumental and vocals separate), sound effects, and the game clock.
#pragma once
#include <tamtypes.h>

enum { SON_AUTREMENT = 1, SON_AUCUN = 9 };
int son_init(int premiere);          // and the first sound effects, those of commun.pak. Tries several ways, each with its time, then goes on without sound;
                                     // 0: the files did not come back
extern int son_essai_bloque;         // tests

// Music. Time is in 1/100000 s, as in the scripts; it is negative while waiting for the start.
void musique_changer(const char *nom, float debut, float duree, float sortie, float entree);
// in the menus, without waiting: the current one fades out in `sortie` seconds, then this one (NULL: nothing) fades in and loops; if duree > 0,
// only this part of it, with a fade at each end. The other functions below cancel it
void musique_image(void);            // at each frame
int musique_ouvrir(const char *nom, float debut);  // debut: in seconds, counted from the end if negative
void musique_depart(float silence);  // starts after `silence` seconds
void musique_pause(int oui);         // resumes exactly where it stopped
void musique_boucle(int oui);        // starts again at the end; to be set before the start
void musique_fondu(float duree);     // fades out in `duree` seconds
void musique_volume(int v);          // 0 to 10; the sound effects too
void musique_fermer(void);
void musique_voix(int pour_cent);    // volume of the vocal track
s32 musique_temps(void);             // time being heard right now
s32 musique_duree(void);
// When the file does not come fast enough, the sound stops and the clock waits, until there is enough to go on
int musique_a_sec(void);              // frames for which it has been waiting, 0: it is not
int musique_prete(void);              // 0: it is waiting, and there is not enough yet
void musique_retenir(int oui);        // 1: it waits, whatever has been read, until 0
int musique_verifier(const char *sortie, int secteurs);  // tests: decodes to a file

// Around a new start of the I/O processor
void son_arreter(void);
int son_avant(void);                 // 1: the way that worked starts the sound before anything else
int son_relancer(void);              // 0: the sound has just been lost, and what is left of it may still hold the I/O processor: it has to start again

typedef struct { u32 ruptures, file_min, reserve_min, decodage; s32 ecart; int remplie; u32 bruits, muets; } MesuresSon;  // muets: sound effects with no free voice
extern MesuresSon son_mesures;

// Sound effects, all in commun.pak; same order as BRUITS in outils/fabriquer.py
enum { BRUIT_CURSEUR, BRUIT_OK, BRUIT_RETOUR, BRUIT_COMPTE, BRUIT_BON_RANG, BRUIT_RANG,
       BRUIT_VOIX, BRUIT_CLIC = BRUIT_VOIX + 5, BRUIT_GLISSE = BRUIT_CLIC + 7, BRUIT_TENUE,
       BRUIT_REFUS, BRUIT_PAGE, BRUIT_LISTE, BRUIT_ENVOL, BRUIT_TENUE_PART, BRUIT_TENUE_VIENT, BRUIT_TITRE, BRUIT_TUNNEL,  // MENUS in fabriquer.py
       BRUIT_RIN, BRUIT_LEN = BRUIT_RIN + 5, BRUIT_CHAMBRE = BRUIT_LEN + 5, BRUIT_GENERIQUE = BRUIT_CHAMBRE + 19,
       BRUIT_LOGOS = BRUIT_GENERIQUE + 3, BRUIT_DLC = BRUIT_LOGOS + 2, N_BRUITS };
void bruits_chambre(void);  // those of the room, once its pack is loaded
void bruits_generique(void);  // jump, "SEGA", thanks
void bruits_logos(void);      // the two voices of the first logo
int bruit_dlc(int oui);       // 1: the press sound of the level whose pack is loaded: what to give to bruit_jouer, -1 = silence; 0: it is not needed any more
void bruits_taire(void);      // stops those being heard
int bruit_jouer(int n);       // the channel it plays on, -1 if none
void bruit_couper(int canal);
void bruits_volume(int v);
