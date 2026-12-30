// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Stages, effects and cameras: nodes, animated sequences, pieces drawn from ready-made display lists.
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "scene.h"
typedef struct { char magie[4]; u32 taille, n_tex, tex, n_noeuds, noeuds, n_pieces, pieces, n_groupes, groupes, n_coul, coul, n_cam, cam; f32 duree; u32 horloges; } Entete;
typedef struct { u16 l, h; u32 ou, niveaux, libre; } Texture;
typedef struct { f32 m[4][4]; s32 parent; u32 seq, panneau, libre; } Noeud;
typedef struct { u32 n; u8 canaux, it, ir, is; u32 mode; f32 duree, decalage, pivot[3]; u32 temps, t, r, s, ct, cr, cs, horloge; } Sequence;
typedef struct { s32 image, noeud, couleur; u32 dl, octets, sommets; s8 melange, faces, a, b; s32 uv; f32 centre[3], rayon; u32 peau; s32 test; u32 n_paquets, paquets; } Piece;
typedef struct { u32 dl, octets, sommets; f32 centre[3], rayon; u32 libre; } Paquet;      // a few strips of a piece that follow each other, sorted together in amputer()
typedef struct { s32 noeud, numero; f32 fov, pres, loin; u32 n, mode; f32 duree; u32 temps, angles; } Camera;       // its zoom moves during the shot
typedef struct { f32 duree, decalage; } Horloge;
typedef struct { u32 n_mat, mat, n_som, som, n_ind, ind; } Peau;
typedef struct { s32 noeud; f32 inv[4][4]; } Matrice;
typedef struct { f32 p[3], uv[2]; u32 couleur; u8 m[4]; f32 poids[4]; } Sommet;
struct Scene { u8 *f; Entete *e; Noeud *noeuds; Piece *pieces; Groupe *groupes; Sequence *coul; Camera *cam; GXTexObj *tex; M44 *mondes; };
enum { BOUCLE, TENUE, ALLER_RETOUR, CONTINUE }; enum { C_T = 1, C_Q = 2, C_E = 4, C_S = 8 };
enum { UV = 8 };
u32 scene_pieces, scene_sommets;
static M44 oeil; static Mtx vue; static f32 bords[4][3], loin_max, portee, evase, pres_min;   // camera, view, sides of the picture (normals in camera space)
static int g_melange, g_faces, g_test, g_uv, g_reg, g_tev; static const GXTexObj *g_tex;

static void mul(M44 r, const f32 (*a)[4], const f32 (*b)[4])
{
    M44 t; for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) t[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + (i == 3 ? b[3][j] : 0);
    for (int i = 0; i < 4; i++) t[i][3] = i == 3;
    memcpy(r, t, sizeof t);
}
static void normer(f32 *v) { f32 n = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (n > 0) for (int i = 0; i < 3; i++) v[i] /= n; }
static void croix(f32 *r, const f32 *a, const f32 *b) { f32 x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0]; r[0] = x; r[1] = y; r[2] = z; }

