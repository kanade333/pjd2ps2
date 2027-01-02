// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "affichage.h"
#include "secours.h"
#include <math.h>
#include <dma.h>
#include <ee_regs.h>
#include <fcntl.h>
#include <gif_tags.h>
#include <graph.h>
#include <gs_gp.h>
#include <gs_privileged.h>
#include <gs_psm.h>
#include <kernel.h>
#include <malloc.h>
#include <screenshot.h>
#include <stdio.h>
#include <unistd.h>

// Video memory, in 8 KB pages (512 pages): two 32-bit frames, one 16-bit Z as on PSP, the rest for textures
#define P_IMAGE(i) ((i) * 140)
#define P_Z 280
#define P_TEXTURES 350
#define P_VIDEO 440      // 72 pages: at the end of the texture space, empty during a video
#define TAILLE_CHAINE (32768)  // in 16-byte units

#define X0 ((2048 - LARGEUR / 2) * 16)
#define Y0 ((2048 - HAUTEUR / 2) * 16)

// VU1 microcodes; the packets know their start addresses (outils/exporter_ps2.py)
extern u32 peau_debut[] __attribute__((section(".vudata")));
extern u32 peau_fin[] __attribute__((section(".vudata")));
extern u32 decor_debut[] __attribute__((section(".vudata")));
extern u32 decor_fin[] __attribute__((section(".vudata")));
#define A_PEAU 0
#define A_DECOR 256

Mesures aff_mesures;
float aff_taille = 1;
int aff_compter, aff_sale;
static Chaine chaines[2];
static int courante, en_cours, ouverte;
static u32 t_envoi, t_debut;

void ch_ouvrir(Chaine *c)
{
    c->bloc = c->p;
    ch_tag(c, DMA_CNT, 0, 0, VIF_FLUSH, VIF_DIRECT(0));
    c->p++;  // room for the GIF tag
}

void ch_fermer(Chaine *c)
{
    u32 n = c->p - c->bloc - 2;
    u32 *w = (u32 *)c->bloc;
    w[0] |= n + 1;
    w[3] |= n + 1;
    c->bloc[1].dw[0] = GIF_SET_TAG(n, 1, 0, 0, 0, 1);
    c->bloc[1].dw[1] = 0xE;  // address + data
    if (c->p > c->fin)
        printf("ERROR: display list too long\n");
}

static void envoyer(Chaine *c)
{
    FlushCache(0);
    *GS_REG_CSR = 2;  // clears the FINISH event
    t_envoi = cycles();
    *R_EE_D1_QWC = 0;
    *R_EE_D1_TADR = (u32)c->debut & 0x1fffffff;
    *R_EE_D1_CHCR = 0x145;  // from memory, chain, tags passed on to the VIF, start
    en_cours = 1;
}

void aff_attendre(void)
{
    if (!en_cours)
        return;
    u32 t = cycles();
    while ((*R_EE_D1_CHCR & 0x100) || !(*GS_REG_CSR & 2))
        if (cycles() - t > 294912000) {
            u32 v[8] = {*R_EE_VIF1_STAT, *R_EE_D1_CHCR, *R_EE_D1_TADR, *R_EE_D1_MADR, *R_EE_D1_QWC, (u32)chaines[0].debut, *(vu32 *)0x10003020,
                        *GS_REG_CSR};
            u32 vu;
            __asm__ volatile("cfc2 %0, $29" : "=r"(vu));
            secours_arret("The display is stuck. Please take a photo of this screen.\n\n   VIF1 %08x  VU %08x  GIF %08x  CSR %08x\n   "
                          "DMA %08x tag %08x data %08x count %x list %08x", (unsigned)v[0], (unsigned)vu, (unsigned)v[6], (unsigned)v[7],
                          (unsigned)v[1], (unsigned)v[2], (unsigned)v[3], (unsigned)v[4], (unsigned)v[5]);
        }
    aff_mesures.dessin = cycles() - t_envoi;
    en_cours = 0;
}

int aff_en_cours(void) { return ouverte; }

static void finir(Chaine *c)
{
    ch_ouvrir(c);
    ch_reg(c, GS_REG_FINISH, 0);
    ch_fermer(c);
    ch_tag(c, DMA_END, 0, 0, 0, 0);
}

