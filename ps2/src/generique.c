// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "generique.h"
#include "camera.h"
#include "danse.h"
#include "fichiers.h"
#include "modele.h"
#include "planche.h"
#include "scene.h"
#include "son.h"
#include <gs_gp.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A walk under scrolling names, which she knocks about by jumping.
// outils/generique.py did the layout: each line knows its place, in an image of 480 x 272 pixels, and the date when it is there.
// The names, the sky, the landscape and the ending are therefore deduced from the elapsed time. From one frame to the next, only the character and
// the offset of the knocked names are kept, and that offset closes little by little. Everything is in seconds: the frame rate changes nothing.
#define LIGNES_MAX 600
#define N_CIELS 5
#define FREIN 0.4f        // a line takes twice this time to stop, and as long to start again
#define APPROCHE 120      // pixels: the names already push each other before entering the image
#define RETOUR 0.35f      // in this time a knocked name covers two thirds of the way back to its place
#define VIF 1000.0f       // pixels per second: how much more a name can move to get out of the way
#define AIR 3.0f          // pixels between two names pushing each other
#define PASSES 8
#define DETOUR 40.0f      // extra pixels a name accepts to travel to pass on the side where it is expected
#define PESANTEUR 33.0f   // units per second, every second
#define LARGE 2.4f        // what pushes the names around her, in units
#define HAUTE 3.0f
#define DEPART 5.5f       // where she stops when arriving, to the right of the middle
#define PROFIL 0.85f      // radians: how far she turns to walk
#define ENCHAINER 0.15f   // seconds from one animation to the next
#define OS 32

enum { REPOS, MARCHE, COURSE, SAUT, PIROUETTE };
static const struct {
    u8 n, mouvements[5];  // those of hachune.dan that fit, one or another at random
    float cadence;
    float duree;          // seconds of animation before moving on to what follows, 0 = never
    u8 suite;
    float vitesse;        // units per second: when walking, or upward at the start of a jump
} ALLURES[] = {
    [REPOS] = {5, {1, 2, 3, 4, 6}, 1, 4, REPOS, 0},      // waves a leek, or two, sways, takes a deep breath, waves her hand
    [MARCHE] = {2, {7, 10}, 1.7f, 0, 0, 7},
    [COURSE] = {2, {8, 12}, 1.7f, 0, 0, 18},
    [SAUT] = {1, {13}, 1, 0, 0, 12.5f},                  // arms spread, hair in the air
    [PIROUETTE] = {2, {9, 11}, 2.5f, 1.95f, SAUT, 11},   // two spins; three jumps in a row fit in the image in 16:9
};

typedef struct { float p[2], t[2]; } Rect;  // top left corner and size, width then height
typedef struct {
    Rect r;               // where the line is
    float but[2];         // where it should be
    int rang;             // who pushes it: 0 the character, 1 a name she pushes, and so on; LIBRE: nobody
    int ligne;
} Nom;
enum { LIBRE = 99 };

static GeneriqueFichier *fichier;
static const LigneGenerique *lignes;
static float instant;
static u32 horloge;       // the same thing in microseconds: a sum of small floats would fall behind in ten minutes

static Nom noms[64];      // on screen or nearly
static int n_noms;
static u32 premiere;      // of the lines that have not left yet
static float ecarts[LIGNES_MAX][2];

static Planche police, ciels[N_CIELS], logos[4];  // logos[0]: the final picture, full screen
static Scene vue, paysages[4];                    // the last one: the thank-you
static const CameraFichier *objectif;
static Mat4 camera;       // it does not move, and points straight ahead
static float echelle;     // pixels per unit, where she walks
static float sol, bord;   // height of the ground, in pixels; from the middle to the point where she has disappeared, in units

static Modele corps;
static const DanseFichier *danse;
static struct {
    float x, y, vx, vy;   // x: 0 in the middle of the image
    float cap;
    int sauts;            // since leaving the ground
    int entre;            // she comes in on her own, as long as the player does not take control
    int etat, mouvement, avant;  // avant: the animation she is leaving
    float s, s_avant;
} moi;

