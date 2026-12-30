// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "chambre.h"
#include "accueil.h"
#include "camera.h"
#include "costume.h"
#include "fenetre.h"
#include "fichiers.h"
#include "habillage.h"
#include "jeu.h"
#include "miku.h"
#include "options.h"
#include "panne.h"
#include "progres.h"
#include "pv.h"
#include "records.h"
#include "sauvegarde.h"
#include "scene.h"
#include "son.h"
#include "tables.h"
#include <libcdvd.h>
#include <osd_config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DT (1 / 60.0f)
#define N_OBJETS 5
#define FONDU (1 / 6.0f)   // from one gesture to the next
#define PLAFOND 13.3f      // its height, the same in all the rooms
#define VOILE 0.5f         // seconds, for a page to go white, then for the next one to come out of it
#define REPOS 3.0f         // seconds without touching the camera: the hints and the clock come back, and it turns by itself
#define TOUR_SEUL 0.125f   // radians per second; the player's own turn: 1
#define ELOIGNE 7.5f       // units per second
#define POUSSEE 0.55f      // the camera ignores the stick below this
#define PANNEAU 0.2f       // seconds
#define AVANT_VOILE 5      // images between the list and the white
#define VISIBLES 6         // lines of a list
#define COULEUR_HEURE 0x777844u

enum { ACTE_LIVRE = 3, RARES = 7, N_ACTES = 10 };
enum { BASE, ATTENTE, ARRIVEE, DEPART, GESTES };                     // motions of an activity; a rare one only has 1, 2...
enum { E_MARCHE, E_ARRIVEE, E_ATTENTE, E_GESTE, E_DEPART, E_RARE };  // what Miku is doing
enum { U_VUE, U_QUESTION, U_MUSIQUE, U_PLACES };                      // what the player is doing: the view, leaving, "Set BGM", "Change Layout"
enum { C_LISTE, C_DECIDE, C_POSE, C_SORT };                           // in "Change Layout": choosing, confirming, waiting for the item, leaving
enum { L_PIECE, L_OBJET, L_ACTE = L_OBJET + N_OBJETS, N_LECTURES };  // what is read in the background

EssaiChambre chambre_essai;
static const ChambreFichier *donnees;
static const ActiviteFichier *actes;
static const PlaceFichier *places;
static const PrixFichier *lots;
static const u32 *ordre, *rangs;      // of the tunes in their list, of the items in theirs
static Scene piece, objets[N_OBJETS], bulles;
static Modele livre;
static const DanseFichier *danse_livre, *marche, *marche_tete, *danse, *danse_tete;
static const u8 *script;

static int voulu[N_LECTURES], present[N_LECTURES], lu, lu_numero;    // lu: what is being read, -1 = nothing
static void *acte_lu;                                                // the next activity, waiting for its turn

typedef struct { const LigneActe *l; int n, i; float s; } Partition;

static struct {
    int acte, suivant, etape;
    int mouvement, avant;
    float s, s_avant, melange;
    float geste, sejour;             // seconds left
    float pas;
    int pied, bulle;
    float bulle_s, place[4];
    Partition script, garde;            // garde: the standby one, resumed after a gesture
} miku;

static struct {
    VueFichier vue;
    float ecart[3];                  // height, rotation, distance
    float oeil[3], cible[3];
    float repos;                     // seconds left
    int aides, cote, tourne;         // the hints and the clock are there; which way it turns by itself
} cam;

static int images, usage, retour;
static int gel;                      // frames left behind the white of the entrance or of a page: she only goes on moving
static float chance;                 // of a rare activity: it grows with each gesture
static int vers;                     // what comes after the white: U_VUE, U_MUSIQUE, U_PLACES; -1: the next activity
static float blanc, blanc_vers, blanc_pas;
static Question question;
static Planche bandeau, vignettes[2];
static Cadre cadres[1 + N_OBJETS], cadre_musique;    // each place keeps its line while the page is open
static int place, etape, bout, infos;     // place: the one being arranged; bout: frames since this step; infos: its panel is shown
static int page_t;                        // images since the page opened
static float infos_a, liste_a;            // the list comes in, then the panel; they leave the other way round
static float image_s;                     // seconds since the picture of the panel changed

static float hasard(const float *de_a) { return de_a[0] + (de_a[1] - de_a[0]) * (rand() % 1000) * 0.001f; }
static s32 horloge(void) { return images * (SECONDE / 60); }
static int page(void) { return usage == U_MUSIQUE || usage == U_PLACES; }
static int style(void) { return options.piece < N_STYLES && progres_ouvert(G_OBJET, options.piece) ? options.piece : 0; }

// ---- reads ----
static const char *nom_lecture(int i, int n)
{
    static char nom[20];
    sprintf(nom, i == L_PIECE ? "piece%d.scn" : i == L_ACTE ? "acte%d.pak" : "obj%03d.scn", n);
    return nom;
}

static void recevoir(int i, int n, void *f)
{
    if (i == L_ACTE) {
        free(acte_lu);
        acte_lu = f && !memcmp(f, "PAK1", 4) ? f : NULL;
        if (!acte_lu)
            free(f);
    } else {
        Scene *s = i == L_PIECE ? &piece : &objets[i - L_OBJET];
        aff_attendre();
        scene_liberer(s);
        if (f)
            scene_ouvrir(s, f);
    }
    present[i] = n;
}

