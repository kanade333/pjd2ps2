// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "galerie.h"
#include "camera.h"
#include "fenetre.h"
#include "fichiers.h"
#include "habillage.h"
#include "panne.h"
#include "planche.h"
#include "progres.h"
#include "sauvegarde.h"
#include "son.h"
#include "video.h"
#include <stdio.h>

#define DT (1 / 60.0f)
#define N_VUES 198          // the intro video, the credits, then the pictures; in the table of the pages: nothing there
#define N_PAGES 10
#define COLONNES 6
#define LIGNES 4
#define PAR_PAGE (COLONNES * LIGNES)
#define SAUT 0.05f          // seconds: the cursor, from one thumbnail to the next
#define GLISSADE 0.5f       // a page, or a picture that opens or closes

enum { INFO_BARRE, INFO_CURSEUR, INFO_GAUCHE, INFO_DROITE, INFO_FERMEE, INFO_NOUVELLE };
enum { E_CHOIX, E_CURSEUR, E_PAGE, E_LIT, E_GRANDIT, E_OUVERTE, E_PETITE, E_QUESTION };

static Planche titre, infos, feuilles[4], vue;
static int page, colonne, ligne, garder;             // garder: coming back from the video or the credits
static int etat, sens, avant, lu, nouveau, retour;   // sens: where the new page comes from; avant: the page that leaves; nouveau: to be saved
static int tenues[4];                                // frames each pair of directions has been held
static int credits_neufs;                            // their NEW mark stays until the page changes
static float t, curseur[2], depart[2];
static Question question;
static const int debuts[5] = {0, 61, 125, 189, N_VUES};  // first picture of each thumbnail sheet
static int avec_video;                               // the disc can be made without the intro video

static int case_(int p, int c, int l) { return hab_donnees->galerie[p * PAR_PAGE + l * COLONNES + c]; }
static int choix(void) { return case_(page, colonne, ligne); }
static int visible(int i) { return (i || avec_video) && progres_ouvert(G_IMAGE, i); }
static float x_de(int c) { return 65 + 70 * c; }
static float y_de(int l) { return 74 + 41 * l; }

int galerie_charger(void)
{
    int bon = paquet_charger(PAQUET_ACTE, "galerie.pak") && planche_charger(&titre, "titregal.pln") && planche_charger(&infos, "infos.pln");
    for (int i = 0; i < 4; i++) {
        char nom[12];
        sprintf(nom, "vues%d.pln", i);
        bon = bon && planche_charger(&feuilles[i], nom);
    }
    if (!garder)
        page = colonne = ligne = 0;
    garder = etat = retour = credits_neufs = 0;
    lu = -1;
    curseur[0] = x_de(colonne);
    curseur[1] = y_de(ligne);
    avec_video = video_presente("intro.m2v");
    hab_aides_posees();
    if (!bon)
        printf("ERROR: gallery\n");
    return bon;
}

static int recevoir(void)  // the requested picture has been read; 0: unreadable
{
    void *f = fichier_recu();
    aff_attendre();
    planche_liberer(&vue);
    lu = -1;
    return planche_ouvrir(&vue, f);
}

void galerie_liberer(void)
{
    while (lu >= 0 && fichier_attendu())
        panne_guetter();
    if (lu >= 0)
        recevoir();
    aff_attendre();
    planche_liberer(&vue);
    planche_liberer(&titre);
    planche_liberer(&infos);
    for (int i = 0; i < 4; i++)
        planche_liberer(&feuilles[i]);
    paquet_liberer(PAQUET_ACTE);
}

static void vers(int e)
{
    etat = e;
    t = 0;
}

static void plus_nouvelle(void)  // removes the NEW mark
{
    if (progres_nouvelle(choix())) {
        progres_vue(choix());
        nouveau = 1;
    }
}

static void deplacer(int c, int l)  // skips the empty places
{
    do {
        colonne = (colonne + c + COLONNES) % COLONNES;
        ligne = (ligne + l + LIGNES) % LIGNES;
    } while (choix() == N_VUES);
    depart[0] = curseur[0];
    depart[1] = curseur[1];
    bruit_jouer(BRUIT_CURSEUR);
    vers(E_CURSEUR);
}