Scene *scene_ouvrir(u8 *f)
{
    if (!f || memcmp(f, "DCW1", 4)) return NULL;
    Scene *s = calloc(1, sizeof *s); if (!s) return NULL; Entete *e = (Entete *)f; s->f = f; s->e = e; s->noeuds = (Noeud *)(f + e->noeuds); s->pieces = (Piece *)(f + e->pieces); s->groupes = (Groupe *)(f + e->groupes);
    s->coul = (Sequence *)(f + e->coul); s->cam = (Camera *)(f + e->cam); s->mondes = memalign(32, (e->n_noeuds + 1) * sizeof(M44)); s->tex = calloc(e->n_tex + 1, sizeof(GXTexObj)); if (!s->mondes || !s->tex) { scene_fermer(s); return NULL; } Texture *t = (Texture *)(f + e->tex);
    for (u32 i = 0; i < e->n_tex; i++) {
        int p2 = !(t[i].l & (t[i].l - 1)) && !(t[i].h & (t[i].h - 1)); u8 w = p2 ? GX_REPEAT : GX_CLAMP;
        GX_InitTexObj(&s->tex[i], f + t[i].ou, t[i].l, t[i].h, GX_TF_RGBA8, w, w, t[i].niveaux > 0);
        GX_InitTexObjLOD(&s->tex[i], t[i].niveaux ? GX_LIN_MIP_LIN : GX_LINEAR, GX_LINEAR, 0, t[i].niveaux, -.4f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    }
    DCFlushRange(f, e->taille); GX_InvalidateTexAll(); return s;
}
void scene_fermer(Scene *s) { if (!s) return; free(s->mondes); free(s->tex); free(s); }
const Groupe *scene_groupe(const Scene *s, int n) { return s && n >= 0 && n < (int)s->e->n_groupes ? &s->groupes[n] : NULL; }

typedef struct { int a, b; f32 f; } Place;
static Place placer(const Sequence *q, const f32 *c, f32 t)
{
    int n = q->n; f32 d = q->duree; if (t < 0) t = 0;
    if (q->mode == ALLER_RETOUR && d > 0) { t = fmodf(t, 2 * d); if (t > d) t = 2 * d - t; } else if (q->mode != TENUE && d > 0) { f32 r = fmodf(t, d); t = r < .001f && t > .001f ? d : r; }   // at its very end it is on its last picture, not yet on the first
    if (n == 1 || t <= c[0]) return (Place){0, 0, 0};
    f32 fin = c[n - 1];
    if (t >= fin) return q->mode == CONTINUE && d > fin ? (Place){n - 1, 0, (t - fin) / (d - fin)} : (Place){n - 1, n - 1, 0};
    int a = 0, b = n - 1; while (b - a > 1) { int m = (a + b) / 2; if (c[m] <= t) a = m; else b = m; }
    return (Place){a, b, (t - c[a]) / (c[b] - c[a])};
}
static void interpoler(f32 *r, const u8 *f0, u32 cles, u32 ctl, int n, int mode, int quat, Place p)       // quat: the short way round; three angles turn as they are written
{
    const f32 *v = (const f32 *)(f0 + cles), *a = v + p.a * n, *b = v + p.b * n; f32 f = mode ? p.f : 0, g = 1 - f;
    if (mode == 2 && ctl && p.a < p.b) {
        const f32 *c = (const f32 *)(f0 + ctl) + 6 * p.a; f32 k0 = g * g * g, k1 = 3 * f * g * g, k2 = 3 * f * f * g, k3 = f * f * f;
        for (int i = 0; i < 3; i++) r[i] = k0 * a[i] + k1 * c[i] + k2 * c[3 + i] + k3 * b[i];
        return;
    }
    if (quat && a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0) f = -f;
    for (int i = 0; i < n; i++) r[i] = g * a[i] + f * b[i];
}
static void matrice(M44 m, const u8 *f, const Sequence *q, f32 t)
{
    Place p = placer(q, (const f32 *)(f + q->temps), t); f32 v[4]; memset(m, 0, sizeof(M44)); m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1;
    if (q->canaux & C_E) {
        interpoler(v, f, q->r, q->cr, 4, q->ir, 0, p); const f32 k = .017453293f;
        f32 cx = cosf(v[0] * k), sx = sinf(v[0] * k), cy = cosf(v[1] * k), sy = sinf(v[1] * k), cz = cosf(v[2] * k), sz = sinf(v[2] * k);
        m[0][0] = cy * cz; m[0][1] = cy * sz; m[0][2] = -sy; m[1][0] = sx * sy * cz - cx * sz; m[1][1] = sx * sy * sz + cx * cz; m[1][2] = sx * cy;
        m[2][0] = cx * sy * cz + sx * sz; m[2][1] = cx * sy * sz - sx * cz; m[2][2] = cx * cy;
    } else if (q->canaux & C_Q) {
        interpoler(v, f, q->r, q->cr, 4, q->ir == 2 ? 1 : q->ir, 1, p); f32 n = v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]; n = n > 0 ? 1 / sqrtf(n) : 1;
        f32 x = v[0] * n, y = v[1] * n, z = v[2] * n, w = v[3] * n;
        m[0][0] = 1 - 2 * (y * y + z * z); m[0][1] = 2 * (x * y - z * w); m[0][2] = 2 * (x * z + y * w); m[1][0] = 2 * (x * y + z * w); m[1][1] = 1 - 2 * (x * x + z * z); m[1][2] = 2 * (y * z - x * w);
        m[2][0] = 2 * (x * z - y * w); m[2][1] = 2 * (y * z + x * w); m[2][2] = 1 - 2 * (x * x + y * y);
    }
    v[0] = v[1] = v[2] = 0; if (q->canaux & C_T) interpoler(v, f, q->t, q->ct, 3, q->it, 0, p);
    const f32 *c = q->pivot; for (int i = 0; i < 3; i++) m[3][i] = v[i] + c[i] - (c[0] * m[0][i] + c[1] * m[1][i] + c[2] * m[2][i]);
    if (q->canaux & C_S) { interpoler(v, f, q->s, q->cs, 3, q->is, 0, p); for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m[i][j] *= v[i]; }
}
static f32 heure(const Scene *s, u32 h, f32 t) { if (!h) return t; const Horloge *o = (const Horloge *)(s->f + s->e->horloges) + h - 1; return o->duree > 0 ? fmodf(t + o->decalage, o->duree) : t; }
static void orienter(M44 m, const f32 *place, int mode)  // faces the eye; 4: entirely, else around the vertical only
{
    f32 *x = m[0], *y = m[1], *z = m[2];
    for (int i = 0; i < 3; i++) { z[i] = oeil[3][i] - place[i]; y[i] = mode == 4 ? oeil[1][i] : i == 1; m[3][i] = place[i]; m[i][3] = 0; }
    m[3][3] = 1; croix(x, y, z); normer(x); if (mode == 4) croix(y, z, x); else croix(z, x, y);
    normer(y); normer(z);
}
static void poser(Scene *s, u32 d, u32 n, f32 t, const f32 (*monde)[4])
{
    static const f32 zero[3];
    for (u32 i = d; i < d + n; i++) {
        const Noeud *o = &s->noeuds[i]; M44 m; const f32 (*l)[4] = o->m;
        if (o->panneau && o->panneau != UV) { orienter(s->mondes[i], o->parent >= 0 ? s->mondes[o->parent][3] : monde ? monde[3] : zero, o->panneau); continue; }
        if (o->seq) { const Sequence *q = (const Sequence *)(s->f + o->seq); matrice(m, s->f, q, heure(s, q->horloge, t)); l = m; }
        if (o->parent >= 0) mul(s->mondes[i], l, s->mondes[o->parent]); else if (monde && !o->panneau) mul(s->mondes[i], l, monde); else memcpy(s->mondes[i], l, sizeof(M44));
    }
}
int scene_camera(Scene *s, int numero, f32 t, M44 m, f32 *fov, f32 *pres, f32 *loin)
{
    for (u32 i = 0; s && i < s->e->n_cam; i++) {
        const Camera *c = &s->cam[i]; if (c->numero != numero || c->noeud < 0) continue;
        int r = c->noeud; while (s->noeuds[r].parent >= 0) r = s->noeuds[r].parent;
        poser(s, r, c->noeud - r + 1, t, NULL); memcpy(m, s->mondes[c->noeud], sizeof(M44)); for (int k = 0; k < 3; k++) normer(m[k]);
        *fov = c->fov; if (c->n) { Sequence q = {.n = c->n, .mode = c->mode, .duree = c->duree}; Place p = placer(&q, (const f32 *)(s->f + c->temps), t); const f32 *v = (const f32 *)(s->f + c->angles); *fov = v[p.a] + (v[p.b] - v[p.a]) * p.f; }
        *pres = c->pres; *loin = c->loin; return 1;
    }
    return 0;
}
const f32 *scene_vue(void) { return &vue[0][0]; }
void scene_reglages_miku(void)
{
    g_melange = g_faces = g_test = g_uv = g_reg = g_tev = -99; g_tex = NULL; GX_SetNumTevStages(1); GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE); GX_SetCullMode(GX_CULL_NONE);
    GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE); GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR); GX_LoadPosMtxImm(vue, GX_PNMTX0); GX_SetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE); GX_SetZCompLoc(GX_FALSE);
}
void scene_regarder(const M44 c, f32 fov, f32 pres, f32 loin)
{
    memcpy(oeil, c, sizeof oeil); f32 x = tanf(fov * .00872664626f), y = x * 272 / 480; loin_max = loin; portee = x * 2048 / 240; evase = sqrtf(1 + portee * portee); pres_min = pres;
    for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) vue[i][j] = c[i][j]; vue[i][3] = -(c[3][0] * c[i][0] + c[3][1] * c[i][1] + c[3][2] * c[i][2]); }
    Mtx44 p; guFrustum(p, y * pres, -y * pres, -x * pres, x * pres, pres, loin); GX_LoadProjectionMtx(p, GX_PERSPECTIVE);
    f32 a = 1 / sqrtf(1 + x * x), b = 1 / sqrtf(1 + y * y); f32 k[4][3] = {{a, 0, -x * a}, {-a, 0, -x * a}, {0, b, -y * b}, {0, -b, -y * b}}; memcpy(bords, k, sizeof bords);
    for (int f = GX_VTXFMT1; f <= GX_VTXFMT1; f++) { GX_SetVtxAttrFmt(f, GX_VA_POS, GX_POS_XYZ, GX_F32, 0); GX_SetVtxAttrFmt(f, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0); GX_SetVtxAttrFmt(f, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0); }
    scene_reglages_miku();
}
typedef struct { Mtx m; f32 uv[2][4]; u32 couleur; f32 distance; Scene *s; const Piece *p; void (*autre)(void *); void *qui; int lot; } Attente;
#define ATTENTES 1024
static Attente attente[ATTENTES]; static u16 ordre[ATTENTES]; static int n_attente, lots;