static void lectures(void)
{
    if (lu >= 0 && !fichier_attendu()) {
        recevoir(lu, lu_numero, fichier_recu());
        lu = -1;
    }
    for (int i = 0; i < N_LECTURES && lu < 0; i++) {
        if (present[i] == voulu[i])
            continue;
        if (voulu[i] < 0) {
            recevoir(i, -1, NULL);
            continue;
        }
        lu = i;
        lu_numero = voulu[i];
        fichier_demander(nom_lecture(i, lu_numero));
    }
}

static void lire_maintenant(int i)
{
    recevoir(i, voulu[i], voulu[i] < 0 ? NULL : fichier_charger(nom_lecture(i, voulu[i]), NULL));
}

// ---- what Miku chooses to do ----
static u32 date_lue;         // seconds since the first day of 2000, on the local time
static int date_images;      // since it was read
static char date_texte[80];
static const u8 MOIS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

static int bcd(int v) { return (v >> 4) * 10 + (v & 15); }
static int jours_mois(int m, int an) { return MOIS[m] + (m == 1 && an % 4 == 0); }

static void lire_date(void)
{
    sceCdCLOCK h;
    s64 s = 12 * 3600;
    if (sceCdReadClock(&h) && !h.stat) {
        int an = bcd(h.year), jours = an * 365 + (an + 3) / 4 + bcd(h.day) - 1;
        for (int m = 0; m < bcd(h.month & 0x1f) - 1 && m < 12; m++)
            jours += jours_mois(m, an);
        s = jours * 86400LL + bcd(h.hour) * 3600 + bcd(h.minute) * 60 + bcd(h.second);
        s += (configGetTimezone() - 540 + (configIsDaylightSavingEnabled() ? 60 : 0)) * 60;  // the clock is on Japan time
    }
    date_lue = s < 0 ? 0 : s;
    date_images = 0;
}

static int heure(void) { return date_lue / 3600 % 24; }

static void ecrire_date(void)
{
    u32 t = date_lue + date_images / 60;
    int jours = t / 86400, an = 0, m = 0;
    for (; jours >= 365 + (an % 4 == 0); an++)
        jours -= 365 + (an % 4 == 0);
    for (; jours >= jours_mois(m, an); m++)
        jours -= jours_mois(m, an);
    sprintf(date_texte, "%04d/%02d/%02d      %02d:%02d:%02d", 2000 + an, m + 1, jours + 1, (int)(t / 3600 % 24), (int)(t / 60 % 60), (int)(t % 60));
}

static int tirer_rare(void)
{
    const int tous = N_STYLES + places[N_OBJETS].premier + places[N_OBJETS].nombre;
    int n = 0;
    for (int i = 0; i < tous; i++)
        n += progres_ouvert(G_OBJET, i);
    return rand() % 100 <= (int)chance + (int)(donnees->rare[0] + (float)(donnees->rare[1] - donnees->rare[0]) * n / tous);
}

static void tenter(void)     // a gesture, or a rare activity: the next draws are more likely to give a rare one, until some of these have been seen
{
    static const u8 VUS[N_ACTES - RARES][2] = {{4, 6}, {4, 6}, {3, 6}};
    chance += 0.4f;
    if (miku.acte >= RARES && (miku.mouvement == VUS[miku.acte - RARES][0] || miku.mouvement == VUS[miku.acte - RARES][1]))
        chance = 0;
}

static int pose(int k);

static int tirer_acte(void)
{
    int h = heure(), l = 4;
    for (int i = 1; i < 4; i++)
        if (h >= donnees->heures[i - 1] && h < donnees->heures[i])
            l = i;
    for (;;) {
        int x = rand() % (donnees->tirage[l][6] + 1), k = 0;
        while (k < 6 && x >= donnees->tirage[l][k])
            k++;
        if (k < 4 || pose(k == 4 ? 2 : k == 5 ? 4 : 5))  // the last three take place in front of an item
            return k;
    }
}

// ---- script of a gesture: face, hands, bubbles, sound effects ----
static void suivre_script(float pas)
{
    Partition *p = &miku.script;
    s32 t = horloge();
    p->s += pas;
    for (int garde = 0; garde < 64 && p->i < p->n && p->s >= p->l[p->i].date; garde++) {
        const LigneActe *l = &p->l[p->i++];
        if (l->saut < 0) {
            p->s = -l->saut;
            p->i = (int)l->saut_ligne + 1;
            continue;
        }
        if (l->regard >= 0)
            visage_commande(&miku_visage, CMD_REGARD, (s32[]){l->regard, 300, 500}, t);
        if (l->expression >= 0)
            visage_commande(&miku_visage, CMD_EXPRESSION, (s32[]){l->expression}, t);
        if (l->yeux >= 0) {
            visage_commande(&miku_visage, CMD_EXPRESSION, (s32[]){13}, t);
            visage_commande(&miku_visage, CMD_YEUX, (s32[]){l->yeux == 1 ? 1 : 2, l->yeux_duree * 1000}, t);
        }
        if (l->bouche >= 0)
            visage_commande(&miku_visage, CMD_BOUCHE, (s32[]){l->bouche, l->bouche_duree * 1000}, t);
        for (int i = 0; i < 2; i++)
            if (l->mains[i] >= 0)
                visage_commande(&miku_visage, CMD_MAIN, (s32[]){i, l->mains[i]}, t);
        if (l->bulle >= -1)
            miku.bulle = l->bulle, miku.bulle_s = 0;
        if (l->bruit >= 0 && l->bruit < N_BRUITS - BRUIT_CHAMBRE)
            bruit_jouer(BRUIT_CHAMBRE + l->bruit);
    }
}

