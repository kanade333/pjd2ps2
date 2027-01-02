// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// 2D drawing, files, text, help bar.
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <gccore.h>
#include <asndlib.h>
#include <ogc/conf.h>
#include "garde.h"
#include "temps.h"
#include "disque.h"
#include "scene.h"
#include "manettes.h"
#include "dualshock.h"
#include "ecran.h"
#include "accueil.h"
#include "sauvegarde.h"
#include "musique.h"
#include "maison.h"
void son_sortir(void);
int cadence = 60, pas60 = 1;
#ifndef FORMAT_LARGE                                        // -DFORMAT_LARGE=0: a 4:3 television, for the tests
#define FORMAT_LARGE (CONF_GetAspectRatio() == CONF_ASPECT_16_9)
#endif
Image poireau, medailles, fiche_img, fond, sprites, chiffres, notes_img, cadres, rangs, logo, police, touches_img, manettes_img, bilan, resultat, icones, modules_img, petits, vitrine, home_img, sombres, noms_img, signes_img, fiche2_img, fiche3_img;
GXRModeObj *mode; void *ecran[2]; int tampon, fondu, fondu_blanc; u64 depart, derniere; u32 retards, travail_max;
f32 blanc, vu_liste = 1, vu_boite = 1; int vu_sous = 1, ombre_texte = 1; static f32 force_ = 1; static int blanc_n = BLANC; void (*pendant)(void);