// The BIOS may leave a graphics transfer unfinished: start again from scratch.
static void circuits_reset(void)
{
    *R_EE_VIF1_FBRST = 1;
    __asm__ volatile("sync.l");
    *R_EE_VIF1_ERR = 0;
    *(vu32 *)0x10003000 = 1;  // GIF_CTRL: reset
    __asm__ volatile("sync.l");
    *GS_REG_CSR = 1 << 9;     // GS reset
    __asm__ volatile("sync.l");
}

// The drawing is stuck in the middle: the text of secours.c would wait for ever behind it. Its channel, the vector unit and the circuits start again
void aff_liberer(void)
{
    if (!(*(vu32 *)0x10009000 & 0x100) && !(*(vu32 *)0x10003020 & 0xC00))     // channel 1; what the GIF is busy with
        return;
    const u32 v = *(vu32 *)0x1000F520;           // the channels can only be stopped while they are all held
    u32 f;
    *(vu32 *)0x1000F590 = v | 0x10000;
    *(vu32 *)0x10009000 = 0;
    *(vu32 *)0x10009020 = 0;
    *(vu32 *)0x1000F590 = v & ~0x10000;
    __asm__ volatile("cfc2 %0, $28\nori %0, %0, 0x200\nctc2 %0, $28\nsync.p" : "=&r"(f));
    circuits_reset();
}

static void microcode(Chaine *c, const u32 *debut, const u32 *fin, u32 adresse)
{
    u32 n = (fin - debut) / 2;
    for (u32 i = 0; i < n; i += 256) {
        u32 k = n - i < 256 ? n - i : 256;
        ch_tag(c, DMA_REF, (k + 1) / 2, debut + 2 * i, VIF_NOP, VIF_MPG(k, adresse + i));
    }
}

void aff_reset(void)
{
    dma_reset();
    circuits_reset();
}