static void jouer(int etape, int mouvement, int fondu)
{
    const u8 *p = script + 4;
    miku.etape = etape;
    miku.avant = miku.mouvement;
    miku.s_avant = miku.s;
    miku.melange = fondu ? 0 : 1;
    miku.mouvement = mouvement;
    miku.s = 0;
    for (int k = 1; k < mouvement; k++)
        p += 4 + *(const s32 *)p * sizeof(LigneActe);
    miku.script = (Partition){(const LigneActe *)(p + 4), *(const s32 *)p, 0, 0};
    suivre_script(0);    // its first lines at once
}

static float duree(void)
{
    const MouvementFichier *m = danse_mouvement(danse, miku.mouvement);
    return m ? m->duree : 0;
}

static int hasard_entre(int a, int b) { return a + rand() % (b - a + 1); }

// ---- camera ----
static void borner(void)
{
    const ActiviteFichier *a = &actes[miku.acte];
    for (int i = 0; i < 3; i++)
        cam.ecart[i] = cam.ecart[i] < a->limites[i][0] ? a->limites[i][0] : cam.ecart[i] > a->limites[i][1] ? a->limites[i][1] : cam.ecart[i];
}

static void recentrer(void)
{
    memset(cam.ecart, 0, sizeof cam.ecart);
    borner();
}

static void reposer(void)  // a new view
{
    recentrer();
    cam.repos = REPOS;
    cam.aides = cam.cote = cam.tourne = 0;
}

static void sans_aides(void)   // the hints and the clock are gone at once
{
    cam.repos = REPOS;
    cam.aides = cam.cote = 0;
    hab_aides_absentes();
}

static void placer_oeil(const VueFichier *v, const float *ecart, float *oeil, float *cible)
{
    float d[3];
    for (int i = 0; i < 3; i++) {
        d[i] = v->oeil[i] - v->cible[i];
        cible[i] = v->cible[i];
    }
    float n = sqrtf(scal(d, d)), h = asinf(d[1] / n) - ecart[0], a = atan2f(d[0], d[2]) + ecart[1];
    n += ecart[2];
    oeil[0] = cible[0] + n * cosf(h) * sinf(a);
    oeil[1] = cible[1] + n * sinf(h);
    oeil[2] = cible[2] + n * cosf(h) * cosf(a);
}

static void vers_vue(const VueFichier *v, const float *ecart)
{
    static const float ZERO[3];
    cam.vue = *v;
    placer_oeil(v, ecart ? ecart : ZERO, cam.oeil, cam.cible);
}

// ---- sequence of events ----
static void commencer(int k, int tout_de_suite)  // activity k has been read
{
    char nom[16];
    int coiffure = miku_tete.f->coiffure;
    if (acte_lu) {
        paquet_poser(PAQUET_ACTE, acte_lu);
        acte_lu = NULL;
    } else {
        printf("ERROR: activity %d\n", k);     // its file is missing: what she was doing is still in memory, it starts again
        k = voulu[L_ACTE] = present[L_ACTE] = miku.acte;
    }
    danse = danse_charger("acte.dan");
    script = fichier_charger("acte.bin", NULL);
    sprintf(nom, "acte%d.dan", coiffure);
    danse_tete = coiffure == COURTS ? NULL : danse_charger(nom);
    miku.acte = k;
    miku.suivant = -1;
    miku.bulle = -1;
    miku.mouvement = BASE;
    miku.s = 0;
    miku.geste = hasard(donnees->gestes);
    miku.sejour = chambre_essai.suite ? 1 : hasard(k < RARES ? donnees->sejour : donnees->rares);
    if (chambre_essai.geste)
        miku.geste = 1;
    visage_debut(&miku_visage);
    lire_date();
    reposer();
    sans_aides();
    int marcher = k < RARES && !tout_de_suite;
    memcpy(miku.place, marcher ? actes[k].debut : actes[k].fin, sizeof miku.place);
    if (marcher) {
        miku.etape = E_MARCHE;
        miku.pas = miku.pied = 0;
        miku.melange = 1;
        vers_vue(&donnees->survol, NULL);
    } else {
        jouer(k < RARES ? E_ATTENTE : E_RARE, k < RARES ? ATTENTE : hasard_entre(1, danse->n_mouvements - 1), 0);
        if (k >= RARES && chambre_essai.geste)
            jouer(E_RARE, chambre_essai.geste - 1, 0);
        if (k >= RARES)
            tenter();
    }
    printf("PORTAGE: room, activity %d%s\n", k, marcher ? ", walking" : "");
}

static void blanchir(float vers, float secondes)
{
    blanc_vers = vers;
    blanc_pas = DT / secondes;
}

static void changer(int k, float fondu)  // switches to activity k behind a white fade
{
    miku.suivant = voulu[L_ACTE] = k;
    blanchir(1, fondu);
}

