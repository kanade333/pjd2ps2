// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The videos of the discs: made into JPEG images by outils/video_wii.py, decoded here one by one straight into textures; the graphics chip makes the colours.
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <gccore.h>
#include <asndlib.h>
#include "temps.h"
#include "jeu.h"
#include "disque.h"
#include "film.h"
#include "musique.h"
#include "sauvegarde.h"
enum { L = 480, H = 272, MORCEAU = 1 << 16, MORCEAUX = 32 };
typedef struct { u16 court[512]; u8 valeurs[256]; int fin[18], decale[17]; } Table;       // court: length << 8 | value, for the codes of 9 bits or less
static Table tables[4]; static u16 quant[4][64]; static const u8 *lu, *bout; static u32 bits; static int n_bits;
static const u8 zigzag[64] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
static inline void remplir(void)
{
    while (n_bits <= 24) { u32 o = 0; if (lu < bout) { o = *lu; if (o == 0xFF) { if (lu[1]) o = 0; else lu += 2; } else lu++; } bits |= o << (24 - n_bits); n_bits += 8; }   // a mark stops the reading: zeros after it
}
static inline int code(const Table *t)
{
    remplir(); int c = t->court[bits >> 23]; if (c) { bits <<= c >> 8; n_bits -= c >> 8; return c & 255; }
    u32 v = bits >> 16; for (int n = 10; n <= 16; n++) if ((int)v < t->fin[n]) { int q = (v >> (16 - n)) + t->decale[n]; bits <<= n; n_bits -= n; return t->valeurs[q & 255]; }
    return -1;
}
static inline int nombre_(int n) { if (!n) return 0; remplir(); int v = bits >> (32 - n); bits <<= n; n_bits -= n; return v >> (n - 1) ? v : v - (1 << n) + 1; }
static int table(const u8 *d, int reste)                 // DHT
{
    while (reste >= 17) {
        Table *t = &tables[(d[0] >> 4 & 1) << 1 | (d[0] & 1)]; memset(t, 0, sizeof *t); int c = 0, k = 0, total = 0; for (int n = 1; n <= 16; n++) total += d[n];
        if (total > 256 || reste < 17 + total) return -1;
        memcpy(t->valeurs, d + 17, total);
        for (int n = 1; n <= 16; n++) {
            t->decale[n] = k - c;
            for (int i = 0; i < d[n]; i++, c++, k++) if (n <= 9) for (int j = 0; j < 1 << (9 - n); j++) t->court[(c << (9 - n) | j) & 511] = n << 8 | t->valeurs[k];
            t->fin[n] = c << (16 - n); c <<= 1;
        }
        d += 17 + total; reste -= 17 + total;
    }
    return 0;
}
static inline u32 borne(int v) { return (u32)v > 255 ? (v < 0 ? 0 : 255) : v; }
#define F(x) ((int)((x) * 4096 + .5))
#define UN(a, b, c, d, e, f, g, h) \
    int p2 = c, p3 = g, p1 = (p2 + p3) * F(.5411961f), t2 = p1 - p3 * F(1.847759065f), t3 = p1 + p2 * F(.765366865f); p2 = a; p3 = e; int t0 = (p2 + p3) * 4096, t1 = (p2 - p3) * 4096; \
    int x0 = t0 + t3, x3 = t0 - t3, x1 = t1 + t2, x2 = t1 - t2; t0 = h; t1 = f; t2 = d; t3 = b; p3 = t0 + t2; int p4 = t1 + t3; p1 = t0 + t3; p2 = t1 + t2; int p5 = (p3 + p4) * F(1.175875602f); \
    t0 *= F(.298631336f); t1 *= F(2.053119869f); t2 *= F(3.072711026f); t3 *= F(1.501321110f); p1 = p5 - p1 * F(.899976223f); p2 = p5 - p2 * F(2.562915447f); p3 = -p3 * F(1.961570560f); p4 = -p4 * F(.390180644f); \
    t3 += p1 + p4; t2 += p2 + p3; t1 += p2 + p4; t0 += p1 + p3;