void aff_init(void)
{
    circuits_reset();
    graph_set_mode(GRAPH_MODE_INTERLACED, GRAPH_MODE_NTSC, GRAPH_MODE_FIELD, GRAPH_ENABLE);
    graph_set_screen(0, 0, LARGEUR, HAUTEUR);
    graph_set_bgcolor(0, 0, 0);
    for (int i = 0; i < 2; i++) {
        chaines[i].debut = memalign(64, TAILLE_CHAINE * 16);
        chaines[i].fin = chaines[i].debut + TAILLE_CHAINE;
    }
    // video memory still holds the picture of the previous program: both frames to black before turning the screen on
    Chaine *c = &chaines[0];
    c->p = c->debut;
    ch_ouvrir(c);
    ch_reg(c, GS_REG_PRMODECONT, 1);
    ch_reg(c, GS_REG_XYOFFSET_1, 0);
    ch_reg(c, GS_REG_SCISSOR_1, GS_SET_SCISSOR(0, 1023, 0, 1023));
    ch_reg(c, GS_REG_TEST_1, GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    ch_reg(c, GS_REG_ZBUF_1, GS_SET_ZBUF(P_Z, GS_ZBUF_16S, 1));
    ch_reg(c, GS_REG_PRIM, GS_SET_PRIM(6, 0, 0, 0, 0, 0, 0, 0, 0));
    for (int k = !aff_sale; k < 2; k++) {
        ch_reg(c, GS_REG_FRAME_1, GS_SET_FRAME(P_IMAGE(0), k ? LARGEUR / 64 : 16, GS_PSM_32, 0));
        ch_reg(c, GS_REG_RGBAQ, k ? GS_SET_RGBAQ(0, 0, 0, 0x80, 0) : GS_SET_RGBAQ(0xE9, 0xC3, 0x17, 0x5A, 0));
        ch_reg(c, GS_REG_XYZ2, GS_SET_XYZ(0, 0, 0));
        ch_reg(c, GS_REG_XYZ2, GS_SET_XYZ((k ? LARGEUR : 1024) * 16, (k ? 2 * HAUTEUR : 1024) * 16, 0));
    }
    ch_fermer(c);
    // microcode and double buffer of the VU1
    u32 *q = (u32 *)(c->p + 1);
    ch_tag(c, DMA_CNT, 1, 0, VIF_FLUSH, VIF_STCYCL(1, 1));
    q[0] = VIF_BASE(40);
    q[1] = VIF_OFFSET(492);
    q[2] = q[3] = VIF_NOP;
    c->p++;
    microcode(c, peau_debut, peau_fin, A_PEAU);
    microcode(c, decor_debut, decor_fin, A_DECOR);
    finir(c);
    envoyer(c);
    aff_attendre();
    graph_set_framebuffer_filtered(P_IMAGE(1) * 2048, LARGEUR, GS_PSM_32, 0, 0);
    graph_enable_output();
    secours_vivant();
}

static int marge(int taille) { return (int)(taille * (1 - aff_taille) / 2 + 0.5f); }
static int vue_x, vue_y;       // offset of the reduced view, in pixels
static float taille_entiere;   // aff_taille outside a reduced view, 0: there is none

static void cadrer(Chaine *c, int haut, int bas)
{
    int x = marge(LARGEUR), y = marge(HAUTEUR) + vue_y;
    ch_reg(c, GS_REG_SCISSOR_1, GS_SET_SCISSOR(x + vue_x, LARGEUR - 1 - x + vue_x, y + (int)(haut * aff_taille + 0.5f), y + (int)(bas * aff_taille + 0.5f) - 1));
}

static void compter(Chaine *c);

Chaine *aff_debut(u8 r, u8 v, u8 b)
{
    Chaine *c = &chaines[courante];
    ouverte = 1;
    t_debut = cycles();
    aff_mesures.copies = 0;
    c->p = c->debut;
    ch_ouvrir(c);
    ch_reg(c, GS_REG_PRMODECONT, 1);
    ch_reg(c, GS_REG_FRAME_1, GS_SET_FRAME(P_IMAGE(courante), LARGEUR / 64, GS_PSM_32, 0));
    ch_reg(c, GS_REG_ZBUF_1, GS_SET_ZBUF(P_Z, GS_ZBUF_16S, 0));
    ch_reg(c, GS_REG_XYOFFSET_1, GS_SET_XYOFFSET(X0, Y0));
    ch_reg(c, GS_REG_SCISSOR_1, GS_SET_SCISSOR(0, LARGEUR - 1, 0, HAUTEUR - 1));
    ch_reg(c, GS_REG_COLCLAMP, 1);
    ch_reg(c, GS_REG_DTHE, 0);
    ch_reg(c, GS_REG_PABE, 0);
    ch_reg(c, GS_REG_FBA_1, 0);
    ch_reg(c, GS_REG_TEXA, GS_SET_TEXA(0x80, 0, 0x80));
    ch_reg(c, GS_REG_ALPHA_1, GS_SET_ALPHA(0, 1, 0, 1, 0));
    ch_reg(c, GS_REG_TEX1_1, GS_SET_TEX1(1, 0, 1, 1, 0, 0, 0));  // bilinear filtering
    ch_reg(c, GS_REG_CLAMP_1, 0);                                // repeated textures
    ch_reg(c, GS_REG_TEST_1, GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    ch_reg(c, GS_REG_PRIM, GS_SET_PRIM(6, 0, 0, 0, 0, 0, 0, 0, 0));
    for (int k = aff_taille < 1 ? 0 : 1; k < 2; k++) {  // the whole screen in black, then the background of the picture
        int x = k ? marge(LARGEUR) : 0, y = k ? marge(HAUTEUR) : 0;
        ch_reg(c, GS_REG_RGBAQ, k ? GS_SET_RGBAQ(r, v, b, 0x80, 0) : GS_SET_RGBAQ(0, 0, 0, 0x80, 0));
        ch_reg(c, GS_REG_XYZ2, GS_SET_XYZ(X0 + x * 16, Y0 + y * 16, 0));
        ch_reg(c, GS_REG_XYZ2, GS_SET_XYZ(X0 + (LARGEUR - x) * 16, Y0 + (HAUTEUR - y) * 16, 0));
    }
    cadrer(c, 0, HAUTEUR);
    ch_fermer(c);
    aff_test(c, TEST_NET);
    if (aff_compter)
        compter(c);
    return c;
}

void aff_test(Chaine *c, int mode)
{
    static const u64 tests[] = {
        GS_SET_TEST(1, 5, 0x0D, 0, 0, 0, 1, 2),  // opacity > 0.1; nearer Z
        GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 2),
        GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 2),
        GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1),
        GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1),
    };
    ch_ouvrir(c);
    ch_reg(c, GS_REG_TEST_1, tests[mode]);
    ch_reg(c, GS_REG_ZBUF_1, GS_SET_ZBUF(P_Z, GS_ZBUF_16S, mode >= TEST_TRANSPARENT));
    ch_fermer(c);
}

