// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "miku.h"
#include "scene.h"
#include <string.h>

Modele miku_corps, miku_tete;
Visage miku_visage;
Mat4 miku_os[OS_MAX];
static Mat4 monde_tete[OS_MAX], finales[OS_MAX];
static Scene ombre;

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

int miku_dessiner(Chaine *c, const Mat4 vp, const Attitude *a, s32 t)
{
    float cy = cosf(a->angle), sy = sinf(a->angle);
    Mat4 racine = {{cy, 0, -sy, 0}, {0, 1, 0, 0}, {sy, 0, cy, 0}, {a->place[0], a->place[1], a->place[2], 1}};
    if (!a->corps || (a->tete && !danse_mouvement(a->tete, a->mouvement)) || !poser(a->corps, a, &racine, miku_os))
        return 0;
    if (a->ombre && a->corps->hanches >= 0) {
        const float *h = miku_os[a->corps->hanches][3];
        Mat4 m = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {h[0], a->hauteur, h[2], 1}};
        aff_test(c, TEST_SANS_ALPHA);
        scene_dessiner(&ombre, c, vp, &(Dessin){0, 0, m, NULL});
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
    danse_matrices(a->tete, (const Mat4 *)monde_tete, miku_tete.matrices, miku_tete.f->n_matrices, vp, finales);
    modele_dessiner(&miku_tete, c, (const Mat4 *)finales);
    if (a->accroches)
        a->accroches(c, vp, 1);
    return 1;
}