// The PSP does not cut a triangle that reaches too far: as soon as one corner, in front of the near side, falls more than 2048 dots from the
// middle of its 480 x 272 picture, the whole triangle is thrown away. A shaft of light seen from too close vanishes that way (song 91), when
// the Wii would cut it at the edge of the screen and keep it.
static int trop_loin(const Mtx m, const f32 *v)
{
    f32 z = -(m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2] + m[2][3]), l = portee * z; if (z <= pres_min) return 0;
    return fabsf(m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2] + m[0][3]) > l || fabsf(m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2] + m[1][3]) > l;
}
static u8 *loins(u32 n) { static u8 *t; static u32 place; if (n > place) { free(t); t = malloc(n); place = t ? n : 0; } return t; }
typedef struct __attribute__((packed)) { f32 p[3]; u32 couleur; f32 uv[2]; } Point;       // in a display list, not aligned
enum { A_VOIR, TRANQUILLE, HORS };
static int boule(const Mtx m, const f32 *c, f32 r)                    // TRANQUILLE: no point of this sphere can fall so far, it is well in front or all behind the near side. HORS: nothing of it is in the picture
{
    f32 q[3]; for (int k = 0; k < 3; k++) q[k] = m[k][0] * c[0] + m[k][1] * c[1] + m[k][2] * c[2] + m[k][3];
    f32 l = -portee * q[2] - r * evase; if (r - q[2] <= pres_min || (fabsf(q[0]) < l && fabsf(q[1]) < l)) return TRANQUILLE;
    for (int k = 0; k < 4; k++) if (bords[k][0] * q[0] + bords[k][1] * q[1] + bords[k][2] * q[2] < -r) return HORS;
    return A_VOIR;
}
static int marquer(const u8 *d, const Paquet *b, const Mtx m, u32 *garde)       // the points that fall too far -> how many triangles go away; garde: how many stay
{
    const u8 *fin = d + b->octets; u8 *t = loins(b->sommets); u32 k = 0, jete = 0; f32 v[3]; if (!t) return 0;
    while (d + 3 <= fin && *d) {
        int bande = (*d & 0xF8) == GX_TRIANGLESTRIP; u32 n = d[1] << 8 | d[2]; const Point *o = (const Point *)(d + 3); d += 3 + n * sizeof *o; if (k + n > b->sommets) return 0;
        for (u32 i = 0; i < n; i++) { memcpy(v, o[i].p, sizeof v); t[k + i] = trop_loin(m, v); }
        for (u32 i = 0; i + 2 < n; i += bande ? 1 : 3) if (t[k + i] | t[k + i + 1] | t[k + i + 2]) jete++; else ++*garde;
        k += n;
    }
    return jete;
}
static void garder(const u8 *d, const Paquet *b, u32 garde)          // draws the triangles that stay, after marquer()
{
    const u8 *fin = d + b->octets, *t = loins(b->sommets); u32 k = 0, reste = 0;
    while (d + 3 <= fin && *d) {
        int bande = (*d & 0xF8) == GX_TRIANGLESTRIP; u32 n = d[1] << 8 | d[2]; const Point *o = (const Point *)(d + 3); d += 3 + n * sizeof *o;
        for (u32 i = 0; i + 2 < n; i += bande ? 1 : 3) {
            if (t[k + i] | t[k + i + 1] | t[k + i + 2]) continue;
            if (!reste) { reste = garde < 21000 ? garde : 21000; garde -= reste; GX_Begin(GX_TRIANGLES, GX_VTXFMT1, reste * 3); }
            int pair = bande && (i & 1); const u32 c[3] = {i + pair, i + 1 - pair, i + 2};
            for (int j = 0; j < 3; j++) { Point x; memcpy(&x, &o[c[j]], sizeof x); GX_Position3f32(x.p[0], x.p[1], x.p[2]); GX_Color1u32(x.couleur); GX_TexCoord2f32(x.uv[0], x.uv[1]); }
            if (!--reste) GX_End();
        }
        k += n;
    }
}
static int amputer(const Scene *s, const Piece *p, const Mtx m)       // -> 1: the piece has been drawn, without the triangles that go away
{
    f32 e = 0; for (int a = 0; a < 3; a++) { f32 l = m[0][a] * m[0][a] + m[1][a] * m[1][a] + m[2][a] * m[2][a]; if (l > e) e = l; }
    e = sqrtf(e); if (boule(m, p->centre, p->rayon * e) == TRANQUILLE) return 0;       // the usual case
    const Paquet tout = {p->dl, p->octets, p->sommets, {p->centre[0], p->centre[1], p->centre[2]}, p->rayon, 0}, *b = p->n_paquets ? (const Paquet *)(s->f + p->paquets) : &tout;
    u8 *de = NULL; u32 octets = 0;                                    // the packets that go as they are, sent together
    for (u32 i = p->n_paquets ? p->n_paquets : 1; i--; b++) {
        u32 garde = 0; int ou = boule(m, b->centre, b->rayon * e); if (ou == TRANQUILLE || (ou == A_VOIR && !marquer(s->f + b->dl, b, m, &garde))) { if (!octets) de = s->f + b->dl; octets += b->octets; continue; }
        if (octets) GX_CallDispList(de, octets);
        octets = 0; if (garde) garder(s->f + b->dl, b, garde);
    }
    if (octets) GX_CallDispList(de, octets);
    return 1;
}

