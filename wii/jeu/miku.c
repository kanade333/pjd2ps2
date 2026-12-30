// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// A character: costume, skeleton, dance, face, hands, skinning by the processor, shadow. Rows, translation in the fourth.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "miku.h"
#include "scene.h"
#define M43 M44
typedef struct { u32 nom; s32 parent; f32 t[3]; } Os;
typedef struct { s32 os; f32 inv[4][4]; } Matrice;
typedef struct { s32 image; u32 debut, nombre, faces; } Lot;                       // faces: 2 = see-through
typedef struct { f32 p[3], uv[2]; u32 couleur; u8 m[4]; f32 poids[4]; } Sommet;
typedef struct { u32 genre, numero, n, ind, ecarts; } Cible;
typedef struct { s32 racine, tete; u32 n_os, n_mat, n_lots, n_som, n_ind, n_cibles, os, mat, lots, som, ind, cibles; } Entete;
typedef struct { u16 l, h; u32 ou, niveaux, libre; } Texture;
typedef struct { Entete *e; Os *os; Matrice *mat; Lot *lots; Sommet *som; u16 *ind; Cible *cib; f32 (*pos)[3]; s16 piste[64]; const u8 *images; int pas; M44 monde[64]; f32 q[64][4], q_avant[64][4], t[3], t_avant[3]; } Bloc;
struct Perso {
    u8 *f; Bloc b[2]; GXTexObj tex[24]; int n_images, boucle, pose; GXColor teinte; const u8 *joues; f32 taille, fondu, fondu_date; M44 origine; f32 cx, cz, vise, oeil[3], yeux[4];
    struct { int expression, main[2], bouche, regard; f32 bouche_date, bouche_duree, bouche_avant[8], regard_date, regard_duree, regard_force, regard_avant[4]; int ferme, bouge, vers, cligne; f32 yeux_date, yeux_duree, repos; u8 fixes, formes[4]; } v;
};
enum { FACE, SOURCILS, OEIL_G, OEIL_D, MAIN_G, MAIN_D };
// Faces 7, 8 and 12 to 21 are measured on the pictures of the editor of the game. Eyelids: 0 a little lowered, 1 closed in an arc, 2 squeezed, 3 wide open, 4 wink, 5 determined, 6 half closed, last column 16 closed. Eyebrows: 0 raised in the middle, 1 lower, 2 frown, 3 arch, 4, 5.
#define NEUTRE 19
static const struct { f32 o[8], s[6]; } FACES[23] = {
    [0] = {{.8f}, {1, 0, -.7f, .3f}}, [1] = {{0, 1.1f, 0, 0, 0, 0, 0, .05f}, {0, -.4f, -.4f, 1}}, [2] = {{0, 0, 1.1f}, {0, .8f, 1.1f, -.6f}}, [3] = {{0, 0, 0, 1.4f}, {0, -.5f, -.5f, 1.3f}}, [4] = {{0, 0, 0, .15f, 1.1f}, {-.6f, 0, -.2f, .9f, 1.1f}},
    [5] = {{0, 0, 0, 0, 0, 1}, {0, .5f, 1.2f, -.6f}}, [6] = {{.2f, .25f}, {0, -.2f, -.3f, .9f}}, [7] = {{.4f}, {.45f}}, [8] = {{.8f}, {.4f}}, [9] = {{1, 0, 0, 0, 0, 0, 0, .2f}, {0, -.3f, -.4f, 1}},
    [10] = {{.7f, 0, 0, 0, 0, .4f}, {0, .6f, .6f, -.2f}}, [11] = {{.2f, .1f}, {.4f, 0, -.5f, .7f}}, [12] = {{.5f}, {.4f}}, [13] = {{.65f, 0, 0, 0, 0, 0, .65f}, {.25f, 0, 0, .3f}}, [14] = {{0, 0, 0, 0, 0, 0, 0, 1.05f}, {0}}, [15] = {{1}, {0, .5f, 0, 0, 0, .2f}}, [16] = {{.7f, 0, 0, 0, 0, 0, 0, .5f}, {.6f, 1, .3f}},
    [17] = {{.8f}, {1}}, [18] = {{1.1f, 0, 0, 0, 0, 0, .6f, .08f}, {.95f, 0, 0, 0, 0, .08f}}, [20] = {{.3f}, {.25f, 0, 0, .3f}}, [21] = {{.3f}, {0, .4f, 0, 0, 0, .28f}} };
