// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "generique.h"
#include "camera.h"
#include "danse.h"
#include "fichiers.h"
#include "modele.h"
#include "planche.h"
#include "scene.h"
#include "son.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The credits as in the original game: the names cross the image and push each other aside, Hachune Miku walks, runs and jumps, pushing them all.
// The original draws 30 images per second and counts most of its speeds in images. Each of them is a step here, done in the same order, whatever
// the frame rate; the display goes from one step to the next. Layout, speeds and gestures come from generique.dat (outils/generique.py).
#define TIERS 100100                // a step: two frames of a 59.94 Hz screen, in thirds of a microsecond
#define PAS (TIERS / 3000000.0f)    // in seconds
#define LIGNES_MAX 600
#define HEURTS_MAX 40     // pairs of names pulled apart in one step
#define N_CIELS 5
#define OS 32

typedef struct { float de[2], a[2]; } Cadre;  // top left and bottom right corners

typedef struct {
    Cadre la, avant;          // where it is, and where it was one step earlier
    float but;                // where it should be, from left to right: its height never changes
    float v, pas;             // points per second, and the most it moves in one step to go back to its place
    float passe, attendu;     // seconds since it entered, and spent in its place
    u8 visible, fini;
    u8 pousse, chaine;        // moved by another name during this step; by her, directly or through others
} Nom;

typedef struct {
    float de, vers, t, duree, part;
    int actif;
} Voile;

typedef struct { float x, y, cap; } Pose;
typedef struct { int numero, formes; float date; } Geste;  // animation, its row of `formes`, and the second it started

static GeneriqueFichier *fichier;
static const LigneGenerique *lignes;
static u32 horloge;           // microseconds since the start: a sum of small floats would fall behind in ten minutes
static u32 n_pas;             // the last step done. What follows is ready for the image after it; `avant` is for its own image

static Nom noms[LIGNES_MAX];
static int premier, suivant;  // the names on their way, the last one excluded
static float attente;         // seconds since the last one started
static Cadre elle, elle_avant;  // the box around her that pushes the names, and the same one step earlier

static int ciel, ciel_avant;
static float ciel_date, ciel_duree, merci;  // seconds; merci < 0: not yet
static int remercie;          // its sound was heard

static Voile voile;           // the white
static int fin;               // where the ending is
static int image;             // the final picture is there
enum { PAS_ENCORE, QUITTER, BLANCHIR, ATTENDRE, ECLAIRCIR, MONTRER, TERMINER, FINI };

static struct {
    Pose la, avant;           // drawn after the last step, and during it
    float bond;               // how far she was moved to come back by the other side
    float v;                  // units per step
    float cap, vrille;        // degrees
    float haut, depart, t;    // the jump: height, height at its start, and time
    int sauts;                // since she left the ground
    int tourne;
    int marche, saut;         // 0 no, 1 walks or jumps, 2 runs or spins
    int marche_vue, saut_vu;  // those of her gesture
    Geste geste, prochain;    // during the last step, and after it
} moi;
static int saute, quitte;     // pressed since the last step: the jump, and START
static int muet;              // no sound: fast forward to the start of a test

static Planche police, ciels[N_CIELS], logos[4];  // logos[0]: the final picture, full screen
static Scene vue, paysages[4];                    // the last one: the thanks
static const CameraFichier *objectif;
static Mat4 camera;           // it does not move, and points straight ahead
static float echelle, sol;    // pixels per unit, where she walks, and height of the ground: in an image of 480 x 272
static Modele corps;
static const DanseFichier *danse;