int generique_charger(void)
{
    char nom[16];
    int bon = paquet_charger(PAQUET_ACTE, "credits.pak");
    fichier = bon ? fichier_charger("generique.dat", NULL) : NULL;
    bon = fichier && !memcmp(fichier->magie, "GEN2", 4) && fichier->n_lignes <= LIGNES_MAX;
    bon = bon && planche_charger(&police, "noms.pln") && planche_charger(&logos[0], "sega.pln");
    for (int i = 0; i < N_CIELS; i++) {
        sprintf(nom, "ciel%d.pln", i);
        bon = bon && planche_charger(&ciels[i], nom);
    }
    for (int i = 1; i < 4; i++) {
        sprintf(nom, "logo%d.pln", i);
        bon = bon && planche_charger(&logos[i], nom);
    }
    for (int i = 0; i < 4; i++) {
        sprintf(nom, "paysage%d.scn", i);
        bon = bon && scene_charger(&paysages[i], nom);
    }
    bon = bon && scene_charger(&vue, "vue.scn") && vue.f->n_cameras && (objectif = scene_camera(&vue, vue.cameras[0].numero, 0, camera)) != NULL;
    bon = bon && modele_charger(&corps, "hachune.mdl") && corps.f->n_matrices <= OS && (danse = danse_charger("hachune.dan")) != NULL && danse->n_os <= OS;
    if (bon) {
        lignes = DANS(fichier, fichier->lignes, LigneGenerique);
        echelle = 240 / (tanf(objectif->fov * (float)M_PI / 360) * camera[3][2]);
        sol = 136 + camera[3][1] * echelle;
        bord = 240 / echelle + LARGE * 0.7f;
        bruits_generique();
    } else
        printf("ERROR: credits\n");
    return bon;
}

void generique_liberer(void)
{
    aff_attendre();
    planche_liberer(&police);
    for (int i = 0; i < N_CIELS; i++)
        planche_liberer(&ciels[i]);
    for (int i = 0; i < 4; i++) {
        planche_liberer(&logos[i]);
        scene_liberer(&paysages[i]);
    }
    scene_liberer(&vue);
    modele_liberer(&corps);
    danse = NULL;
    fichier = NULL;
    paquet_liberer(PAQUET_ACTE);
}

static float rejoindre(float dt, float delai) { return 1 - expf(-dt / delai); }  // share of the way covered toward a goal

// ---- the character ----
// An animation of this state, with the matching shape of the face, eyebrows and hands
static void choisir(int etat)
{
    static const char *const LOTS[4] = {"faceShape", "mayuShape", "RhandShape", "LhandShape"};
    const u8 *choix = ALLURES[etat].mouvements;
    int n = ALLURES[etat].n, k = rand() % n;
    if (etat == REPOS && instant >= fichier->merci)
        k = n - 1;  // she says goodbye
    else if (choix[k] == moi.mouvement)
        k = (k + 1) % n;
    moi.avant = moi.mouvement;
    moi.s_avant = moi.s;
    moi.etat = etat;
    moi.mouvement = choix[k];
    moi.s = 0;
    const u8 *formes = fichier->formes[moi.mouvement - 1];
    for (u32 i = 0; i < corps.f->n_lots; i++)
        for (k = 0; k < 4; k++)
            if (!strcmp(corps.lots[i].nom, LOTS[k])) {
                memset(corps.poids[i], 0, sizeof corps.poids[i]);
                if (formes[k] < corps.lots[i].n_morphs)
                    corps.poids[i][formes[k]] = 1;
            }
}