static void avancer_miku(int suite)   // suite: 0, she only goes on moving
{
    float fin = miku.etape == E_MARCHE ? 0 : duree();
    miku.s += DT;
    miku.s_avant += DT;
    miku.bulle_s += DT;
    if (miku.melange < 1)
        miku.melange += DT / FONDU;
    if (!suite)
        return;
    if (miku.etape != E_MARCHE)
        suivre_script(DT);
    switch (miku.etape) {
    case E_MARCHE: {
        const float *a = actes[miku.acte].debut, *b = actes[miku.acte].fin;
        float x = b[0] - a[0], z = b[2] - a[2], d = sqrtf(x * x + z * z), f = d > 0 ? miku.s * tables->rythme.marche / d : 1, tour = b[3] - a[3];
        f = f < 1 ? f : 1;
        tour -= 6.2831853f * roundf(tour / 6.2831853f);
        for (int i = 0; i < 3; i++)
            miku.place[i] = a[i] + (b[i] - a[i]) * f;
        miku.place[3] = a[3] + tour * f;
        miku.pas += DT;
        if (miku.pas > tables->rythme.pas) {
            bruit_jouer(BRUIT_CHAMBRE + donnees->pas[style()] + miku.pied);
            miku.pied ^= 1;
            miku.pas = 0;
        }
        if (f >= 1) {
            jouer(E_ARRIVEE, ARRIVEE, 0);
            reposer();
        }
        break;
    }
    case E_ARRIVEE:
        if (miku.s >= fin) {
            jouer(E_ATTENTE, ATTENTE, 1);
            sans_aides();
        }
        break;
    case E_ATTENTE:
        miku.geste -= DT;
        miku.sejour -= DT;
        if (miku.geste <= 0) {
            miku.garde = miku.script;
            jouer(E_GESTE, chambre_essai.geste ? chambre_essai.geste - 1 : hasard_entre(GESTES, danse->n_mouvements - 1), 1);
            tenter();
        } else if (miku.sejour <= 0) {
            int k = chambre_essai.suite ? chambre_essai.suite - 1 : tirer_rare() ? hasard_entre(RARES, N_ACTES - 1) : tirer_acte();
            chambre_essai.suite = 0;
            if (k == miku.acte) {
                miku.sejour = hasard(donnees->sejour);
                break;
            }
            miku.suivant = voulu[L_ACTE] = k;
            jouer(E_DEPART, DEPART, 1);
        }
        break;
    case E_GESTE:
        if (miku.s >= fin) {
            Partition garde = miku.garde;
            jouer(E_ATTENTE, ATTENTE, 1);
            miku.script = garde;
            miku.geste = hasard(donnees->gestes);
        }
        break;
    case E_DEPART:
        if (miku.s >= fin)
            changer(miku.suivant, tables->rythme.activite[0]);
        break;
    case E_RARE:               // over and over
        if ((miku.sejour -= DT) <= 0)
            changer(tirer_acte(), tables->rythme.activite[1]);
        break;
    }
}

static void regarder(const Manette *m)  // the view: the player turns it, and it turns by itself when left alone
{
    const float vues = hab_aides_opacite();      // the hints
    float avant[3], x = (fabsf(m->gx) < POUSSEE ? 0 : m->gx) + m->dx, z = m->boutons & PAD_UP ? -1 : m->boutons & PAD_DOWN ? 1 : m->dy;
    int touchee = 0;
    memcpy(avant, cam.ecart, sizeof avant);
    if (!(m->boutons & PAD_L1 && m->boutons & (PAD_UP | PAD_DOWN))) {    // together they do nothing
        cam.ecart[0] += (fabsf(m->gy) < POUSSEE ? 0 : m->gy) * DT;
        cam.ecart[1] += (x < -1 ? -1 : x > 1 ? 1 : x) * DT;
        cam.ecart[2] += z * ELOIGNE * DT;
        borner();
        touchee = m->appuis & PAD_SELECT || memcmp(avant, cam.ecart, sizeof avant);
        if (m->appuis & PAD_SELECT)
            recentrer();
        if (cam.tourne) {
            const float a = cam.ecart[1];
            cam.ecart[1] += cam.tourne * TOUR_SEUL * DT;
            borner();
            if (cam.ecart[1] == a)
                cam.tourne = -cam.tourne;
        }
    }
    if (touchee) {
        if (vues >= 1)         // those that are still coming stay
            cam.aides = 0;
        cam.repos = REPOS;
        cam.tourne = 0;
    } else if (vues <= 0 && (cam.repos -= DT) <= 0) {
        cam.aides = 1;
        cam.cote ^= 1;
        cam.tourne = cam.cote ? 1 : -1;
    }
    if (cam.ecart[1] > 6.2831853f || cam.ecart[1] < -6.2831853f)  // full turn, when the camera is free
        cam.ecart[1] = fmodf(cam.ecart[1], 6.2831853f);
}

