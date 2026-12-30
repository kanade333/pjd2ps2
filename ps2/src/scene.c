// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "scene.h"
#include "camera.h"
#include "fichiers.h"
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

MesuresScene scene_mesures;

int scene_charger(Scene *s, const char *nom) { return scene_ouvrir(s, fichier_charger(nom, NULL)); }

int scene_ouvrir(Scene *s, void *fichier)
{
    SceneFichier *f = fichier;
    memset(s, 0, sizeof *s);
    if (!f || memcmp(f->magie, "DSC6", 4)) {
        fichier_liberer(f);
        return 0;
    }
    s->f = f;
    s->textures = DANS(f, f->textures, TextureFichier);
    s->noeuds = DANS(f, f->noeuds, NoeudFichier);
    s->pieces = DANS(f, f->pieces, PieceFichier);
    s->groupes = DANS(f, f->groupes, GroupeFichier);
    s->couleurs = DANS(f, f->couleurs, SequenceFichier);
    s->cameras = DANS(f, f->cameras, CameraFichier);
    s->mondes = memalign(16, (f->n_noeuds + 1) * sizeof(Mat4));
    aff_textures(s->textures, f->n_textures, f);
    return 1;
}

void scene_liberer(Scene *s)
{
    aff_textures_vider();
    free(s->mondes);
    fichier_liberer(s->f);
    memset(s, 0, sizeof *s);
}

// ---- animation ----

typedef struct { int a, b; float f; } Place;  // between keys a and b

static Place placer(const SequenceFichier *q, const float *cles, float t)
{
    int n = q->n;
    float d = q->duree;
    if (q->mode == ALLER_RETOUR && d > 0) {
        t = fmodf(t, 2 * d);
        t = t > d ? 2 * d - t : t;
    } else if (q->mode != TENUE && d > 0 && t > d)  // exactly at the end: still the last key
        t = fmodf(t, d);
    if (n == 1 || t <= cles[0])
        return (Place){0, 0, 0};
    float fin = cles[n - 1];
    if (t >= fin) {
        if (q->mode == BOUCLE_CONTINUE && d > fin)
            return (Place){n - 1, 0, (t - fin) / (d - fin)};
        return (Place){n - 1, n - 1, 0};
    }
    int a = 0, b = n - 1;
    while (b - a > 1) {
        int m = (a + b) / 2;
        if (cles[m] <= t)
            a = m;
        else
            b = m;
    }
    return (Place){a, b, (t - cles[a]) / (cles[b] - cles[a])};
}

// Value of a channel of `n` numbers; `pas`: numbers per key in the file
static void interpoler(float *r, const u8 *base, u32 cles, u32 controles, int pas, int n, int mode, Place p)
{
    const float *v = (const float *)(base + cles), *a = v + p.a * pas, *b = v + p.b * pas;
    float f = p.f, g = 1 - f;
    if (mode == PALIER)
        f = 0, g = 1;
    if (mode == BEZIER && p.a != p.b) {
        const float *c = (const float *)(base + controles) + 6 * p.a;
        float k0 = g * g * g, k1 = 3 * f * g * g, k2 = 3 * f * f * g, k3 = f * f * f;
        for (int i = 0; i < 3; i++)
            r[i] = k0 * a[i] + k1 * c[i] + k2 * c[3 + i] + k3 * b[i];
        return;
    }
    if (n == 4 && a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0)
        f = -f;  // quaternions: the shortest way
    for (int i = 0; i < n; i++)
        r[i] = g * a[i] + f * b[i];
}

static void matrice_sequence(Mat4 m, const u8 *base, const SequenceFichier *q, float t)
{
    Place p = placer(q, (const float *)(base + q->temps), t);
    float v[4];
    if (q->canaux & CANAL_EULER) {
        interpoler(v, base, q->r, q->cr, 4, 3, q->ir, p);
        const float rad = 0.017453293f;
        float cx = cosf(v[0] * rad), sx = sinf(v[0] * rad), cy = cosf(v[1] * rad), sy = sinf(v[1] * rad);
        float cz = cosf(v[2] * rad), sz = sinf(v[2] * rad);
        m[0][0] = cy * cz;                m[0][1] = cy * sz;                m[0][2] = -sy;
        m[1][0] = sx * sy * cz - cx * sz; m[1][1] = sx * sy * sz + cx * cz; m[1][2] = sx * cy;
        m[2][0] = cx * sy * cz + sx * sz; m[2][1] = cx * sy * sz - sx * cz; m[2][2] = cx * cy;
    } else if (q->canaux & CANAL_QUATERNION) {
        interpoler(v, base, q->r, q->cr, 4, 4, q->ir, p);
        float n = 1 / sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]);
        mat_quat(m, v[0] * n, v[1] * n, v[2] * n, v[3] * n);
    } else
        mat_identite(m);
    m[0][3] = m[1][3] = m[2][3] = 0;
    m[3][3] = 1;
    v[0] = v[1] = v[2] = 0;
    if (q->canaux & CANAL_T)
        interpoler(v, base, q->t, q->ct, 3, 3, q->it, p);
    const float *c = q->pivot;
    for (int i = 0; i < 3; i++)
        m[3][i] = v[i] + c[i] - (c[0] * m[0][i] + c[1] * m[1][i] + c[2] * m[2][i]);
    if (q->canaux & CANAL_S) {
        interpoler(v, base, q->s, q->cs, 3, 3, q->is, p);
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                m[i][j] *= v[i];
    }
}