static void tourner(int d)  // to another page: the cursor stays in place, or goes back to the last thumbnail
{
    int k = ligne * COLONNES + colonne;
    avant = page;
    page = (page + d + N_PAGES) % N_PAGES;
    while (case_(page, k % COLONNES, k / COLONNES) == N_VUES)
        k--;
    colonne = k % COLONNES;
    ligne = k / COLONNES;
    curseur[0] = x_de(colonne);
    curseur[1] = y_de(ligne);
    sens = d;
    credits_neufs = 0;
    bruit_jouer(BRUIT_PAGE);
    vers(E_PAGE);
}

static void demander(void)
{
    char nom[24];
    int n = choix() - 2;
    if (n < N_ATTENTES)
        sprintf(nom, "att%02d.pln", n);
    else
        sprintf(nom, "gal%03d.pln", n - N_ATTENTES);
    lu = n;
    fichier_demander(nom);
}

static void demander_si(int texte)  // a question
{
    const char *q = hab_texte(texte);
    question_debut(&question, Q_OUI_NON, 1, &q);
    vers(E_QUESTION);
}

static int sens_tenu(const Manette *m, int k, u16 moins, u16 plus)     // pressed, or held: five a second, half as fast as asked by the
{                                                                      // original, which misses every other one while the cursor moves
    return tenues[k] % 12 ? 0 : m->boutons & moins ? -1 : m->boutons & plus ? 1 : 0;
}

static int choisir(const Manette *m)
{
    int haut = sens_tenu(m, 0, PAD_UP, 0), bas = sens_tenu(m, 1, 0, PAD_DOWN), cote = sens_tenu(m, 2, PAD_LEFT, PAD_RIGHT), autre = sens_tenu(m, 3, PAD_L1, PAD_R1);
    if (haut || bas)
        deplacer(0, haut ? -1 : 1);
    else if (cote)
        deplacer(cote, 0);
    else if (autre)
        tourner(autre);
    else if (m->appuis & PAD_CIRCLE && !visible(choix()))
        bruit_jouer(BRUIT_REFUS);
    else if (m->appuis & PAD_CIRCLE) {
        bruit_jouer(BRUIT_OK);
        if (choix() == 1) {
            credits_neufs |= progres_nouvelle(1);
            plus_nouvelle();
            demander_si(T_GENERIQUE);
        } else if (!choix()) {
            plus_nouvelle();
            garder = 1;
            return 2;
        } else {
            demander();
            vers(E_LIT);
        }
    } else if (m->appuis & PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        demander_si(T_RETOUR);
    }
    return 0;
}

int galerie_avancer(const Manette *m)
{
    static const u16 PAIRES[4] = {PAD_UP, PAD_DOWN, PAD_LEFT | PAD_RIGHT, PAD_L1 | PAD_R1};
    t += DT;
    if (retour)
        return 0;
    for (int i = 0; i < 4; i++)
        tenues[i] = m->boutons & PAIRES[i] && !(m->appuis & PAIRES[i]) ? tenues[i] + 1 : 0;
    switch (etat) {
    case E_CHOIX:
        retour = choisir(m);
        break;
    case E_CURSEUR: {
        float part = t < SAUT ? t / SAUT : 1;
        curseur[0] = depart[0] + (x_de(colonne) - depart[0]) * part;
        curseur[1] = depart[1] + (y_de(ligne) - depart[1]) * part;
        if (part >= 1)
            vers(E_CHOIX);
        break;
    }
    case E_LIT:
        if (!fichier_attendu())
            vers(recevoir() ? E_GRANDIT : E_CHOIX);
        break;
    case E_GRANDIT:
        if (t >= GLISSADE) {
            plus_nouvelle();
            vers(E_OUVERTE);
        }
        break;
    case E_OUVERTE:
        if (m->appuis & (PAD_CIRCLE | PAD_CROSS)) {
            bruit_jouer(BRUIT_RETOUR);
            vers(E_PETITE);
        }
        break;
    case E_QUESTION:
        question_avancer(&question, m);
        if (!question_finie(&question))
            break;
        vers(E_CHOIX);
        if (question.oui) {
            garder = question.lignes[0] == hab_texte(T_GENERIQUE);
            retour = garder ? 3 : 1;
            if (nouveau)
                sauvegarde_ecrire();
            nouveau = 0;
        }
        break;
    default:
        if (t >= GLISSADE)
            vers(E_CHOIX);
    }
    return retour;
}