static void peau(Scene *s, const Piece *p)
{
    static f32 (*pos)[3]; static u32 place; static M44 m[64]; const Peau *k = (const Peau *)(s->f + p->peau); const Matrice *a = (const Matrice *)(s->f + k->mat); const Sommet *v = (const Sommet *)(s->f + k->som); const u16 *t = (const u16 *)(s->f + k->ind);
    if (k->n_som > place) { free(pos); place = k->n_som; pos = memalign(32, place * 12); }
    if (!pos || k->n_mat > 64) return;
    for (u32 i = 0; i < k->n_mat; i++) mul(m[i], a[i].inv, s->mondes[a[i].noeud]);
    for (u32 i = 0; i < k->n_som; i++) {
        f32 x = 0, y = 0, z = 0; const f32 *q = v[i].p;
        for (int j = 0; j < 4 && v[i].poids[j] > 0; j++) { const f32 (*b)[4] = m[v[i].m[j]], w = v[i].poids[j]; x += w * (q[0] * b[0][0] + q[1] * b[1][0] + q[2] * b[2][0] + b[3][0]); y += w * (q[0] * b[0][1] + q[1] * b[1][1] + q[2] * b[2][1] + b[3][1]); z += w * (q[0] * b[0][2] + q[1] * b[1][2] + q[2] * b[2][2] + b[3][2]); }
        pos[i][0] = x; pos[i][1] = y; pos[i][2] = z;
    }
    u8 *l = loins(k->n_som); u32 jetes = 0; for (u32 i = 0; l && i < k->n_som; i++) jetes += l[i] = trop_loin(vue, pos[i]);
    for (u32 d = 0; d < k->n_ind;) {
        u32 n = k->n_ind - d < 65535 / 3 * 3 ? k->n_ind - d : 65535 / 3 * 3; GX_Begin(GX_TRIANGLES, GX_VTXFMT1, n);
        for (u32 i = d; i < d + n; i++) { u32 a = i - i % 3; const f32 *q = pos[t[jetes && (l[t[a]] | l[t[a + 1]] | l[t[a + 2]]) ? a : i]]; GX_Position3f32(q[0], q[1], q[2]); GX_Color1u32(v[t[i]].couleur); GX_TexCoord2f32(v[t[i]].uv[0], v[t[i]].uv[1]); }
        GX_End(); d += n;
    }
}
static void piece(Scene *s, const Piece *p, const Mtx m, const f32 (*uv)[4], u32 coul)
{
    if (p->melange != g_melange) {
        int b = g_melange = p->melange; GX_SetBlendMode(b == 0 ? GX_BM_NONE : b == 4 ? GX_BM_SUBTRACT : GX_BM_BLEND, b == 3 ? GX_BL_ONE : GX_BL_SRCALPHA, b == 1 ? GX_BL_INVSRCALPHA : GX_BL_ONE, GX_LO_CLEAR);
        GX_SetNumTevStages(b == 4 ? 2 : 1);
        if (b == 4) { GX_SetTevOrder(GX_TEVSTAGE1, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLORNULL); GX_SetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_APREV, GX_CC_ZERO); GX_SetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); GX_SetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV); GX_SetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV); }
    }
    if (p->faces != g_faces) { g_faces = p->faces; GX_SetCullMode(p->faces ? GX_CULL_FRONT : GX_CULL_NONE); }
    if (p->test != g_test) { g_test = p->test; if (p->test >= 0) GX_SetAlphaCompare(GX_GREATER, p->test, GX_AOP_AND, GX_ALWAYS, 0); else GX_SetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0); GX_SetZCompLoc(p->test >= 0 ? GX_FALSE : GX_TRUE); }   // what is hidden costs no texture, but for the pieces with holes
    int tev = p->image >= 0; if (tev != g_tev) { g_tev = tev; GX_SetTevOp(GX_TEVSTAGE0, tev ? GX_MODULATE : GX_PASSCLR); }
    if (tev && &s->tex[p->image] != g_tex) { g_tex = &s->tex[p->image]; GX_LoadTexObj((GXTexObj *)g_tex, GX_TEXMAP0); }
    int reg = coul != 0xFFFFFFFF; if (reg != g_reg) { g_reg = reg; GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_VTX, reg ? GX_SRC_REG : GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE); }
    if (reg) GX_SetChanMatColor(GX_COLOR0A0, (GXColor){coul >> 24, coul >> 16, coul >> 8, coul});
    int anim = p->uv >= 0; if (anim != g_uv) { g_uv = anim; GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, anim ? GX_TEXMTX0 : GX_IDENTITY); }
    if (anim) GX_LoadTexMtxImm((f32 (*)[4])uv, GX_TEXMTX0, GX_MTX2x4);
    scene_pieces++; scene_sommets += p->sommets;
    if (p->peau) { GX_LoadPosMtxImm(vue, GX_PNMTX0); peau(s, p); return; }
    GX_LoadPosMtxImm((f32 (*)[4])m, GX_PNMTX0); if (p->octets && !amputer(s, p, m)) GX_CallDispList(s->f + p->dl, p->octets);
}
static u32 teinter(const Scene *s, const Piece *p, f32 t, f32 opaque)
{
    f32 v[4] = {1, 1, 1, 1};
    if (p->couleur >= 0) { const Sequence *q = &s->coul[p->couleur]; Place k = placer(q, (const f32 *)(s->f + q->temps), heure(s, q->horloge, t)); const f32 *c = (const f32 *)(s->f + q->r); for (int i = 0; i < 4; i++) v[i] = c[4 * k.a + i] + (c[4 * k.b + i] - c[4 * k.a + i]) * k.f; }
    u32 r = 0; v[3] *= opaque; for (int i = 0; i < 4; i++) r = r << 8 | (u32)(v[i] <= 0 ? 0 : v[i] >= 1 ? 255 : v[i] * 255 + .5f);
    return r;
}
static const f32 (*racine)[4];
void scene_placer(const M44 m) { racine = m; }
void scene_dessiner(Scene *s, int n, f32 t, int devant, f32 opaque)
{
    const Groupe *g = scene_groupe(s, n); if (!g) return;
    const f32 (*monde)[4] = devant == 1 ? (const f32 (*)[4])oeil : racine; poser(s, g->noeud, g->noeuds, t, monde); int avant = -9; Mtx m; f32 ech = 1; lots++;
    for (u32 i = g->piece; i < g->piece + g->pieces; i++) {
        const Piece *p = &s->pieces[i]; u32 c = teinter(s, p, t, opaque); if (p->melange && !(c & 255) && p->melange != 3) continue;
        static const M44 un = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}; int nd = p->noeud; M44 os; const f32 (*w)[4] = nd >= 0 ? s->mondes[nd] : monde ? monde : un;
        if (p->peau) { const Matrice *a = (const Matrice *)(s->f + ((const Peau *)(s->f + p->peau))->mat); mul(os, a->inv, s->mondes[a->noeud]); w = os; nd = -8; }
        if (nd != avant || nd == -8) {
            avant = nd; ech = 0;
            for (int a = 0; a < 3; a++) { f32 l = w[a][0] * w[a][0] + w[a][1] * w[a][1] + w[a][2] * w[a][2]; if (l > ech) ech = l; for (int r = 0; r < 3; r++) m[r][a] = vue[r][0] * w[a][0] + vue[r][1] * w[a][1] + vue[r][2] * w[a][2]; }
            for (int r = 0; r < 3; r++) m[r][3] = vue[r][0] * w[3][0] + vue[r][1] * w[3][1] + vue[r][2] * w[3][2] + vue[r][3];
            ech = sqrtf(ech);
        }
        f32 q[3], r = p->rayon * ech; int dehors = 0; for (int k = 0; k < 3; k++) q[k] = m[k][0] * p->centre[0] + m[k][1] * p->centre[1] + m[k][2] * p->centre[2] + m[k][3];
        for (int k = 0; k < 4; k++) if (bords[k][0] * q[0] + bords[k][1] * q[1] + bords[k][2] * q[2] < -r) dehors = 1;
        if (dehors || q[2] > r || q[2] < -loin_max - r) continue;
        f32 uv[2][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}};
        if (p->uv >= 0) { const f32 (*u)[4] = s->mondes[p->uv]; for (int k = 0; k < 2; k++) { uv[k][0] = u[0][k]; uv[k][1] = u[1][k]; uv[k][2] = 0; uv[k][3] = u[3][k] - floorf(u[3][k]); } uv[0][2] = uv[1][2] = 0; }
        f32 loin_ = q[0] * q[0] + q[1] * q[1] + q[2] * q[2]; if (p->peau) { int o = ((const Matrice *)(s->f + ((const Peau *)(s->f + p->peau))->mat))->noeud; while (s->noeuds[o].parent >= 0) o = s->noeuds[o].parent; const f32 *e = s->mondes[o][3]; loin_ = 0; for (int k = 0; k < 3; k++) { f32 d = vue[k][0] * e[0] + vue[k][1] * e[1] + vue[k][2] * e[2] + vue[k][3]; loin_ += d * d; } }   // a piece with a skeleton is sorted by the root of its bones (the curtains of 21, 57 and 59, the water of 61)
        if (((p->melange && p->melange != 5) || devant == 2) && n_attente < ATTENTES) { Attente *x = &attente[n_attente++]; memcpy(x->m, m, sizeof m); memcpy(x->uv, uv, sizeof uv); x->couleur = c; x->distance = loin_; x->s = s; x->p = p; x->autre = NULL; x->lot = p->peau ? lots : 0; continue; }
        piece(s, p, m, uv, c);
    }
}
void scene_attendre(const f32 *q, void (*autre)(void *), void *qui)
{
    if (n_attente >= ATTENTES) return;
    Attente *x = &attente[n_attente++]; x->distance = 0; x->autre = autre; x->qui = qui; x->lot = 0;
    for (int k = 0; k < 3; k++) { f32 d = vue[k][0] * q[0] + vue[k][1] * q[1] + vue[k][2] * q[2] + vue[k][3]; x->distance += d * d; }
}
static int plus_loin(const void *a, const void *b) { int i = *(const u16 *)a, j = *(const u16 *)b; f32 d = attente[j].distance - attente[i].distance; return d > 0 ? 1 : d < 0 ? -1 : attente[i].lot && attente[i].lot == attente[j].lot ? j - i : i - j; }   // several skeletons of a group at the same place: the last one first (91)
int scene_en_attente(void) { return n_attente; }
void scene_transparents_premiers(int profondeur, int n)
{
    if (n > n_attente) n = n_attente;
    for (int i = 0; i < n; i++) ordre[i] = i;
    if (profondeur == 1) qsort(ordre, n, sizeof *ordre, plus_loin);   // 2: a test without sorting. What is fixed to the screen keeps the order of its file (seen on 30 songs of the PSP)
    GX_SetZMode(profondeur ? GX_TRUE : GX_FALSE, GX_LEQUAL, GX_FALSE);
    for (int i = 0; i < n; i++) { const Attente *x = &attente[ordre[i]]; if (x->autre) { x->autre(x->qui); GX_SetZMode(profondeur ? GX_TRUE : GX_FALSE, GX_LEQUAL, GX_FALSE); continue; } piece(x->s, x->p, x->m, x->uv, x->couleur); }
    n_attente -= n; memmove(attente, attente + n, n_attente * sizeof *attente); GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
}
void scene_transparents(int profondeur) { scene_transparents_premiers(profondeur, ATTENTES); }
