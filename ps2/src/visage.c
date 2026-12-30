// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "visage.h"
#include "pv.h"
#include "tables.h"
#include <string.h>

// Targets of faceShape: 0-5 expressions, 6-11 mouth (A, I, U-O, laugh, anger, E), 12 eyes closed.
// Their weights, per expression: tables->clip.faces, whose last column is for target 12, and eyebrows.
#define AUCUNE_EXPRESSION 13
// combined eye movements: one bit per target of eye_baseShape
static const u8 REGARDS[9] = {1, 2, 4, 8, 1 | 4, 1 | 8, 2 | 4, 2 | 8, 0};

#define CLIN 0.06f

void visage_lier(Visage *v, const Modele *corps, const Modele *tete)
{
    v->face = modele_lot(tete, "faceShape");
    v->oeil = modele_lot(tete, "eye_baseShape");
    v->sourcils = modele_lot(tete, "mayuShape");
    v->mains[0] = modele_lot(corps, "LhandShape");
    v->mains[1] = modele_lot(corps, "RhandShape");
}

void visage_debut(Visage *v)
{
    v->expression = AUCUNE_EXPRESSION;
    v->main[0] = v->main[1] = 2;
    memset(&v->yeux, 0, sizeof v->yeux);
    memset(&v->bouche, 0, sizeof v->bouche);
    memset(&v->regard, 0, sizeof v->regard);
    v->yeux.clignements = 1;
    v->bouche.cible = 6;
    v->regard.numero = 8;
}

static float avancement(s32 debut, float duree, s32 t)
{
    float s = (t - debut) / (float)SECONDE;
    return duree <= 0 || s >= duree ? 1 : s <= 0 ? 0 : s / duree;
}

static void poids_bouche(const Visage *v, float *r, s32 t)
{
    float f = avancement(v->bouche.debut, v->bouche.duree, t);
    for (int i = 0; i < 6; i++)
        r[i] = v->bouche.avant[i] * (1 - f) + (i == v->bouche.cible ? f : 0);
}

static void poids_regard(const Visage *v, float *r, s32 t)
{
    float f = avancement(v->regard.debut, v->regard.duree, t);
    for (int i = 0; i < 4; i++)
        r[i] = v->regard.avant[i] * (1 - f) + (v->regard.actifs >> i & 1 ? v->regard.force * f : 0);
}

int visage_commande(Visage *v, int code, const s32 *p, s32 date)
{
    switch (code) {
    case CMD_EXPRESSION:
        if (p[0] == v->expression || (u32)p[0] > AUCUNE_EXPRESSION)
            break;
        v->expression = p[0];
        v->yeux.actif = v->yeux.ferme = 0;
        v->yeux.repos = date;
        v->yeux.clignements = p[0] != 1 && p[0] != 2 && p[0] != 4;  // those that already close the eyes
        break;
    case CMD_VISAGE_EDIT:  // face of an added song; beyond 13, the neutral face with closed eyes
        visage_commande(v, CMD_EXPRESSION, (s32[]){p[0] < AUCUNE_EXPRESSION ? p[0] : AUCUNE_EXPRESSION}, date);
        v->yeux.actif = v->yeux.ferme = 0;
        v->yeux.clignements = p[0] != 1 && p[0] != 2 && p[0] != 4;
        if (p[0] > AUCUNE_EXPRESSION)
            visage_commande(v, CMD_YEUX, (s32[]){1, 0}, date);
        visage_commande(v, CMD_BOUCHE, (s32[]){p[1], 100}, date);
        break;
    case CMD_YEUX:
        v->yeux.actif = 1;
        v->yeux.vers = p[0] == 1 ? 1 : p[0] == 2 ? 0 : !v->yeux.ferme;
        v->yeux.debut = date;
        v->yeux.duree = p[1] * 0.001f;
        v->yeux.clignements = 0;
        break;
    case CMD_BOUCHE:
        if (p[0] == v->bouche.cible)
            break;
        poids_bouche(v, v->bouche.avant, date);
        v->bouche.cible = p[0];
        v->bouche.debut = date;
        v->bouche.duree = p[1] * 0.001f;
        break;
    case CMD_REGARD:
        if (p[0] == v->regard.numero || (u32)p[0] > 8)
            break;
        poids_regard(v, v->regard.avant, date);
        v->regard.numero = p[0];
        v->regard.actifs = REGARDS[p[0]];
        v->regard.debut = date;
        v->regard.duree = p[1] * 0.001f;
        v->regard.force = p[2] * 0.001f;
        break;
    case CMD_MAIN:
        if ((u32)p[0] < 2)
            v->main[p[0]] = p[1];
        break;
    default:
        return 0;
    }
    return 1;
}

static float fermeture(Visage *v, s32 t)
{
    float f = v->yeux.ferme;
    if (v->yeux.actif) {
        float a = avancement(v->yeux.debut, v->yeux.duree, t);
        f = v->yeux.vers ? a : 1 - a;
        if (a >= 1) {
            v->yeux.actif = 0;
            v->yeux.ferme = v->yeux.vers;
            v->yeux.repos = t;
            if (!v->yeux.vers)
                v->yeux.clignements = 1;
        }
    }
    if (v->yeux.clignements && !v->yeux.ferme) {
        // one blink every 3 to 6 seconds; the draw depends on the date, to stay reproducible
        float s = (t - v->yeux.repos) / (float)SECONDE - 3 - ((u32)v->yeux.repos * 2654435761u >> 24) * (3 / 256.0f);
        if (s >= 0 && s < 2 * CLIN)
            f = s < CLIN ? s / CLIN : 2 - s / CLIN;
        else if (s >= 2 * CLIN)
            v->yeux.repos = t;
    }
    return f;
}

static float *poids(Modele *m, int lot)
{
    static float rebut[CIBLES_MAX];
    float *w = lot >= 0 ? m->poids[lot] : rebut;
    memset(w, 0, sizeof m->poids[0]);
    return w;
}

void visage_poser(Visage *v, Modele *corps, Modele *tete, s32 t)
{
    float e = fermeture(v, t), *w = poids(tete, v->face), *s = poids(tete, v->sourcils);
    if (v->expression < AUCUNE_EXPRESSION) {
        const float *x = tables->clip.faces[v->expression];
        for (int i = 0; i < 6; i++)
            w[i] = x[i] * (1 - e);
        w[12] = x[6] + e * (1 - x[6]);
        memcpy(s, tables->clip.sourcils[v->expression], sizeof tables->clip.sourcils[0]);
    } else
        w[12] = e;
    poids_bouche(v, w + 6, t);
    poids_regard(v, poids(tete, v->oeil), t);
    for (int i = 0; i < 2; i++) {
        float *m = poids(corps, v->mains[i]);
        if ((u32)v->main[i] < CIBLES_MAX)
            m[v->main[i]] = 1;
    }
}
