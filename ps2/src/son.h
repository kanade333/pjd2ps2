// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Sound: streamed music (instrumental and vocals separate), sound effects, and the game clock.
#pragma once
#include <tamtypes.h>

int son_init(void);

// Music. Time is in 1/100000 s, as in the scripts; it is negative while waiting for the start.
int musique_ouvrir(const char *nom, float debut);  // debut: in seconds, counted from the end if negative
void musique_depart(float silence);  // starts after `silence` seconds
void musique_pause(int oui);         // resumes exactly where it stopped
void musique_boucle(int oui);        // starts again at the end; to be set before the start
void musique_fondu(float duree);     // fades out in `duree` seconds
void musique_fermer(void);
void musique_voix(int pour_cent);    // volume of the vocal track
s32 musique_temps(void);             // time being heard right now
s32 musique_duree(void);
int musique_verifier(const char *sortie, int secteurs);  // tests: decodes to a file

typedef struct { u32 ruptures, file_min, reserve_min, decodage; s32 ecart; int remplie; u32 bruits, muets; } MesuresSon;  // muets: sound effects with no free voice
extern MesuresSon son_mesures;

// Sound effects, all in commun.pak; same order as BRUITS in outils/fabriquer.py
enum { BRUIT_CURSEUR, BRUIT_OK, BRUIT_RETOUR, BRUIT_COMPTE, BRUIT_BON_RANG, BRUIT_RANG,
       BRUIT_VOIX, BRUIT_CLIC = BRUIT_VOIX + 5, BRUIT_GLISSE = BRUIT_CLIC + 7, BRUIT_TENUE, BRUIT_CHAMBRE, BRUIT_GENERIQUE = BRUIT_CHAMBRE + 19, N_BRUITS = BRUIT_GENERIQUE + 3 };
int bruits_charger(void);
void bruits_chambre(void);  // those of the room, once its pack is loaded
void bruits_generique(void);  // jump, "SEGA", thanks
void bruit_jouer(int n);