static const u8 REGARDS[9] = {1, 2, 4, 8, 1 | 4, 1 | 8, 2 | 4, 2 | 8, 0};
static u32 crc(const char *s) { u32 c = ~0u; for (; *s; s++) { c ^= (u8)*s; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); } return ~c; }
static void mul(M43 r, const f32 (*a)[4], const f32 (*b)[4])
{
    M43 t; for (int i = 0; i < 4; i++) { for (int j = 0; j < 3; j++) t[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + (i == 3 ? b[3][j] : 0); t[i][3] = i == 3; }
    memcpy(r, t, sizeof t);
}
Perso *perso_charger(const char *costume, void *(*lire)(const char *, u32 *))
{
    char nom[24]; snprintf(nom, sizeof nom, "s%s.per", costume); u8 *f = lire(nom, NULL); if (!f) return NULL;
    Perso *p = memalign(32, sizeof *p); if (!p) { free(f); return NULL; } memset(p, 0, sizeof *p); p->f = f; p->taille = 1; u32 n = ((u32 *)f)[2]; Texture *t = (Texture *)(f + ((u32 *)f)[3]); if (n > 24) n = 24;
    for (u32 i = 0; i < n; i++) { GX_InitTexObj(&p->tex[i], f + t[i].ou, t[i].l, t[i].h, GX_TF_RGBA8, GX_REPEAT, GX_REPEAT, t[i].niveaux > 0); GX_InitTexObjLOD(&p->tex[i], t[i].niveaux ? GX_LIN_MIP_LIN : GX_LINEAR, GX_LINEAR, 0, t[i].niveaux, -1, GX_FALSE, GX_FALSE, GX_ANISO_1); }
    for (int k = 0; k < 2; k++) {
        Bloc *b = &p->b[k]; Entete *e = b->e = (Entete *)(f + 32 + k * sizeof(Entete)); b->os = (Os *)(f + e->os); b->mat = (Matrice *)(f + e->mat); b->lots = (Lot *)(f + e->lots); b->som = (Sommet *)(f + e->som); b->ind = (u16 *)(f + e->ind); b->cib = (Cible *)(f + e->cibles);
        b->pos = memalign(32, 2 * e->n_som * 12);        // place of the vertices, then their base with the face on
    }
    if (!p->b[0].pos || !p->b[1].pos) { perso_liberer(p); return NULL; } f32 zero[3] = {0, 0, 0}; perso_placer(p, zero, 0); perso_visage_debut(p); GX_InvalidateTexAll(); return p;
}
void perso_liberer(Perso *p) { if (!p) return; free(p->b[0].pos); free(p->b[1].pos); free(p->f); free(p); }
void perso_danser(Perso *p, u8 *c, int partie, int boucle)
{
    if (!p || !c) return;
    const u32 *e = (u32 *)c, *noms = e + 16; u32 tout = 0; for (int i = 0; i < 7; i++) tout += e[3 + 2 * i];
    int a = 12 + 8 * e[0], h = 12 + 8 * e[1]; const u8 *d = (const u8 *)(noms + e[0] + e[1]);
    p->b[0].images = d + e[2 + 2 * partie] * a; p->b[1].images = d + tout * a + e[2 + 2 * partie] * h; p->b[0].pas = a; p->b[1].pas = h; p->n_images = e[3 + 2 * partie]; p->boucle = boucle;
    for (int k = 0; k < 2; k++) { Bloc *b = &p->b[k]; const u32 *l = k ? noms + e[0] : noms; for (u32 i = 0; i < b->e->n_os; i++) { b->piste[i] = -1; for (u32 j = 0; j < e[k]; j++) if (l[j] == b->os[i].nom) b->piste[i] = j; } }
}
void perso_fondre(Perso *p, f32 duree)
{
    if (!p || !p->pose || duree <= 0) return;
    for (int k = 0; k < 2; k++) { Bloc *b = &p->b[k]; memcpy(b->q_avant, b->q, sizeof b->q); memcpy(b->t_avant, b->t, sizeof b->t); } p->fondu = duree; p->fondu_date = -1;
}
void perso_visage_debut(Perso *p) { if (!p) return; memset(&p->v, 0, sizeof p->v); p->v.expression = NEUTRE; p->v.main[0] = p->v.main[1] = 2; p->v.bouche = p->v.regard = 8; p->v.cligne = 1; }
void perso_formes(Perso *p, const u8 *f) { if (!p) return; p->v.fixes = 1; memcpy(p->v.formes, f, 4); }
static f32 avance(f32 debut, f32 duree, f32 t) { f32 s = t - debut; return duree <= 0 || s >= duree ? 1 : s <= 0 ? 0 : s / duree; }
static void bouche(const Perso *p, f32 *r, f32 t) { f32 f = avance(p->v.bouche_date, p->v.bouche_duree, t); for (int i = 0; i < 8; i++) r[i] = p->v.bouche_avant[i] * (1 - f) + (i == p->v.bouche ? f : 0); }
static void regard(const Perso *p, f32 *r, f32 t) { f32 f = avance(p->v.regard_date, p->v.regard_duree, t); for (int i = 0; i < 4; i++) r[i] = p->v.regard_avant[i] * (1 - f) + (REGARDS[p->v.regard] >> i & 1 ? p->v.regard_force * f : 0); }
int perso_ordre(Perso *p, int code, const s32 *a, f32 t)
{
    if (!p) return 0;
    switch (code) {
    case 22: if (a[1] == p->v.expression || (u32)a[1] > 22) break; p->v.expression = a[1]; p->v.bouge = p->v.ferme = 0; p->v.repos = t; { const int ouverts = a[1] != 1 && a[1] != 2 && a[1] != 4; if (p->v.cligne == -2 || p->v.cligne == 3) p->v.cligne = ouverts ? 3 : -2; else if (p->v.cligne >= 0) p->v.cligne = ouverts; } break;
    case 18: p->v.bouge = 1; p->v.vers = a[1] == 1; p->v.yeux_date = t; p->v.yeux_duree = a[2] * .001f; if (p->v.cligne == 3) p->v.cligne = -2; else if (p->v.cligne > 0) p->v.cligne = 0; break;
    case 19: if (a[2] == p->v.bouche) break; bouche(p, p->v.bouche_avant, t); p->v.bouche = a[2]; p->v.bouche_date = t; p->v.bouche_duree = a[3] * .001f; break;
    case 21: if (a[1] == p->v.regard || (u32)a[1] > 8) break; regard(p, p->v.regard_avant, t); p->v.regard = a[1]; p->v.regard_date = t; p->v.regard_duree = a[2] * .001f; p->v.regard_force = a[3] * .001f; break;
    case 20: if ((u32)a[1] < 2) p->v.main[a[1]] = a[2]; break;
    case 100: p->v.cligne = a[1]; p->v.bouge = p->v.ferme = 0; p->v.repos = t; break;      // the level editor: blinks or not, eyes open; 2: the blinks of the menus; -1: never by itself (the clips of extend: their script has all the blinks); -2: those of 2nd: as in the menus, but only after an order 22, and until an order 18
    case 101: p->fondu = 0; break;                                                        // and no blend after a jump in time
    default: return 0;
    }
    return 1;
}
static f32 fermeture(Perso *p, f32 t)
{
    f32 f = p->v.ferme; const f32 clin = .06f;
    if (p->v.bouge) { f32 a = avance(p->v.yeux_date, p->v.yeux_duree, t); f = p->v.vers ? a : 1 - a; if (a >= 1) { p->v.bouge = 0; p->v.ferme = p->v.vers; p->v.repos = t; if (!p->v.vers && !p->v.cligne) p->v.cligne = 1; } }
    if ((p->v.cligne == 2 || p->v.cligne == 3) && !p->v.ferme && !p->v.bouge) { f32 s = t - p->v.repos - 4.75f - ((u32)(p->v.repos * 1000) * 2654435761u >> 24) * (p->v.cligne == 3 ? .7f / 256 : .5f / 256); if (s >= 1 / 6.f) p->v.repos = t; else if (s > 0) f = s < .05f ? s * 20 : s < .1f ? 1 : (1 / 6.f - s) * 15; }   // the menus and the results: 23 blinks timed in extend; the clips of 2nd (3): up to 5.45 s
    if (p->v.cligne == 1 && !p->v.ferme && !p->v.bouge) { f32 s = t - p->v.repos - 3 - ((u32)(p->v.repos * 1000) * 2654435761u >> 24) * (3 / 256.0f); if (s >= 0 && s < 2 * clin) f = s < clin ? s / clin : 2 - s / clin; else if (s >= 2 * clin) p->v.repos = t; }
    return f;
}
void perso_placer(Perso *p, const f32 *q, f32 angle) { if (!p) return; f32 c = cosf(angle * .017453293f), s = sinf(angle * .017453293f); M44 m = {{c, 0, -s, 0}, {0, 1, 0, 0}, {s, 0, c, 0}, {q[0], q[1], q[2], 1}}; memcpy(p->origine, m, sizeof m); }
void perso_grandir(Perso *p, f32 k) { if (p) for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) p->origine[i][j] *= k; }
static void squelette(Perso *p, Bloc *b, int corps, f32 im, const f32 (*origine)[4], f32 part)
{
    int n = p->n_images, i = (int)im, j = i + 1 < n ? i + 1 : p->boucle ? 0 : i; f32 f = im - i; const u8 *ia = b->images + i * b->pas, *ib = b->images + j * b->pas; const f32 *ta = (f32 *)ia, *tb = (f32 *)ib; const s16 *qa = (s16 *)(ta + 3), *qb = (s16 *)(tb + 3);
    const int v[4] = {i ? i - 1 : 0, i, j, j + 1 < n ? j + 1 : j}; f32 pas[3];      // how far the hips go: just before, now, just after
    for (int k = 0; k < 3; k++) { const f32 *za = (f32 *)(p->b[0].images + v[k] * p->b[0].pas), *zb = (f32 *)(p->b[0].images + v[k + 1] * p->b[0].pas); pas[k] = fabsf(za[0] - zb[0]) + fabsf(za[1] - zb[1]) + fabsf(za[2] - zb[2]); }
    if (pas[1] > 1 && (pas[1] > 30 || (pas[1] > 3 * pas[0] && pas[1] > 3 * pas[2]))) f = 0;   // a cut between two dances: no mix. A flight goes on (64, 75, 81, 90): 11 per picture at the most
    for (u32 k = 0; k < b->e->n_os; k++) {
        const Os *o = &b->os[k]; int c = b->piste[k]; M43 l = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {o->t[0], o->t[1], o->t[2], 1}};
        f32 *r = b->q[k]; r[0] = r[1] = r[2] = 0; r[3] = 1;
        if (c >= 0) {
            const s16 *u = qa + 4 * c, *v = qb + 4 * c; f32 q[4], s = 0, d = 0; for (int e = 0; e < 4; e++) d += (f32)u[e] * v[e];
            for (int e = 0; e < 4; e++) { q[e] = u[e] * (1 - f) + v[e] * (d < 0 ? -f : f); s += q[e] * q[e]; }
            s = s > 0 ? 1 / sqrtf(s) : 1; for (int e = 0; e < 4; e++) r[e] = q[e] * s;
        }
        if (part < 1) {                                   // the pose of before leaves little by little
            const f32 *a = b->q_avant[k]; f32 d = a[0] * r[0] + a[1] * r[1] + a[2] * r[2] + a[3] * r[3], g = d < 0 ? -part : part, s = 0;
            for (int e = 0; e < 4; e++) { r[e] = a[e] * (1 - part) + r[e] * g; s += r[e] * r[e]; } s = s > 0 ? 1 / sqrtf(s) : 1; for (int e = 0; e < 4; e++) r[e] *= s;
        }
        if (c >= 0 || part < 1) {
            f32 x = r[0], y = r[1], z = r[2], w = r[3];
            l[0][0] = 1 - 2 * (y * y + z * z); l[0][1] = 2 * (x * y - z * w); l[0][2] = 2 * (x * z + y * w); l[1][0] = 2 * (x * y + z * w); l[1][1] = 1 - 2 * (x * x + z * z); l[1][2] = 2 * (y * z - x * w); l[2][0] = 2 * (x * z - y * w); l[2][1] = 2 * (y * z + x * w); l[2][2] = 1 - 2 * (x * x + y * y);
        }
        if (corps && (int)k == b->e->racine) for (int e = 0, repos = !ta[0] && !ta[1] && !ta[2]; e < 3; e++) { b->t[e] = repos ? o->t[e] : ta[e] * (1 - f) + tb[e] * f; if (part < 1) b->t[e] = b->t_avant[e] * (1 - part) + b->t[e] * part; l[3][e] = b->t[e]; for (int h = 0; h < 3; h++) l[e][h] *= p->taille; }
        mul(b->monde[k], l, o->parent >= 0 ? b->monde[o->parent] : origine);
    }
}
static void visage(Perso *p, Bloc *b, f32 t)               // the base of the vertices, with the face and the hands of the moment
{
    f32 w[6][17]; memset(w, 0, sizeof w); f32 e = fermeture(p, t); int x = p->v.expression;
    for (int i = 0; i < 7; i++) w[FACE][i] = FACES[x].o[i] * (1 - e);
    f32 c = FACES[x].o[7]; w[FACE][16] = c + e * (1.08f - c); memcpy(w[SOURCILS], FACES[x].s, 24); bouche(p, &w[FACE][8], t); regard(p, w[OEIL_G], t); if (p->vise > 0) for (int i = 0; i < 4; i++) w[OEIL_G][i] += p->yeux[i]; memcpy(w[OEIL_D], w[OEIL_G], 16);
    for (int i = 0; i < 2; i++) if ((u32)p->v.main[i] < 8) w[MAIN_G + i][p->v.main[i]] = 1;
    if (p->v.fixes) { static const u8 ou[4] = {FACE, SOURCILS, MAIN_D, MAIN_G}; memset(w, 0, sizeof w); for (int i = 0; i < 4; i++) if (p->v.formes[i] < 17) w[ou[i]][p->v.formes[i]] = 1; }
    f32 (*r)[3] = b->pos + b->e->n_som; for (u32 i = 0; i < b->e->n_som; i++) { r[i][0] = b->som[i].p[0]; r[i][1] = b->som[i].p[1]; r[i][2] = b->som[i].p[2]; }
    for (u32 i = 0; i < b->e->n_cibles; i++) {
        const Cible *q = &b->cib[i]; f32 k = q->genre < 6 && q->numero < 17 ? w[q->genre][q->numero] : 0; if (k == 0) continue;
        const u16 *ix = (u16 *)(p->f + q->ind); const f32 *d = (f32 *)(p->f + q->ecarts); for (u32 j = 0; j < q->n; j++, d += 3) { f32 *v = r[ix[j]]; v[0] += k * d[0]; v[1] += k * d[1]; v[2] += k * d[2]; }
    }
}
void perso_viser(Perso *p, const f32 *oeil, f32 part) { if (!p) return; p->vise = part; if (oeil) memcpy(p->oeil, oeil, 12); }
static int viser(Perso *p, M44 o)                         // o: what holds the head, turned towards the point; the eyes do the rest. 0 = nothing to do
{
    static const f32 PART[2] = {.12f, .18f}, LIMITE = 45, YEUX = 25; if (p->vise <= 0) return 0; Bloc *b = &p->b[1]; const f32 *h = perso_os(p, "head_o"); if (!h) return 0; u32 i = 0; while (i < b->e->n_mat && b->monde[b->mat[i].os][0] != h) i++; if (i == b->e->n_mat) return 0;
    M43 m; mul(m, b->mat[i].inv, b->monde[b->mat[i].os]); f32 d[3], n = 0, l = 0, e[2], q[2]; for (int k = 0; k < 3; k++) { d[k] = p->oeil[k] - h[12 + k]; n += d[k] * d[k]; l += m[2][k] * m[2][k]; } if (n < .01f || l < 1e-6f) return 0;
    n = 1 / sqrtf(n); l = 1 / sqrtf(l); f32 av = atan2f(m[2][0], m[2][2]); e[0] = (atan2f(d[0], d[2]) - av) * 57.29578f; e[1] = (asinf(d[1] * n) - asinf(m[2][1] * l)) * 57.29578f; if (e[0] > 180) e[0] -= 360; if (e[0] < -180) e[0] += 360;
    for (int k = 0; k < 2; k++) { q[k] = e[k] * PART[k]; q[k] = (q[k] > LIMITE ? LIMITE : q[k] < -LIMITE ? -LIMITE : q[k]) * p->vise; f32 r = (e[k] - q[k]) / YEUX; r = (r > 1 ? 1 : r < -1 ? -1 : r) * p->vise; p->yeux[k ? 0 : 3] = r > 0 ? r : 0; p->yeux[k ? 1 : 2] = r < 0 ? -r : 0; q[k] *= .017453293f; }
    f32 c = cosf(q[0]), s = sinf(q[0]), C = cosf(q[1]), S = sinf(q[1]), a[3] = {cosf(av + q[0]), 0, -sinf(av + q[0])};
    for (int k = 0; k < 3; k++) { f32 v[3] = {o[k][0] * c + o[k][2] * s, o[k][1], o[k][2] * c - o[k][0] * s}, z = (a[0] * v[0] + a[2] * v[2]) * (1 - C), x[3] = {-a[2] * v[1], a[2] * v[0] - a[0] * v[2], a[0] * v[1]}; for (int j = 0; j < 3; j++) o[k][j] = v[j] * C - x[j] * S + a[j] * z; }
    return 1;
}
void perso_poser(Perso *p, f32 danse, f32 t)
{
    if (!p || !p->b[0].images) return;
    f32 im = danse * 30; if (im < 0) im = 0;
    if (p->boucle) im = p->n_images > 1 ? fmodf(im, p->n_images - 1) : 0; else if (im > p->n_images - 1) im = p->n_images - 1;   // the last image of a turn is the first one again: the clapping of STANDARD comes back every 1.933 s in extend, for 59 images
    f32 part = 1; if (p->fondu > 0) { if (p->fondu_date < 0) p->fondu_date = t; part = (t - p->fondu_date) / p->fondu; if (part >= 1) { part = 1; p->fondu = 0; } else part = part * part * (3 - 2 * part); }
    squelette(p, &p->b[0], 1, im, p->origine, part); squelette(p, &p->b[1], 0, im, p->b[0].monde[p->b[0].e->tete], part); p->pose = 1; M44 vers; memcpy(vers, p->b[0].monde[p->b[0].e->tete], sizeof vers); if (viser(p, vers)) squelette(p, &p->b[1], 0, im, vers, part);
    for (int k = 0; k < 2; k++) {
        static M43 m[64]; Bloc *b = &p->b[k]; const Entete *e = b->e; visage(p, b, t); for (u32 i = 0; i < e->n_mat; i++) mul(m[i], b->mat[i].inv, b->monde[b->mat[i].os]);
        const f32 (*base)[3] = b->pos + e->n_som;
        for (u32 i = 0; i < e->n_som; i++) {
            const Sommet *s = &b->som[i]; const f32 *q = base[i]; f32 x = 0, y = 0, z = 0;
            for (int j = 0; j < 4 && s->poids[j] > 0; j++) { const f32 (*a)[4] = m[s->m[j]], w = s->poids[j]; x += w * (q[0] * a[0][0] + q[1] * a[1][0] + q[2] * a[2][0] + a[3][0]); y += w * (q[0] * a[0][1] + q[1] * a[1][1] + q[2] * a[2][1] + a[3][1]); z += w * (q[0] * a[0][2] + q[1] * a[1][2] + q[2] * a[2][2] + a[3][2]); }
            b->pos[i][0] = x; b->pos[i][1] = y; b->pos[i][2] = z;
        }
        DCFlushRange(b->pos, e->n_som * 12);
    }
}
void perso_ombre(Perso *p, f32 sol)                      // as on PSP: a round one under the hips, .6 black in the middle, nothing at 2.5
{
    if (!p || !p->b[0].images) return;
    const f32 *h = perso_racine(p); scene_reglages_miku(); GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR); GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE); GX_SetCullMode(GX_CULL_BACK);   // only seen from above (song 38 at 44 s: the camera is under the stairs)
    GX_Begin(GX_TRIANGLEFAN, GX_VTXFMT1, 34); GX_Position3f32(h[0], sol, h[2]); GX_Color1u32(153); GX_TexCoord2f32(0, 0);
    for (int i = 0; i <= 32; i++) { f32 a = i * (6.2831853f / 32); GX_Position3f32(h[0] + 2.5f * cosf(a), sol, h[2] + 2.5f * sinf(a)); GX_Color1u32(0); GX_TexCoord2f32(0, 0); } GX_End();
    scene_reglages_miku();
}
static GXColor voile; void perso_voile(u32 c) { voile = (GXColor){c >> 24, c >> 16, c >> 8, c}; }
static void lots(Perso *p, int de, int a, u32 genre)
{
    scene_reglages_miku(); if (!genre) GX_SetAlphaCompare(GX_GREATER, 100, GX_AOP_AND, GX_ALWAYS, 0); else GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_FALSE);
    if (p->teinte.a) { GX_SetTevColor(GX_TEVREG0, p->teinte); GX_SetNumTevStages(2); GX_SetTevOrder(GX_TEVSTAGE1, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLORNULL); GX_SetTevColorIn(GX_TEVSTAGE1, GX_CC_CPREV, GX_CC_C0, GX_CC_A0, GX_CC_ZERO); GX_SetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); GX_SetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV); GX_SetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); }
    GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_INDEX16); GX_SetVtxDesc(GX_VA_CLR0, GX_INDEX16); GX_SetVtxDesc(GX_VA_TEX0, GX_INDEX16);
    for (int k = de; k < a; k++) {
        Bloc *b = &p->b[k]; GX_SetArray(GX_VA_POS, b->pos, 12); GX_SetArray(GX_VA_CLR0, &b->som[0].couleur, sizeof(Sommet)); GX_SetArray(GX_VA_TEX0, b->som[0].uv, sizeof(Sommet)); GX_InvVtxCache();
        for (u32 l = 0; l < b->e->n_lots; l++) {
            const Lot *o = &b->lots[l]; const u16 *t = b->ind + o->debut; if (o->image < 0 || (o->faces & 2) != genre) continue;
            GX_LoadTexObj(&p->tex[o->image], GX_TEXMAP0); GX_Begin(GX_TRIANGLES, GX_VTXFMT1, o->nombre);
            for (u32 i = 0; i < o->nombre; i++) { GX_Position1x16(t[i]); GX_Color1x16(t[i]); GX_TexCoord1x16(t[i]); } GX_End();
        }
    }
    GX_ClearVtxDesc(); GX_SetVtxDesc(GX_VA_POS, GX_DIRECT); GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT); GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT); scene_reglages_miku();
}
static void joues_(const Perso *p)                          // flat, right on the skin, in the frame of the face
{
    const f32 *m = perso_os(p, "head_o"), *q = (f32 *)(p->joues + 8); u32 n = *(u32 *)p->joues, c = *(u32 *)(p->joues + 4); if (!m) return;
    scene_reglages_miku(); GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR); GX_Begin(GX_TRIANGLES, GX_VTXFMT1, n);
    for (u32 i = 0; i < n; i++, q += 3) { GX_Position3f32(q[0] * m[0] + q[1] * m[4] + q[2] * m[8] + m[12], q[0] * m[1] + q[1] * m[5] + q[2] * m[9] + m[13], q[0] * m[2] + q[1] * m[6] + q[2] * m[10] + m[14]); GX_Color1u32(c); GX_TexCoord2f32(0, 0); }
    GX_End(); scene_reglages_miku();
}
static void voiles_corps(void *p) { lots(p, 0, 1, 2); }
static void voiles_tete(void *p) { lots(p, 1, 2, 2); }
void perso_dessiner(Perso *p)
{
    if (!p || !p->b[0].images) return;
    p->teinte = voile; lots(p, 0, 2, 0); if (p->joues) joues_(p);
    for (int k = 0; k < 2; k++) {                       // what is see-through waits for the pieces of the stage (scene_transparents, or a_plat)
        const Bloc *b = &p->b[k]; f32 q[3] = {0, 0, 0}; u32 n = 0;
        for (u32 l = 0; l < b->e->n_lots; l++) if (b->lots[l].faces & 2) for (u32 i = 0; i < b->lots[l].nombre; i++, n++) for (int e = 0; e < 3; e++) q[e] += b->pos[b->ind[b->lots[l].debut + i]][e];
        if (n) { for (int e = 0; e < 3; e++) q[e] /= n; scene_attendre(q, k ? voiles_tete : voiles_corps, p); }
    }
}
void perso_joues(Perso *p, const u8 *f) { if (p) p->joues = f; }
const f32 GRANDEURS[3] = {1, .9618f, 1.072f};
int perso_carrure(int qui) { static const u8 q[9] = {0, 1, 1, 0, 2, 2, 1, 0, 0}; return q[(u32)qui % 9]; }   // Rin, Len and Neru; KAITO and MEIKO
void perso_taille(Perso *p, f32 g) { if (p) p->taille = g; }
const f32 *perso_os(const Perso *p, const char *nom) { u32 c = crc(nom); for (int k = 0; p && k < 2; k++) for (u32 i = 0; i < p->b[k].e->n_os; i++) if (p->b[k].os[i].nom == c) return p->b[k].monde[i][0]; return NULL; }
const f32 *perso_racine(const Perso *p) { return p->b[0].monde[p->b[0].e->racine][3]; }
void perso_cadrer(f32 dx, f32 haut, f32 loin) { f32 a = .106f, c = cosf(a), s = sinf(a); M44 m = {{1, 0, 0, 0}, {0, c, -s, 0}, {0, s, c, 0}, {-dx, haut + loin * s, loin * c, 1}}; scene_regarder(m, 54.43f, 1, 100); }
void perso_suivre(Perso *p, f32 dx, f32 haut, f32 loin, int debut)
{
    const f32 *h = p->b[0].monde[p->b[0].e->racine][3]; if (debut || fabsf(h[0] - p->cx) + fabsf(h[2] - p->cz) > 6) { p->cx = h[0]; p->cz = h[2]; }
    p->cx += (h[0] - p->cx) * .06f; p->cz += (h[2] - p->cz) * .06f; f32 a = .106f, c = cosf(a), s = sinf(a); M44 m = {{1, 0, 0, 0}, {0, c, -s, 0}, {0, s, c, 0}, {p->cx - dx, haut + loin * s, p->cz + loin * c, 1}}; scene_regarder(m, 54.43f, 1, 100);
}