// An object attached to a stage loops on its own clock
static float heure(const u8 *base, u32 numero, float t)
{
    if (!numero)
        return t;
    const HorlogeFichier *h = DANS(base, ((const SceneFichier *)base)->horloges, HorlogeFichier) + numero - 1;
    return h->duree > 0 ? fmodf(t + h->decalage, h->duree) : t;
}

static Mat4 oeil;  // camera of the current frame

void scene_oeil(const Mat4 camera) { memcpy(oeil, camera, sizeof oeil); }
const float *scene_place_oeil(void) { return oeil[3]; }

// Billboard facing the camera: it keeps its position, but neither the rotation nor the size of its parents
static void orienter(Mat4 m, const float *place, int mode)
{
    float *x = m[0], *y = m[1], *z = m[2];
    for (int i = 0; i < 3; i++) {
        z[i] = oeil[3][i] - place[i];
        y[i] = mode == 4 ? oeil[1][i] : i == 1;
        m[3][i] = place[i];
        m[i][3] = 0;
    }
    m[3][3] = 1;
    croix(x, y, z);
    normer(x);
    if (mode == 4)
        croix(y, z, x);
    else
        croix(z, x, y);
    normer(y);
    normer(z);
}

static void poser(Scene *s, u32 debut, u32 n, float t, const float (*monde)[4])
{
    const u8 *base = (const u8 *)s->f;
    for (u32 i = debut; i < debut + n; i++) {
        const NoeudFichier *o = &s->noeuds[i];
        Mat4 m;
        if (o->panneau && o->panneau != NOEUD_UV) {
            static const float origine[3];
            orienter(s->mondes[i], o->parent >= 0 ? s->mondes[o->parent][3] : monde ? monde[3] : origine, o->panneau);
            continue;
        }
        if (o->sequence) {
            const SequenceFichier *q = DANS(base, o->sequence, SequenceFichier);
            matrice_sequence(m, base, q, heure(base, q->horloge, t));
        } else
            memcpy(m, o->m, sizeof m);
        if (o->parent >= 0)
            mat_mul(s->mondes[i], m, s->mondes[o->parent]);
        else if (monde && !o->panneau)
            mat_mul(s->mondes[i], m, monde);
        else
            memcpy(s->mondes[i], m, sizeof m);
    }
}

const CameraFichier *scene_camera(Scene *s, int numero, float t, Mat4 m)
{
    for (u32 i = 0; s->f && i < s->f->n_cameras; i++) {
        const CameraFichier *c = &s->cameras[i];
        if (c->numero != numero)
            continue;
        if (c->noeud < 0) {
            mat_identite(m);
            return c;
        }
        int racine = c->noeud;
        while (s->noeuds[racine].parent >= 0)
            racine = s->noeuds[racine].parent;
        poser(s, racine, c->noeud - racine + 1, t, NULL);
        memcpy(m, s->mondes[c->noeud], sizeof(Mat4));
        for (int k = 0; k < 3; k++)
            normer(m[k]);
        return c;
    }
    return NULL;
}

// ---- drawing ----

void scene_ecran(Chaine *c)
{
    scene_portee(1);
    // the picture covers the whole 4096 x 4096 area of the GS: only the triangles that leave it are discarded
    static const float z = 65504.0f / 32;
    float *f = (float *)(c->p + 2);
    u32 *q = (u32 *)(c->p + 1);
    ch_tag(c, DMA_CNT, 3, 0, VIF_FLUSHE, VIF_STCYCL(1, 1));
    q[0] = q[1] = q[2] = VIF_NOP;
    q[3] = VIF_UNPACK_V4_32(2, 0);
    f[0] = 2047 * aff_taille; f[1] = 2047 * aff_taille; f[2] = z; f[3] = 0;
    f[4] = 2048; f[5] = 2048; f[6] = z; f[7] = 0;
    c->p += 3;
}