static void vignette(int i, float x, float y, float neuf)    // neuf: 1, its NEW mark is in place
{
    int f = 0;
    if (i == N_VUES)
        return;
    while (i >= debuts[f + 1])
        f++;
    if (visible(i))
        plan_image(&feuilles[f], i - debuts[f], x, y, 1, BLANC, 0);
    else
        plan_image(&infos, INFO_FERMEE, x, y, 1, BLANC, 0);
    if (progres_nouvelle(i) || (i == 1 && credits_neufs))
        plan_image(&infos, INFO_NOUVELLE, x - 24.5f * neuf, y - 19.5f, 1, BLANC, 0);
}

static void vignettes(int p, float x, float neuf)
{
    for (int i = 0; i < PAR_PAGE; i++)
        vignette(case_(p, i % COLONNES, i / COLONNES), x_de(i % COLONNES) + x, y_de(i / COLONNES), neuf);
}

void galerie_dessiner(Chaine *c)
{
    static const u8 AIDES[4] = {AIDE_PAGE, AIDE_BOUGER, AIDE_OK, AIDE_RETOUR};
    char texte[24];
    int ouverts = 0, k = choix();
    float part = t < GLISSADE ? t / GLISSADE : 1;
    float grand = etat == E_GRANDIT ? part : etat == E_OUVERTE ? 1 : etat == E_PETITE ? 1 - part : 0;  // of the picture
    plan_debut(c);
    plan_image(&infos, INFO_BARRE, 240, 232.5f, 1, BLANC, 0);
    if (etat != E_PAGE) {
        plan_image(&infos, INFO_CURSEUR, curseur[0], curseur[1], 1, opacite(1 - grand), 0);
        plan_image(&infos, INFO_GAUCHE, 16.5f, 136, 1, BLANC, 0);
        plan_image(&infos, INFO_DROITE, 463.5f, 136, 1, BLANC, 0);
        vignettes(page, 0, 1);
    } else {
        vignettes(page, 480 * sens * (1 - part), part);
        vignettes(avant, -480 * sens * part, 1);
    }
    hab_bandeau(&titre);
    sprintf(texte, hab_texte(T_PAGE), page + 1, N_PAGES);
    hab_lame(NULL, 0, 1);     // here its text is a little higher, on a black shadow
    plan_texte(&fen_police, 8, 35, 1, opacite(1 - grand) & 0xff000000, EN_HAUT, texte);
    plan_texte(&fen_police, 7, 34, 1, opacite(1 - grand), EN_HAUT, texte);
    if (grand < 1) {
        u32 a = opacite(1 - grand);
        for (int i = 0; i < N_VUES; i++)
            ouverts += visible(i);
        sprintf(texte, "%3d%%", hab_pour_cent(ouverts, N_VUES));
        fen_texte(228, 226, a, 0, texte);
        if (etat != E_PAGE) {
            fen_texte_centre(109, 226, a, 0, hab_texte(T_GALERIE + k));
            fen_texte_centre(372, 226, a, 0, visible(k) ? hab_texte(T_AUTEURS + k) : FERME);
        }
    }
    hab_aides(4, AIDES);
    if (grand > 0) {
        if (ecran_aspect < ASPECT_JEU - 0.01f)
            plan_voile((u32)(grand * 128) << 24);  // on a 4:3 screen, around the picture
        plan_image(&vue, 0, x_de(colonne) + (240 - x_de(colonne)) * grand, y_de(ligne) + (136 - y_de(ligne)) * grand,
                   etat == E_PETITE ? grand : 0.2f + 0.8f * grand, opacite(grand), 0);
    }
    if (etat == E_QUESTION)
        question_dessiner(&question);
    plan_fin();
}