void *charger(const char *nom, u32 *t)
{
    u64 ou; u32 n; if (disque_ouvrir() < 0 || disque_trouver(nom, &ou, &n)) return NULL;
    const u32 m = (n + 31) & ~31u, k = 1 << 18; u8 *p = memalign(32, m); if (!p) return NULL;
    for (u32 i = 0; i < m; i += k) if (disque_lire(p + i, m - i < k ? m - i : k, ou + i)) { free(p); return NULL; }
    if (t) *t = n;
    return p;
}
static void objet(Image *i, u32 *p)
{
    static const u8 f[3] = {GX_TF_RGBA8, GX_TF_RGB565, GX_TF_IA8};
    i->l = p[0]; i->h = p[1]; GX_InitTexObj(&i->o, p + 8, p[0], p[1], f[p[2] < 3 ? p[2] : 0], GX_CLAMP, GX_CLAMP, GX_FALSE);
    GX_InitTexObjLOD(&i->o, GX_LINEAR, GX_LINEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1);
}
int image(Image *i, const char *nom) { u32 *p = charger(nom, NULL); if (!p) return -1; objet(i, p); GX_InvalidateTexAll(); return 0; }   // the graphics chip keeps pictures by their place, and this place may have held another one
int image_relire(Image *i, const char *nom)
{
    void *vieux = i->l ? MEM_PHYSICAL_TO_K0(GX_GetTexObjData(&i->o)) : NULL; if (vieux) { GX_DrawDone(); free((u8 *)vieux - 32); i->l = 0; }
    return image(i, nom);
}
static struct { u8 *p; u32 t, lu, part; u64 ou; } avance; static Demande morceau_ ATTRIBUTE_ALIGN(32);
void image_prevoir(const char *nom)
{
    if (avance.part) disque_attendre(&morceau_); free(avance.p); memset(&avance, 0, sizeof avance); u32 n; if (disque_trouver(nom, &avance.ou, &n)) return; avance.t = (n + 31) & ~31u; avance.p = memalign(32, avance.t);
}
int image_avancer(void)                                  // 1 = it is there
{
    if (!avance.p) return 0; if (avance.part) { int v = disque_venu(&morceau_); if (!v) return 0; if (v > 0) avance.lu += avance.part; avance.part = 0; }
    if (avance.lu >= avance.t) return 1; if (disque_occupe()) return 0; u32 k = avance.t - avance.lu; avance.part = k < 1 << 16 ? k : 1 << 16; disque_demander(&morceau_, avance.p + avance.lu, avance.part, avance.ou + avance.lu); return 0;
}
int image_prevue(Image *i)                               // what is still missing is read now
{
    if (!avance.p) return -1; if (avance.part) { if (disque_tenir(&morceau_) > 0) avance.lu += avance.part; avance.part = 0; }
    int r = avance.lu < avance.t && disque_lire(avance.p + avance.lu, avance.t - avance.lu, avance.ou + avance.lu); if (r) free(avance.p); else { image_rendre(i); objet(i, (u32 *)avance.p); GX_InvalidateTexAll(); } avance.p = NULL; return r;
}
void image_rendre(Image *i) { if (!i->l) return; GX_DrawDone(); free((u8 *)MEM_PHYSICAL_TO_K0(GX_GetTexObjData(&i->o)) - 32); i->l = 0; GX_InvalidateTexAll(); }
int images_charger(void)
{
    return image(&poireau, "pointeur.tex") | image(&medailles, "medailles.tex") | image(&fiche_img, "fiche.tex") | image(&sprites, "sprites.tex") | image(&chiffres, "chiffres.tex") | image(&notes_img, "notes.tex") | image(&cadres, "cadres.tex") | image(&rangs, "rangs.tex") | image(&logo, "logo.tex") | image(&touches_img, "touches.tex")
        | image(&manettes_img, "manettes.tex") | image(&bilan, "bilan.tex") | image(&resultat, "resultat.tex") | image(&icones, "icones.tex") | image(&modules_img, "modules.tex")
        | image(&vitrine, "vitrine.tex") | image(&home_img, "boites.tex") | image(&sombres, "sombres.tex") | image(&noms_img, "noms.tex") | image(&signes_img, "signes.tex") | image(&fiche2_img, "fiche2.tex") | image(&fiche3_img, "fiche3.tex");
}
void a_plat(void)
{
    if (scene_en_attente()) scene_transparents(1);      // the lace of a character drawn over a page
    scene_reglages_miku(); Mtx44 p; guOrtho(p, 0, 272, 0, 480, 0, 1); GX_LoadProjectionMtx(p, GX_ORTHOGRAPHIC);
    Mtx m; guMtxIdentity(m); GX_LoadPosMtxImm(m, GX_PNMTX0); GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
}
static f32 vue_x, vue_y, vue_l, vue_h;
void ecran_profondeur(f32 l) { GX_SetViewport(vue_x, vue_y, vue_l, vue_h, l < 1 ? 0 : .01f, l); }
void ecran_couper(f32 y, f32 h) { int a = vue_y + y * vue_h / 272, b = ceilf(vue_y + (y + h) * vue_h / 272), x = vue_x; if (a < 0) a = 0; if (b > mode->efbHeight) b = mode->efbHeight; GX_SetScissor(x, a, (int)ceilf(vue_x + vue_l) - x, b - a); }
void ecran_taille(void)
{
    f32 h = FORMAT_LARGE ? mode->efbHeight : mode->efbHeight * 0.7556f;                       // 480 x 272 on a 16:9 or a 4:3 screen
    vue_l = mode->fbWidth * (100 - s_.accueil.moins_large) / 100.f; vue_h = h * (100 - s_.accueil.moins_haut) / 100.f; vue_x = (mode->fbWidth - vue_l) / 2; vue_y = (mode->efbHeight - vue_h) / 2;
    GX_SetViewport(vue_x, vue_y, vue_l, vue_h, 0, 1); ecran_couper(0, 272);
}
void video(void)
{
    static u8 fifo[256 * 1024] ATTRIBUTE_ALIGN(32);
    static GXRModeObj large; large = *VIDEO_GetPreferredMode(NULL); large.viWidth = 704; large.viXOrigin = (720 - 704) / 2; mode = &large; cadence = mode->viTVMode >> 2 == VI_PAL || mode->viTVMode >> 2 == VI_DEBUG_PAL ? 50 : 60;   // the 640 points cover the whole width of a picture; the modes of libogc leave a tenth black, and it looks stretched upwards
    for (int i = 0; i < 2; i++) { ecran[i] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(mode)); VIDEO_ClearFrameBuffer(mode, ecran[i], COLOR_BLACK); }
    VIDEO_Configure(mode); VIDEO_SetNextFramebuffer(ecran[0]); VIDEO_SetBlack(false); VIDEO_Flush(); VIDEO_WaitVSync();
    if (mode->viTVMode & VI_NON_INTERLACE) VIDEO_WaitVSync();
    GX_Init(fifo, sizeof fifo); GX_SetCopyClear((GXColor){0, 0, 0, 255}, GX_MAX_Z24);
    GX_SetDispCopySrc(0, 0, mode->fbWidth, mode->efbHeight);
    u32 h = GX_SetDispCopyYScale(GX_GetYScaleFactor(mode->efbHeight, mode->xfbHeight)); GX_SetDispCopyDst(mode->fbWidth, h);
    GX_SetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter); GX_SetFieldMode(mode->field_rendering, mode->viHeight == 2 * mode->xfbHeight ? GX_ENABLE : GX_DISABLE);
    ecran_taille(); depart = derniere = gettime();
    a_plat();
    GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_DIRECT); GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT); GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0); GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GX_SetNumChans(1); GX_SetNumTexGens(1); GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY); GX_SetNumTevStages(1);
    GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
    GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE); GX_SetCullMode(GX_CULL_NONE); GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GX_SetAlphaUpdate(GX_FALSE); GX_InvVtxCache(); GX_InvalidateTexAll();
}
// The loading dots: nine, a ball goes to and fro and leaves a trail. The program is busy with the disc: each read gives them a turn.
static struct { int la, n, monte, plein, vient; Image *im; u64 d; } attend; static void envoyer(void);
static int tete(int n) { n = (n % 20 + 20) % 20; return n < 3 ? 0 : n < 10 ? n - 2 : n < 13 ? 8 : 20 - n; }   // a tenth of a second each: three at both ends
static void attente_dessiner(int n, int blanc)
{
    a_plat(); if (attend.im) poser(attend.im, 0, 0, attend.im->l, attend.im->h, 240, 136, 480, 272, 0xFFFFFFFF); else rectangle(0, 0, 480, 272, 0x000000FF);
    for (int i = 0; i < 9; i++) { int t = 0; for (int a = 2; a >= 0; a--) if (tete(n - a) == i) t = 3 - a; poser(&petits, 212 + 10 * t, 0, 10, 10, 402 + 9 * i, 265, 10, 10, 0xFFFFFFFF); }
    if (blanc) rectangle(0, 0, 480, 272, 0xFFFFFF00 | blanc);
}
static void attente_image(int n, int blanc) { attente_dessiner(n, blanc); envoyer(); }
static int points_la(void) { return 2 + ticks_to_millisecs(gettime() - attend.d) / 100; }
static volatile int bouton_console;                      // 1 Reset, 2 Power: known from an interrupt, only noted there
static void b_reset(u32 irq, void *ctx) { bouton_console = 1; }
static void b_power(void) { bouton_console = 2; }
void boutons_console(void) { SYS_SetResetCallback(b_reset); SYS_SetPowerCallback(b_power); }   // the button of a Wii Remote comes here too
void quitter_console(int ou)                             // leaves the game, everything saved
{
    static int dedans; if (dedans++) return; VIDEO_SetBlack(true); VIDEO_Flush(); sauvegarde_ecrire(); sauvegarde_attendre(); garde_proteger(sauvegarde_la); dualshock_fin(); ASND_Pause(1); ASND_End(); VIDEO_WaitVSync(); SYS_ResetSystem(ou, 0, 0); exit(0);   // a console without a menu comes back from there
}
void boutons_voir(void) { int b = bouton_console; if (!b) return; bouton_console = 0; SYS_Report("BUTTON %s\n", b == 2 ? "Power" : "Reset"); quitter_console(b == 2 ? SYS_POWEROFF : SYS_RETURNTOMENU); }
void attente(Image *im) { vu_liste = vu_boite = vu_sous = 1; attend.im = im; attend.monte = BLANC; attend.plein = 8; attend.n = 2; attend.d = gettime(); fondu = fondu_blanc = 0; blanc = 0; opacite(1); for (int n = IM(attend.vient), i = n; i > 0; i--) { attente_image(points_la(), 255 * i / n); VIDEO_WaitVSync(); } attend.vient = 0; attente_image(points_la(), 0); VIDEO_WaitVSync(); attend.la = 1; }
int attente_la(void) { return attend.la; }
void attente_fondre(int n, int plein) { attend.monte = n; attend.plein = plein; }
void attente_venir(int n) { attend.vient = n; }
void attente_tenir(f32 s) { while (attend.la && ticks_to_millisecs(gettime() - attend.d) < s * 1000) { VIDEO_WaitVSync(); musique_remplir(); attente_tour(); } }
static void points_directs(int n)                        // a page has been waiting for three seconds, for a hard disk that wakes up: the dots come over it, and nothing else. Written in the picture that is on the screen, by the processor alone: the graphics chip may be in the middle of the next one
{
    static u32 dessous[36][64]; static u64 de; const int neuf = de != derniere; de = derniere;   // what the picture has there: the dots of before go away
    const f32 ex = vue_l / 480, ey = vue_h / 272 * mode->xfbHeight / mode->efbHeight, y0 = vue_y * mode->xfbHeight / mode->efbHeight; int c[9]; for (int i = 0; i < 9; i++) { c[i] = 0; for (int a = 2; a >= 0; a--) if (tete(n - a) == i) c[i] = 3 - a; }
    const int ya = y0 + 258 * ey, xa = (int)(vue_x + 394 * ex) / 2;
    for (int y = ya; y < (int)(y0 + 272 * ey) && y < mode->xfbHeight && y < ya + 36; y++) {
        u32 *p = (u32 *)ecran[tampon] + y * (mode->fbWidth / 2); const f32 v = (y + .5f - y0) / ey - 265;
        for (int x = xa; x < (int)(vue_x + 480 * ex) / 2 && x < xa + 64; x++) {
            u32 *q = &dessous[y - ya][x - xa]; if (neuf) *q = p[x]; const f32 u = (2 * x + 1 - vue_x) / ex - 402; const int i = (int)floorf(u / 9 + .5f); if (i < 0 || i > 8) continue;
            f32 d = 2.4f + .6f * c[i] + .5f - sqrtf((u - 9 * i) * (u - 9 * i) + v * v); d = d < 0 ? 0 : d > 1 ? 1 : d; const int g = 74 + 48 * c[i], fin = (*q >> 24) > 128 ? 235 - g : 16 + g; u32 z = 0;   // dark dots over a white page
            for (int b = 0; b < 4; b++) { const int s = 24 - 8 * b, a = *q >> s & 255; z |= (u32)(a + (int)(((b & 1 ? 128 : fin) - a) * d)) << s; } p[x] = z;
        }
    }
}
void sortir_du_blanc(int plein, int n) { blanc = 0; blanc_n = IM(n); fondu_blanc = IM(plein) + blanc_n; aide_neuve(); }
enum { SOMMEIL = 30 };                                    // tenths of a second without a new image
void attente_points(void) { boutons_voir(); static int vu; int n = ticks_to_millisecs(gettime() - derniere) / 100; if (!attend.la && n > SOMMEIL && n != vu) points_directs((vu = n) - SOMMEIL + 1); }
void attente_tour(void)
{
    boutons_voir(); musique_tour(); const int maison = manettes_guetter(0) && maison_prete(); int n = points_la();
    if (!attend.la) {                                    // HOME waits for the next picture: this one may be half drawn
        static int dedans, vu; if (pendant) { if (!dedans && ticks_to_microsecs(gettime() - derniere) > 12000) { dedans = 1; pendant(); dedans = 0; } return; }
        n = ticks_to_millisecs(gettime() - derniere) / 100; if (n > SOMMEIL && n != vu) points_directs((vu = n) - SOMMEIL + 1); return;
    }
    if (maison) { attente_dessiner(n, 0); photo_prendre(); envoyer(); VIDEO_WaitVSync(); maison_ouvrir(); attend.n = -1; }   // HOME works there too
    if (n == attend.n) return;
    attend.n = n; attente_image(n, 0);
}
static void envoyer(void)
{
    GX_DrawDone(); tampon ^= 1; GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE); GX_CopyDisp(ecran[tampon], GX_TRUE); GX_DrawDone(); GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    VIDEO_SetNextFramebuffer(ecran[tampon]); VIDEO_Flush();
}
static u32 numero_;                                       // of the image that is being drawn
static Image photo; static void *photo_;                  // what was on the screen when the HOME menu came
void photo_prendre(void)
{
    const u16 l = mode->fbWidth, h = mode->efbHeight; const u32 t = GX_GetTexBufferSize(l, h, GX_TF_RGB565, GX_FALSE, 0); photo_rendre(); if (!(photo_ = memalign(32, t))) return; DCInvalidateRange(photo_, t);
    GX_DrawDone(); GX_SetCopyFilter(GX_FALSE, NULL, GX_FALSE, NULL); GX_SetTexCopySrc(0, 0, l, h); GX_SetTexCopyDst(l, h, GX_TF_RGB565, GX_FALSE); GX_CopyTex(photo_, GX_FALSE); GX_PixModeSync(); GX_DrawDone(); GX_SetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter); GX_InvalidateTexAll();
    GX_InitTexObj(&photo.o, photo_, l, h, GX_TF_RGB565, GX_CLAMP, GX_CLAMP, GX_FALSE); GX_InitTexObjLOD(&photo.o, GX_NEAR, GX_NEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1); photo.l = l; photo.h = h;
}
void photo_poser(void) { if (photo.l) poser(&photo, vue_x, vue_y, vue_l, vue_h, 240, 136, 480, 272, 0xFFFFFFFF); else rectangle(0, 0, 480, 272, 255); }   // dot for dot
void photo_rendre(void) { if (!photo_) return; GX_DrawDone(); free(photo_); photo_ = NULL; photo.l = 0; GX_InvalidateTexAll(); }
void montrer_seule(void) { boutons_voir(); envoyer(); VIDEO_WaitVSync(); }
void montrer(void)
{
    boutons_voir();
    if (attend.la) {                                     // the first image of the new page: the picture goes to white and stays so for a moment, the page comes out of it from the next one
        attend.la = 0; if (attend.im && !fondu_blanc) { for (int m = IM(attend.monte), i = 1; i <= m + IM(attend.plein); i++) { musique_remplir(); attente_image(points_la(), i < m ? i * 255 / m : 255); VIDEO_WaitVSync(); } fondu = 0; sortir_du_blanc(0, BLANC); depart = derniere = gettime(); son_sortir(); return; }
    }
    opacite(1); if (fondu_blanc > 0 || blanc > 0) { f32 b = fondu_blanc > 0 ? (f32)fondu_blanc-- / blanc_n : 0; if (!fondu_blanc) blanc_n = BLANC; if (blanc > b) b = blanc; rectangle(0, 0, 480, 272, 0xFFFFFF00 | (int)(255 * (b < 1 ? b : 1))); }
    if (fondu > 0) { rectangle(0, 0, 480, 272, fondu * 20 > 255 ? 255 : fondu * 20); fondu -= pas60; }
    GX_DrawDone(); u32 w = ticks_to_microsecs(gettime() - depart); if (w > travail_max) travail_max = w; if (!manettes_lues) manettes_guetter(1); manettes_lues = 0; const int maison = manette.maison && maison_prete(); if (maison) photo_prendre(); envoyer(); VIDEO_WaitVSync();
    depart = gettime(); if (ticks_to_microsecs(depart - derniere) > 25000) retards++;
    static int reste; reste += 60; pas60 = reste / cadence; reste %= cadence;
    derniere = depart; if (fondu_blanc <= blanc_n && blanc < 1) son_sortir();   // the white goes: the music that waits for it
    if (maison) { maison_ouvrir(); depart = derniere = gettime(); } manette.maison = 0; numero_++;
}
void opacite(f32 a) { force_ = a < 0 ? 0 : a > 1 ? 1 : a; }
static void sommet(f32 x, f32 y, u32 c, f32 u, f32 v) { if (force_ < 1) c = (c & ~255u) | (u32)((c & 255) * force_); GX_Position2f32(x, y); GX_Color1u32(c); GX_TexCoord2f32(u, v); }
static int forme_;
void poser(Image *i, f32 sx, f32 sy, f32 sl, f32 sh, f32 x, f32 y, f32 l, f32 h, u32 c)
{
    if (!i->l) return; GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE); if (forme_) GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC); GX_LoadTexObj(&i->o, GX_TEXMAP0);
    f32 u = sx / i->l, v = sy / i->h, p = (sx + sl) / i->l, q = (sy + sh) / i->h; l /= 2; h /= 2;
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4); sommet(x - l, y - h, c, u, v); sommet(x + l, y - h, c, p, v); sommet(x + l, y + h, c, p, q); sommet(x - l, y + h, c, u, q); GX_End();
}
void poser_forme(Image *i, f32 sx, f32 sy, f32 sl, f32 sh, f32 x, f32 y, f32 l, f32 h, u32 c) { forme_ = 1; poser(i, sx, sy, sl, sh, x, y, l, h, c); forme_ = 0; }
void poser_tourne(Image *i, f32 sx, f32 sy, f32 sl, f32 sh, f32 x, f32 y, f32 l, f32 h, f32 angle, u32 c)
{
    if (!i->l) return; GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE); GX_LoadTexObj(&i->o, GX_TEXMAP0);
    f32 u = sx / i->l, v = sy / i->h, p = (sx + sl) / i->l, q = (sy + sh) / i->h, s = sinf(angle), k = cosf(angle); l /= 2; h /= 2;
    f32 ax = l * k, ay = l * s, bx = -h * s, by = h * k; GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
    sommet(x - ax - bx, y - ay - by, c, u, v); sommet(x + ax - bx, y + ay - by, c, p, v); sommet(x + ax + bx, y + ay + by, c, p, q); sommet(x - ax + bx, y - ay + by, c, u, q); GX_End();
}
void ruban(const f32 (*p)[2], int n, f32 large, f32 cote, u32 c0, u32 c1)
{
    if (n < 2) return;
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR); GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT0, 2 * n);
    for (int i = 0; i < n; i++) {
        const f32 *a = p[i ? i - 1 : 0], *b = p[i < n - 1 ? i + 1 : i]; f32 dx = b[0] - a[0], dy = b[1] - a[1], d = sqrtf(dx * dx + dy * dy), f = (f32)i / (n - 1), e = cote * sinf(f * 3.14159f); if (d < .001f) d = 1;
        f32 nx = -dy / d, ny = dx / d; u32 c = 0; for (int k = 0; k < 32; k += 8) c |= (u32)((c0 >> k & 255) * (1 - f) + (c1 >> k & 255) * f) << k;
        sommet(p[i][0] + nx * (e + large / 2), p[i][1] + ny * (e + large / 2), c, 0, 0); sommet(p[i][0] + nx * (e - large / 2), p[i][1] + ny * (e - large / 2), c, 0, 0);
    }
    GX_End();
}
void bandeau(Image *i, const Point *p, int n)
{
    if (!i->l) return; GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE); GX_LoadTexObj(&i->o, GX_TEXMAP0); GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT0, n); for (; n--; p++) sommet(p->x, p->y, p->c, p->u / i->l, p->v / i->h); GX_End();
}
void rectangle(f32 x, f32 y, f32 l, f32 h, u32 c)
{
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4); sommet(x, y, c, 0, 0); sommet(x + l, y, c, 0, 0); sommet(x + l, y + h, c, 0, 0); sommet(x, y + h, c, 0, 0); GX_End();
}
void arc(f32 x, f32 y, f32 r, f32 part, f32 large, u32 c)            // clock hand / progress ring
{
    if (part <= 0) return;
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR); GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT0, 66);
    for (int i = 0; i <= 32; i++) { f32 a = part * i / 32 * 6.2831853f, s = sinf(a), k = -cosf(a); sommet(x + s * r, y + k * r, c, 0, 0); sommet(x + s * (r + large), y + k * (r + large), c, 0, 0); }
    GX_End();
}
void nombre(int v, int cases, f32 x, f32 y, int petit)               // right edge on x. petit: 0 score, 1 combo, 2 chance time
{
    static const struct { u8 l, h, sy; f32 pas; } n[3] = {{18, 18, 21, 13.5f}, {12, 18, 0, 11}, {13, 14, 41, 11}};
    for (int i = 0; i < cases || v; i++, v /= 10) {
        int d = v % 10; poser(&chiffres, d ? (d - 1) * n[petit].l : 9 * n[petit].l, n[petit].sy, n[petit].l, n[petit].h, x - n[petit].l / 2.0f - i * n[petit].pas, y, n[petit].l, n[petit].h, 0xFFFFFFFF);
        if (v < 10 && i + 1 >= cases) break;
    }
}
void chiffres_jeu(int genre, int v, f32 x, f32 y, u32 c)
{
    static const struct { u8 l, h, sy, pas; } n[3] = {{12, 18, 0, 8}, {13, 14, 41, 12}, {15, 14, 57, 10}}; char s[12]; snprintf(s, sizeof s, genre == 2 ? "+%d" : "%d", v);
    for (const char *p = s; *p; p++, x += n[genre].pas) { int d = *p - '0', k = genre == 2 ? *p == '+' ? 0 : d ? d : 10 : d ? d - 1 : 9; coin(&chiffres, k * n[genre].l, n[genre].sy, n[genre].l, n[genre].h, x, y, c); }
}
void tranches(int sx, int sy, int sl, int sh, int bx, int by, f32 x, f32 y, f32 l, f32 h, u32 c)   // frame whose corners keep their size
{
    f32 u[4] = {0, bx, sl - bx, sl}, v[4] = {0, by, sh - by, sh}, a[4] = {0, bx, l - bx, l}, b[4] = {0, by, h - by, h};
    for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) if (v[j + 1] > v[j] && b[j + 1] > b[j])
        poser(&cadres, sx + u[i], sy + v[j], u[i + 1] - u[i], v[j + 1] - v[j], x + (a[i] + a[i + 1]) / 2, y + (b[j] + b[j + 1]) / 2, a[i + 1] - a[i], b[j + 1] - b[j], c);
}
static f32 texte(int gras, f32 x, f32 y, f32 k, int cale, u32 c, int ombre, const char *s)
{
    f32 l = 0, H = hauteurs[gras] * k; for (const u8 *p = (u8 *)s; *p; p++) if (*p >= 32 && *p < 32 + N_ELEMENTS(lettres[0])) l += lettres[gras][*p - 32].pas * k;
    f32 q = cale ? x - (cale == 1 ? l / 2 : l) : x; if (k == 1) q = floorf(q + .5f);
    if (c & 255) for (int o = ombre > 0; o >= 0; o--) { f32 z = q + o; u32 t = o ? (c & 255) / (3 - ombre) : c; for (const u8 *p = (u8 *)s; *p; p++) if (*p >= 32 && *p < 32 + N_ELEMENTS(lettres[0])) {
        int i = *p - 32; f32 w = lettres[gras][i].l; if (*p != 32) poser(&police, lettres[gras][i].x, lettres[gras][i].y, w, hauteurs[gras], z + w * k / 2 - k, y + o, w * k, H, t); z += lettres[gras][i].pas * k; } }
    return l;
}
f32 ecrire(int gras, f32 x, f32 y, f32 h, int cale, u32 c, const char *f, ...)
{
    char s[160]; va_list a; va_start(a, f); vsnprintf(s, sizeof s, f, a); va_end(a);
    f32 k = gras ? 1 : h / 11.3f; if (k > .87f && k < 1.3f) k = 1;               // the letters are drawn as in the game, dot for dot: only the very small and the very big ones are not
    return texte(gras, x, y, k, cale, c, gras ? 0 : ombre_texte, s);
}
void touche_teinte(int t, f32 x, f32 y, f32 c, u32 teinte) { if (t >= 0) poser(&touches_img, t % 16 * 32, t / 16 * 32, 32, 32, x, y, c, c, teinte); }
void touche(int t, f32 x, f32 y, f32 c) { touche_teinte(t, x, y, c, 0xFFFFFFFF); }
void page(const char *titre)
{
    page_avec(titre, 0);
}
static char titre_[40]; static int plus_; int page_hote, page_points, page_nue_; static u32 points_;   // to draw the same page again, behind a question
void page_avec(const char *titre, int plus)
{
    if (titre) { snprintf(titre_, sizeof titre_, "%s", titre); plus_ = plus; page_hote = page_points = 0; }
    fond_vivant(plus_); if (!page_nue_) page_dessus();
}
void page_dessus(void)                                    // its band, its title and its points
{
    poser(&fond, 0, 0, 480, 20, 240, 10, 480, 20, 0xFFFFFFFF); if (titre_[0]) poser(&titre_img, 208, 0, 16, 16, 11, 9, 16, 16, 0xFFFFFFFF); ecrire(1, 24, 9, 13, 0, 0xDEFAFCFF, "%s", titre_); if (page_points) points_titre(points_);
}
void bande_titre(f32 l, f32 y)                                       // the band under the title of the page, for a text of this width
{
    l = l * 12.5f / 12 + .5f; coin(&cadres, 160, 200, 30, 13, 0, y, 0xFFFFFFFF); poser(&cadres, 190, 200, 14, 13, 30 + l / 2, y + 6.5f, l, 13, 0xFFFFFFFF); coin(&cadres, 204, 200, 38, 13, 30 + l, y, 0xFFFFFFFF);
}
void sous_titre(const char *t) { bande_titre(6 * strlen(t), 24); ombre_texte = 2; if (vu_sous) ecrire(0, 30, 28, 12, 0, 0xFFFFFFFF, "%s", t); ombre_texte = 1; }   // where we are in the page: the real games have two places for it
void sous_titre_jeu(const char *t) { bande_titre(6 * strlen(t), 25); ombre_texte = 2; if (vu_sous) ecrire(0, 36, 29, 12, 0, 0xFFFFFFFF, "%s", t); ombre_texte = 1; }
void texte_lignes(f32 x, f32 y, f32 h, f32 pas, u32 c, const char *t) { char b[96]; while (*t) { int n = strcspn(t, "\n"); snprintf(b, sizeof b, "%.*s", n, t); ecrire(0, x, y, h, 0, c, "%s", b); y += pas; t += n; if (*t) t++; } }
void texte_aide(const char *t)                    // the box on the right and its text, in the middle of its height
{
    int n = 1; for (const char *p = t; *p; p++) n += *p == '\n'; f32 f = force_; opacite(vu_boite); coin(&home_img, 331, 110, 181, 124, 288, 45, 0xFFFFFFFF); texte_lignes(306, 122 - 6 * n, 12, 12, 0xFFFFFFFF, t); opacite(f);
}
// --- the help bar: the picture of the game and its white signs; what does not fit goes by from right to left ---
f32 touche_jeu(int genre, int t, f32 x, f32 y, u32 c) { if (t < 0) return 0; coin(&signes_img, signes[genre][t].x, signes[genre][t].y, signes[genre][t].l, signes[genre][t].h, x, y, c); return signes[genre][t].l; }
static f32 barre_bas(void);                               // how low the bar still is
static f32 barre_un(const Aide *a, f32 x, int f)          // one sign, two dots and its text; f: how visible; -> its width
{
    int t = touche_de(manette.active, a->action), ou = a->texte[0] == '/'; f32 l = t < 0 ? 0 : signes[0][t].l + 5, y = f ? barre_bas() : 0; if (f && t >= 0) { touche_jeu(0, t, x, 259 + y, 0xFFFFFF00 | f); if (a->texte[0] && !ou) touche_jeu(0, T_POINTS, x + l - 4, 259 + y, 0xFFFFFF00 | f); }
    if (ou) return l - 18 + (t < 0 ? 0 : 1 + texte(0, x + l - 4, 264 + y, 1, 0, 0xDDDDDD00 | f, 0, "/"));   // this one / the next one
    if (!a->texte[0]) return l - 18;                         // two signs for one text: the next one comes right after
    return l + texte(0, x + l, 264 + y, 1, 0, 0xDDDDDD00 | f, 0, a->texte);
}
static void barre_ligne(const Aide *a, int n, f32 s, int f)
{
    const f32 vide = 105; f32 l = 15 * (n - 1); for (int i = 0; i < n; i++) l += barre_un(&a[i], 0, 0); int tourne = l > 454; f32 x = tourne ? 12 - fmodf(s * 60, l + vide) : 466 - l;   // vide: before it comes again, 88 to 123 dots in extend
    for (int k = 0; k <= tourne; k++, x += vide - 15) for (int i = 0; i < n; i++) x += (x < 480 ? barre_un(&a[i], x, f) : 0) + 15;
}
f32 aide_debut(const Aide *a, int n) { f32 l = 15 * (n - 1); for (int i = 0; i < n; i++) l += barre_un(&a[i], 0, 0); return 466 - l; }
static struct { Aide a[12]; int n, neuve, m; u64 d; u32 vue; } barre;   // the one on the screen, and since when. As in the game: the old one goes at once with its dark strip, the new one comes up from the edge of the screen in 12 images, its text gets clear from the 6th on, in 10
void aide_neuve(void) { barre.neuve = 1; }
void aide_meme(void) { barre.neuve = 0; }                 // a page that comes under the same title keeps the bar, if its text is the same
static f32 barre_age(void) { return ticks_to_microsecs(gettime() - barre.d) * 1e-6f; }
static f32 barre_bas(void) { return floorf(13 * powf(.6f, barre_age() * 30) + .5f); }   // 13 dots, then 8, 5, 3, 2, 1 at each picture of the game
static void aide_noter(const Aide *a, int n)
{
    barre.m = manette.active; if (n > 12) n = 12; int meme = n == barre.n && !barre.neuve; for (int i = 0; meme && i < n; i++) meme = a[i].action == barre.a[i].action && !strcmp(a[i].texte, barre.a[i].texte);
    if (!meme) { memcpy(barre.a, a, n * sizeof *a); barre.n = n; barre.d = gettime(); barre.neuve = 0; }
}
void aide_vite(const Aide *a, int n) { aide_noter(a, n); barre.d = gettime() - millisecs_to_ticks(1000); }   // this bar is there at once
const char *aide_de(u32 action) { if (barre.vue == numero_ && barre.m == manette.active) for (int i = 0; i < barre.n; i++) if (barre.a[i].action == action && barre.a[i].texte[0]) return barre.a[i].texte; return NULL; }
void aide_encore(void)                                    // the same as before: under a question, where another controller may have other buttons for it: then only the strip stays
{
    barre.vue = numero_;
    static u64 seul; f32 s = barre_age() - .1f; if (manette.branchees) seul = 0; else if (!seul) seul = gettime(); if (seul && gettime() - seul > millisecs_to_ticks(500)) { texte(0, 466, 264 + barre_bas(), 1, 2, 0xDDDDDDFF, 0, "Turn on a controller"); return; }
    if (barre.n && s > 0 && barre.m == manette.active) barre_ligne(barre.a, barre.n, s, s < 1 / 6.f ? (int)(255 * 6 * s) : 255);
}
Image *barre_autre; int barre_y;                          // the strip of another page: the editor has its own
void aide_fond(void) { coin(barre_autre ? barre_autre : &signes_img, 0, barre_autre ? barre_y : 0, 480, 18, 0, 254 + barre_bas(), 0xFFFFFFFF); }
void aide_nue(const Aide *a, int n) { aide_noter(a, n); aide_encore(); }
void aide(const Aide *a, int n) { aide_noter(a, n); aide_fond(); aide_encore(); }
void aide_part(const Aide *a, int n, f32 s)               // it goes away for s seconds: its strip slides out under the screen, the text gets clear where it is (extend, after the notice)
{
    static const u8 bas[8] = {0, 5, 10, 13, 15, 16, 17, 18}; int k = 1 + (int)(s * 30); aide_vite(a, n); if (k < 7) coin(&signes_img, 0, 0, 480, 18, 0, 254 + bas[k], 0xFFFFFFFF); if (k < 6) barre_ligne(a, n, 1, 255 * (6 - k) / 6);
}
// --- the window of the questions and of the messages: the page gets dark at once, a line grows from the middle, then it unfolds and its text comes; the same the other way round to close ---
static f32 TRAIT = .183f, PLI = .14f;                    // the line grows as fast for every window, and so does its height: a small one is there sooner
void fenetre_fermer(Fenetre *f) { f->ferme = 1; f->d = gettime(); }
int fenetre_prete(const Fenetre *f) { return !f->ferme && ticks_to_microsecs(gettime() - f->d) * 1e-6f >= TRAIT + PLI; }
static f32 oui_y;                                         // where the last window has its yes and no
f32 panneau_temps(f32 l, f32 h) { TRAIT = l / 1530; PLI = (h - 4) / 855; return TRAIT + PLI; }
f32 panneau_ouvre(f32 x, f32 y, f32 l, f32 h, f32 s)
{
    panneau_temps(l, h); if (s <= 0) return 0;
    if (s < TRAIT) {                                      // the top of the frame, flat
        f32 u = s / TRAIT; const f32 a[4] = {0, 60, l - 60, l}; static const u8 q[4] = {0, 60, 76, 136};
        for (int i = 0; i < 3; i++) poser(&cadres, q[i], 124, q[i + 1] - q[i], 16, x + l / 2 + ((a[i] + a[i + 1]) / 2 - l / 2) * u, y + ceilf(h / 2) + 1, (a[i + 1] - a[i]) * u, 8, 0xFFFFFFFF);
        x += l / 2; y += ceilf(h / 2) - 1; f32 g = x + (52 - l / 2) * u; rectangle(g, y, (l - 57) * u, 1, 0xA6D2E9FF); rectangle(g, y + 2, (l - 101) * u, 1, 0xA4CDDBFF); rectangle(x + (4 - l / 2) * u, y + 3, 48 * u, 1, 0xA3D1DFFF);   // its lines stay as bright as they are thin
        return 0;
    }
    f32 u = (s - TRAIT) / PLI; if (u > 1) u = 1; f32 H = 4 + (h - 4) * u; if (H < 29) H = 29; tranches(0, 124, 136, 108, 60, 14, x, y + floorf((h - H) / 2), l, H, 0xFFFFFFFF); return u;
}
f32 fenetre_cadre(const Fenetre *f, f32 large, int rangs, f32 *y)   // large: of its text; rangs: its lines, with the one of yes and no. -> how visible the text is (-1: closed), y: the middle of its first line
{
    int vide = rangs == 4 && !f->serre; oui_y = vide ? 169 : rangs > 3 ? 159 : 151;   // vide: an empty line before yes and no
    f32 s = ticks_to_microsecs(gettime() - f->d) * 1e-6f, l = f->l > 0 ? f->l : large + 32 < 158 ? 158 : large + 32, h = vide ? 145 : rangs > 3 ? 20 * rangs + 45 : f->serre == 2 ? 110 : 108; if (y) *y = vide ? 97 : rangs > 3 ? 137 - 10 * (rangs - 1) : 116;
    panneau_temps(l, h);
    if (f->ferme) { s = TRAIT + PLI - s; if (s < -.067f) return -1; } if (!f->clair) rectangle(0, 0, 480, 272, 0x000000AA); return panneau_ouvre(240 - l / 2, 136 - ceilf(h / 2), l, h, s);
}
void oui_non(int rangs, f32 a, const char *oui, const char *non)
{
    f32 y = oui_y; u32 c = 0xFFFFFF00 | (int)(255 * a); (void)rangs; if (a <= 0) return;
    touche_jeu(1, touche_de(manette.active, A_OK), 177, y, c); touche_jeu(1, T_POINTS, 192, y, c); if (oui[0] == 'Y') coin(&cadres, 186, 28, 62, 14, 199, y, c); else texte(0, 200, y + 7, 1, 0, c, 1, oui); touche_jeu(1, touche_de(manette.active, A_RETOUR), 248, y, c); touche_jeu(1, T_POINTS, 263, y, c); if (non[0] == 'N') coin(&cadres, 186, 42, 62, 14, 270, y, c); else texte(0, 271, y + 7, 1, 0, c, 1, non);
}
void panneau(f32 x, f32 y, f32 l, f32 h) { tranches(0, 124, 136, 108, 60, 46, x, y, l, h, 0xFFFFFFFF); }
void curseur_haut(f32 x, f32 y, f32 l, f32 h)              // the bar of the chosen line. Its light is full when the list opens, gone 0.6 s later, and so on, whatever line is chosen
{
    static u64 debut, vue; u64 t = gettime(); if (ticks_to_millisecs(t - vue) > 100) debut = t; vue = t; f32 u = fabsf(1 - ticks_to_millisecs(t - debut) % 1200 / 600.f);
    int b = l < 104 ? 10 : 52; tranches(136, 124, 120, 18, b, 6, x, y + 1, l, h, 0xFFFFFFFF); tranches(136, 142, 120, 18, b < 52 ? 20 : b, 6, x, y + 1, l, h, 0xFFFFFF00 | (int)(255 * u));
}
void curseur(f32 x, f32 y, f32 l) { curseur_haut(x, y, l, 18); }
void coin(Image *i, int sx, int sy, int l, int h, f32 x, f32 y, u32 c) { poser(i, sx, sy, l, h, x + l / 2.f, y + h / 2.f, l, h, c); }
void petit_nombre(int v, int cases, f32 x, f32 y, int grand, u32 c) { int l = grand ? 10 : 8, h = grand ? 16 : 14; f32 pas = grand ? 10 : 8; for (int i = 0; i < cases || v; i++, v /= 10) poser(&petits, v % 10 * l, grand ? 20 : 36, l, h, x - pas * (i + .5f), y, l, h, c); }
void points_titre(u32 p) { page_points = 1; points_ = p; poser(&petits, 120, 60, 30, 12, 393, 10, 30, 12, 0xDBFEFFFF); petit_nombre(p, 7, 476, 9, 1, 0xFFFFFFFF); }
static void bords(const u8 *a, f32 l, f32 *d, f32 *s)       // where the pieces of a frame begin, on the screen and in the picture; the last half point of each side keeps one colour: past it there is the edge of another frame
{
    f32 w = a[0] + a[1] + a[2], z[6] = {0, .5f, a[0], l - a[2], l - .5f, l}, t[6] = {.5f, .5f, a[0], w - a[2], w - .5f, w - .5f}; for (int i = 0; i < 6; i++) { d[i] = i < 5 && z[i] > l - .5f ? l - .5f : z[i]; s[i] = t[i] > w - .5f ? w - .5f : t[i]; }
}
void cadre(int sx, int sy, const u8 *a, const u8 *b, f32 x, f32 y, f32 l, f32 h, u32 c)
{
    f32 X[6], U[6], Y[6], V[6]; bords(a, l, X, U); bords(b, h, Y, V);
    for (int j = 0; j < 5; j++) for (int i = 0; i < 5; i++) if (X[i + 1] > X[i] && Y[j + 1] > Y[j]) poser(&cadres, sx + U[i], sy + V[j], U[i + 1] - U[i], V[j + 1] - V[j], x + (X[i] + X[i + 1]) / 2, y + (Y[j] + Y[j + 1]) / 2, X[i + 1] - X[i], Y[j + 1] - Y[j], c);
}
void sans_ombre(Image *i, int sx, int sy, int l, int h, f32 x, f32 y, f32 L, f32 H, u32 c)   // a text that is a picture, whose half shadow is in it: none, or all black, as ombre_texte says
{
    GX_SetNumTevStages(2); GX_SetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0); GX_SetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_RED); GX_SetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP1);   // the points of the shadow are the black ones
    GX_SetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV); GX_SetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); GX_SetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_APREV, GX_CA_TEXA, GX_CA_ZERO); GX_SetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    if (ombre_texte > 1) poser(i, sx, sy, l, h, x + 1, y + 1, L, H, c & 255); poser(i, sx, sy, l, h, x, y, L, H, c); GX_SetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0); GX_SetNumTevStages(1);
}