#define KX (LARGEUR / 2 / 2047.0f)  // share of the GS area taken by the picture
#define KY (HAUTEUR / 2 / 2047.0f)

enum { DEHORS, VISIBLE, DEDANS, A_CHEVAL };  // outside the picture, inside the picture, inside the GS area, across its edge

// Edges, in the space of the piece, stored by fours: group 0 = sides of the picture, 1 = sides of the GS area (where the
// VU1 gives up), 2 = near and far (twice). a[k][j]: coefficient k (x, y, z, constant) of edge j; positive = inside.
typedef struct { Vec4 a[4], n[3]; } Quatre;  // n: absolute values of a[0..2]
typedef struct { Quatre q[3]; float longueur[3][4]; } Bords __attribute__((aligned(16)));

static void bords_de(Bords *b, const Mat4 m)
{
    for (int k = 0; k < 4; k++) {
        float x = m[k][0], y = m[k][1], z = m[k][2], w = m[k][3], u = w * KX, v = w * KY;
        float *i = b->q[0].a[k], *g = b->q[1].a[k], *p = b->q[2].a[k];
        i[0] = u - x; i[1] = u + x; i[2] = v - y; i[3] = v + y;
        g[0] = w - x; g[1] = w + x; g[2] = w - y; g[3] = w + y;
        p[0] = p[2] = w - z; p[1] = p[3] = w + z;
    }
    for (int g = 0; g < 3; g++)
        for (int j = 0; j < 4; j++) {
            float s = 0;
            for (int k = 0; k < 3; k++) {
                float c = b->q[g].a[k][j];
                b->q[g].n[k][j] = fabsf(c);
                s += c * c;
            }
            b->longueur[g][j] = sqrtf(s);
        }
}

// Bounding sphere of a piece
static int situer(const Bords *b, const float *c, float r)
{
    int etat = VISIBLE;
    for (int g = 0; g < 3; g += 2)
        for (int j = 0; j < (g ? 2 : 4); j++) {
            const Vec4 *a = b->q[g].a;
            float d = a[0][j] * c[0] + a[1][j] * c[1] + a[2][j] * c[2] + a[3][j], l = r * b->longueur[g][j];
            if (d < -l)
                return DEHORS;
            if (d >= l)
                continue;
            a = b->q[1].a;
            if (g || a[0][j] * c[0] + a[1][j] * c[1] + a[2][j] * c[2] + a[3][j] < r * b->longueur[1][j])
                etat = A_CHEVAL;
            else if (etat == VISIBLE)
                etat = DEDANS;
        }
    return etat;
}

// Bounding boxes of the packets of a piece, on the VU0: outside if an edge has the whole box behind it
static void situer_boites(u8 *etats, const Bords *b, const Vec4 *boites, int n)
{
    __asm__ volatile(
#define GROUPE(o, x, y, z, w, i, j, k) \
        "lqc2 $vf" #x ", 0+" #o "(%0)\nlqc2 $vf" #y ", 16+" #o "(%0)\nlqc2 $vf" #z ", 32+" #o "(%0)\nlqc2 $vf" #w ", 48+" #o "(%0)\n" \
        "lqc2 $vf" #i ", 64+" #o "(%0)\nlqc2 $vf" #j ", 80+" #o "(%0)\nlqc2 $vf" #k ", 96+" #o "(%0)\n"
        GROUPE(0, 10, 11, 12, 13, 14, 15, 16) GROUPE(112, 17, 18, 19, 20, 21, 22, 23) GROUPE(224, 24, 25, 26, 27, 28, 29, 30)
        : : "r"(b));
    for (int p = 0; p < n; p++, boites += 2) {
        u32 dehors, travers;
        // d: signed distance from the center to each edge; e: half size of the box in that direction
#define DISTANCES(d, e, x, y, z, w, i, j, k) \
        "vmulax.xyzw $ACC, $vf" #x ", $vf1x\nvmadday.xyzw $ACC, $vf" #y ", $vf1y\n" \
        "vmaddaz.xyzw $ACC, $vf" #z ", $vf1z\nvmaddw.xyzw $vf" #d ", $vf" #w ", $vf0w\n" \
        "vmulax.xyzw $ACC, $vf" #i ", $vf2x\nvmadday.xyzw $ACC, $vf" #j ", $vf2y\nvmaddz.xyzw $vf" #e ", $vf" #k ", $vf2z\n"
        __asm__ volatile("lqc2 $vf1, 0(%2)\nlqc2 $vf2, 16(%2)\n"
                         DISTANCES(3, 4, 10, 11, 12, 13, 14, 15, 16)
                         DISTANCES(5, 6, 17, 18, 19, 20, 21, 22, 23)
                         DISTANCES(7, 8, 24, 25, 26, 27, 28, 29, 30)
                         "vadd.xyzw $vf3, $vf3, $vf4\nvsub.xyzw $vf5, $vf5, $vf6\nvadd.xyzw $vf4, $vf7, $vf8\nvsub.xyzw $vf6, $vf7, $vf8\n"
                         "vmini.xyzw $vf3, $vf3, $vf4\nvmini.xyzw $vf5, $vf5, $vf6\n"
                         "qmfc2 %0, $vf3\nqmfc2 %1, $vf5\n"
                         "psraw %0, %0, 31\npsraw %1, %1, 31\nppach %0, $0, %0\nppach %1, $0, %1\n"  // a negative sign among the four?
                         "sltu %0, $0, %0\nsltu %1, $0, %1\n"
                         : "=&r"(dehors), "=&r"(travers) : "r"(boites));
        etats[p] = dehors ? DEHORS : travers ? A_CHEVAL : DEDANS;
    }
}

