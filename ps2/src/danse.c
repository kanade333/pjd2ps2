// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "danse.h"
#include "fichiers.h"
#include <string.h>

#define IPS 30.0f  // keys per second

DanseFichier *danse_charger(const char *nom)
{
    DanseFichier *d = fichier_charger(nom, NULL);
    return d && !memcmp(d->magie, "DAN2", 4) && d->n_os <= OS_MAX ? d : NULL;
}

const MouvementFichier *danse_mouvement(const DanseFichier *d, int numero)
{
    const MouvementFichier *m = DANS(d, d->mouvements, MouvementFichier);
    for (u32 i = 0; i < d->n_mouvements; i++)
        if (m[i].numero == numero)
            return &m[i];
    return NULL;
}

typedef struct { Vec4 q[OS_MAX]; float racine[3]; } Pose;

static void lire(const DanseFichier *d, const MouvementFichier *m, float s, Pose *p)
{
    const Vec4 *rac = DANS(d, m->racines, Vec4);
    if (m->duree > 0 && s >= m->duree)
        s = m->tenue ? m->duree : fmodf(s, m->duree);
    float image = s <= 0 ? 0 : s * IPS;
    if (image > m->n_images - 1)
        image = m->n_images - 1;
    u32 i = (u32)image, j = i + 1 < m->n_images ? i + 1 : i;
    float f = image - i;
    const s16 *a = DANS(d, m->quats, s16) + i * d->n_os * 4, *b = DANS(d, m->quats, s16) + j * d->n_os * 4;
    for (u32 k = 0; k < d->n_os; k++, a += 4, b += 4)
        for (int c = 0; c < 4; c++)
            p->q[k][c] = a[c] + (b[c] - a[c]) * f;
    for (int c = 0; c < 3 && m->racine >= 0; c++)
        p->racine[c] = rac[i][c] + (rac[j][c] - rac[i][c]) * f;
}

void danse_pose_melee(const DanseFichier *d, const MouvementFichier *m, float s, const MouvementFichier *avant, float s_avant, float part,
                      const Mat4 *racine, Mat4 *monde)
{
    const s8 *parents = DANS(d, d->parents, s8);
    const Vec4 *tr = DANS(d, d->translations, Vec4);
    static Pose p, v;
    lire(d, m, s, &p);
    if (avant && part < 1) {
        lire(d, avant, s_avant, &v);
        for (u32 k = 0; k < d->n_os; k++) {
            float *a = v.q[k], *b = p.q[k];
            float g = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3] < 0 ? part - 1 : 1 - part;
            for (int c = 0; c < 4; c++)
                b[c] = b[c] * part + a[c] * g;
        }
        for (int c = 0; c < 3 && avant->racine == m->racine; c++)
            p.racine[c] = p.racine[c] * part + v.racine[c] * (1 - part);
    }
    for (u32 k = 0; k < d->n_os; k++) {
        const float *q = p.q[k];
        float n = 1 / sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
        Mat4 l;
        mat_quat(l, q[0] * n, q[1] * n, q[2] * n, q[3] * n);
        memcpy(l[3], (int)k == m->racine ? p.racine : tr[k], 12);
        l[3][3] = 1;
        if (parents[k] >= 0)
            mat_mul(monde[k], l, monde[parents[k]]);
        else if (racine)
            mat_mul(monde[k], l, *racine);
        else
            memcpy(monde[k], l, sizeof(Mat4));
    }
}

void danse_pose(const DanseFichier *d, const MouvementFichier *m, float s, const Mat4 *racine, Mat4 *monde)
{
    danse_pose_melee(d, m, s, NULL, 0, 1, racine, monde);
}

void danse_matrices(const DanseFichier *d, const Mat4 *monde, const u8 (*table)[2], int n, const Mat4 vp, Mat4 *finales)
{
    const Mat4 *inv = d ? DANS(d, d->inverses, Mat4) : NULL;
    const u8 *os = d ? DANS(d, d->os_de_bm, u8) : NULL;
    for (int i = 0; i < n; i++) {
        if (table[i][1] == 255) {
            mat_mul(finales[i], monde[table[i][0]], vp);
        } else {
            mat_mul(finales[i], inv[table[i][1]], monde[os[table[i][1]]]);
            mat_mul(finales[i], finales[i], vp);
        }
    }
}
