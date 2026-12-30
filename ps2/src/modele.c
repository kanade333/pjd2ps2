// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "modele.h"
#include "fichiers.h"
#include <malloc.h>
#include <stdio.h>
#include <string.h>

int modele_charger(Modele *m, const char *nom)
{
    memset(m, 0, sizeof *m);
    m->f = fichier_charger(nom, NULL);
    if (!m->f || memcmp(m->f->magie, "DMD1", 4) || m->f->n_lots > LOTS_MAX)
        return 0;
    m->textures = DANS(m->f, m->f->textures, TextureFichier);
    m->lots = DANS(m->f, m->f->lots, LotFichier);
    m->matrices = (const u8(*)[2])DANS(m->f, m->f->matrices, u8);
    aff_textures(m->textures, m->f->n_textures, m->f);
    for (u32 i = 0; i < m->f->n_lots; i++) {
        LotFichier *l = &m->lots[i];
        if (!l->n_morphs)
            continue;
        for (int k = 0; k < 2; k++) {
            m->copie[i][k] = memalign(64, l->qwc * 16);
            memcpy(m->copie[i][k], DANS(m->f, l->vif, u8), l->qwc * 16);
        }
    }
    return 1;
}

void modele_liberer(Modele *m)
{
    aff_textures_vider();
    for (int i = 0; i < LOTS_MAX; i++)
        for (int k = 0; k < 2; k++)
            free(m->copie[i][k]);
    fichier_liberer(m->f);
    memset(m, 0, sizeof *m);
}

int modele_lot(const Modele *m, const char *nom)
{
    for (u32 i = 0; i < m->f->n_lots; i++)
        if (!strcmp(m->lots[i].nom, nom))
            return i;
    return -1;
}

// Recomputes the positions of a batch: base + sum of the weighted targets
static void deformer(Modele *m, int i, int k)
{
    LotFichier *l = &m->lots[i];
    if (!memcmp(m->faits[i][k], m->poids[i], sizeof m->poids[i]))
        return;
    memcpy(m->faits[i][k], m->poids[i], sizeof m->poids[i]);
    u8 *d = m->copie[i][k] + l->positions;
    const Vec4 *base = DANS(m->f, l->base, Vec4);
    for (u32 n = 0, p = 0; n < l->n_sommets; p++) {
        Vec4 *v = (Vec4 *)(d + p * l->paquet);
        for (u32 j = 0; j < l->par && n < l->n_sommets; j++, n++)
            memcpy(v[j], base[n], 16);
    }
    const MorphFichier *t = DANS(m->f, l->morphs, MorphFichier);
    for (u32 c = 0; c < l->n_morphs; c++) {
        float w = m->poids[i][c];
        if (w == 0)
            continue;
        const u16 *idx = DANS(m->f, t[c].indices, u16);
        const float *dl = DANS(m->f, t[c].deltas, float);
        for (u32 j = 0; j < t[c].n; j++, dl += 3) {
            float *v = (float *)(d + idx[j] / l->par * l->paquet + idx[j] % l->par * 16);
            v[0] += dl[0] * w;
            v[1] += dl[1] * w;
            v[2] += dl[2] * w;
        }
    }
}

enum { VOILE = 2 };  // LotFichier.faces

static void dessiner(Modele *m, Chaine *c, const Mat4 *matrices, u32 voile)
{
    static int image;
    int texture = -1;
    image = aff_mesures.images & 1;
    for (u32 i = 0; i < m->f->n_lots; i++) {
        LotFichier *l = &m->lots[i];
        if ((l->faces & VOILE) != voile)
            continue;
        if ((int)l->texture != texture)
            aff_lier_texture(c, &m->textures[texture = l->texture]);
        u32 *q = (u32 *)(c->p + 1);
        ch_tag(c, DMA_CNT, 3 + 4 * l->n_matrices, 0, VIF_FLUSHE, VIF_STCYCL(1, 1));
        q[0] = q[1] = q[2] = VIF_NOP;
        q[3] = VIF_UNPACK_V4_32(1, 2);
        q[4] = l->faces & 1 ? 0x20 : 0;
        q[5] = q[6] = q[7] = 0;
        q[8] = q[9] = q[10] = VIF_NOP;
        q[11] = VIF_UNPACK_V4_32(4 * l->n_matrices, 8);
        for (u32 k = 0; k < l->n_matrices; k++)
            memcpy(q + 12 + 16 * k, matrices[l->matrices[k]], 64);
        c->p += 3 + 4 * l->n_matrices;
        const u8 *vif = DANS(m->f, l->vif, u8);
        if (l->n_morphs) {
            deformer(m, i, image);
            vif = m->copie[i][image];
        }
        ch_tag(c, DMA_REF, l->qwc, vif, VIF_NOP, VIF_NOP);
    }
}

void modele_dessiner(Modele *m, Chaine *c, const Mat4 *matrices) { dessiner(m, c, matrices, 0); }
void modele_voiles(Modele *m, Chaine *c, const Mat4 *matrices) { dessiner(m, c, matrices, VOILE); }

int modele_voile(const Modele *m, float centre[3])
{
    for (u32 i = 0; m->f && i < m->f->n_lots; i++)
        if (m->lots[i].faces & VOILE) {
            memcpy(centre, DANS(m->f, m->lots[i].base, float), 12);
            return 1;
        }
    return 0;
}