void aff_cadre(Chaine *c, int haut, int bas)
{
    ch_ouvrir(c);
    cadrer(c, haut, bas);
    ch_fermer(c);
}

void aff_vue(Chaine *c, float part, float x, float y)
{
    if (taille_entiere)
        aff_taille = taille_entiere;
    vue_x = (int)floorf((x - LARGEUR / 2) * aff_taille + 0.5f);
    vue_y = (int)floorf((y - HAUTEUR / 2) * aff_taille + 0.5f);
    taille_entiere = part < 1 ? aff_taille : 0;
    aff_taille *= part;
    ch_ouvrir(c);
    ch_reg(c, GS_REG_XYOFFSET_1, GS_SET_XYOFFSET(X0 - vue_x * 16, Y0 - vue_y * 16));
    cadrer(c, 0, HAUTEUR);
    ch_fermer(c);
}

void aff_melange(Chaine *c, int additif)
{
    ch_ouvrir(c);
    ch_reg(c, GS_REG_ALPHA_1, additif ? GS_SET_ALPHA(0, 2, 0, 1, 0) : GS_SET_ALPHA(0, 1, 0, 1, 0));
    ch_fermer(c);
}

void aff_fin(void)
{
    finir(&chaines[courante]);
    aff_mesures.ee = cycles() - t_debut;
    aff_mesures.chaine = (u8 *)chaines[courante].p - (u8 *)chaines[courante].debut;
    aff_attendre();
    graph_wait_vsync();
    static u32 t_avant;
    u32 t = cycles();
    aff_mesures.retards += t - t_avant > 7400000;  // one and a half frames
    t_avant = t;
    graph_set_framebuffer_filtered(P_IMAGE(1 - courante) * 2048, LARGEUR, GS_PSM_32, 0, 0);
    envoyer(&chaines[courante]);
    courante ^= 1;
    ouverte = 0;
    aff_mesures.images++;
    secours_vivant();
}

static void copier(Chaine *c, u32 bloc, int tbw, int psm, int l, int h, const void *donnees, u32 taille)
{
    ch_ouvrir(c);
    ch_reg(c, GS_REG_BITBLTBUF, GS_SET_BITBLTBUF(0, 0, 0, bloc, tbw, psm));
    ch_reg(c, GS_REG_TRXPOS, 0);
    ch_reg(c, GS_REG_TRXREG, GS_SET_TRXREG(l, h));
    ch_reg(c, GS_REG_TRXDIR, 0);
    ch_fermer(c);
    u32 n = (taille + 15) / 16;
    ch_tag(c, DMA_CNT, 1, 0, VIF_NOP, VIF_DIRECT(1));
    c->p->dw[0] = GIF_SET_TAG(n, 1, 0, 0, 2, 0);  // image mode
    c->p->dw[1] = 0;
    c->p++;
    ch_tag(c, DMA_REF, n, donnees, VIF_NOP, VIF_DIRECT(n));
}