typedef struct {
    float p[4];     // before division: from -w to w inside the GS area
    float uv[2], c[4];
} Coin;

// Clips a polygon by one edge of the area: we keep w - signe * axe >= 0
static int couper(Coin *r, const Coin *s, int n, int axe, float signe)
{
    int k = 0;
    const Coin *a = &s[n - 1];
    float da = a->p[3] - signe * a->p[axe];
    for (int i = 0; i < n; i++) {
        const Coin *b = &s[i];
        float db = b->p[3] - signe * b->p[axe];
        if ((da >= 0) != (db >= 0)) {
            float f = da / (da - db);
            const float *x = (const float *)a, *y = (const float *)b;
            float *z = (float *)&r[k++];
            for (int j = 0; j < 10; j++)
                z[j] = x[j] + (y[j] - x[j]) * f;
        }
        if (db >= 0)
            r[k++] = *b;
        a = b;
        da = db;
    }
    return k;
}

// Same computation as the VU1, on the VU0. Returns in `liste` the triangles to clip (their last vertex, and which edges they
// cross): they stick out of the area, without being entirely on one side of the picture. 6 bits per vertex: +x -x +y -y +z -z
typedef struct { u8 sommet, bords; } ACouper;

// Bit 0 of each group of 6 bits: this group is not zero
static inline u32 un_par_sommet(u32 x)
{
    x |= x >> 3;
    return (x | x >> 1 | x >> 2) & 0x41041;
}

static int transformer(Vec4 *r, ACouper *liste, const Vec4 *v, int n, const Mat4 m)
{
    static const Vec4 serre __attribute__((aligned(16))) = {1 / KX, 1 / KY, 1, 1};
    __asm__ volatile("lqc2 $vf5, 0(%0)\nlqc2 $vf6, 16(%0)\nlqc2 $vf7, 32(%0)\nlqc2 $vf8, 48(%0)\nlqc2 $vf9, 0(%1)\n" : : "r"(m), "r"(serre));
    u64 zone = 0, image = 0;  // the last vertices, the most recent at the bottom
    int k = 0;
    for (int i = 0; i < n; i += 4) {
        u32 a, b;
#define SOMMET(k, reg) \
        "lqc2 $vf1, " #k "(%2)\n" \
        "vmulax.xyzw  $ACC, $vf5, $vf1x\n" \
        "vmadday.xyzw $ACC, $vf6, $vf1y\n" \
        "vmaddaz.xyzw $ACC, $vf7, $vf1z\n" \
        "vmaddw.xyzw  $vf" #reg ", $vf8, $vf0w\n" \
        "vclipw.xyz   $vf" #reg ", $vf" #reg "w\n" \
        "sqc2 $vf" #reg ", " #k "(%3)\n"
        __asm__ volatile(SOMMET(0, 11) SOMMET(16, 12) SOMMET(32, 13) SOMMET(48, 14)
                         "vmul.xyz $vf15, $vf11, $vf9\nvmul.xyz $vf16, $vf12, $vf9\nvmul.xyz $vf17, $vf13, $vf9\nvmul.xyz $vf18, $vf14, $vf9\n"
                         "vnop\n"
                         "cfc2 %0, $18\n"
                         "vclipw.xyz $vf15, $vf11w\nvclipw.xyz $vf16, $vf12w\nvclipw.xyz $vf17, $vf13w\nvclipw.xyz $vf18, $vf14w\n"
                         "vnop\nvnop\nvnop\nvnop\nvnop\n"
                         "cfc2 %1, $18\n"
                         : "=&r"(a), "=&r"(b) : "r"(v + i), "r"(r + i) : "memory");
        zone = zone << 24 | (a & 0xffffff);
        image = image << 24 | (b & 0xffffff);
        u32 sort = zone | zone >> 6 | zone >> 12, pris = un_par_sommet(sort) & ~un_par_sommet(image & image >> 6 & image >> 12);
        for (int j = i, d = 18; pris; j++, d -= 6)
            if (pris >> d & 1) {
                pris ^= 1 << d;
                if (j >= 2 && j < n)
                    liste[k++] = (ACouper){j, sort >> d & 63};
            }
    }
    return k;
}