int generique_charger(void)
{
    char nom[16];
    int bon = paquet_charger(PAQUET_ACTE, "credits.pak");
    fichier = bon ? fichier_charger("generique.dat", NULL) : NULL;
    bon = fichier && !memcmp(fichier->magie, "GEN3", 4) && fichier->n_lignes <= LIGNES_MAX;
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

// This processor cuts off the digits that do not fit in a float, and the PSP rounds them. It decides whether two names pushed side by side
// still touch at the next step: cut off, they would go through her four times as often as in the original
static float arrondi(double x)
{
    volatile double precis = x;  // volatile: or the compiler would do the sums with floats
    return (float)precis;
}

static float plus(float a, float b) { return arrondi((double)a + (double)b); }
static float fois(float a, float b) { return arrondi((double)a * (double)b); }

static void bruit(int n)
{
    if (!muet)
        bruit_jouer(BRUIT_GENERIQUE + n);
}

// ---- the character ----
static void decoller(int maniere)
{
    moi.sauts++;
    moi.t = fichier->saut_depart;
    moi.depart = moi.haut;
    moi.saut = maniere;
    bruit(0);
}

// The part of her side that she shows when walking this way, wherever she is seen from
static float profil(int sens) { return sens * fichier->cap - fichier->cap_pente * (moi.la.x - fichier->milieu); }

// sens: 1 to the right, -1 to the left
static void marcher(int sens, int court)
{
    const AllureGenerique *a = court ? &fichier->course : &fichier->marche;
    float v = sens * moi.v, pas = v >= 0 ? a->elan : a->retour;
    if (!moi.tourne) {
        float but = profil(sens);
        moi.cap += sens * fichier->cap_pas;
        if (sens * moi.cap >= sens * but)
            moi.cap = but;
    }
    moi.marche = 1 + !!court;
    if (court)
        v = fminf(plus(v, pas), a->vitesse);
    else {
        if (v < a->vitesse) {
            v = plus(v, pas);
            if (sens > 0 ? v > a->vitesse : v < a->vitesse)  // as in the original: to the left she walks at full speed at once
                v = a->vitesse;
        }
        if (moi.haut > 0)
            v = fminf(v, fichier->course.vitesse);
        else if (v > a->vitesse)
            v = fmaxf(v * fichier->ralenti, a->vitesse);
    }
    moi.v = sens * v;
}

static void diriger(u16 boutons)
{
    const u16 touches[2] = {PAD_RIGHT, PAD_LEFT};
    if (moi.sauts) {
        if (saute && moi.sauts < fichier->sauts)
            decoller(2);
        moi.t = plus(moi.t, fois(fichier->saut_vitesse, PAS));
        moi.haut = arrondi((double)moi.depart + (double)fichier->saut * (1 - (double)fois(moi.t, moi.t)));
        if (moi.haut < 0.001f)  // on the ground, whatever the rounding
            moi.haut = moi.sauts = 0;
    } else if (saute) {
        moi.haut = 0;
        decoller(1);
    } else {
        moi.saut = moi.tourne = 0;
        moi.vrille = 0;
    }
    moi.bond = moi.la.x > fichier->bords[1] ? -fichier->tour : moi.la.x < fichier->bords[0] ? fichier->tour : 0;
    moi.la.x = plus(moi.la.x, moi.bond);
    for (int i = 0, sens = 1; i < 2; i++, sens = -1)
        if (moi.bond && !moi.tourne && boutons & touches[i])
            moi.cap = profil(sens);
    for (int i = 0, sens = 1; i < 2; i++, sens = -1)
        if (boutons & touches[i])
            marcher(sens, boutons & PAD_SQUARE);
        else if (moi.haut <= 0 && sens * moi.v > 0) {
            moi.v *= fichier->ralenti;
            if (sens * moi.v < fichier->arret)
                moi.v = moi.marche = 0;
        }
    moi.la.x = plus(moi.la.x, moi.v);
    moi.la.y = moi.haut;
    if (moi.tourne)
        moi.vrille += fichier->vrille * PAS;
    moi.la.cap = moi.cap + moi.vrille;
}

static void jouer(const u8 *choix, int n)
{
    int numero = choix[rand() % n];
    if (numero != moi.prochain.numero)
        moi.prochain.date = (n_pas + 1) * PAS;
    moi.prochain.numero = moi.prochain.formes = numero;
}

static void suivre_marche(void)
{
    if (moi.marche == moi.marche_vue)
        return;
    moi.marche_vue = moi.marche;
    if (moi.marche == 2)
        jouer(fichier->courses, sizeof fichier->courses);
    else if (moi.marche)
        jouer(fichier->marches, sizeof fichier->marches);
    else
        jouer(fichier->repos, sizeof fichier->repos);
}

// Her gesture changes with what she does. A single jump keeps the one she had
static void choisir_geste(void)
{
    if (moi.saut != moi.saut_vu) {
        moi.saut_vu = moi.saut;
        if (moi.saut == 2) {
            jouer(fichier->vrilles, sizeof fichier->vrilles);
            moi.tourne = 1;
            moi.vrille = 0;
        } else {
            if (!moi.saut)
                moi.marche_vue = -1;
            suivre_marche();
        }
    }
    if (!moi.saut)
        suivre_marche();
}

// Face, eyebrows and hands
static void changer_formes(int rang)
{
    static const char *const LOTS[4] = {"faceShape", "mayuShape", "RhandShape", "LhandShape"};
    for (u32 i = 0; i < corps.f->n_lots; i++)
        for (int k = 0; k < 4; k++)
            if (!strcmp(corps.lots[i].nom, LOTS[k])) {
                int forme = fichier->formes[rang][k];
                memset(corps.poids[i], 0, sizeof corps.poids[i]);
                if (forme < corps.lots[i].n_morphs)
                    corps.poids[i][forme] = 1;
            }
}

// ---- the names ----
static int est_nom(int i) { return lignes[i].genre <= GEN_LOGO; }

static void poser(Cadre *c, int k, float debut, float taille)
{
    c->de[k] = debut;
    c->a[k] = plus(debut, taille);
}

// a compared with b, from left to right (k = 0) or from top to bottom (1): 1 after it, -1 before, 0 level with it
static int cote(int k, const Cadre *a, const Cadre *b) { return a->de[k] >= b->a[k] ? 1 : a->a[k] <= b->de[k] ? -1 : 0; }

// Do they overlap? bord: or only touch by an edge
static int touche(const Cadre *a, const Cadre *b, int bord)
{
    for (int k = 0; k < 2; k++)
        if (bord ? a->de[k] > b->a[k] || a->a[k] < b->de[k] : cote(k, a, b))
            return 0;
    return 1;
}

// How far a name was from her one step earlier: width plus height
static float eloignement(const Nom *n)
{
    const Cadre *a = &n->avant, *b = &elle_avant;
    float d[2];
    for (int k = 0; k < 2; k++)
        d[k] = a->de[k] > b->a[k] ? plus(a->de[k], -b->a[k]) : a->a[k] < b->de[k] ? plus(b->de[k], -a->a[k]) : 0;
    return plus(d[0], d[1]);
}

// Which one of two names gives way, and how: pushed against the other one, or back to where it was; 0: neither
enum { A_CEDE = 1, B_CEDE, A_REVIENT, B_REVIENT };
static int qui_cede(const Nom *a, const Nom *b)
{
    float loin_a = eloignement(a), loin_b = eloignement(b);
    int moins_loin = loin_a < loin_b ? B_CEDE : loin_a > loin_b ? A_CEDE : 0;
    if (a->chaine != b->chaine)
        return a->chaine ? B_CEDE : A_CEDE;
    if (!a->chaine) {
        if (!touche(&a->avant, &b->la, 1))
            return A_REVIENT;
        if (!touche(&a->la, &b->avant, 1))
            return B_REVIENT;
    } else if (moins_loin)
        return moins_loin;
    return !a->pousse ? A_CEDE : !b->pousse ? B_CEDE : moins_loin;
}

// Pulls a name apart from the first one that it overlaps, among those that started after it -> which one, 0: none
static int separer(int i)
{
    Nom *a = &noms[i];
    const float *ta = lignes[i].t;
    if (!a->visible || !est_nom(i))
        return 0;
    for (int j = i + 1; j < suivant; j++) {
        Nom *b = &noms[j];
        const float *tb = lignes[j].t;
        int cede, c[2];
        if (!b->visible || !est_nom(j) || !touche(&a->la, &b->la, 0) || !(cede = qui_cede(a, b)))
            continue;
        for (int k = 0; k < 2; k++)  // where they were before says on which side each of them stays
            c[k] = cote(k, &a->avant, cede >= A_REVIENT ? &b->la : &b->avant);
        if (!c[0] && !c[1])
            continue;
        for (int k = 1; k >= 0; k--) {
            if (!c[k])
                continue;
            if (cede == A_REVIENT)
                poser(&a->la, k, a->avant.de[k], ta[k]);
            else if (cede == B_REVIENT)
                poser(&b->la, k, b->avant.de[k], tb[k]);
            else {
                Cadre *bouge = cede == A_CEDE ? &a->la : &b->la, *reste = cede == A_CEDE ? &b->la : &a->la;
                float taille = cede == A_CEDE ? ta[k] : tb[k];
                int apres = (cede == A_CEDE) == (c[k] > 0);
                poser(bouge, k, apres ? reste->a[k] : plus(reste->de[k], -taille), taille);
                if (!k && !apres && bouge->a[k] < 0)
                    poser(bouge, k, plus(bouge->de[k], -1), taille);
            }
        }
        a->pousse = b->pousse = 1;
        if (cede == B_CEDE || cede == B_REVIENT)
            b->chaine |= a->chaine;
        else
            a->chaine |= b->chaine;
        return j;
    }
    return 0;
}

static void bousculer(void)
{
    u16 heurts[HEURTS_MAX][2];
    elle_avant = elle;
    const float pieds[2] = {plus(240, fois(plus(moi.la.x, -camera[3][0]), echelle)), plus(sol, -fois(moi.la.y, echelle))};
    poser(&elle, 0, plus(pieds[0], -fichier->boite[0]), 2 * fichier->boite[0]);
    poser(&elle, 1, plus(pieds[1], -fichier->boite[1]), fichier->boite[1]);
    for (int i = premier; i < suivant; i++) {
        const LigneGenerique *l = &lignes[i];
        Nom *a = &noms[i];
        const float but[2] = {a->but, l->p[1]};
        if (!est_nom(i))
            continue;
        a->pousse = a->chaine = 0;
        a->avant = a->la;
        for (int k = 0; k < 2; k++) {
            float reste = plus(but[k], -a->la.de[k]);
            if (reste != 0)
                poser(&a->la, k, fabsf(reste) <= a->pas ? but[k] : plus(a->la.de[k], reste < 0 ? -a->pas : a->pas), l->t[k]);
        }
        if (!touche(&elle, &a->la, 0))
            continue;
        a->chaine = 1;
        for (int k = 0; k < 2; k++) {
            int c = cote(k, &elle_avant, &a->avant);
            if (c)
                poser(&a->la, k, c < 0 ? elle.a[k] : plus(elle.de[k], -l->t[k]), l->t[k]);
        }
    }
    for (int i = premier, n = 0; i < suivant;) {
        int j = separer(i);
        if (!j) {
            i++;
            continue;
        }
        for (int k = 0; k < n; k++)
            if (heurts[k][0] == i && heurts[k][1] == j)
                return;  // going round in circles: enough for this step
        if (n == HEURTS_MAX)
            return;
        heurts[n][0] = i;
        heurts[n++][1] = j;
        i = premier;
    }
}

// The names of the next image, and what happens in it
static void defiler(void)
{
    float date = (n_pas + 1) * PAS;
    for (attente = plus(attente, PAS); suivant < (int)fichier->n_lignes && attente >= lignes[suivant].attente; suivant++) {
        attente = plus(attente, -lignes[suivant].attente);
        noms[suivant].visible = 1;
    }
    for (int i = premier; i < suivant; i++) {
        const LigneGenerique *l = &lignes[i];
        Nom *a = &noms[i];
        if (a->fini)
            continue;
        if (est_nom(i)) {
            float chemin;
            a->passe = plus(a->passe, PAS);
            chemin = fois(a->v, a->passe);
            if ((l->genre == GEN_TEXTE_ARRET || l->genre == GEN_LOGO_ARRET) && chemin >= fichier->entree) {
                if (a->attendu > l->pause)
                    chemin = fois(a->v, plus(a->passe, -a->attendu));
                else {
                    chemin = fichier->entree;
                    a->attendu = plus(a->attendu, PAS);
                }
            }
            a->but = plus(l->p[0] + fichier->entree, -chemin);
            a->fini = chemin >= fichier->sortie;
            a->visible = !a->fini;
            continue;
        }
        a->fini = 1;
        if (l->genre == GEN_CIEL && l->numero != ciel) {
            ciel_avant = ciel;
            ciel = l->numero;
            ciel_date = date;
            ciel_duree = l->pause;
        } else if (l->genre == GEN_MERCI)
            merci = date;
        else if (l->genre == GEN_FIN && !fin)
            fin = BLANCHIR;
    }
    while (premier < suivant && noms[premier].fini)
        premier++;
    bousculer();
}

// ---- sequence of events ----
static void blanchir(float vers, float duree) { voile = (Voile){1 - vers, vers, 0, duree, 1 - vers, 1}; }

static void avancer_voile(Voile *v)
{
    if (!v->actif)
        return;
    v->part = v->de + (v->vers - v->de) * v->t / v->duree;
    v->t += PAS;
    if (v->t > v->duree - PAS / 2) {
        v->part = v->vers;
        v->actif = 0;
    }
}

static void terminer(void)
{
    static u32 depuis;
    if (fin == QUITTER || fin == BLANCHIR) {
        float duree = fin == QUITTER ? fichier->quitter : fichier->fondu;
        premier = suivant = fichier->n_lignes;  // the names go at once
        blanchir(1, duree);
        if (!muet)
            musique_fondu(duree);
        fin = fin == QUITTER ? TERMINER : ATTENDRE;
    } else if (fin == MONTRER) {
        if ((n_pas - depuis) * PAS > fichier->tenue - PAS / 2) {
            blanchir(1, fichier->fondu);
            fin = TERMINER;
        }
    } else if (fin && !voile.actif) {
        if (fin == ATTENDRE) {
            image = 1;
            blanchir(0, fichier->fondu);
        } else if (fin == ECLAIRCIR) {
            bruit(1);
            depuis = n_pas;
        }
        fin++;
    }
}

// The player is not heard while the image is even a little white
static int libre(void) { return n_pas * PAS > fichier->eclaircir - PAS / 2 && voile.part < 1 / 255.0f; }

static void faire_un_pas(u16 boutons)
{
    n_pas++;
    if (merci >= 0 && !remercie && n_pas * PAS > merci + fichier->remercier - PAS / 2) {
        bruit(2);
        remercie = 1;
    }
    if (moi.geste.formes != moi.prochain.formes)
        changer_formes(moi.prochain.formes);
    moi.geste = moi.prochain;
    moi.avant = moi.la;
    if (!libre())
        saute = quitte = boutons = 0;
    if (!image)
        diriger(boutons);
    if (quitte && !fin)
        fin = QUITTER;
    saute = quitte = 0;
    terminer();
    avancer_voile(&voile);
    defiler();
    choisir_geste();
}

float generique_instant(void) { return horloge / 1000000.0f; }

void generique_debut(float saut)
{
    horloge = saut * 1000000;
    n_pas = 0;
    memset(noms, 0, sizeof noms);
    for (u32 i = 0; i < fichier->n_lignes; i++) {
        noms[i].but = lignes[i].p[0] + fichier->entree;
        noms[i].v = fois(fichier->vitesse, lignes[i].facteur);
        noms[i].pas = fois(noms[i].v, fichier->rappel);
        for (int k = 0; k < 2; k++)
            poser(&noms[i].la, k, k ? lignes[i].p[1] : noms[i].but, lignes[i].t[k]);
        noms[i].avant = noms[i].la;
    }
    premier = suivant = 0;
    attente = 0;
    memset(&elle, 0, sizeof elle);
    ciel = ciel_avant = ciel_date = ciel_duree = 0;
    merci = -1;
    remercie = fin = image = saute = quitte = 0;
    memset(&voile, 0, sizeof voile);
    memset(&moi, 0, sizeof moi);
    moi.geste = moi.prochain = (Geste){fichier->debut, 0, 0};
    changer_formes(0);
    defiler();
    muet = 1;
    generique_avancer(&(Manette){1}, 0);
    muet = 0;
}

void generique_quitter(void) { quitte = 1; }

int generique_avancer(const Manette *m, float dt)
{
    horloge += (u32)(dt * 1000000 + 0.5f);
    saute |= m->appuis & PAD_CROSS;
    while (fin != FINI && horloge * 3 >= (n_pas + 1) * TIERS)
        faire_un_pas(m->boutons);
    return fin == FINI;
}

// ---- drawing ----
static float entre(float a, float b, float part) { return a + (b - a) * part; }

static void dessiner_voile(float part)
{
    Voile apres = voile;
    avancer_voile(&apres);
    plan_voile(opacite(entre(voile.part, apres.part, part)) | 0xFFFFFF);
}

static void dessiner_personnage(Chaine *c, const Mat4 vp, float part)
{
    static Mat4 monde[OS], finales[OS];
    const MouvementFichier *m = danse_mouvement(danse, moi.geste.numero);
    float tour = moi.la.cap - moi.avant.cap, s = generique_instant() - moi.geste.date;
    // no half-way when she changes side, or stops spinning
    float cap = (moi.avant.cap + (moi.bond || fabsf(tour) > 60 ? 0 : tour * part)) * (float)M_PI / 180, cy = cosf(cap), sy = sinf(cap);
    Mat4 racine = {{cy, 0, -sy, 0}, {0, 1, 0, 0}, {sy, 0, cy, 0},
                   {entre(moi.avant.x, moi.la.x - moi.bond, part), entre(moi.avant.y, moi.la.y, part), 0, 1}};
    if (!m)
        return;
    danse_pose(danse, m, m->duree > 0 ? fmodf(fmaxf(s, 0), m->duree) : 0, (const Mat4 *)&racine, monde);
    danse_matrices(danse, (const Mat4 *)monde, corps.matrices, corps.f->n_matrices, vp, finales);
    modele_dessiner(&corps, c, (const Mat4 *)finales);
}

static void dessiner_nom(int i, float part)
{
    const LigneGenerique *l = &lignes[i];
    const Nom *a = &noms[i];
    const u16 *lettres = DANS(fichier, l->texte, u16);
    // the original cuts off the fraction of its pixels: the same with ours, and the text stays sharp while scrolling
    float x = floorf(entre(a->avant.de[0], a->la.de[0], part) * LARGEUR / 480 + 0.01f) * 480 / LARGEUR, y = entre(a->avant.de[1], a->la.de[1], part);
    if (!a->visible || x >= 480 || x + l->t[0] <= 0)
        return;
    if (l->genre >= GEN_LOGO_ARRET)
        plan_image(&logos[l->numero & 3], 0, x, y, 1, l->couleur, COIN | EN_BAS);
    for (u32 k = 0; k < l->n; k++) {
        float large = police.m[lettres[k]].l;
        if (lettres[k] && x < 480 && x + large > 0)
            plan_image(&police, lettres[k], x, y, 1, l->couleur, COIN | EN_BAS);
        x += large;
    }
}

// The game's image is 272 lines high; a 4:3 screen shows 360, and everything is aligned to the bottom: it is the sky that goes higher
void generique_dessiner(Chaine *c)
{
    float t = generique_instant(), part = fin == FINI ? 1 : (horloge * 3 - n_pas * TIERS) / (float)TIERS;
    if (image) {
        plan_debut(c);
        plan_voile(0x80FFFFFF);
        plan_image(&logos[0], 0, 0, 0, 1, BLANC, COIN);
        dessiner_voile(part);
        plan_fin();
        return;
    }
    int change = t < ciel_date;  // in the next image
    float reste = change ? 1 : ciel_duree > 0 ? 1 - (t - ciel_date) / ciel_duree : 0;
    scene_ecran(c);
    scene_oeil(camera);
    plan_debut(c);
    plan_marge(0);
    if (!change)
        plan_image(&ciels[ciel], 0, 0, 272 - ciels[0].m[0].h, 1, BLANC, COIN | EN_BAS);
    if (reste > 0)
        plan_image(&ciels[ciel_avant], 0, 0, 272 - ciels[0].m[0].h, 1, opacite(reste), COIN | EN_BAS);
    float decalage = (plan_y(0, EN_BAS) - plan_y(0, AU_MILIEU)) / 2047;
    plan_fin();
    Mat4 vp;
    camera_matrice(vp, camera, objectif->fov * (float)M_PI / 180, objectif->pres, objectif->loin);
    for (int i = 0; i < 4; i++)
        vp[i][1] += decalage * vp[i][3];
    scene_dessiner(&paysages[(change ? ciel_avant : ciel) / 2], c, vp, &(Dessin){-1, t, NULL, NULL, 1});
    if (merci >= 0 && t >= merci)
        scene_dessiner(&paysages[3], c, vp, &(Dessin){-1, t - merci, NULL, NULL, 1});
    scene_transparents(c);
    aff_test(c, TEST_NET);
    dessiner_personnage(c, vp, part);
    plan_debut(c);
    plan_marge(0);
    for (int texte = 0; texte < 2; texte++)  // the logos are under the names
        for (int i = premier; i < suivant; i++)
            if (est_nom(i) && (lignes[i].genre < GEN_LOGO_ARRET) == texte)
                dessiner_nom(i, part);
    dessiner_voile(part);
    plan_fin();
}