static void bouger(const Manette *m, float dt)
{
    int sens = (m->boutons & PAD_RIGHT || m->gx > 0.5f) - (m->boutons & PAD_LEFT || m->gx < -0.5f);
    int allure = m->boutons & PAD_SQUARE ? COURSE : MARCHE, saute = m->appuis & PAD_CROSS && moi.sauts < 3, etat = moi.etat;
    moi.entre = moi.entre && !sens && !m->appuis && moi.x < DEPART;
    sens += moi.entre;
    if (saute) {
        etat = moi.sauts++ ? PIROUETTE : SAUT;
        moi.vy = ALLURES[etat].vitesse;
        bruit_jouer(BRUIT_GENERIQUE);
    }
    // the speed catches up with the requested one, more slowly in the air
    float delai = moi.sauts ? 0.25f : 0.1f, part = rejoindre(dt, delai), voulue = sens * ALLURES[allure].vitesse;
    moi.x += voulue * dt + (moi.vx - voulue) * delai * part;
    moi.vx += (voulue - moi.vx) * part;
    if (moi.x > bord || moi.x < -bord)  // gone out on one side, she comes back on the other
        moi.x -= moi.x > 0 ? 2 * bord : -2 * bord;
    if (moi.sauts) {
        moi.y += (moi.vy - PESANTEUR / 2 * dt) * dt;
        moi.vy -= PESANTEUR * dt;
        if (moi.y <= 0 && moi.vy < 0)
            moi.y = moi.sauts = 0;
    }
    if (!moi.sauts)
        etat = sens ? allure : REPOS;
    // at rest she looks at the player, wherever she is
    moi.cap += (atan2f(-moi.x, camera[3][2]) + sens * PROFIL - moi.cap) * rejoindre(dt, 0.08f);
    moi.s += dt * ALLURES[moi.etat].cadence;
    moi.s_avant += dt;
    if (etat != moi.etat || saute)
        choisir(etat);
    else if (ALLURES[etat].duree > 0 && moi.s >= ALLURES[etat].duree)
        choisir(ALLURES[etat].suite);
}

// ---- the names ----
// Distance left, in seconds of scrolling: steady, then an even braking until the stop
static float chemin(float t) { return t <= -FREIN ? -t : t >= FREIN ? 0 : (FREIN - t) * (FREIN - t) / (4 * FREIN); }