// ---- "Set BGM" ----
static const MusiqueFichier *airs(void) { return DANS(donnees, donnees->musiques, MusiqueFichier); }
static int air(void) { return options.musique && options.musique <= donnees->n_musiques ? options.musique - 1 : 1; }  // its place among the titles
// Opened by the song of the same rank among the 32 first ones, which is not always its own: the original goes by the place in the list. The last ones are always there.
#define AIRS_CHANSONS 32
static int gagnable(int n) { return n >= 2 && n < 2 + AIRS_CHANSONS; }
static int air_ouvert(int n) { return !gagnable(n) || progres_ouvert(G_CHANSON, n - 2); }
static int air_neuf(int i) { return gagnable(ordre[i]) && progres_neuf(G_CHANSON, ordre[i] - 2); }
static const char *nom_air(int i) { return air_ouvert(ordre[i]) ? DANS(donnees, airs()[ordre[i]].titre, char) : FERME; }

static int airs_ouverts(void)  // out of 100, without the first two
{
    int v = 0, n = donnees->n_musiques;
    for (int i = 2; i < n; i++)
        v += air_ouvert(i);
    return n > 2 ? hab_pour_cent(v, n - 2) : 100;
}

static void jouer_air(float fondu)
{
    int n = airs()[air()].fichier;
    char nom[16];
    sprintf(nom, "bgm%02d.mus", n);
    if (!jeu_essai.muet)
        musique_changer(n < 0 ? NULL : nom, 0, 0, fondu, fondu);
}

// ---- "Change Layout" ----
static int lot(int k, int i) { return !k ? i : i ? (int)rangs[places[k].premier + i - 1] : -1; }  // line i of a place, among the prizes; -1: "None"
static int dernier(int k) { return N_STYLES + places[k].premier - 1; }    // the prize just before those of place k: options.objets counts from there
static int gagne(int k, int i) { return lot(k, i) < 0 || progres_ouvert(G_OBJET, lot(k, i)); }
static int lot_neuf(int i) { return lot(place, i) >= 0 && progres_neuf(G_OBJET, lot(place, i)); }
static int pose(int k)  // the line in place
{
    if (!k)
        return style();
    int n = options.objets[k - 1] ? dernier(k) + options.objets[k - 1] : -1, i = places[k].nombre;
    while (i && (lot(k, i) != n || !gagne(k, i)))
        i--;
    return i;
}
static const char *nom_ligne(int i)
{
    int n = lot(place, i);
    if (n < 0 || !gagne(place, i))
        return n < 0 ? hab_texte(T_RIEN) : FERME;
    return DANS(donnees, n < N_STYLES ? DANS(donnees, donnees->styles, u32)[n] : DANS(donnees, donnees->objets, u32)[n - N_STYLES], char);
}

static void poser(int k, int i)
{
    if (!k)
        options.piece = i;
    else
        options.objets[k - 1] = i ? lot(k, i) - dernier(k) : 0;
    voulu[k] = !k ? i : i ? lot(k, i) - N_STYLES : -1;
}

// ---- the pages ----
static void ouvrir(int p)
{
    usage = p;
    etape = C_LISTE;
    infos_a = liste_a = page_t = 0;
    image_s = 1;
    infos = 1;
    hab_aides_absentes();
    if (p == U_MUSIQUE) {
        cadre_debut(&cadre_musique, 8, 82, 464, VISIBLES, donnees->n_musiques, 0, nom_air);
        cadre_musique.neuf = air_neuf;
        for (u32 i = 0; i < donnees->n_musiques; i++)
            if (ordre[i] == (u32)air() && airs()[ordre[i]].fichier >= 0)     // no mark on silence, until it is chosen again
                cadre_musique.porte = i;
        return;
    }
    place = 0;
    for (int k = 0; k <= N_OBJETS; k++) {
        cadre_debut(&cadres[k], 6, 82, 188, VISIBLES, places[k].nombre + (k > 0), 0, nom_ligne);
        cadres[k].porte = pose(k);
        cadres[k].neuf = lot_neuf;
    }
}

static void quitter_page(void)  // the panel goes first, then the white comes
{
    bruit_jouer(BRUIT_RETOUR);
    etape = C_SORT;
    bout = 0;
    miku.suivant = voulu[L_ACTE] = chambre_essai.acte ? chambre_essai.acte - 1 : tirer_acte();
}

static void avancer_musique(const Manette *m)
{
    Cadre *l = &cadre_musique;
    cadre_avancer(l, m);
    if (m->appuis & PAD_CIRCLE && !air_ouvert(ordre[l->choix]))
        bruit_jouer(BRUIT_REFUS);
    else if (m->appuis & PAD_CIRCLE) {
        bruit_jouer(BRUIT_OK);
        options.musique = ordre[l->choix] + 1;
        if (gagnable(ordre[l->choix]))
            progres_connu(G_CHANSON, ordre[l->choix] - 2);
        l->porte = l->choix;
        jouer_air(0);
        sauvegarde_ecrire();
    } else if (m->appuis & PAD_CROSS)
        quitter_page();
}

static void vers_etape(int e)
{
    etape = e;
    bout = 0;
    cadres[place].figee = e != C_LISTE;
}

