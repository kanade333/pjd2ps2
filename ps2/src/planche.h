// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// 2D images of the interface, in the coordinates of the PSP screen (480 x 272, y downward).
// On a 4:3 screen the game picture takes up the middle; the HAUT and BAS zones attach to the real edges.
#pragma once
#include "affichage.h"

typedef struct {
    PlancheFichier *f;
    MorceauFichier *m;
} Planche;

int planche_charger(Planche *p, const char *nom);
int planche_ouvrir(Planche *p, void *fichier);  // already read; 0: bad, it is then freed
void planche_liberer(Planche *p);

enum {
    AU_MILIEU = 0, EN_HAUT = 1, EN_BAS = 2,  // zone
    COIN = 4,       // x, y = top left corner; otherwise the center
    RETOURNE = 8,   // half turn
};

#define BLANC 0x80808080u
static inline u32 opacite(float a) { return 0x808080u | (u32)(a <= 0 ? 0 : a >= 1 ? 128 : a * 128) << 24; }

void plan_debut(Chaine *c);
void plan_marge(float part);  // room left at the edges (0 to 1): the zones slide with it
void plan_image(const Planche *p, int n, float x, float y, float echelle, u32 couleur, int options);
static inline void plan_poser(const Planche *p, int n, Lieu l, u32 couleur, int options) { plan_image(p, n, l.x, l.y, 1, couleur, options); }
void plan_etendre(const Planche *p, int n, float y, u32 couleur, int zone);  // extends a banner to the edge
void plan_rectangle(float x, float y, float l, float h, u32 couleur, int zone);
void plan_boite_vide(float x, float y, float l, float h, u32 couleur, int zone);  // 2-pixel outline
void plan_boite(const Planche *p, int n, float x, float y, float l, float h, u32 couleur, int zone);  // stretched piece
void plan_tranche(const Planche *p, int n, float x, float y, float l, float v0, float v1, u32 couleur, int zone);  // its lines v0 to v1 (0 to 1), not squeezed
void plan_voile(u32 couleur);         // the whole screen
void plan_bords(u32 couleur);         // frame at the edge of the picture
void plan_degrade(float x, float l, u32 gauche, u32 droite);  // full-height band
void plan_fond(const Planche *p, int n, u32 couleur);  // 480 x 272 image: its edge lines are extended to the edge of the screen
void plan_couvrir(const Planche *p, int n, float part, u32 couleur);  // image enlarged to fill the screen; part: edge kept, 0 left to 1 right
void plan_video(const u8 *image);      // the frame of a video, in the middle; NULL: the same as last time
float plan_largeur(const Planche *police, const char *texte);
const char *plan_couper(const Planche *police, const char *texte, float large, int mots, char *ligne);  // copies what fits in this width; mots: between two words, if possible. -> the rest
void plan_texte(const Planche *police, float x, float y, float echelle, u32 couleur, int zone, const char *texte);
void plan_fin(void);
float plan_x(float x);
float plan_y(float y, int zone);