static inline u32 en_entier(float f) { return (u32)(s32)f; }

// The PSP does not clip a triangle that reaches too far: as soon as one corner, in front of the near side, falls more than 2048 dots
// from the middle of its 480 x 272 picture, the whole triangle is thrown away. A shaft of light seen from too close vanishes that way.
int scene_garder;
static float portee[2];
void scene_portee(float serrage) { portee[0] = 2048 / 240.0f * KX * serrage; portee[1] = 2048 / 240.0f * KY * ecran_aspect * serrage; }
static inline int trop_loin(const float *v) { return v[2] < v[3] && (fabsf(v[0]) > portee[0] * v[3] || fabsf(v[1]) > portee[1] * v[3]); }

// The VU1 discards the triangles that leave the GS area or pass behind the eye: we clip them here.
static void reprendre(const PieceFichier *p, const u8 *vif, const u16 *paquets, int nombre, Chaine *c, const Mat4 m, const float *teinte, const float *place)
{
    static const float z = 65504.0f / 32;
    static Vec4 s[84];
    static ACouper liste[84];
    int ouvert = 0;
    while (nombre--) {
        const u32 *w = (const u32 *)(vif + *paquets++ * PAQUET_QWC * 16);
        // a packet: codes, GIF tag, codes, positions + flags; then code + uv, code + colors, MSCAL
        const u32 *tag = w + 4;
        int n = w[11] >> 16 & 255;
        const Vec4 *xyz = (const Vec4 *)(w + 12);
        const s16 *uv = (const s16 *)(w + 13 + 4 * n);
        const u8 *rvb = (const u8 *)(w + 14 + 5 * n);
        u32 prim = (tag[1] >> 15 & 0x7f8) | 5;  // same settings, as a fan
        n = transformer(s, liste, xyz, n, m);
        for (const ACouper *l = liste; l < liste + n; l++) {
            int i = l->sommet, bords = l->bords;
            u32 d = ((const u32 *)xyz[i])[3];
            if (d & 1)
                continue;
            const float *A = s[i - 2], *B = s[i - 1], *C = s[i];
            float x = A[3] * KX, y = B[3] * KX, u = C[3] * KX;
            if ((A[0] > x && B[0] > y && C[0] > u) || (A[0] < -x && B[0] < -y && C[0] < -u))
                continue;  // everything is to the right of the picture, or to the left
            x = A[3] * KY, y = B[3] * KY, u = C[3] * KY;
            if ((A[1] > x && B[1] > y && C[1] > u) || (A[1] < -x && B[1] < -y && C[1] < -u))
                continue;
            if (p->faces) {
                float det = A[0] * (B[1] * C[3] - B[3] * C[1]) - A[1] * (B[0] * C[3] - B[3] * C[0]) + A[3] * (B[0] * C[1] - B[1] * C[0]);
                if ((det > 0) != !!(d & 0x20))
                    continue;
            }
            if (trop_loin(A) || trop_loin(B) || trop_loin(C)) {
                scene_mesures.jetes++;
                if (!scene_garder)
                    continue;
            }
            // a vertex behind the eye has its signs flipped: we then test every edge
            if (A[3] <= 0 || B[3] <= 0 || C[3] <= 0)
                bords = 63;
            Coin t[2][12], *de = t[0], *vers = t[1];
            for (int k = 0; k < 3; k++) {
                int j = i - 2 + k;
                memcpy(de[k].p, s[j], 16);
                de[k].uv[0] = uv[2 * j] * place[0] + uv[2 * j + 1] * place[2] + place[4];
                de[k].uv[1] = uv[2 * j] * place[1] + uv[2 * j + 1] * place[3] + place[5];
                for (int l = 0; l < 4; l++)
                    de[k].c[l] = rvb[4 * j + l] * teinte[l];
            }
            int k = 3, cote = 63;
            if (bords & 16) {
                k = couper(vers, de, k, 2, 1);
                Coin *x = de;
                de = vers;
                vers = x;
            }
            // everything is now in front of the eye: which edges does it still cross, is it entirely on one side of the picture?
            bords &= 32;
            for (int j = 0; j < k; j++) {
                const float *v = de[j].p, w = v[3], x = w * KX, y = w * KY;
                bords |= (v[0] > w) | (v[0] < -w) << 1 | (v[1] > w) << 2 | (v[1] < -w) << 3;
                cote &= (v[0] > x) | (v[0] < -x) << 1 | (v[1] > y) << 2 | (v[1] < -y) << 3;
            }
            if (cote)
                continue;
            for (int b = 0; b < 6 && k >= 3; b++) {
                if (!(bords >> b & 1))
                    continue;
                k = couper(vers, de, k, b / 2, b & 1 ? -1 : 1);
                Coin *x = de;
                de = vers;
                vers = x;
            }
            if (k < 3)
                continue;
            if (!ouvert) {
                ouvert = 1;
                c->bloc = c->p;
                ch_tag(c, DMA_CNT, 0, 0, VIF_FLUSH, VIF_DIRECT(0));
            }
            scene_mesures.polygones++;
            c->p->dw[0] = (u64)(k | 1 << 15) | (u64)1 << 46 | (u64)prim << 47 | (u64)3 << 60;
            c->p->dw[1] = 0x512;
            c->p++;
            for (int j = 0; j < k; j++) {
                const Coin *v = &de[j];
                float q = 1 / v->p[3];
                float *g = (float *)c->p;
                u32 *e = (u32 *)c->p;
                g[0] = v->uv[0] * q; g[1] = v->uv[1] * q; g[2] = q; g[3] = 0;
                for (int l = 0; l < 4; l++)
                    e[4 + l] = en_entier(v->c[l]);
                e[8] = en_entier((v->p[0] * q * (2047 * aff_taille) + 2048) * 16);
                e[9] = en_entier((v->p[1] * q * (2047 * aff_taille) + 2048) * 16);
                e[10] = en_entier((v->p[2] * q * z + z) * 16);
                e[11] = 0;
                c->p += 3;
            }
        }
    }
    if (ouvert) {
        u32 n = c->p - c->bloc - 1;
        u32 *t = (u32 *)c->bloc;
        t[0] |= n;
        t[3] |= n;
        scene_mesures.reprises++;
    }
}