static void avancer_places(const Manette *m)
{
    Cadre *l = &cadres[place];
    int d = m->appuis & PAD_L1 ? -1 : !!(m->appuis & PAD_R1);
    bout++;
    if (etape == C_POSE) {
        if (present[place] != voulu[place] || lu == place)
            return;
        if (!place || l->choix)
            bruit_jouer(BRUIT_CHAMBRE + 17);
        vers_etape(C_LISTE);
        sauvegarde_ecrire();
    } else if (etape == C_DECIDE && m->appuis & PAD_CIRCLE) {
        int avant = pose(place);
        bruit_jouer(BRUIT_OK);
        vers_etape(l->choix == avant ? C_LISTE : C_POSE);
        if (l->choix == avant)
            return;
        if (place && avant) {        // the old one goes at once
            bruit_jouer(BRUIT_CHAMBRE + 18);
            recevoir(place, -1, NULL);
        }
        poser(place, l->porte = l->choix);
    } else if (etape == C_DECIDE && m->appuis & PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        vers_etape(C_LISTE);
    } else if (etape == C_DECIDE || infos_a != infos)  // the panel is on its way
        return;
    else {
        if (cadre_avancer(l, m))
            image_s = 0;
        if (m->appuis & PAD_CIRCLE && !gagne(place, l->choix))
            bruit_jouer(BRUIT_REFUS);
        else if (m->appuis & PAD_CIRCLE) {
            bruit_jouer(BRUIT_OK);
            infos = infos_a = 1;
            if (lot(place, l->choix) >= 0)
                progres_connu(G_OBJET, lot(place, l->choix));
            vers_etape(C_DECIDE);
        } else if (m->appuis & PAD_CROSS)
            quitter_page();
        else if (m->appuis & PAD_SQUARE) {
            bruit_jouer(BRUIT_OK);
            infos ^= 1;
        } else if (d && place + d >= 0 && place + d <= N_OBJETS) {
            bruit_jouer(BRUIT_PAGE);
            place += d;
            image_s = 0;
        }
    }
}

static void avancer_page(const Manette *m)
{
    const float pas = DT / PANNEAU;
    page_t++;
    image_s += DT;
    if (etape == C_SORT) {
        if (infos_a > 0)
            infos_a = fmaxf(0, infos_a - pas);
        else if (liste_a > 0)
            liste_a = fmaxf(0, liste_a - pas);
        else if (blanc_vers < 1 && ++bout >= AVANT_VOILE)
            blanchir(1, VOILE);
    } else if (liste_a < 1)
        liste_a = fminf(1, liste_a + pas);
    else if (blanc <= 0) {
        usage == U_MUSIQUE ? avancer_musique(m) : avancer_places(m);
        if (etape != C_SORT)
            infos_a = usage == U_PLACES && infos ? fminf(1, infos_a + pas) : fmaxf(0, infos_a - pas);
    }
    vers_vue(&places[usage == U_PLACES ? place : 0].vue, NULL);
}

static void choisir(const Manette *m)  // from the view
{
    if (m->appuis & PAD_CROSS) {
        const char *q = hab_texte(T_RETOUR);
        bruit_jouer(BRUIT_RETOUR);
        question_debut(&question, Q_OUI_NON, 1, &q);
        usage = U_QUESTION;
    } else if (m->appuis & (PAD_SQUARE | PAD_TRIANGLE)) {
        bruit_jouer(BRUIT_OK);
        vers = m->appuis & PAD_TRIANGLE ? U_MUSIQUE : U_PLACES;
        chance = 0;
        blanchir(1, VOILE);
    }
}

static void avancer_voile(void)
{
    if (blanc < blanc_vers)
        blanc = blanc + blanc_pas < 1 ? blanc + blanc_pas : 1;
    else if (blanc > blanc_vers)
        blanc = blanc > blanc_pas ? blanc - blanc_pas : 0;
    if (blanc < 1 || blanc_vers < 1)
        return;
    if (vers >= 0) {
        ouvrir(vers);
        vers = -1;
        blanchir(0, VOILE);
    } else if (miku.suivant >= 0 && present[L_ACTE] == miku.suivant && lu != L_ACTE) {
        int assise = page();  // she is already there when a page closes
        usage = U_VUE;
        commencer(miku.suivant, assise);
        blanchir(0, assise ? VOILE : tables->rythme.activite[0]);
        gel = assise ? roundf(VOILE / DT) : 0;
    }
}

// ---- entering and leaving ----
int chambre_charger(void)
{
    char nom[20];
    lu = -1;
    acte_lu = NULL;
    if (!costume_installer(progres_costume()) || !miku_habiller() || !paquet_charger(PAQUET_CHANSON, "chambre.pak") ||
        !planche_charger(&bandeau, "bandeau2.pln") || !planche_charger(&vignettes[0], "vign0.pln") || !planche_charger(&vignettes[1], "vign1.pln"))
        return 0;
    donnees = fichier_charger("chambre.dat", NULL);
    actes = DANS(donnees, donnees->activites, ActiviteFichier);
    places = DANS(donnees, donnees->places, PlaceFichier);
    lots = DANS(donnees, donnees->lots, PrixFichier);
    ordre = DANS(donnees, donnees->ordre, u32);
    rangs = DANS(donnees, donnees->rangs, u32);
    marche = danse_charger("marche.dan");
    sprintf(nom, "marche%d.dan", (int)miku_tete.f->coiffure);
    marche_tete = miku_tete.f->coiffure == COURTS ? NULL : danse_charger(nom);
    danse_livre = danse_charger("livre.dan");
    modele_charger(&livre, "livre.mdl");
    scene_charger(&bulles, "bulles.scn");
    bruits_chambre();
    voulu[L_PIECE] = style();
    for (int i = 0; i < N_OBJETS; i++) {
        if (options.objets[i] > places[1 + i].nombre)
            options.objets[i] = 0;
        voulu[L_OBJET + i] = pose(1 + i) ? lot(1 + i, pose(1 + i)) - N_STYLES : -1;
    }
    lire_date();
    voulu[L_ACTE] = chambre_essai.acte ? chambre_essai.acte - 1 : tirer_acte();
    for (int i = 0; i < N_LECTURES; i++)
        lire_maintenant(i);
    return piece.f && acte_lu;
}

