// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "miku.h"
#include "scene.h"
#include <string.h>

Modele miku_corps, miku_tete;
Visage miku_visage;
Mat4 miku_os[OS_MAX];
static Mat4 monde_tete[OS_MAX], finales[OS_MAX], finales_tete[OS_MAX];
static Scene ombre;
static Mat4 sous;   // where the shadow is, since the last drawing
static int ombragee;

int miku_init(void) { return scene_charger(&ombre, "ombre.scn"); }

int miku_habiller(void)
{
    if (!modele_charger(&miku_corps, "corps.mdl") || !modele_charger(&miku_tete, "tete.mdl"))
        return 0;
    visage_lier(&miku_visage, &miku_corps, &miku_tete);
    return 1;
}

void miku_deshabiller(void)
{
    modele_liberer(&miku_corps);
    modele_liberer(&miku_tete);
}

static int poser(const DanseFichier *d, const Attitude *a, const Mat4 *racine, Mat4 *monde)
{
    const MouvementFichier *m = danse_mouvement(d, a->mouvement), *v = a->melange < 1 ? danse_mouvement(d, a->avant) : NULL;
    if (m)
        danse_pose_melee(d, m, a->s, v, a->s_avant, a->melange, racine, monde);
    return m != NULL;
}

void miku_ombre(Chaine *c, const Mat4 vp)
{
    if (!ombragee)
        return;
    aff_test(c, TEST_SANS_ALPHA);
    scene_dessiner(&ombre, c, vp, &(Dessin){0, 0, (const float (*)[4])sous, NULL});
    ombragee = 0;
}

static void voiles_corps(Chaine *c) { modele_voiles(&miku_corps, c, (const Mat4 *)finales); }
static void voiles_tete(Chaine *c) { modele_voiles(&miku_tete, c, (const Mat4 *)finales_tete); }

// The see-through parts of the costume wait for those of the stage
static void voile(const Modele *m, const Mat4 lieu, void (*dessiner)(Chaine *c))
{
    float p[3], q[3];
    if (!modele_voile(m, p))
        return;
    for (int k = 0; k < 3; k++)
        q[k] = p[0] * lieu[0][k] + p[1] * lieu[1][k] + p[2] * lieu[2][k] + lieu[3][k];
    scene_attendre(q, dessiner);
}

static int trop_pres(const float *hanches, const float *tete)  // or low enough to see her from below
{
    const float *o = scene_place_oeil(), x = o[0] - hanches[0], z = o[2] - hanches[2], d = x * x + z * z;
    return o[1] - hanches[1] < 2.4f && (d <= 4 || d <= 14.4f * (tete[1] - o[1]));
}

int miku_dessiner(Chaine *c, const Mat4 vp, const Attitude *a, s32 t)
{
    ombragee = 0;
    float cy = cosf(a->angle), sy = sinf(a->angle);
    Mat4 racine = {{cy, 0, -sy, 0}, {0, 1, 0, 0}, {sy, 0, cy, 0}, {a->place[0], a->place[1], a->place[2], 1}};
    if (!a->corps || (a->tete && !danse_mouvement(a->tete, a->mouvement)) || !poser(a->corps, a, &racine, miku_os))
        return 0;
    if (a->fuite && a->corps->hanches >= 0 && trop_pres(miku_os[a->corps->hanches][3], miku_os[OS_TETE][3]))
        return 0;
    ombragee = a->ombre && a->corps->hanches >= 0;
    if (ombragee) {
        const float *h = miku_os[a->corps->hanches][3];
        mat_identite(sous);
        sous[3][0] = h[0], sous[3][1] = a->hauteur, sous[3][2] = h[2];
    }
    if (a->cachee)
        return 0;
    visage_poser(&miku_visage, &miku_corps, &miku_tete, t);
    if (a->accroches)
        a->accroches(c, vp, 0);
    aff_test(c, TEST_NET);
    if (a->tete)
        poser(a->tete, a, (const Mat4 *)&miku_os[a->corps->tete], monde_tete);
    else
        memcpy(monde_tete[1], miku_os[a->corps->tete], sizeof(Mat4));  // short hair: the head is a single block
    danse_matrices(a->corps, (const Mat4 *)miku_os, miku_corps.matrices, miku_corps.f->n_matrices, vp, finales);
    modele_dessiner(&miku_corps, c, (const Mat4 *)finales);
    danse_matrices(a->tete, (const Mat4 *)monde_tete, miku_tete.matrices, miku_tete.f->n_matrices, vp, finales_tete);
    modele_dessiner(&miku_tete, c, (const Mat4 *)finales_tete);
    voile(&miku_corps, (const float (*)[4])racine, voiles_corps);
    voile(&miku_tete, (const float (*)[4])miku_os[a->corps->tete], voiles_tete);
    if (a->accroches)
        a->accroches(c, vp, 1);
    return 1;
}
