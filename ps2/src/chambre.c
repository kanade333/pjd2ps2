// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "chambre.h"
#include "camera.h"
#include "costume.h"
#include "fenetre.h"
#include "fichiers.h"
#include "jeu.h"
#include "miku.h"
#include "options.h"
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
#define FONDU (1 / 3.0f)   // from one gesture to the next
#define PATIENCE 12        // frames without moving in a list before reading the chosen item
#define AIDE_IMAGES 420
#define PLAFOND 13.3f      // its height, the same in all the rooms

enum { ACTE_LIVRE = 3, RARES = 7, N_ACTES = 10 };
enum { BASE, ATTENTE, ARRIVEE, DEPART, GESTES };                     // motions of an activity; a rare one only has 1, 2...
enum { E_MARCHE, E_ARRIVEE, E_ATTENTE, E_GESTE, E_DEPART, E_RARE };  // what Miku is doing
enum { U_LIBRE, U_SORTIE, U_PLACES, U_LISTE, U_MUSIQUE };            // what the player is doing
enum { L_PIECE, L_OBJET, L_ACTE = L_OBJET + N_OBJETS, N_LECTURES };  // what is read in the background

static const char *const PLACES[1 + N_OBJETS] = {"Style", "Object 1", "Object 2", "Object 3", "On the wall", "On the floor"};
static const char *const OUI_NON[2] = {"Yes", "No"};

EssaiChambre chambre_essai;
static const ChambreFichier *donnees;
static const ActiviteFichier *actes;
static const PlaceFichier *places;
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
    float oeil[3], cible[3], decale;
} cam;

static int images, usage, retour, aide, change;
static int amenage;                  // 1: the fade is coming, 2: the items are being arranged, Miku is not there
static float blanc, blanc_vers, blanc_pas;
static Choix fen;
static Liste liste;
static int immobile, avant_liste;

static float hasard(const float *de_a) { return de_a[0] + (de_a[1] - de_a[0]) * (rand() % 1000) * 0.001f; }
static s32 horloge(void) { return images * (SECONDE / 60); }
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
        acte_lu = f;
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
static int heure(void)
{
    sceCdCLOCK h;
    if (!sceCdReadClock(&h) || h.stat)
        return 12;
    int m = ((h.hour >> 4) * 10 + (h.hour & 15) - 9) * 60 + (h.minute >> 4) * 10 + (h.minute & 15);  // the clock is on Japan time
    m += configGetTimezone() + (configIsDaylightSavingEnabled() ? 60 : 0);
    return (m + 2880) % 1440 / 60;
}

static int tirer_rare(void)
{
    int bons = 0;
    for (int i = 0; i < N_CHANSONS * 3; i++)
        bons += records[i / 3][i % 3].reussites > 0;
    return rand() % 100 < donnees->rare[0] + (donnees->rare[1] - donnees->rare[0]) * bons / (N_CHANSONS * 3);
}

static int tirer_acte(void)
{
    int h = heure(), l = 4;
    for (int i = 1; i < 4; i++)
        if (h >= donnees->heures[i - 1] && h < donnees->heures[i])
            l = i;
    for (;;) {
        int x = rand() % (donnees->tirage[l][6] + 1), k = 0;
        while (k < 6 && x > donnees->tirage[l][k])
            k++;
        if (k < 4 || options.objets[k == 4 ? 1 : k == 5 ? 3 : 4])  // the last three take place in front of an item
            return k;
    }
}