static void teinter(float *r, const Scene *s, const PieceFichier *p, float t, const float *teinte)
{
    for (int i = 0; i < 4; i++)
        r[i] = teinte ? teinte[i] : 1;
    if (p->couleur < 0)
        return;
    const SequenceFichier *q = &s->couleurs[p->couleur];
    const u8 *base = (const u8 *)s->f;
    float v[4];
    Place k = placer(q, (const float *)(base + q->temps), heure(base, q->horloge, t));
    const float *a = (const float *)(base + q->r) + 4 * k.a, *b = (const float *)(base + q->r) + 4 * k.b;
    for (int i = 0; i < 4; i++) {
        v[i] = a[i] + (b[i] - a[i]) * k.f;
        r[i] *= v[i] < 0 ? 0 : v[i] > 1 ? 1 : v[i];
    }
}

// Texture: u' = u r[0] + v r[2] + r[4]; v' = u r[1] + v r[3] + r[5]
static void placer_texture(float *r, const Scene *s, const PieceFichier *p)
{
    float e = p->echelle_uv;
    if (p->noeud_uv < 0) {
        r[0] = r[3] = e;
        r[1] = r[2] = r[4] = r[5] = 0;
        return;
    }
    const float (*m)[4] = (const float (*)[4])s->mondes[p->noeud_uv];
    for (int k = 0; k < 2; k++) {
        r[k] = m[0][k] * e;
        r[2 + k] = m[1][k] * e;
        r[4 + k] = m[3][k] - floorf(m[3][k]);  // textures repeat: small numbers for the GS
    }
}

// ---- drawing order ----
// Opaque pieces right away, in file order; transparent ones set aside,
// then drawn from the farthest to the nearest, without writing depth (scene_transparents).

typedef struct {
    Mat4 m;                    // all the way to the screen
    float couleur[4];
    float texture[6];
    float distance;            // squared, from the eye to the center of the piece
    Scene *s;
    const PieceFichier *p;
    int ou;
    void (*autre)(Chaine *c);  // not a piece of a scene
} Attente;