// Tests: instead of its color, each drawn pixel adds 1, even those rejected by depth or transparency (the GS spends
// the same time on them). Everything is diverted to context 2, which the game does not use; Z, useless here, lends its space to the texture.
static void compter(Chaine *c)
{
    static u32 un[64] __attribute__((aligned(64)));
    for (int i = 0; i < 64; i++)
        un[i] = 0x80010101;
    copier(c, P_Z * 32, 1, GS_PSM_32, 8, 8, un, sizeof un);
    ch_ouvrir(c);
    ch_reg(c, GS_REG_TEXFLUSH, 0);
    ch_reg(c, GS_REG_FRAME_2, GS_SET_FRAME(P_IMAGE(courante), LARGEUR / 64, GS_PSM_32, 0));
    ch_reg(c, GS_REG_ZBUF_2, GS_SET_ZBUF(P_Z, GS_ZBUF_16S, 1));
    ch_reg(c, GS_REG_XYOFFSET_2, GS_SET_XYOFFSET(X0, Y0));
    ch_reg(c, GS_REG_SCISSOR_2, GS_SET_SCISSOR(0, LARGEUR - 1, 0, HAUTEUR - 1));
    ch_reg(c, GS_REG_TEST_2, GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    ch_reg(c, GS_REG_FBA_2, 0);
    ch_reg(c, GS_REG_ALPHA_2, GS_SET_ALPHA(0, 2, 2, 1, 0x80));  // color + background
    ch_reg(c, GS_REG_TEX0_2, GS_SET_TEX0(P_Z * 32, 1, GS_PSM_32, 0, 0, 1, 1, 0, 0, 0, 0, 0));
    ch_reg(c, GS_REG_TEX1_2, GS_SET_TEX1(1, 0, 0, 0, 0, 0, 0));
    ch_reg(c, GS_REG_CLAMP_2, 0);
    ch_reg(c, GS_REG_PRMODECONT, 0);
    ch_reg(c, GS_REG_PRMODE, 1 << 4 | 1 << 6 | 1 << 9);  // texture, blending, context 2
    ch_fermer(c);
}

// The texture space is a circular queue: a texture that is requested and missing is copied after the others
// and evicts the oldest ones. Everything happens in the display list: what comes before is drawn before the copy.
#define PLACES 1024
static TextureFichier *presentes[PLACES];
static u32 premiere, derniere, base = P_TEXTURES * 32, tete = P_TEXTURES * 32;

static int chasser(u32 debut, u32 fin)
{
    TextureFichier *t = presentes[premiere % PLACES];
    if (premiere == derniere || t->vram >= fin || t->vram + t->blocs + 4 <= debut)
        return 0;
    t->vram = 0;
    premiere++;
    return 1;
}

static void loger(Chaine *c, TextureFichier *t)
{
    u32 n = t->blocs + 4;
    if (tete + n > 16384) {
        while (chasser(tete, 16384))
            ;
        tete = base;
    }
    while (chasser(tete, tete + n))
        ;
    if (derniere - premiere >= PLACES)
        chasser(0, 16384);
    t->vram = tete;
    presentes[derniere++ % PLACES] = t;
    tete += n;
    copier(c, t->vram, t->tbw, t->psm, t->largeur, t->hauteur, t->fichier + t->pixels, t->taille);
    copier(c, t->vram + t->blocs, 1, GS_PSM_32, 16, 16, t->fichier + t->palette, 1024);
    ch_ouvrir(c);
    ch_reg(c, GS_REG_TEXFLUSH, 0);
    ch_fermer(c);
    aff_mesures.copies += t->taille;
}

void aff_textures(TextureFichier *t, int n, const void *fichier)
{
    for (int i = 0; i < n; i++) {
        t[i].fichier = fichier;
        t[i].vram = 0;
    }
}

void aff_textures_vider(void)
{
    aff_attendre();
    while (chasser(0, 16384))
        ;
    premiere = derniere = 0;
    tete = base;
}

// The whole screen with this picture of the video memory, dot for dot
static void recopier(Chaine *c, int page, int psm, int x0, int y0)
{
    ch_reg(c, GS_REG_TEXFLUSH, 0);
    ch_reg(c, GS_REG_TEX0_1, GS_SET_TEX0(page * 32, LARGEUR / 64, psm, 10, 9, 0, 1, 0, 0, 0, 0, 0));
    ch_reg(c, GS_REG_TEX1_1, GS_SET_TEX1(1, 0, 0, 0, 0, 0, 0));
    ch_reg(c, GS_REG_CLAMP_1, 0);
    ch_reg(c, GS_REG_PRIM, GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    ch_reg(c, GS_REG_UV, GS_SET_UV(8, 8));
    ch_reg(c, GS_REG_XYZ2, GS_SET_XYZ(x0, y0, 0));
    ch_reg(c, GS_REG_UV, GS_SET_UV(LARGEUR * 16 + 8, HAUTEUR * 16 + 8));
    ch_reg(c, GS_REG_XYZ2, GS_SET_XYZ(x0 + LARGEUR * 16, y0 + HAUTEUR * 16, 0));
    ch_reg(c, GS_REG_TEX1_1, GS_SET_TEX1(1, 0, 1, 1, 0, 0, 0));
}

void aff_geler(void)
{
    base = P_TEXTURES * 32 + LARGEUR / 64 * (HAUTEUR / 64) * 32;     // in 16 bits, a page is 64 x 64 dots
    aff_textures_vider();
    Chaine *c = &chaines[courante];
    c->p = c->debut;
    ch_ouvrir(c);
    ch_reg(c, GS_REG_PRMODECONT, 1);
    ch_reg(c, GS_REG_FRAME_1, GS_SET_FRAME(P_TEXTURES, LARGEUR / 64, GS_PSM_16, 0));
    ch_reg(c, GS_REG_ZBUF_1, GS_SET_ZBUF(P_Z, GS_ZBUF_16S, 1));
    ch_reg(c, GS_REG_XYOFFSET_1, 0);
    ch_reg(c, GS_REG_SCISSOR_1, GS_SET_SCISSOR(0, LARGEUR - 1, 0, HAUTEUR - 1));
    ch_reg(c, GS_REG_TEST_1, GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    recopier(c, P_IMAGE(courante ^ 1), GS_PSM_32, 0, 0);
    ch_fermer(c);
    finir(c);
    envoyer(c);
    aff_attendre();
}

void aff_gele(Chaine *c)
{
    ch_ouvrir(c);
    recopier(c, P_TEXTURES, GS_PSM_16, X0, Y0);
    ch_fermer(c);
}

void aff_degeler(void)
{
    base = P_TEXTURES * 32;
    aff_textures_vider();
}

void aff_lier_texture(Chaine *c, TextureFichier *t)
{
    if (!t->vram)
        loger(c, t);
    ch_ouvrir(c);
    ch_reg(c, GS_REG_TEX0_1, GS_SET_TEX0(t->vram, t->tbw, t->psm, t->tw, t->th, 1, 0, t->vram + t->blocs, 0, 0, 0, 1));
    ch_fermer(c);
}

// Upload in squares of 16 x 16 pixels and GS settings taken from the mpeg example of the PS2SDK (samples/mpeg/mpeg.c), modified:
// (c) 2006-2007 Eugene Plotnikov <e-plotnikov@operamail.com>, Licenced under Academic Free License version 2.0 (licenses/AFL-2.0.txt)
void aff_lier_video(Chaine *c, const u8 *image)
{
    if (image) {
        ch_ouvrir(c);
        ch_reg(c, GS_REG_BITBLTBUF, GS_SET_BITBLTBUF(0, 0, 0, P_VIDEO * 32, 8, GS_PSM_32));
        ch_reg(c, GS_REG_TRXREG, GS_SET_TRXREG(16, 16));
        ch_fermer(c);
        for (int y = 0; y < VIDEO_H; y += 16)  // the IPU outputs squares of 16 x 16 pixels, row by row
            for (int x = 0; x < VIDEO_L; x += 16, image += 1024) {
                ch_tag(c, DMA_CNT, 4, 0, VIF_NOP, VIF_DIRECT(4));
                c->p->dw[0] = GIF_SET_TAG(2, 0, 0, 0, 0, 1);
                c->p->dw[1] = 0xE;
                c->p++;
                ch_reg(c, GS_REG_TRXPOS, GS_SET_TRXPOS(0, 0, x, y, 0));
                ch_reg(c, GS_REG_TRXDIR, 0);
                c->p->dw[0] = GIF_SET_TAG(64, 1, 0, 0, 2, 0);
                c->p->dw[1] = 0;
                c->p++;
                ch_tag(c, DMA_REF, 64, image, VIF_NOP, VIF_DIRECT(64));
            }
    }
    ch_ouvrir(c);
    if (image)
        ch_reg(c, GS_REG_TEXFLUSH, 0);
    ch_reg(c, GS_REG_TEX0_1, GS_SET_TEX0(P_VIDEO * 32, 8, GS_PSM_32, 9, 9, 0, 0, 0, 0, 0, 0, 0));
    ch_fermer(c);
}

u8 *aff_lire(void)
{
    aff_attendre();
    u8 *px = memalign(64, LARGEUR * HAUTEUR * 4);
    for (int y = 0; y < HAUTEUR; y += 64)  // the DMA counts on 16 bits
        ps2_screenshot(px + y * LARGEUR * 4, P_IMAGE(1 - courante) * 32, 0, y, LARGEUR, 64, GS_PSM_32);
    FlushCache(0);
    return px;
}

int aff_capture(const char *chemin)
{
    u32 taille = LARGEUR * HAUTEUR * 4;
    u8 *px = aff_lire();
    int f = open(chemin, O_CREAT | O_WRONLY | O_TRUNC, 0666);
    int n = f >= 0 ? write(f, px, taille) : -1;
    if (f >= 0)
        close(f);
    free(px);
    return n == (int)taille;
}