// ---- script of a gesture: face, hands, bubbles, sound effects ----
static void suivre_script(void)
{
    Partition *p = &miku.script;
    s32 t = horloge();
    p->s += DT;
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

static void vers_vue(const VueFichier *v, const float *ecart, float part)  // part: 1 = right away
{
    float oeil[3], cible[3];
    placer_oeil(v, ecart, oeil, cible);
    for (int i = 0; i < 3; i++) {
        cam.oeil[i] += (oeil[i] - cam.oeil[i]) * part;
        cam.cible[i] += (cible[i] - cam.cible[i]) * part;
    }
    cam.vue.fov += (v->fov - cam.vue.fov) * part;
    cam.vue.pres = v->pres;
}

// ---- sequence of events ----
static void commencer(int k, int tout_de_suite)  // activity k has been read
{
    static const float ZERO[3];
    char nom[16];
    int coiffure = miku_tete.f->coiffure;
    if (acte_lu) {
        paquet_poser(PAQUET_ACTE, acte_lu);
        acte_lu = NULL;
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
    miku.sejour = chambre_essai.suite ? 1 : hasard(donnees->sejour);
    if (chambre_essai.geste)
        miku.geste = 1;
    visage_debut(&miku_visage);
    recentrer();
    int marcher = k < RARES && !tout_de_suite;
    memcpy(miku.place, marcher ? actes[k].debut : actes[k].fin, sizeof miku.place);
    if (marcher) {
        miku.etape = E_MARCHE;
        miku.pas = 0;
        miku.melange = 1;
        vers_vue(&donnees->survol, ZERO, 1);
    } else {
        jouer(k < RARES ? E_ATTENTE : E_RARE, k < RARES ? ATTENTE : hasard_entre(1, danse->n_mouvements - 1), 0);
        if (k >= RARES && chambre_essai.geste)
            jouer(E_RARE, chambre_essai.geste - 1, 0);
        vers_vue(&actes[k].vue, cam.ecart, 1);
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

static void avancer_miku(void)
{
    float fin = miku.etape == E_MARCHE ? 0 : duree();
    miku.s += DT;
    miku.s_avant += DT;
    miku.bulle_s += DT;
    if (miku.melange < 1)
        miku.melange += DT / FONDU;
    if (miku.etape != E_MARCHE)
        suivre_script();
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
            vers_vue(&actes[miku.acte].vue, cam.ecart, 1);
        }
        break;
    }
    case E_ARRIVEE:
        if (miku.s >= fin)
            jouer(E_ATTENTE, ATTENTE, 1);
        break;
    case E_ATTENTE:
        miku.geste -= DT;
        miku.sejour -= DT;
        if (miku.geste <= 0) {
            miku.garde = miku.script;
            jouer(E_GESTE, chambre_essai.geste ? chambre_essai.geste - 1 : hasard_entre(GESTES, danse->n_mouvements - 1), 1);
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
    case E_RARE:
        if (miku.s < fin)
            break;
        miku.s = fin - 0.001f;  // stays there until the fade
        if (blanc_vers < 1)
            changer(miku.suivant >= 0 ? miku.suivant : tirer_acte(), tables->rythme.activite[miku.etape == E_RARE]);
        break;
    }
}

static void tourner(const Manette *m)
{
    float x = m->gx + m->dx, y = m->gy;
    float z = (m->boutons & PAD_UP ? -1 : 0) + (m->boutons & PAD_DOWN ? 1 : 0) + (m->dy > 0.2f || m->dy < -0.2f ? m->dy : 0);
    x = x > 0.2f || x < -0.2f ? x : m->boutons & PAD_RIGHT ? 1 : m->boutons & PAD_LEFT ? -1 : 0;
    y = y > 0.2f || y < -0.2f ? y : 0;
    cam.ecart[0] -= y * 1.2f * DT;
    cam.ecart[1] += x * 1.6f * DT;
    cam.ecart[2] += z * 4 * DT;
    if (m->appuis & PAD_SELECT)
        memset(cam.ecart, 0, sizeof cam.ecart);
    if (cam.ecart[1] > 6.2831853f || cam.ecart[1] < -6.2831853f)  // full turn, when the camera is free
        cam.ecart[1] = fmodf(cam.ecart[1], 6.2831853f);
    borner();
}

// ---- what the player chooses ----
static int musique_choisie(void) { return options.musique && options.musique <= donnees->n_musiques ? options.musique - 1 : 1; }

static void jouer_musique(void)
{
    int n = DANS(donnees, donnees->musiques, MusiqueFichier)[musique_choisie()].fichier;
    char nom[16];
    sprintf(nom, "bgm%02d.mus", n);
    jeu_musique(n < 0 ? NULL : nom);
}

static const char *nom_musique(int i) { return DANS(donnees, DANS(donnees, donnees->musiques, MusiqueFichier)[i].titre, char); }
// Number of a line of the open list, among the prizes; -1: "None"
static int lot(int place, int i) { return !place ? i : i ? N_STYLES + places[place].premier + i - 1 : -1; }
static int possede(int place, int i) { return lot(place, i) < 0 || progres_ouvert(G_OBJET, lot(place, i)); }
static const char *nom_style(int i) { return !possede(0, i) ? FERME : DANS(donnees, DANS(donnees, donnees->styles, u32)[i], char); }
static const char *nom_objet(int i) { return !possede(fen.choix, i) ? FERME : i ? DANS(donnees, DANS(donnees, donnees->objets, u32)[places[fen.choix].premier + i - 1], char) : "None"; }

static void poser_choix(int place, int n)  // n: line of the list
{
    if (!place)
        options.piece = n;
    else
        options.objets[place - 1] = n;
    voulu[place] = !place ? n : n ? places[place].premier + n - 1 : -1;
}

static void ouvrir_places(int choix)
{
    choix_debut(&fen, PLACES, 1 + N_OBJETS, 140);
    fen.x = 96;
    fen.choix = choix;
    usage = U_PLACES;
}

static int avancer_usage(const Manette *m)
{
    int r;
    switch (usage) {
    case U_LIBRE:
        if (amenage)
            break;
        if (m->appuis & PAD_SQUARE) {
            bruit_jouer(BRUIT_OK);
            amenage = 1;
            change = 0;
            miku.suivant = -1;
            blanchir(1, 0.25f);
        } else if (m->appuis & PAD_TRIANGLE) {
            bruit_jouer(BRUIT_OK);
            liste_debut(&liste, donnees->n_musiques, musique_choisie(), nom_musique);
            usage = U_MUSIQUE;
        } else if (m->appuis & PAD_CROSS) {
            bruit_jouer(BRUIT_RETOUR);
            choix_debut(&fen, OUI_NON, 2, 190);
            choix_message(&fen, "Leave the room?", NULL);
            usage = U_SORTIE;
        }
        break;
    case U_SORTIE:
        r = choix_avancer(&fen, m);
        if (r == 0)
            retour = 1;
        else if (r != -1)
            choix_fermer(&fen);
        if (!fen.ouverte && fen.ouverture <= 0)
            usage = U_LIBRE;
        break;
    case U_PLACES:
        r = choix_avancer(&fen, m);
        if (r >= 0) {
            avant_liste = !r ? style() : possede(r, options.objets[r - 1]) ? options.objets[r - 1] : 0;
            liste_debut(&liste, places[r].nombre + (r > 0), avant_liste, r ? nom_objet : nom_style);
            immobile = 0;
            usage = U_LISTE;
        } else if (r == -2)
            choix_fermer(&fen);
        if (!fen.ouverte && fen.ouverture <= 0) {
            if (change)
                sauvegarde_ecrire();
            usage = U_LIBRE;
            changer(chambre_essai.acte ? chambre_essai.acte - 1 : tirer_acte(), 0.25f);
        }
        break;
    case U_LISTE:
        liste_defiler(&liste);
        immobile = liste_avancer(&liste, m) ? 0 : immobile + 1;
        r = possede(fen.choix, liste.choix);
        if (r && (immobile == PATIENCE || m->appuis & PAD_CIRCLE))
            poser_choix(fen.choix, liste.choix);
        if (m->appuis & PAD_CIRCLE && !r)
            bruit_jouer(BRUIT_RETOUR);
        else if (m->appuis & PAD_CIRCLE) {
            bruit_jouer(BRUIT_CHAMBRE + (liste.choix || !fen.choix ? 17 : 18));
            change |= liste.choix != avant_liste;
            ouvrir_places(fen.choix);
        } else if (m->appuis & PAD_CROSS) {
            bruit_jouer(BRUIT_RETOUR);
            poser_choix(fen.choix, avant_liste);
            ouvrir_places(fen.choix);
        }
        break;
    case U_MUSIQUE:
        liste_defiler(&liste);
        liste_avancer(&liste, m);
        if (m->appuis & PAD_CIRCLE) {
            bruit_jouer(BRUIT_OK);
            if (liste.choix != musique_choisie()) {
                options.musique = liste.choix + 1;
                sauvegarde_ecrire();
                jouer_musique();
            }
            usage = U_LIBRE;
        } else if (m->appuis & (PAD_CROSS | PAD_TRIANGLE)) {
            bruit_jouer(BRUIT_RETOUR);
            usage = U_LIBRE;
        }
        break;
    }
    return retour;
}

// ---- entering and leaving ----
int chambre_charger(void)
{
    char nom[20];
    lu = -1;
    acte_lu = NULL;
    if (!costume_installer(progres_costume()) || !miku_habiller() || !paquet_charger(PAQUET_CHANSON, "chambre.pak"))
        return 0;
    donnees = fichier_charger("chambre.dat", NULL);
    actes = DANS(donnees, donnees->activites, ActiviteFichier);
    places = DANS(donnees, donnees->places, PlaceFichier);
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
        voulu[L_OBJET + i] = options.objets[i] && possede(1 + i, options.objets[i]) ? places[1 + i].premier + options.objets[i] - 1 : -1;
    }
    voulu[L_ACTE] = chambre_essai.acte ? chambre_essai.acte - 1 : tirer_acte();
    for (int i = 0; i < N_LECTURES; i++)
        lire_maintenant(i);
    return piece.f && acte_lu;
}

void chambre_debut(void)
{
    images = usage = retour = amenage = 0;
    blanc = blanc_vers = 0;
    cam.decale = 0;
    aide = AIDE_IMAGES;
    commencer(voulu[L_ACTE], 1);
    jouer_musique();
}

void chambre_liberer(void)
{
    while (lu >= 0 && fichier_attendu())
        aff_attendre();
    if (lu >= 0)
        recevoir(lu, lu_numero, fichier_recu());
    lu = -1;
    aff_attendre();
    scene_liberer(&piece);
    for (int i = 0; i < N_OBJETS; i++)
        scene_liberer(&objets[i]);
    scene_liberer(&bulles);
    modele_liberer(&livre);
    miku_deshabiller();
    free(acte_lu);
    acte_lu = NULL;
    paquet_liberer(PAQUET_ACTE);
    paquet_liberer(PAQUET_CHANSON);
}

int chambre_avancer(const Manette *m)
{
    static const float ZERO[3];
    images++;
    lectures();
    if (m->boutons || m->gx > 0.5f || m->gx < -0.5f || m->gy > 0.5f || m->gy < -0.5f)
        aide = AIDE_IMAGES;
    else if (aide)
        aide--;
    int r = avancer_usage(m);
    if (blanc < blanc_vers)
        blanc = blanc + blanc_pas < 1 ? blanc + blanc_pas : 1;
    else if (blanc > blanc_vers)
        blanc = blanc > blanc_pas ? blanc - blanc_pas : 0;
    if (blanc >= 1 && blanc_vers >= 1) {
        if (amenage == 1) {
            amenage = 2;
            ouvrir_places(0);
            vers_vue(&places[0].vue, ZERO, 1);
            blanchir(0, 0.25f);
        } else if (miku.suivant >= 0 && present[L_ACTE] == miku.suivant && lu != L_ACTE) {
            commencer(miku.suivant, amenage == 2);
            amenage = 0;
            blanchir(0, 0.5f);
        }
    }
    if (amenage == 2) {
        if (usage != U_LIBRE)
            vers_vue(&places[fen.choix].vue, ZERO, 0.12f);
    } else {
        avancer_miku();
        if (usage != U_LISTE && usage != U_MUSIQUE)
            tourner(m);
        if (miku.etape != E_MARCHE)
            vers_vue(&actes[miku.acte].vue, cam.ecart, 0.25f);
    }
    float d = usage == U_MUSIQUE ? 0.36f : 0;  // the arranging views already leave room for the window
    cam.decale += (d - cam.decale) * 0.12f;
    return r;
}

// ---- drawing ----
static void dessiner_livre(Chaine *c, const Mat4 vp)
{
    static Mat4 monde[8], finales[8];
    const float *p = actes[ACTE_LIVRE].fin;
    float cy = cosf(p[3]), sy = sinf(p[3]);
    Mat4 racine = {{cy, 0, -sy, 0}, {0, 1, 0, 0}, {sy, 0, cy, 0}, {p[0], p[1], p[2], 1}};
    int lit = miku.acte == ACTE_LIVRE && miku.etape == E_GESTE && amenage < 2;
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

void chambre_dessiner(Chaine *c)
{
    static const u8 AIDES[4] = {53, 5, 20, AIDE_RETOUR}, AIDES_LISTE[3] = {AIDE_BOUGER, AIDE_OK, AIDE_RETOUR};
    Mat4 vp, m;
    float s = images * DT;
    camera_regard(m, cam.oeil, cam.cible, 0);
    camera_matrice(vp, m, cam.vue.fov * 0.017453293f, cam.vue.pres, LOIN_JEU);
    // the music list takes the left of the screen; seen from above, 4:3 keeps the bottom edge of the original frame
    float haut = (cam.oeil[1] - PLAFOND) / 10, bas = (1 - ecran_aspect * 272 / 480) * (haut < 0 || amenage < 2 ? 0 : haut > 1 ? 1 : haut);
    for (int i = 0; i < 4; i++) {
        vp[i][0] += cam.decale * (LARGEUR / 2) / 2047 * vp[i][3];
        vp[i][1] += (bas > 0 ? bas : 0) * (HAUTEUR / 2) / 2047 * vp[i][3];
    }
    scene_ecran(c);
    scene_oeil(m);
    aff_test(c, TEST_SANS_ALPHA);
    u64 devant = 0;  // seen from above, the outside and the ceiling would hide the room
    for (u32 i = 0; amenage == 2 && cam.oeil[1] > PLAFOND && piece.f && i < piece.f->n_groupes; i++)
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
    if (amenage < 2) {
        Attitude a = {danse, danse_tete, miku.mouvement, miku.s, miku.avant, miku.s_avant, miku.melange,
                      {miku.place[0], miku.place[1], miku.place[2]}, miku.place[3], 1, 0, 0.05f};
        if (miku.etape == E_MARCHE)
            a.corps = marche, a.tete = marche_tete, a.mouvement = 1;
        miku_dessiner(c, vp, &a, horloge());
    }
    scene_transparents(c);
    if (amenage < 2)
        dessiner_bulle(c, vp);
    plan_debut(c);
    if (blanc > 0)
        plan_voile(0xFFFFFF | (u32)(blanc * 128) << 24);
    if (usage == U_LISTE || usage == U_MUSIQUE) {
        plan_degrade(0, 300, 0x60401000, 0x00401000);
        liste_dessiner(&liste, usage == U_MUSIQUE ? "Room music" : PLACES[fen.choix], 0);
        fen_aides(3, AIDES_LISTE);
        if (usage == U_LISTE && lu >= 0)
            fen_texte(400, 24, BLANC, 0x80000000, "Loading...");
    } else if (usage != U_LIBRE)
        choix_dessiner(&fen);
    else if (aide && !amenage)
        fen_aides(4, AIDES);
    plan_fin();
}