#define ATTENTE_MAX 1024
static Attente attente[ATTENTE_MAX] __attribute__((aligned(16)));
static u16 ordre[ATTENTE_MAX];
static int n_attente;

static struct { int additif; const TextureFichier *texture; } reglages;

static Mat4 regard;  // camera and projection of the skinned pieces (only one per frame)

// A bone deforms the piece: base pose -> bone -> world
static void matrice_os(Mat4 r, const Scene *s, const PeauFichier *k, int i)
{
    const float (*inverse)[4] = (const float (*)[4])DANS(s->f, k->inverses, Mat4)[i];
    if (k->noeuds[i] < 0)
        memcpy(r, inverse, sizeof(Mat4));
    else
        mat_mul(r, inverse, (const float (*)[4])s->mondes[k->noeuds[i]]);
}

// Same microcode as Miku
static void piece_peau(Chaine *c, const Scene *s, const PieceFichier *p)
{
    const PeauFichier *k = DANS(s->f, p->peau, PeauFichier);
    u32 *q = (u32 *)(c->p + 1);
    ch_tag(c, DMA_CNT, 3 + 4 * k->n, 0, VIF_FLUSHE, VIF_STCYCL(1, 1));
    q[0] = q[1] = q[2] = VIF_NOP;
    q[3] = VIF_UNPACK_V4_32(1, 2);
    q[4] = p->faces ? 0x20 : 0;
    q[5] = q[6] = q[7] = 0;
    q[8] = q[9] = q[10] = VIF_NOP;
    q[11] = VIF_UNPACK_V4_32(4 * k->n, 8);
    for (u32 i = 0; i < k->n; i++) {
        Mat4 a, b;
        matrice_os(a, s, k, i);
        mat_mul(b, (const float (*)[4])a, (const float (*)[4])regard);
        memcpy(q + 12 + 16 * i, b, 64);
    }
    c->p += 3 + 4 * k->n;
    ch_tag(c, DMA_REF, p->qwc, DANS(s->f, p->vif, u8), VIF_NOP, VIF_NOP);
}

static void piece(Chaine *c, const Scene *s, const PieceFichier *p, const Mat4 m, const float *coul, const float *place, int ou, const Bords *b)
{
    if ((p->melange == MELANGE_ADDITIF) != reglages.additif)
        aff_melange(c, reglages.additif ^= 1);
    if (p->texture >= 0 && &s->textures[p->texture] != reglages.texture)
        aff_lier_texture(c, &s->textures[p->texture]), reglages.texture = &s->textures[p->texture];
    if (p->peau) {
        piece_peau(c, s, p);
        return;
    }
    u32 *q = (u32 *)(c->p + 1);
    float *f = (float *)q;
    ch_tag(c, DMA_CNT, 9, 0, VIF_FLUSHE, VIF_STCYCL(1, 1));
    q[0] = q[1] = q[2] = VIF_NOP;
    q[3] = VIF_UNPACK_V4_32(8, 2);
    memcpy(f + 4, coul, 16);
    for (int k = 0; k < 6; k++)
        f[8 + 4 * (k >> 1) + (k & 1)] = place[k];
    q[18] = p->faces ? 0x21 : 1;
    memcpy(f + 20, m, 64);
    c->p += 9;
    const u8 *vif = DANS(s->f, p->vif, u8);
    if (ou == VISIBLE) {
        ch_tag(c, DMA_REF, p->qwc, vif, VIF_NOP, VIF_NOP);
        return;
    }
    // packet by packet: those outside the picture are not sent, those touching an edge of the area are redone
    u32 depart = cycles();
    static u16 travers[256];
    static u8 etats[256];
    int n = (p->qwc + PAQUET_QWC - 1) / PAQUET_QWC, debut = -1, t = 0;
    situer_boites(etats, b, DANS(s->f, p->boites, Vec4), n);
    for (int k = 0; k <= n; k++) {
        int e = k < n ? etats[k] : DEHORS;
        if (e == DEHORS) {
            if (debut >= 0)
                ch_tag(c, DMA_REF, (k < n ? k * PAQUET_QWC : (int)p->qwc) - debut * PAQUET_QWC, vif + debut * PAQUET_QWC * 16, VIF_NOP, VIF_NOP);
            debut = -1;
            continue;
        }
        if (debut < 0)
            debut = k;
        if (e == A_CHEVAL)
            travers[t++] = k;
    }
    if (t)
        reprendre(p, vif, travers, t, c, m, coul, place);
    scene_mesures.couper += cycles() - depart;
}