static float haut_ecran(void) { return 272 - 480 / ecran_aspect; }  // see generique_dessiner
static float borner(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

// To within a tenth of a pixel, otherwise rounding would cause pointless repeats
static int touche(const Rect *a, const Rect *b, float air)
{
    air -= 0.1f;
    return a->p[0] < b->p[0] + b->t[0] + air && b->p[0] < a->p[0] + a->t[0] + air && a->p[1] < b->p[1] + b->t[1] + air && b->p[1] < a->p[1] + a->t[1] + air;
}

// Moves a out of r by the shortest way; b: the line that is in r, if there is one. At equal rank, each one goes half the way
static void ecarter(Nom *a, const Rect *r, Nom *b)
{
    float plafond = haut_ecran(), air = b ? AIR : 0, moindre = 1e9f, pas = 0;
    int sens = 0;
    for (int i = 0; i < 4; i++) {  // left, right, up, down
        int k = i >> 1;
        float d = i & 1 ? r->p[k] + r->t[k] + air - a->r.p[k] : r->p[k] - air - a->r.t[k] - a->r.p[k], cout = fabsf(d);
        if (b && (i & 1 ? a->but[k] + a->r.t[k] <= b->but[k] : a->but[k] >= b->but[k] + r->t[k]))
            cout += DETOUR;  // it is expected on the other side
        if (k && (a->r.p[1] + d < plafond || a->r.p[1] + a->r.t[1] + d > sol))
            cout += 1000;
        if (cout < moindre)
            moindre = cout, pas = d, sens = k;
    }
    if (b && a->rang == b->rang) {
        pas /= 2;
        b->r.p[sens] -= pas;
    }
    a->r.p[sens] += pas;
}

static void defiler(float dt)
{
    const Rect elle = {{240 + (moi.x - LARGE / 2) * echelle, sol - (moi.y + HAUTE) * echelle}, {LARGE * echelle, HAUTE * echelle}};
    float garde = expf(-dt / RETOUR), limite = VIF * dt;
    n_noms = 0;
    for (u32 i = premiere; i < fichier->n_lignes && n_noms < (int)(sizeof noms / sizeof *noms); i++) {
        const LigneGenerique *l = &lignes[i];
        float t = instant - l->date, x = l->x + l->vitesse * (chemin(t) - chemin(l->pause - t)), *e = ecarts[i];
        if (t < 0 && x > 480 + APPROCHE)
            break;  // they are sorted in the order they enter
        if (x + l->l + (e[0] > 0 ? e[0] : 0) <= 0) {
            premiere += i == premiere;
            continue;
        }
        e[0] *= garde;
        e[1] *= garde;
        noms[n_noms++] = (Nom){{{x + e[0], l->y + e[1]}, {l->l, l->h}}, {x, l->y}, LIBRE, i};
    }
    for (int passe = 0, encore = 1; encore && passe < PASSES; passe++) {
        encore = 0;
        for (int i = 0; i < n_noms; i++)
            if (touche(&noms[i].r, &elle, 0)) {
                ecarter(&noms[i], &elle, NULL);
                encore = 1, noms[i].rang = 0;
            }
        for (int i = 1; i < n_noms; i++)
            for (int k = 0; k < i; k++) {
                Nom *a = &noms[i], *b = &noms[k];
                if (!touche(&a->r, &b->r, AIR))
                    continue;
                if (a->rang < b->rang)
                    a = b, b = &noms[i];  // a gives way
                ecarter(a, &b->r, b);
                encore = 1;
                if (a->rang > b->rang)
                    a->rang = b->rang + 1;
            }
    }
    for (int i = 0; i < n_noms; i++) {
        Nom *a = &noms[i];
        a->r.p[1] = borner(a->r.p[1], haut_ecran(), sol - a->r.t[1]);
        for (int k = 0; k < 2; k++) {
            float *e = &ecarts[a->ligne][k];
            *e += borner(a->r.p[k] - a->but[k] - *e, -limite, limite);
            a->r.p[k] = a->but[k] + *e;
        }
    }
}

// ---- sequence of events ----
float generique_instant(void) { return instant; }

void generique_debut(float saut)
{
    instant = saut;
    horloge = saut * 1000000;
    premiere = 0;
    memset(ecarts, 0, sizeof ecarts);
    memset(&moi, 0, sizeof moi);
    moi.entre = saut <= 0;
    moi.x = moi.entre ? -bord : DEPART;
    choisir(REPOS);
    defiler(0);
}

int generique_avancer(const Manette *m, float dt)
{
    static const Manette RIEN;
    float avant = instant, merci = fichier->merci, fin = fichier->fin;
    horloge += (u32)(dt * 1000000 + 0.5f);
    instant = horloge / 1000000.0f;
    if (avant < merci && instant >= merci && moi.etat == REPOS)
        choisir(REPOS);
    if (avant < merci + 2 && instant >= merci + 2)
        bruit_jouer(BRUIT_GENERIQUE + 2);
    if (avant < fin && instant >= fin)
        musique_fondu(1);
    if (avant < fin + 2 && instant >= fin + 2)
        bruit_jouer(BRUIT_GENERIQUE + 1);
    bouger(instant < fin ? m : &RIEN, dt);
    defiler(dt);
    return instant >= fin + 5;
}

// ---- drawing ----
static void voile(float part) { plan_voile(opacite(part) | 0xFFFFFF); }

// A landscape fading out over the new one, already drawn. Its pieces are opaque: blending is forced, with the gradient and the texture
static void effacer_paysage(Chaine *c, const Mat4 vp, Scene *s, float part)
{
    ch_ouvrir(c);
    ch_reg(c, GS_REG_PRMODECONT, 0);
    ch_reg(c, GS_REG_PRMODE, 1 << 3 | 1 << 4 | 1 << 6);
    ch_fermer(c);
    scene_dessiner(s, c, vp, &(Dessin){-1, instant, NULL, (const float[]){1, 1, 1, part}, 0});
    ch_ouvrir(c);
    ch_reg(c, GS_REG_PRMODECONT, 1);
    ch_fermer(c);
}

static float boucle(const MouvementFichier *m, float s) { return m && m->duree > 0 ? fmodf(s, m->duree) : 0; }

static void dessiner_personnage(Chaine *c, const Mat4 vp)
{
    static Mat4 monde[OS], finales[OS];
    float cy = cosf(moi.cap), sy = sinf(moi.cap), part = moi.s / (ENCHAINER * ALLURES[moi.etat].cadence);
    Mat4 racine = {{cy, 0, -sy, 0}, {0, 1, 0, 0}, {sy, 0, cy, 0}, {camera[3][0] + moi.x, moi.y, 0, 1}};
    const MouvementFichier *m = danse_mouvement(danse, moi.mouvement), *avant = part < 1 ? danse_mouvement(danse, moi.avant) : NULL;
    if (!m)
        return;
    danse_pose_melee(danse, m, boucle(m, moi.s), avant, boucle(avant, moi.s_avant), part, (const Mat4 *)&racine, monde);
    danse_matrices(danse, (const Mat4 *)monde, corps.matrices, corps.f->n_matrices, vp, finales);
    modele_dessiner(&corps, c, (const Mat4 *)finales);
}

static void dessiner_noms(void)
{
    for (int i = 0; i < n_noms; i++) {
        const LigneGenerique *l = &lignes[noms[i].ligne];
        const u16 *lettres = DANS(fichier, l->texte, u16);
        float x = floorf(noms[i].r.p[0] * LARGEUR / 480 + 0.5f) * 480 / LARGEUR, y = noms[i].r.p[1];  // to the nearest pixel: the text stays sharp while scrolling
        if (l->logo)
            plan_image(&logos[l->logo & 3], 0, x, y, 1, l->couleur, COIN | EN_BAS);
        for (int k = 0; k < l->n; k++) {
            float large = police.m[lettres[k]].l;
            if (lettres[k] && x < 480 && x + large > 0)
                plan_image(&police, lettres[k], x, y, 1, l->couleur, COIN | EN_BAS);
            x += large;
        }
    }
}

// The game's image is 272 lines high; a 4:3 screen shows 360, and everything is aligned to the bottom: it is the sky that goes higher
void generique_dessiner(Chaine *c)
{
    float fin = instant - fichier->fin;
    if (fin >= 1) {
        plan_debut(c);
        voile(1);
        plan_image(&logos[0], 0, 0, 0, 1, BLANC, COIN);
        voile(fin < 2 ? 2 - fin : fin - 4);
        plan_fin();
        return;
    }
    const CielGenerique *ciel = DANS(fichier, fichier->ciels, CielGenerique), *premier = ciel;
    while (ciel + 1 < premier + fichier->n_ciels && instant >= ciel[1].date)
        ciel++;
    float part = ciel > premier ? (instant - ciel->date) / ciel->fondu : 1;
    int ancien = part < 1 ? ciel[-1].numero : ciel->numero;
    scene_ecran(c);
    scene_oeil(camera);
    plan_debut(c);
    plan_marge(0);
    plan_image(&ciels[ciel->numero], 0, 0, 272 - ciels[0].m[0].h, 1, BLANC, COIN | EN_BAS);
    if (part < 1)
        plan_image(&ciels[ancien], 0, 0, 272 - ciels[0].m[0].h, 1, opacite(1 - part), COIN | EN_BAS);
    float decalage = (plan_y(0, EN_BAS) - plan_y(0, AU_MILIEU)) / 2047;
    plan_fin();
    Mat4 vp;
    camera_matrice(vp, camera, objectif->fov * (float)M_PI / 180, objectif->pres, objectif->loin);
    for (int i = 0; i < 4; i++)
        vp[i][1] += decalage * vp[i][3];
    scene_dessiner(&paysages[ciel->numero / 2], c, vp, &(Dessin){-1, instant, NULL, NULL, 1});
    if (ancien / 2 != ciel->numero / 2)
        effacer_paysage(c, vp, &paysages[ancien / 2], 1 - part);
    if (instant >= fichier->merci)
        scene_dessiner(&paysages[3], c, vp, &(Dessin){-1, instant - fichier->merci, NULL, NULL, 1});
    scene_transparents(c);
    aff_test(c, TEST_NET);
    dessiner_personnage(c, vp);
    plan_debut(c);
    plan_marge(0);
    dessiner_noms();
    voile(fin);
    plan_fin();
}