static void poser_bloc(int *b, u8 *haut, u8 *bas, int plat)       // inverse transform, into the two 8 x 4 tiles of the texture
{
    if (plat) { u32 v = borne(((b[0] + 4) >> 3) + 128); memset(haut, v, 32); memset(bas, v, 32); return; }
    for (int i = 0; i < 8; i++) {
        int *q = b + i; if (!(q[8] | q[16] | q[24] | q[32] | q[40] | q[48] | q[56])) { int v = q[0] * 4; for (int k = 0; k < 64; k += 8) q[k] = v; continue; }
        UN(q[0], q[8], q[16], q[24], q[32], q[40], q[48], q[56]) x0 += 512; x1 += 512; x2 += 512; x3 += 512;
        q[0] = (x0 + t3) >> 10; q[56] = (x0 - t3) >> 10; q[8] = (x1 + t2) >> 10; q[48] = (x1 - t2) >> 10; q[16] = (x2 + t1) >> 10; q[40] = (x2 - t1) >> 10; q[24] = (x3 + t0) >> 10; q[32] = (x3 - t0) >> 10;
    }
    for (int i = 0; i < 8; i++) {
        int *q = b + 8 * i; u32 *s = (u32 *)(i < 4 ? haut + 8 * i : bas + 8 * (i - 4));
        UN(q[0], q[1], q[2], q[3], q[4], q[5], q[6], q[7]) int z = 65536 + (128 << 17); x0 += z; x1 += z; x2 += z; x3 += z;
        s[0] = borne((x0 + t3) >> 17) << 24 | borne((x1 + t2) >> 17) << 16 | borne((x2 + t1) >> 17) << 8 | borne((x3 + t0) >> 17);
        s[1] = borne((x3 - t0) >> 17) << 24 | borne((x2 - t1) >> 17) << 16 | borne((x1 - t2) >> 17) << 8 | borne((x0 - t3) >> 17);
    }
}
static int image_jpeg(const u8 *d, u32 taille, u8 *plans[3])
{
    const u8 *z = d + taille; int q[3] = {0, 0, 0}, h[3] = {0, 0, 0}, reprise = 0; if (d[0] != 0xFF || d[1] != 0xD8) return -1; d += 2;
    for (;;) {
        if (d + 4 > z || d[0] != 0xFF) return -2;
        int m = d[1], n = d[2] << 8 | d[3]; const u8 *c = d + 4; if (d + 2 + n > z) return -3;
        if (m == 0xDB) for (const u8 *e = c; e + 65 <= d + 2 + n; e += 65) { if (e[0] > 3) return -4; for (int i = 0; i < 64; i++) quant[e[0]][i] = e[1 + i]; }
        else if (m == 0xC4) { if (table(c, n - 2)) return -5; }
        else if (m == 0xDD) reprise = c[0] << 8 | c[1];
        else if (m == 0xC0) { if ((c[1] << 8 | c[2]) != H || (c[3] << 8 | c[4]) != L || c[5] != 3 || c[7] != 0x22 || c[10] != 0x11 || c[13] != 0x11) return -6; for (int i = 0; i < 3; i++) q[i] = c[8 + 3 * i] & 3; }
        else if (m == 0xDA) { for (int i = 0; i < 3; i++) h[i] = c[2 + 2 * i] & 1; d += 2 + n; break; }
        d += 2 + n;
    }
    lu = d; bout = z; bits = n_bits = 0; int dc[3] = {0, 0, 0}, b[64], faits = 0;
    for (int my = 0; my < H / 16; my++) for (int mx = 0; mx < L / 16; mx++, faits++) {
        if (reprise && faits && !(faits % reprise)) { while (lu + 1 < bout && !(lu[0] == 0xFF && (lu[1] & 0xF8) == 0xD0)) lu++; lu += 2; bits = n_bits = 0; dc[0] = dc[1] = dc[2] = 0; }
        for (int k = 0; k < 6; k++) {
            int p = k < 4 ? 0 : k - 3, x = p ? mx : 2 * mx + (k & 1), y = p ? my : 2 * my + (k >> 1), l = p ? L / 16 : L / 8, dernier = 0; const u16 *u = quant[q[p]];
            memset(b, 0, sizeof b); int n = code(&tables[h[p]]); if (n < 0 || n > 11) return -7;
            dc[p] += nombre_(n); b[0] = dc[p] * u[0];
            for (int i = 1; i < 64; i++) { int r = code(&tables[2 | h[p]]); if (r < 0) return -8; int s = r & 15; i += r >> 4; if (!s) { if (r != 0xF0) break; continue; } if (i > 63) return -9; b[zigzag[i]] = nombre_(s) * u[i]; dernier = i; }
            u8 *t = plans[p] + (2 * y * l + x) * 32; poser_bloc(b, t, t + l * 32, !dernier);
        }
    }
    return 0;
}
static void montrer_image(GXTexObj *t)                   // Y + 1.402 V, Y - 0.344 U - 0.714 V, Y + 1.772 U
{
    static const struct { u8 carte, b, k, op; } e[6] = {{1, GX_CC_KONST, GX_TEV_KCSEL_K0, GX_TEV_ADD}, {1, GX_CC_KONST, GX_TEV_KCSEL_K1, GX_TEV_ADD}, {2, GX_CC_KONST, GX_TEV_KCSEL_K2, GX_TEV_ADD}, {2, GX_CC_KONST, GX_TEV_KCSEL_K3, GX_TEV_ADD}, {1, GX_CC_C1, 0, GX_TEV_SUB}, {2, GX_CC_C2, 0, GX_TEV_SUB}};
    a_plat(); GX_SetTevColorS10(GX_TEVREG0, (GXColorS10){-179, 135, -227, 255}); GX_SetTevColor(GX_TEVREG1, (GXColor){0, 88, 0, 255}); GX_SetTevColor(GX_TEVREG2, (GXColor){0, 182, 0, 255});
    GX_SetTevKColor(GX_KCOLOR0, (GXColor){0, 0, 255, 255}); GX_SetTevKColor(GX_KCOLOR1, (GXColor){0, 0, 197, 255}); GX_SetTevKColor(GX_KCOLOR2, (GXColor){255, 0, 0, 255}); GX_SetTevKColor(GX_KCOLOR3, (GXColor){103, 0, 0, 255});
    GX_SetNumTevStages(7); GX_SetNumTexGens(2); GX_SetTexCoordGen(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);      // two sizes of textures: two sets of coordinates
    for (int i = 0; i < 7; i++) {
        int s = GX_TEVSTAGE0 + i; GX_SetTevOrder(s, i < 6 ? GX_TEXCOORD1 : GX_TEXCOORD0, i < 6 ? GX_TEXMAP0 + e[i].carte : GX_TEXMAP0, GX_COLORNULL);
        GX_SetTevColorIn(s, GX_CC_ZERO, i < 6 ? e[i].b : GX_CC_ONE, GX_CC_TEXC, i ? GX_CC_CPREV : GX_CC_C0); GX_SetTevColorOp(s, i < 6 ? e[i].op : GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, i == 6, GX_TEVPREV);
        GX_SetTevAlphaIn(s, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_KONST); GX_SetTevAlphaOp(s, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); GX_SetTevKAlphaSel(s, GX_TEV_KASEL_1); if (i < 4) GX_SetTevKColorSel(s, e[i].k);
    }
    GX_InvalidateTexAll(); for (int i = 0; i < 3; i++) GX_LoadTexObj(&t[i], GX_TEXMAP0 + i);
    GX_Begin(GX_QUADS, GX_VTXFMT0, 4); for (int i = 0; i < 4; i++) { int x = i == 1 || i == 2, y = i > 1; GX_Position2f32(x * L, y * H); GX_Color1u32(0xFFFFFFFF); GX_TexCoord2f32(x, y); } GX_End();
    GX_SetNumTevStages(1); GX_SetNumTexGens(1); GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0); GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);
}
int film_vu = 1; static struct { u8 *son; u32 taille, lu, part; u64 ou; int n, rate; } pret; static Demande bouchee ATTRIBUTE_ALIGN(32);   // the first one is the opening of extend; part: asked for, not there yet
static int film_part(void) { int v = disque_venu(&bouchee); if (v > 0) pret.lu += pret.part; if (v) pret.part = 0; return v; }
void film_oublier(void) { if (pret.part) { disque_attendre(&bouchee); pret.part = 0; } free(pret.son); pret.son = NULL; }
void film_prevoir(int n)                                 // half a piece at each call, without waiting
{
    char f[16]; if (pret.son && pret.n != n) film_oublier(); if (pret.rate == n + 1) return;   // could not be read: film_jouer() tries again
    if (pret.part) { int v = film_part(); if (!v) return; if (v < 0) { film_oublier(); pret.rate = n + 1; return; } }
    if (!pret.son) { snprintf(f, sizeof f, "film_%d.adx", n); if (disque_ouvrir() < 0 || disque_trouver(f, &pret.ou, &pret.taille) || !(pret.son = memalign(32, pret.taille + 32))) return; pret.n = n; pret.lu = 0; }
    if (pret.lu < pret.taille && !disque_occupe()) { u32 k = pret.taille - pret.lu; k = k < MORCEAU / 2 ? (k + 31) & ~31u : MORCEAU / 2; pret.part = k; disque_demander(&bouchee, pret.son + pret.lu, k, pret.ou + pret.lu); }
}
static struct { u8 *tas; u32 *t; u64 ou; u32 taille, lus, part; int n, pas; } tot; static u8 tot_tete[32] ATTRIBUTE_ALIGN(32); static Demande tot_d ATTRIBUTE_ALIGN(32);   // the head of the film, its table, then its first pieces; pas: 0 nothing, 1 the head is asked for, 2 the table, 3 the pieces, -1 it cannot be done: film_jouer() reads everything itself
static u32 tot_table(void) { return (32 + 4 * (((u32 *)tot_tete)[1] + 1) + 31) & ~31u; }
static void tot_rendre(void) { free(tot.tas); free(tot.t); memset(&tot, 0, sizeof tot); tot.pas = -1; }
void film_avancer(int n)
{
    if (tot.pas < 0) return; if (tot.pas) { int v = disque_venu(&tot_d); if (tot.part || tot.pas < 3) { if (!v) return; if (v < 0) { tot_rendre(); return; } } if (tot.part) tot.lus++; tot.part = 0; }
    if (disque_occupe()) return; const u32 *e = (u32 *)tot_tete;
    if (!tot.pas) { char f[16]; snprintf(f, sizeof f, "film_%d.vid", n); if (disque_ouvrir() < 0 || disque_trouver(f, &tot.ou, &tot.taille)) { tot.pas = -1; return; } tot.n = n; tot.pas = 1; tot.lus = tot.part = 0; disque_demander(&tot_d, tot_tete, 32, tot.ou); return; }
    if (tot.pas == 1) { if (memcmp(tot_tete, "VID1", 4) || e[3] != L || e[4] != H || !(tot.t = memalign(32, tot_table()))) { tot_rendre(); return; } tot.pas = 2; disque_demander(&tot_d, tot.t, tot_table(), tot.ou); return; }
    if (tot.pas == 2) { if (!(tot.tas = memalign(32, MORCEAU * MORCEAUX))) { tot_rendre(); return; } tot.pas = 3; }
    if (tot.lus < 8 && tot.lus * MORCEAU < tot.taille) { u32 k = tot.taille - tot.lus * MORCEAU; tot.part = k < MORCEAU ? (k + 31) & ~31u : MORCEAU; disque_demander(&tot_d, tot.tas + tot.lus * MORCEAU, tot.part, tot.ou + tot.lus * MORCEAU); }
}
static int tot_prendre(int n)                             // 1: what has been read is good, and what was on its way has come
{
    if (tot.pas > 0 && (tot.part || tot.pas < 3)) { int v = disque_tenir(&tot_d); if (v < 0) tot_rendre(); else if (tot.part) { tot.lus++; tot.part = 0; } } if (tot.pas < 3 || tot.n != n) { tot_rendre(); tot.pas = 0; return 0; } return 1;
}
int film_jouer(int n)
{
    char f[16]; u64 ou; u32 taille, *t = NULL; u8 *tas = NULL, *une = NULL, *plans[3] = {NULL, NULL, NULL}; int r = -1, franc = blanc >= 1; static u8 tete[32] ATTRIBUTE_ALIGN(32); const u32 *e = (u32 *)tete;
    film_vu = n; son_musique(NULL); musique_fermer(); u64 entree = gettime(); int tenu = mallinfo().uordblks; (void)tenu; snprintf(f, sizeof f, "film_%d.vid", n); DIRE("page film %d\n", n);
    const int deja = tot_prendre(n); if (deja) { ou = tot.ou; taille = tot.taille; t = tot.t; tas = tot.tas; memcpy(tete, tot_tete, 32); tot.t = NULL; tot.tas = NULL; tot.pas = 0; }
    else if (disque_ouvrir() < 0 || disque_trouver(f, &ou, &taille) || disque_lire(tete, 32, ou) || memcmp(tete, "VID1", 4) || e[3] != L || e[4] != H) goto fin;
    u32 images = e[1], cadence = e[2], grande = e[5], m = (32 + 4 * (images + 1) + 31) & ~31u; r = -2; if (!deja && (!(t = memalign(32, m)) || disque_lire(t, m, ou))) goto fin;
    if (!deja) tas = memalign(32, MORCEAU * MORCEAUX); une = memalign(32, grande + 32); GXTexObj o[3];
    for (int i = 0; i < 3; i++) { int l = i ? L / 2 : L, h = i ? H / 2 : H; if (!(plans[i] = memalign(32, l * h))) goto fin; memset(plans[i], i ? 128 : 0, l * h); DCFlushRange(plans[i], l * h); GX_InitTexObj(&o[i], plans[i], l, h, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE); GX_InitTexObjLOD(&o[i], GX_LINEAR, GX_LINEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1); }
    f[7] = 'a'; f[8] = 'd'; f[9] = 'x'; if (!tas || !une) goto fin; if (pret.part) { disque_attendre(&bouchee); film_part(); }
    if (pret.son && pret.n == n) while (pret.lu < pret.taille) { u32 k = pret.taille - pret.lu; k = k < MORCEAU ? (k + 31) & ~31u : MORCEAU; if (disque_lire(pret.son + pret.lu, k, pret.ou + pret.lu)) break; pret.lu += k; }   // what is still missing
    if (pret.son && pret.n == n && pret.lu >= pret.taille) { musique_prendre(pret.son, pret.taille); pret.son = NULL; } else if (musique_ouvrir(f, 0, 0) || musique_finir()) goto fin;
    const u32 *place = t + 8; u32 debut = 0, lus = deja ? tot.lus : 0, vue = (u32)-1, sautees = 0, pire = 0; r = 0;                // pieces of the file: from debut to lus, in the heap
    while (lus < 8 && lus * MORCEAU < taille) { u32 k = taille - lus * MORCEAU; if (disque_lire(tas + lus % MORCEAUX * MORCEAU, k < MORCEAU ? (k + 31) & ~31u : MORCEAU, ou + lus * MORCEAU)) { r = -3; goto fin; } lus++; }
    while (franc && ticks_to_millisecs(gettime() - entree) < 420) { musique_remplir(); VIDEO_WaitVSync(); }
    if (!franc) while (ticks_to_millisecs(gettime() - derniere) < 330) VIDEO_WaitVSync();   // black before it, as long as in extend
    musique_lancer(0, 0, V_FILM); u64 d = gettime(), stop = 0; fondu = franc ? 0 : 13; blanc = 0; int sec = 0;
    for (;;) {
        musique_remplir(); lire_manettes(); if (!stop && (manette.menu & (A_OK | A_RETOUR | A_PAUSE | A_QUITTER) || manette_code(0))) { r = 1; stop = gettime(); } if (stop && ticks_to_millisecs(gettime() - stop) > (franc ? 285 : 330)) break;   // it goes on for a third of a second, then white and silence at once (extend)
        f32 s = ASND_GetTimerVoice(0) * 1e-3f, w = ticks_to_microsecs(gettime() - d) * 1e-6f; if (w > s + 1) s = w; u32 i = (u32)(s * cadence / 1000); if (i >= images) break;     // the sound leads
        if (i != vue) {
            u32 a = place[i] * 32, z = place[i + 1] * 32; debut = a / MORCEAU; if (lus < debut) lus = debut;
            while (lus * MORCEAU < taille && (lus * MORCEAU < z || lus < debut + MORCEAUX - 1)) {
                int presse = lus * MORCEAU < z; u32 k = taille - lus * MORCEAU; if (disque_lire(tas + lus % MORCEAUX * MORCEAU, k < MORCEAU ? (k + 31) & ~31u : MORCEAU, ou + lus * MORCEAU)) { r = -3; goto fin; }
                lus++; if (!presse) break;
            }
            if (z - a > grande) { r = -4; goto fin; }
            for (u32 p = a; p < z;) { u32 q = p % MORCEAU, k = MORCEAU - q; if (k > z - p) k = z - p; memcpy(une + p - a, tas + p / MORCEAU % MORCEAUX * MORCEAU + q, k); p += k; }
            u64 g = gettime(); int x = image_jpeg(une, z - a, plans); u32 us = ticks_to_microsecs(gettime() - g); if (us > pire) pire = us; if (x) DIRE("film image %u bad %d\n", (unsigned)i, x);
            for (int k = 0; k < 3; k++) DCFlushRange(plans[k], k ? L * H / 4 : L * H); if (vue != (u32)-1 && i > vue + 1) sautees += i - vue - 1; vue = i; (void)sautees;
        }
        montrer_image(o); if ((int)s != sec) { sec = s; if (sec % 10 == 0) DIRE("film %d: %d s, skipped %u, decoding %u us\n", n, sec, (unsigned)sautees, (unsigned)pire); } montrer();
    }
    if (franc || stop) { blanc = 1; montrer_image(o); montrer(); }
    DIRE("film %d over (%d): image %u of %u, skipped %u, decoding %u us\n", n, r, (unsigned)vue + 1, (unsigned)images, (unsigned)sautees, (unsigned)pire);
fin:
    musique_fermer(); GX_DrawDone(); for (int i = 0; i < 3; i++) free(plans[i]); free(une); free(tas); free(t); DIRE("film %d: %d bytes kept\n", n, (int)mallinfo().uordblks - tenu); derniere = depart = gettime(); if (r < 0) DIRE("film %d fails %d\n", n, r); return r;
}