static void fermer_reglages(Chaine *c)
{
    if (reglages.additif)
        aff_melange(c, 0);
    memset(&reglages, 0, sizeof reglages);
}

void scene_dessiner(Scene *s, Chaine *c, const Mat4 vp, const Dessin *d)
{
    if (!s->f)
        return;
    u32 p0 = 0, pn = s->f->n_pieces, n0 = 0, nn = s->f->n_noeuds;
    if (d->groupe >= 0) {
        if ((u32)d->groupe >= s->f->n_groupes)
            return;
        const GroupeFichier *g = &s->groupes[d->groupe];
        p0 = g->piece, pn = g->n_pieces, n0 = g->noeud, nn = g->n_noeuds;
    }
    u32 depart = cycles();
    poser(s, n0, nn, d->t, d->monde);
    scene_mesures.poser += cycles() - depart;
    Mat4 identite, m;
    Bords bords;
    mat_identite(identite);
    const float (*monde)[4] = NULL;
    u32 groupe = 0;
    for (u32 i = p0; i < p0 + pn; i++) {
        const PieceFichier *p = &s->pieces[i];
        while (d->sauf && i >= s->groupes[groupe].piece + s->groupes[groupe].n_pieces)
            groupe++;
        if (d->sauf >> groupe & 1)
            continue;
        float coul[4] __attribute__((aligned(16)));
        teinter(coul, s, p, d->couleurs > 0 ? d->couleurs : d->t, d->teinte);
        if (p->melange && coul[3] < 1 / 255.0f)
            continue;  // invisible
        const float (*w)[4] = p->noeud >= 0 ? (const float (*)[4])s->mondes[p->noeud] : d->monde ? d->monde : (const float (*)[4])identite;
        Mat4 premier;
        if (p->peau) {  // the first bone gives the position of the whole
            matrice_os(premier, s, DANS(s->f, p->peau, PeauFichier), 0);
            w = (const float (*)[4])premier;
            memcpy(regard, vp, sizeof regard);
        }
        if (w != monde) {
            mat_mul(m, w, vp);
            bords_de(&bords, (const float (*)[4])m);
        }
        monde = p->peau ? NULL : w;
        int ou = situer(&bords, p->centre, p->rayon);
        scene_mesures.pieces++;
        if (ou == DEHORS) {
            scene_mesures.ecartees++;
            continue;
        }
        float place[6];
        placer_texture(place, s, p);
        if (d->trier && p->melange && n_attente < ATTENTE_MAX) {
            Attente *x = &attente[n_attente++];
            memcpy(x->m, m, 64);
            memcpy(x->couleur, coul, 16);
            memcpy(x->texture, place, sizeof place);
            x->distance = p->rang * 1e9f;
            for (int k = 0; k < 3; k++) {
                float e = p->centre[0] * w[0][k] + p->centre[1] * w[1][k] + p->centre[2] * w[2][k] + w[3][k] - oeil[3][k];
                x->distance += e * e;
            }
            x->s = s;
            x->p = p;
            x->ou = ou;
            x->autre = NULL;
            continue;
        }
        piece(c, s, p, (const float (*)[4])m, coul, place, ou, &bords);
    }
    fermer_reglages(c);
}

void scene_attendre(const float centre[3], void (*autre)(Chaine *c))
{
    if (n_attente >= ATTENTE_MAX)
        return;
    Attente *x = &attente[n_attente++];
    x->distance = 0;
    for (int k = 0; k < 3; k++)
        x->distance += (centre[k] - oeil[3][k]) * (centre[k] - oeil[3][k]);
    x->autre = autre;
}

static int plus_loin(const void *a, const void *b)
{
    int i = *(const u16 *)a, j = *(const u16 *)b;
    float d = attente[j].distance - attente[i].distance;
    return d > 0 ? 1 : d < 0 ? -1 : i - j;
}

void scene_transparents(Chaine *c)
{
    if (!n_attente)
        return;
    for (int i = 0; i < n_attente; i++)
        ordre[i] = i;
    qsort(ordre, n_attente, sizeof *ordre, plus_loin);
    aff_test(c, TEST_TRANSPARENT);
    for (int i = 0; i < n_attente; i++) {
        const Attente *x = &attente[ordre[i]];
        Bords b;
        if (x->autre) {
            fermer_reglages(c);
            x->autre(c);
            continue;
        }
        if (x->ou != VISIBLE)
            bords_de(&b, (const float (*)[4])x->m);
        piece(c, x->s, x->p, (const float (*)[4])x->m, x->couleur, x->texture, x->ou, &b);
    }
    fermer_reglages(c);
    n_attente = 0;
}