void chambre_debut(void)
{
    images = usage = retour = 0;
    blanc = blanc_vers = 0;
    vers = -1;
    chance = 0;
    gel = roundf(VOILE / DT);
    commencer(voulu[L_ACTE], 1);
    jouer_air(1);
}

void chambre_liberer(void)
{
    while (lu >= 0 && fichier_attendu())
        panne_guetter();
    if (lu >= 0)
        recevoir(lu, lu_numero, fichier_recu());
    lu = -1;
    aff_attendre();
    scene_liberer(&piece);
    for (int i = 0; i < N_OBJETS; i++)
        scene_liberer(&objets[i]);
    scene_liberer(&bulles);
    modele_liberer(&livre);
    planche_liberer(&bandeau);
    planche_liberer(&vignettes[0]);
    planche_liberer(&vignettes[1]);
    miku_deshabiller();
    free(acte_lu);
    acte_lu = NULL;
    paquet_liberer(PAQUET_ACTE);
    paquet_liberer(PAQUET_CHANSON);
}

int chambre_avancer(const Manette *m)
{
    date_images++;
    lectures();
    avancer_voile();
    if (usage == U_QUESTION) {  // everything else stands still
        question_avancer(&question, m);
        if (!question_finie(&question))
            return 0;
        usage = U_VUE;
        retour = question.oui;
        if (retour)
            accueil_musique(PG_ACCUEIL);
        return retour;
    }
    images++;
    if (page()) {
        avancer_page(m);
        return 0;
    }
    static const Manette VIDE;
    int suite = blanc_vers < 1 && !gel;
    gel -= gel > 0;
    if (blanc > 0 || !suite)       // no button is heard through the white
        m = &VIDE;
    else
        choisir(m);
    if (usage != U_VUE)
        return 0;
    avancer_miku(suite);
    if (miku.etape != E_MARCHE) {
        if (suite && blanc_vers < 1)
            regarder(m);
        vers_vue(&actes[miku.acte].vue, cam.ecart);
    }
    if (cam.aides || hab_aides_opacite() > 0)
        ecrire_date();
    return retour;
}

// ---- drawing ----
static void dessiner_livre(Chaine *c, const Mat4 vp)
{
    static Mat4 monde[8], finales[8];
    const float *p = actes[ACTE_LIVRE].fin;
    float cy = cosf(p[3]), sy = sinf(p[3]);
    Mat4 racine = {{cy, 0, -sy, 0}, {0, 1, 0, 0}, {sy, 0, cy, 0}, {p[0], p[1], p[2], 1}};
    int lit = miku.acte == ACTE_LIVRE && miku.etape == E_GESTE && !page();
    const MouvementFichier *m = danse_mouvement(danse_livre, lit ? miku.mouvement - GESTES + 1 : 0);
    if (!m || !livre.f || livre.f->n_matrices > 8)
        return;
    aff_test(c, TEST_NET);
    danse_pose(danse_livre, m, lit ? miku.s : 0, (const Mat4 *)&racine, monde);
    danse_matrices(danse_livre, (const Mat4 *)monde, livre.matrices, livre.f->n_matrices, vp, finales);
    modele_dessiner(&livre, c, (const Mat4 *)finales);
}

static void dessiner_bulle(Chaine *c, const Mat4 vp)
{
    if (miku.bulle < 0 || !bulles.f || (u32)miku.bulle >= bulles.f->n_groupes || !danse)
        return;
    const float *p = miku.acte >= RARES ? miku.place : miku_os[danse->tete][3];
    float d = bulles.groupes[miku.bulle].duree;
    Mat4 m = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {p[0], p[1], p[2], 1}};
    aff_test(c, TEST_SANS_ALPHA);
    scene_dessiner(&bulles, c, vp, &(Dessin){miku.bulle, d > 0 ? fmodf(miku.bulle_s, d) : miku.bulle_s, m, NULL, 1});
    scene_transparents(c);
}

static void dessiner_heure(float a)
{
    if (a <= 0)
        return;
    plan_image(&hab_libre, LIBRE_HORLOGE, 3, 1, 1, opacite(a), COIN | EN_HAUT);
    plan_texte(&fen_police, 29, 16, 1, COULEUR_HEURE | (u32)(a * 128) << 24, EN_HAUT, date_texte);
}

