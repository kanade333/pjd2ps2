// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Screen, video memory and display list (a single DMA chain per frame, sent to the VIF1).
#pragma once
#include "formats.h"
#include "maths.h"

#define LARGEUR 640
#define HAUTEUR 448

typedef struct {
    qword_t *debut, *p, *fin;
    qword_t *bloc;  // block of register writes in progress
} Chaine;

// VIF codes
#define VIF_NOP 0u
#define VIF_STCYCL(cl, wl) (0x01000000u | (wl) << 8 | (cl))
#define VIF_OFFSET(n) (0x02000000u | (n))
#define VIF_BASE(n) (0x03000000u | (n))
#define VIF_FLUSHE 0x10000000u
#define VIF_FLUSH 0x11000000u
#define VIF_MPG(n, adr) (0x4A000000u | ((n) & 255) << 16 | (adr))
#define VIF_DIRECT(n) (0x50000000u | (n))
#define VIF_UNPACK_V4_32(n, adr) (0x6C000000u | ((n) & 255) << 16 | (adr))

#define DMA_CNT 1u
#define DMA_REF 3u
#define DMA_END 7u

static inline u32 *ch_tag(Chaine *c, u32 id, u32 qwc, const void *adr, u32 v0, u32 v1)
{
    u32 *w = (u32 *)c->p++;
    w[0] = id << 28 | qwc;
    w[1] = (u32)adr & 0x1fffffff;
    w[2] = v0;
    w[3] = v1;
    return w;
}

// GS register writes
void ch_ouvrir(Chaine *c);
static inline void ch_reg(Chaine *c, u64 reg, u64 val)
{
    c->p->dw[0] = val;
    c->p->dw[1] = reg;
    c->p++;
}
void ch_fermer(Chaine *c);

void aff_reset(void);             // resets the graphics circuits; to be done before starting the IOP modules
void aff_init(void);
void aff_liberer(void);           // when all is lost: a drawing that is stuck lets the text go through
extern float aff_taille;          // share of the screen taken by the picture, in the middle: 1, or less if the TV cuts the edges
Chaine *aff_debut(u8 r, u8 v, u8 b);  // starts a frame in the hidden buffer
void aff_fin(void);                   // sends it, waits for the previous one, swaps the buffers
void aff_attendre(void);              // waits until everything is drawn
int aff_en_cours(void);               // 1: between aff_debut and aff_fin

// Textures: `fichier` = start of the file that contains them. They enter video memory on demand.
void aff_textures(TextureFichier *t, int n, const void *fichier);
void aff_textures_vider(void);        // to be called before freeing a file that contains some
void aff_lier_texture(Chaine *c, TextureFichier *t);
// The last picture, kept as a background: it takes the first half of the texture memory from aff_geler to aff_degeler
void aff_geler(void);
void aff_gele(Chaine *c);
void aff_degeler(void);
#define VIDEO_L 480
#define VIDEO_H 272
void aff_lier_video(Chaine *c, const u8 *image);  // picture output by the IPU, copied to the end of the texture memory; NULL: the one already there

// Drawing settings
// cut out by transparency / none / none and depth read but not written / neither one / 2D pictures
enum { TEST_NET, TEST_SANS_ALPHA, TEST_TRANSPARENT, TEST_PLAT, TEST_2D };
void aff_test(Chaine *c, int mode);
void aff_melange(Chaine *c, int additif);
void aff_vue(Chaine *c, float part, float x, float y);  // what follows is drawn reduced, centered on this point of the screen; part 1: back to normal
void aff_cadre(Chaine *c, int haut, int bas);  // only draws these lines of the picture from now on (bas excluded)

extern int aff_sale;                  // tests: video memory full of leftovers at the start
extern int aff_compter;               // tests: the picture shows how many times each pixel is drawn
u8 *aff_lire(void);                   // last displayed frame, in RGBA; to be released with free
int aff_capture(const char *chemin);  // last displayed frame -> raw RGBA file

typedef struct { u32 ee, dessin, images, copies, retards, chaine; } Mesures;  // cycles at 294.912 MHz; bytes of textures copied; frames longer than one field; bytes sent
extern Mesures aff_mesures;

static inline u32 cycles(void)
{
    u32 c;
    __asm__ volatile("nop\nnop\nnop\nnop\nmfc0 %0, $9" : "=r"(c));      // no waiting loop of six instructions or fewer: the first processors may leave it at once
    return c;
}