static void dessiner_panneau(void)  // of "Change Layout"
{
    const Lieu *l = hab_donnees->lieux;
    int i = cadres[place].choix, n = lot(place, i), k = n < 0 ? -1 : lots[n].condition, t = 0;
    u32 c = opacite(infos_a);
    if (infos_a <= 0)
        return;
    plan_poser(&hab_libre, LIBRE_PANNEAU, tables->menu.panneau[LIBRE_PANNEAU], c, COIN);
    plan_poser(&hab_libre, LIBRE_TENUE, l[13], c, COIN);
    int vue = n >= 0 && gagne(place, i);
    hab_vignette(vue ? &vignettes[lots[n].vignette >> 7] : &hab_absente, vue ? lots[n].vignette & 127 : 1, l[14], c, image_s + DT);
    if (etape == C_DECIDE)
        hab_bouton(hab_texte(T_DECIDE), bout * DT, 1);
    if (k < 0)
        return;
    const char *lignes[3] = {hab_texte(T_LOT)};
    t++;
    if (k & 8)
        lignes[t++] = hab_texte(T_GREAT);
    k &= 7;
    lignes[t++] = hab_texte(T_LOT + (k > 2 ? 3 : k ? 2 : 1));  // the chances of getting it
    for (int j = 0; j < t; j++)
        fen_texte(hab_milieu(lignes[j]), (int)(136 + 72.0f / (t + 1) * (j + 1)), c, 0, lignes[j]);
}

static void dessiner_page(void)
{
    hab_bandeau(&bandeau);
    hab_lame_entre(hab_texte(usage == U_MUSIQUE ? T_MUSIQUE : T_AMENAGER), page_t * DT);
    hab_part(usage == U_MUSIQUE ? airs_ouverts() : place ? hab_ouverts(G_OBJET, dernier(place) + 1, places[place].nombre) : hab_ouverts(G_OBJET, 0, N_STYLES), 1);
    if (liste_a <= 0)
        return;
    cadre_opacite(liste_a);
    if (usage == U_MUSIQUE) {
        cadre_onglet(8, 54, 464, hab_texte(T_MUSIQUE + 1), 0, 0);
        cadre_dessiner(&cadre_musique);
        return;
    }
    cadre_onglet(6, 54, 188, hab_texte(T_PLACES + place), place > 0, place < N_OBJETS);
    cadre_dessiner(&cadres[place]);
    dessiner_panneau();
}

void chambre_dessiner(Chaine *c)
{
    static const u8 VUE[3] = {AIDE_MUSIQUE, AIDE_AMENAGER, AIDE_RETOUR}, MUSIQUE[3] = {AIDE_BOUGER, AIDE_OK, AIDE_RETOUR},
                    PLACES[5] = {AIDE_PAGE, AIDE_BOUGER, AIDE_INFOS, AIDE_OK, AIDE_RETOUR};
    Mat4 vp, m;
    float s = images * DT;
    int seule = page();  // the room without her
    camera_regard(m, cam.oeil, cam.cible, 0);
    camera_matrice(vp, m, cam.vue.fov * 0.017453293f, cam.vue.pres, LOIN_JEU);
    // seen from above, 4:3 keeps the bottom edge of the original frame
    float haut = (cam.oeil[1] - PLAFOND) / 10, bas = (1 - ecran_aspect * 272 / 480) * (haut < 0 || !seule ? 0 : haut > 1 ? 1 : haut);
    for (int i = 0; i < 4 && bas > 0; i++)
        vp[i][1] += bas * (HAUTEUR / 2) / 2047 * vp[i][3];
    scene_ecran(c);
    scene_oeil(m);
    aff_test(c, TEST_SANS_ALPHA);
    u64 devant = 0;  // seen from above, the outside and the ceiling would hide the room
    for (u32 i = 0; seule && cam.oeil[1] > PLAFOND && piece.f && i < piece.f->n_groupes; i++)
        if (!strncmp(piece.groupes[i].nom, "out_", 4) || !strncmp(piece.groupes[i].nom, "tenjo", 5))
            devant |= 1ULL << i;
    if (piece.f)
        scene_dessiner(&piece, c, vp, &(Dessin){-1, s, NULL, NULL, 1, devant});
    for (int i = 0; i < N_OBJETS; i++) {
        const float *p = places[1 + i].lieu;
        float cy = cosf(p[3]), sy = sinf(p[3]);
        Mat4 l = {{cy, 0, -sy, 0}, {0, 1, 0, 0}, {sy, 0, cy, 0}, {p[0], p[1], p[2], 1}};
        if (objets[i].f)
            scene_dessiner(&objets[i], c, vp, &(Dessin){-1, s, l, NULL, 1});
    }
    dessiner_livre(c, vp);
    if (!seule) {
        Attitude a = {danse, danse_tete, miku.mouvement, miku.s, miku.avant, miku.s_avant, miku.melange,
                      {miku.place[0], miku.place[1], miku.place[2]}, miku.place[3], 1, 0, 0.05f};
        if (miku.etape == E_MARCHE)
            a.corps = marche, a.tete = marche_tete, a.mouvement = 1;
        miku_dessiner(c, vp, &a, horloge());
    }
    scene_transparents(c);
    if (!seule) {
        miku_ombre(c, vp);
        dessiner_bulle(c, vp);
    }
    plan_debut(c);
    if (usage == U_MUSIQUE)
        hab_aides(3, MUSIQUE);
    else if (usage == U_PLACES)
        hab_aides(5, PLACES);
    else
        hab_aides(cam.aides ? 3 : 0, VUE);
    if (seule)
        dessiner_page();
    else
        dessiner_heure(hab_aides_opacite());
    if (usage == U_QUESTION)
        question_dessiner(&question);
    if (blanc > 0)
        plan_voile(0xFFFFFF | (u32)(blanc * 128) << 24);
    plan_fin();
}
