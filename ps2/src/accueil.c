// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "accueil.h"
#include "camera.h"
#include "costume.h"
#include "fenetre.h"
#include "fichiers.h"
#include "habillage.h"
#include "jeu.h"
#include "menu.h"
#include "options.h"
#include "progres.h"
#include "pv.h"
#include "records.h"
#include "sauvegarde.h"
#include "scene.h"
#include "son.h"
#include "tables.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define DT (1 / 60.0f)
#define S(x) ((int)((x) * 60 + 0.5f))
#define MUSIQUE_ACCUEIL "bgm55.mus"
#define MUSIQUE_LIBRE "bgm56.mus"
#define N_COULEURS 36

enum { H_LIBRE, H_MODULE, H_CHAMBRE, H_EDITEUR, H_SAUVER, H_OPTIONS, H_GALERIE, H_TITRE, N_ACCUEIL };
enum { P_LISTE, P_CHOIX, P_SORT, P_QUESTION, P_ENVOL, P_TENUE, P_ECRAN, P_CARTE };          // what the page is doing
enum { VERS_QUESTION = N_PAGES, VERS_ECRAN, VERS_RETOUR };                                               // after the list has left, besides the pages
enum { L_AIDE = 4, L_AIDE_TEXTE, L_TENUE = 13, L_PORTRAIT };  // places
enum { T_PART, T_CHARGE, T_VIENT };                                                         // change of costume; groups of tenues.scn

static Scene fond, saut, tenues;
static Planche bandeaux[2], portraits, fond_edition, vignettes[2], a_moi, fond_dlc;
static int page, phase, apres, images, bout;     // images: since the hub was opened; bout: since the phase started
static Liste liste;
static Cadre cadre;
static Question question;
static int gestes_entree;                        // line of the home list
static int chanson = 1, niveau = 1, clip, mode, commencee;
static int retour;                               // ACC_ of the question being asked
static int infos;                                // Module Convert: the panel is shown
static float infos_a;
static int tenue_etape, effacer, message;
static int bouton;                               // images since the buttons of the panel are there
static int noire;                                // Save, Delete Data: nothing but the window, without music
static int depart_miku;                          // image when she started floating
static int choix_ordre[N_CHANSONS_MAX], n_choix;    // songs offered by the editor's list
// The pages of the editor: the list goes first, the rest a little later and all at once, then the next one comes
#define RESTE 3             // images
#define RIEN 2
static float edition_a;     // how much the list is there
static int edition_sort;

static const char *const SAUVER[1] = {"Save the game?"};
static const char *const EFFACER[2] = {"Delete your saved scores", "and unlocked items?"};
static const char *const REMPLACER[2] = {"You already wrote a level for this song.", "Start a new one instead?"};
static const char *const EFFACER_NIVEAU[1] = {"Delete this level?"};
static const char *const FAIT[1] = {"Done."}, *const SANS_CARTE[1] = {"No memory card."}, *const RATE[1] = {"The memory card could not be written."};
static const char *const SANS_DLC[2] = {"Saved, but the memory card is too full", "for the scores of the added levels."};
static const char *const JOUER_EDIT = "Play Edit";      // the only level of those of the PSP's editor: the words of their start sheet
static char ecris[80];              // the first mode has the name of the disc, or ours
static const char *const AUCUN[2] = {"No level yet.", ecris};

static void musique(const char *nom, float debut, float duree, float entree)
{
    if (!jeu_essai.muet)
        musique_changer(nom, debut, duree, 1, entree);
}

// ---- files ----
int accueil_charger(void)
{
    if (!costume_installer(progres_costume()) || !paquet_charger(PAQUET_CHANSON, "accueil.pak"))
        return 0;
    return scene_charger(&fond, "accueil.scn") && scene_charger(&saut, "saut.scn") && scene_charger(&tenues, "tenues.scn") &&
           planche_charger(&bandeaux[0], "bandeau0.pln") && planche_charger(&bandeaux[1], "bandeau1.pln") && planche_charger(&portraits, "portraits.pln") &&
           planche_charger(&fond_edition, "fondedit.pln") && planche_charger(&vignettes[0], "vignette.pln") &&
           planche_charger(&vignettes[1], "vignette2.pln") &&
           (!fichier_present("vignette3.pln", NULL) || planche_charger(&a_moi, "vignette3.pln")) &&
           (!fichier_present("dlc.pln", NULL) || planche_charger(&fond_dlc, "dlc.pln")) && pv_flotter(1);
}

void accueil_liberer(void)
{
    aff_attendre();
    pv_flotter(0);
    scene_liberer(&fond);
    scene_liberer(&saut);
    scene_liberer(&tenues);
    Planche *p[] = {&bandeaux[0], &bandeaux[1], &portraits, &fond_edition, &vignettes[0], &vignettes[1], &a_moi, &fond_dlc};
    for (u32 i = 0; i < sizeof p / sizeof *p; i++)
        planche_liberer(p[i]);
    paquet_liberer(PAQUET_CHANSON);
}

// ---- songs ----
static const Chanson *ligne_chanson(int i) { return menu_rang(i); }
static int ouverte(int i) { int n = ligne_chanson(i)->numero; return n > PERSO || progres_ouvert(G_CHANSON, n - 1); }
static const char *nom_chanson(int i) { return ouverte(i) ? ligne_chanson(i)->titre : FERME; }
static int icone_chanson(int i)
{
    static const u8 ICONES[6] = {16, 18, 19, 20, 17, 21};
    int n = ligne_chanson(i)->numero;
    return !ouverte(i) || n > PERSO ? -1 : progres_neuf(G_CHANSON, n - 1) ? ICONE_NOUVEAU : ICONES[hab_donnees->couleurs[n - 1] - 1];
}
static int niveau_ouvert(const Chanson *k, int n) { return n < 2 || k->numero > PERSO || progres_ouvert(G_DIFFICILE, k->numero - 1); }
static int clip_ouvert(const Chanson *k) { return k->numero > PERSO || progres_ouvert(G_CLIP, k->numero - 1); }

// ---- costumes ----
static int tenue_de(int i) { return hab_donnees->costumes[i]; }
static const char *nom_tenue(int i) { return progres_ouvert(G_COSTUME, tenue_de(i)) ? costume_nom(tenue_de(i)) : FERME; }
static int icone_tenue(int i)
{
    int n = tenue_de(i);
    return !progres_ouvert(G_COSTUME, n) ? -1 : n == (phase == P_TENUE ? tenue_de(liste.choix) : progres_costume()) ? ICONE_PORTE : progres_neuf(G_COSTUME, n) ? ICONE_NOUVEAU : -1;
}

static const char *nom_accueil(int i) { return hab_texte(T_ACCUEIL + i); }
static const char *nom_mode(int i) { return hab_texte(T_MODES + i); }
static const char *nom_choix(int i) { return nom_chanson(choix_ordre[i]); }

// ---- pages ----
static void phase_(int p)
{
    phase = p;
    bout = 0;
    if (p == P_CHOIX)
        bouton = 0;
}

static void poser_question(int genre, int n, const char *const *lignes, int r)
{
    question_debut(&question, genre, n, lignes);
    retour = r;
    phase_(P_QUESTION);
}

static void lister(void)       // the songs that this mode of the editor offers
{
    n_choix = 0;
    for (int i = 0; i < menu_nombre(); i++)
        if (ligne_chanson(i)->numero <= DLC && (mode == MODE_CREER || (ouverte(i) && sauvegarde_niveau_existe(ligne_chanson(i)->numero))))
            choix_ordre[n_choix++] = i;
}

static void ouvrir(int p)
{
    int k = 0;
    page = p;
    hab_aides_page();
    clip = 0;
    if (noire && !jeu_essai.muet)
        musique_changer(MUSIQUE_ACCUEIL, 0, 0, 0, 0);
    noire = 0;
    edition_sort = 0;
    edition_a = DT / 0.2f;
    if (p == PG_MODES)
        mode = 0;
    if (p == PG_ACCUEIL)
        liste_debut(&liste, hab_texte(T_MENU), N_ACCUEIL, gestes_entree, nom_accueil);
    else if (p == PG_LIBRE) {
        for (int i = 0; i < menu_nombre(); i++)
            if (ligne_chanson(i)->numero == chanson)
                k = i;
        for (int i = 0; i < menu_nombre() && !ouverte(k); i++)
            if (ouverte(i))
                k = i;
        liste_debut(&liste, hab_texte(T_ACCUEIL + H_LIBRE), menu_nombre(), k, nom_chanson);
        liste.icone = icone_chanson;
    } else if (p == PG_MODULE) {
        for (int i = 0; i < N_COSTUMES; i++)
            if (tenue_de(i) == progres_costume())
                k = i;
        liste_debut(&liste, hab_texte(T_ACCUEIL + H_MODULE), N_COSTUMES, k, nom_tenue);
        liste.icone = icone_tenue;
        infos = 1;
        infos_a = 1;
    } else if (p == PG_OPTIONS) {
        liste_debut(&liste, hab_texte(T_ACCUEIL + H_OPTIONS), N_OPTIONS, options_ligne, options_nom);
        liste.valeur = options_valeur;
    } else if (p == PG_MODES)
        cadre_debut(&cadre, 20, 55, 200, 6, N_MODES, 0, nom_mode), cadre.h = 190;
    else {
        lister();
        cadre_debut(&cadre, 8, 82, 464, 6, n_choix, 0, nom_choix);
    }
    phase_(P_LISTE);
}

static void quitter_edition(int vers, int r)
{
    apres = vers;
    retour = r;
    edition_sort = 1;
}
static void demander_edition(int genre, int n, const char *const *lignes, int r)
{
    question_debut(&question, genre, n, lignes);
    question_editeur(&question);
    quitter_edition(VERS_QUESTION, r);
}

static void quitter(int vers)
{
    apres = vers;
    liste_sortir(&liste, page != PG_MODULE || infos);
    phase_(P_SORT);
}

void accueil_choisir(int c, int n)
{
    chanson = c;
    niveau = n;
}
int accueil_chanson(void) { return chanson; }
int accueil_niveau(void) { return niveau; }
int accueil_clip(void) { return clip; }
int accueil_mode(void) { return mode; }

void accueil_debut(int p)
{
    images = depart_miku = noire = 0;
    hab_aides_absentes();
    memset(&question, 0, sizeof question);
    sauvegarde_regarder();
    ouvrir(p);
    if (p == PG_LIBRE)
        accueil_musique(p);
    if (!commencee && p == PG_ACCUEIL && (!jeu_essai.manette || jeu_essai.deblocage)) {  // once per game, before the list comes in
        if (sauvegarde_carte() == CARTE_ABSENTE)
            poser_question(Q_MESSAGE, 3, (const char *const[]){hab_texte(T_ATTENTION), sauvegarde_perdue() ? "The memory card does not answer:" : "No memory card:",
                                                                    "your scores will not be saved."}, ACC_RIEN);
        else
            poser_question(Q_MESSAGE, 4, (const char *const[]){hab_texte(T_ATTENTION), "This game saves automatically.", "Do not remove the memory card",
                                                               "while \"Saving...\" is displayed."}, ACC_RIEN);
        question_largeur(&question, 12 * 17);
        liste.phase = L_PARTIE;
    }
    commencee = 1;
}

void accueil_musique(int p)
{
    if (p == PG_MODES)
        musique(NULL, 0, 0, 0);
    else
        musique(p == PG_LIBRE ? MUSIQUE_LIBRE : MUSIQUE_ACCUEIL, 0, 0, 1);
}

void accueil_nouvelle_partie(int nouvelle)
{
    commencee = !nouvelle;
    gestes_entree = 0;
}

void accueil_image(void) { images++; }

// ---- a page and the buttons ----
static void valider_accueil(void)
{
    static const u8 TEXTES[N_ACCUEIL] = {[H_CHAMBRE] = 0, [H_EDITEUR] = 1, [H_GALERIE] = 2};
    int k = gestes_entree = liste.choix;
    bruit_jouer(BRUIT_OK);
    effacer = 0;
    if (k == H_LIBRE || k == H_MODULE || k == H_OPTIONS) {
        if (k == H_LIBRE) {         // from the first song that is open; only a song brings back to its own line
            for (int i = menu_nombre() - 1; i >= 0; i--)
                if (ouverte(i))
                    chanson = ligne_chanson(i)->numero;
            niveau = 1;
        } else if (k == H_OPTIONS)
            options_ligne = 0;
        quitter(k == H_LIBRE ? PG_LIBRE : k == H_MODULE ? PG_MODULE : PG_OPTIONS);
        return;
    }
    quitter(VERS_QUESTION);
    question.n = 0;
    noire = k == H_SAUVER;
    if (k == H_SAUVER)
        question_debut(&question, Q_OUI_NON, 1, SAUVER);
    else if (k == H_TITRE)
        question_debut(&question, Q_OUI_NON, 3, (const char *const[]){hab_texte(T_QUESTION + 3), hab_texte(T_QUESTION + 4), hab_texte(T_QUESTION + 5)});
    else
        question_debut(&question, Q_OUI_NON, 1, (const char *const[]){hab_texte(T_QUESTION + TEXTES[k])});
    retour = k == H_CHAMBRE ? ACC_CHAMBRE : k == H_EDITEUR ? ACC_EDITEUR : k == H_GALERIE ? ACC_GALERIE : k == H_TITRE ? ACC_TITRE : ACC_RIEN;
}

static void avancer_accueil(const Manette *m)
{
    liste_avancer(&liste, m);
    if (m->appuis & PAD_CIRCLE)
        valider_accueil();
    else if (m->appuis & PAD_TRIANGLE && liste.choix == H_SAUVER) {
        valider_accueil();
        effacer = 1;
        question_debut(&question, Q_OUI_NON, 2, EFFACER);
    }
}

static void ecouter(const Chanson *k)
{
    char nom[24];
    const int perso = k->numero > PERSO;
    sprintf(nom, perso ? "per%02d.mus" : "bgm%02d.mus", perso ? k->numero - PERSO : k->numero);
    if (page == PG_CHOIX) {     // the whole song, over and over
        if (!jeu_essai.muet)
            musique_changer(nom, 0, 0, 0, 0);
        return;
    }
    const float debut = k->numero > DLC ? menu_dlc(k->numero)->extrait : 45;
    musique(nom, perso ? debut : hab_donnees->extraits[k->numero - 1][0], perso ? 30 : hab_donnees->extraits[k->numero - 1][1], 2);
}

static int ecoute;

static u16 premier_bouton(u16 appuis)    // when several are pressed at once, a single one counts
{
    return appuis & PAD_CIRCLE ? PAD_CIRCLE : appuis & PAD_CROSS ? PAD_CROSS : appuis & PAD_SQUARE ? PAD_SQUARE : appuis & PAD_TRIANGLE;
}

static void avancer_libre(const Manette *m)
{
    if (liste_avancer(&liste, m)) {
        niveau = 1;
        if (ecoute)
            musique(MUSIQUE_LIBRE, 0, 0, 1);
        ecoute = 0;
    }
    const Chanson *k = ligne_chanson(liste.choix);
    const u16 b = premier_bouton(m->appuis);
    if (b == PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        ecoute = 0;
        quitter(PG_ACCUEIL);
    } else if (b && (!ouverte(liste.choix) || (b == PAD_TRIANGLE && !clip_ouvert(k))))
        bruit_jouer(BRUIT_REFUS);
    else if (b == PAD_SQUARE) {
        bruit_jouer(BRUIT_OK);
        ecouter(k);
        ecoute = 1;
    } else if (b) {
        bruit_jouer(BRUIT_OK);
        if (k->numero <= N_CHANSONS)
            progres_connu(G_CHANSON, k->numero - 1);
        clip = b == PAD_TRIANGLE;
        niveau = k->numero > DLC ? 0 : niveau_ouvert(k, niveau) ? niveau : 1;
        liste_figer(&liste, 1);
        phase_(P_CHOIX);
    }
}

static void avancer_module(const Manette *m)
{
    if (infos_a != infos)       // the panel comes or goes: nothing answers
        return;
    liste_avancer(&liste, m);
    int n = tenue_de(liste.choix);
    const u16 b = premier_bouton(m->appuis);
    if (b == PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        quitter(PG_ACCUEIL);
    } else if (b == PAD_SQUARE) {
        bruit_jouer(BRUIT_OK);
        infos ^= 1;
    } else if (b == PAD_CIRCLE && !progres_ouvert(G_COSTUME, n))
        bruit_jouer(BRUIT_REFUS);
    else if (b == PAD_CIRCLE) {
        bruit_jouer(BRUIT_OK);
        progres_connu(G_COSTUME, n);
        infos = 1;
        infos_a = 1;
        liste_figer(&liste, 1);
        phase_(P_CHOIX);
    }
}

static void avancer_options(const Manette *m)
{
    static int tenue;
    liste_avancer(&liste, m);
    options_ligne = liste.choix;
    int d = manette_repete(m, &tenue, PAD_LEFT, PAD_RIGHT);
    if (d && options_regler(liste.choix, d))
        bruit_jouer(BRUIT_CURSEUR);
    if (m->appuis & PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        sauvegarde_ecrire();
        quitter(PG_ACCUEIL);
    } else if (m->appuis & PAD_CIRCLE && !options_valeur(liste.choix)) {
        bruit_jouer(BRUIT_OK);
        quitter(VERS_ECRAN);
    }
}

// The level of a song, or the big button
static void avancer_choix(const Manette *m)
{
    const Chanson *k = ligne_chanson(liste.choix);
    if (page == PG_LIBRE && !clip && k->numero <= DLC) {
        int n = niveau, total = niveau_ouvert(k, 2) ? 3 : 2;
        static int tenue;
        n += manette_repete(m, &tenue, PAD_LEFT, PAD_RIGHT);
        if (n < 0 || n >= total)        // the other end, for a new press only
            n = m->appuis & (PAD_LEFT | PAD_RIGHT) ? (n + total) % total : niveau;
        if (niveau != n) {
            niveau = n;
            bouton = 0;
            bruit_jouer(BRUIT_CURSEUR);
            return;
        }
    }
    const u16 b = premier_bouton(m->appuis);
    if (b == PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        liste_figer(&liste, 0);
        clip = 0;
        phase_(P_LISTE);
    } else if (b == PAD_CIRCLE) {
        bruit_jouer(BRUIT_OK);
        if (page == PG_LIBRE) {
            chanson = k->numero;
            if (clip)
                question_debut(&question, Q_OUI_NON, 2, (const char *const[]){k->titre, hab_texte(T_JOUER + 1)});
            else
                question_debut(&question, Q_OUI_NON, 3, (const char *const[]){k->titre, k->numero > DLC ? JOUER_EDIT : hab_texte(T_NIVEAUX + niveau), hab_texte(T_JOUER)});
            retour = ACC_CHANSON;
            quitter(VERS_QUESTION);
        } else if (tenue_de(liste.choix) == progres_costume()) {
            liste_figer(&liste, 0);
            phase_(P_LISTE);
        } else {
            musique(NULL, 0, 0, 0);
            tenue_etape = T_PART;
            bruit_jouer(BRUIT_TENUE_PART);
            phase_(P_TENUE);
        }
    }
}

// She leaves in a burst of light, and comes back in her new costume
static void avancer_tenue(void)
{
    if (tenue_etape == T_PART && bout >= S(0.5f)) {
        aff_attendre();
        pv_flotter(0);
        costume_demander(tenue_de(liste.choix));
        tenue_etape = T_CHARGE;
        bout = 0;
    } else if (tenue_etape == T_CHARGE && costume_arrive() && bout >= S(1)) {
        if (costume_present() == tenue_de(liste.choix)) {
            options.costume = tenue_de(liste.choix);
            sauvegarde_ecrire();
        } else
            costume_installer(progres_costume());
        pv_flotter(1);
        depart_miku = images;
        musique(MUSIQUE_ACCUEIL, 0, 0, 1);
        bruits_taire();
        bruit_jouer(BRUIT_TENUE_VIENT);
        tenue_etape = T_VIENT;
        bout = 0;
    } else if (tenue_etape == T_VIENT && bout >= S(0.7f)) {
        liste_figer(&liste, 0);
        phase_(P_LISTE);
    }
}

static void avancer_modes(const Manette *m)
{
    cadre_avancer(&cadre, m);
    mode = cadre.choix;
    if (m->appuis & PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        demander_edition(Q_OUI_NON, 2, (const char *const[]){hab_texte(T_QUITTER), hab_texte(T_QUITTER + 1)}, ACC_SORTIE);
    } else if (m->appuis & PAD_CIRCLE) {
        bruit_jouer(BRUIT_OK);
        lister();
        if (n_choix)
            quitter_edition(PG_CHOIX, ACC_RIEN);
        else {
            snprintf(ecris, sizeof ecris, "Write one with %s first.", nom_mode(0));
            demander_edition(Q_MESSAGE, 2, AUCUN, ACC_RIEN);
        }
    }
}

static void taire(void)     // at once
{
    if (ecoute && !jeu_essai.muet)
        musique_changer(NULL, 0, 0, 0, 0);
    ecoute = 0;
}

static void avancer_chansons(const Manette *m)
{
    cadre_avancer(&cadre, m);
    const Chanson *k = ligne_chanson(choix_ordre[cadre.choix]);
    const u16 b = premier_bouton(m->appuis);
    if (b == PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        taire();
        quitter_edition(PG_MODES, ACC_RIEN);
    } else if (b && b != PAD_TRIANGLE && !ouverte(choix_ordre[cadre.choix]))
        bruit_jouer(BRUIT_REFUS);
    else if (b == PAD_SQUARE) {
        bruit_jouer(BRUIT_OK);
        ecouter(k);
        ecoute = 1;
    } else if (b == PAD_TRIANGLE && mode == MODE_CONTINUER) {
        bruit_jouer(BRUIT_OK);
        effacer = 1;
        demander_edition(Q_OUI_NON, 1, EFFACER_NIVEAU, ACC_RIEN);
    } else if (b == PAD_CIRCLE) {
        bruit_jouer(BRUIT_OK);
        taire();
        chanson = k->numero;
        if (mode == MODE_CREER && sauvegarde_niveau_existe(chanson))
            demander_edition(Q_OUI_NON, 2, REMPLACER, ACC_NIVEAU);
        else
            quitter_edition(VERS_RETOUR, ACC_NIVEAU);
    }
}

static int avancer_edition(const Manette *m)
{
    if (edition_a > 0 && edition_a < 1 && m->appuis & FEN_PASSER)
        edition_a = !edition_sort;
    else if (!edition_sort && edition_a >= 1)
        page == PG_MODES ? avancer_modes(m) : avancer_chansons(m);
    else if (!edition_sort)
        edition_a = fminf(1, edition_a + DT / 0.2f);
    else if (edition_a > 0) {
        edition_a = fmaxf(0, edition_a - DT / 0.2f);
        bout = 0;
    } else if (bout >= RESTE + (apres < N_PAGES) * RIEN) {
        if (apres < N_PAGES)
            ouvrir(apres);
        else if (apres == VERS_QUESTION)
            phase_(P_QUESTION);
        else
            return retour;
    }
    return ACC_RIEN;
}

static int repondre(void)  // the question is closed
{
    if (page == PG_MODES || page == PG_CHOIX) {
        if (question.oui && effacer && page == PG_CHOIX)
            sauvegarde_niveau_effacer(ligne_chanson(choix_ordre[cadre.choix])->numero);
        int p = question.oui && effacer ? PG_MODES : page, r = question.oui && question.genre == Q_OUI_NON ? retour : ACC_RIEN;
        effacer = 0;
        if (r == ACC_RIEN) {
            int choix = cadre.choix;
            ouvrir(p);
            if (p == PG_CHOIX)
                cadre_debut(&cadre, cadre.x, cadre.y, cadre.l, cadre.visibles, cadre.n, choix, nom_choix);
        }
        return r;
    }
    if (message || !question.oui || question.genre == Q_MESSAGE) {
        message = effacer = 0;
        ouvrir(page);
        return ACC_RIEN;
    }
    if (retour == ACC_RIEN) {  // Save, or Delete Data
        if (effacer) {
            progres_debut();
            records_vider();
            options.costume = progres_costume();
        }
        effacer = 0;
        sauvegarde_chanson = chanson;
        sauvegarde_ecrire();
        phase_(P_CARTE);
        return ACC_RIEN;
    }
    ecoute = 0;
    if (retour == ACC_TITRE)        // its music plays until the screen is white
        return retour;
    bruit_jouer(BRUIT_ENVOL);
    phase_(P_ENVOL);
    return ACC_RIEN;
}

int accueil_avancer(const Manette *m)
{
    int r = ACC_RIEN, prete = liste_prete(&liste), en_liste = page < PG_MODES;
    images++;
    bout++;
    bouton++;
    if (en_liste)
        liste_image(&liste, m);
    if (infos_a != infos)
        infos_a = infos ? fminf(1, infos_a + DT / 0.2f) : fmaxf(0, infos_a - DT / 0.2f);
    switch (phase) {
    case P_LISTE:
        if (page >= PG_MODES)
            return avancer_edition(m);
        else if (!prete)
            break;
        else if (page == PG_ACCUEIL)
            avancer_accueil(m);
        else if (page == PG_LIBRE)
            avancer_libre(m);
        else if (page == PG_MODULE)
            avancer_module(m);
        else
            avancer_options(m);
        break;
    case P_CHOIX:
        avancer_choix(m);
        break;
    case P_SORT:
        if (!liste_partie(&liste))
            break;
        if (apres < N_PAGES) {
            if (apres == PG_LIBRE || page == PG_LIBRE)
                accueil_musique(apres);
            ouvrir(apres);
        } else if (apres == VERS_QUESTION) {
            phase_(P_QUESTION);
            if (noire && !jeu_essai.muet)
                musique_changer(NULL, 0, 0, 0, 0);
        } else {
            options_ouvrir(liste.choix);
            phase_(P_ECRAN);
        }
        break;
    case P_QUESTION:
        question_avancer(&question, m);
        if (!question_finie(&question))
            bout = 0;
        else if (page < PG_MODES || !question.oui || bout >= 6)
            r = repondre();
        break;
    case P_CARTE:
        if (sauvegarde_occupee() || bout < S(0.5f))
            break;
        message = 1;
        int e = sauvegarde_carte();
        poser_question(Q_MESSAGE, 1 + (e == CARTE_SANS_DLC), e == CARTE_PRETE ? FAIT : e == CARTE_ABSENTE ? SANS_CARTE : e == CARTE_SANS_DLC ? SANS_DLC : RATE, ACC_RIEN);
        break;
    case P_ENVOL:
        if (bout >= S(1.5f)) {
            if (!jeu_essai.muet)
                musique_changer(NULL, 0, 0, retour == ACC_CHAMBRE, 0);   // cut, except towards the room
            r = retour;
        }
        break;
    case P_TENUE:
        avancer_tenue();
        break;
    case P_ECRAN:
        if (options_avancer(m))
            ouvrir(PG_OPTIONS);
        if (options_silence())
            musique(MUSIQUE_ACCUEIL, 0, 0, 1);
        break;
    }
    return r;
}

// ---- drawing ----
static void vue(Mat4 m, Mat4 vp)
{
    const AccueilFichier *k = hab_donnees;
    camera_regard(m, k->oeil, k->cible, 0);
    camera_matrice(vp, m, k->fov * 0.017453293f, k->pres, k->loin);
}

static void dessiner_fond(Chaine *c, const Mat4 vp, const Mat4 m, float t)
{
    scene_ecran(c);
    scene_oeil(m);
    aff_test(c, TEST_SANS_ALPHA);
    scene_dessiner(&fond, c, vp, &(Dessin){0, fmodf(t, fond.f->duree), NULL, NULL, 1});
    scene_transparents(c);
}

void accueil_fond(Chaine *c)
{
    Mat4 m, vp;
    vue(m, vp);
    dessiner_fond(c, vp, m, hab_temps());
}

static void effet(Chaine *c, const Mat4 vp, Scene *s, int groupe, float t)
{
    aff_test(c, TEST_SANS_ALPHA);
    scene_dessiner(s, c, vp, &(Dessin){groupe, t, NULL, NULL, 1});
    scene_transparents(c);
}

static void vignette(const Planche *p, int n, Lieu l, u32 c) { hab_vignette(p, n, l, c, liste.depuis + DT); }

// A level of the PSP's editor has no picture: its title, on the background of its start sheet
static void vignette_dlc(const Chanson *k, Lieu l, u32 c)
{
    char lignes[3][FEN_COUPE];
    const float s = liste.depuis + DT, e = 0.7f + 0.3f * (s < 0.2f ? s / 0.2f : 1), x = l.x + 64, y = l.y + 32;   // as in hab_vignette
    const int n = fen_couper(&fen_grande, k->titre, 120, lignes, 3), haut = n == 3 ? 30 : 9 * n - 1;     // three lines stay above the marks of the rank
    vignette(&fond_dlc, 0, l, c);
    for (int i = 0; i < n; i++)
        plan_texte(&fen_grande, x - plan_largeur(&fen_grande, lignes[i]) / 2 * e, y + (18 * i - haut) * e, e, c, AU_MILIEU, lignes[i]);
}

// It has neither stars nor three levels: its name of edition is there instead
static void panneau_dlc(const Chanson *k, int choisit, float a)
{
    char lignes[4][FEN_COUPE];
    sprintf(lignes[0], hab_texte(T_BPM), k->tempo);
    int n = 1 + fen_couper(&fen_police, menu_edition(k->numero), 156, &lignes[1], 2);
    if (choisit && !clip)
        sprintf(lignes[n++], hab_texte(T_SCORE), (int)records_de(k->numero)->score);
    const float pas = 72.0f / (n + 1);
    for (int i = 0; i < n; i++)
        fen_texte(hab_milieu(lignes[i]), (int)(pas * i) + (int)(136 + pas), opacite(a), 0, lignes[i]);
    if (choisit)
        hab_bouton(clip ? hab_texte(T_ENJOY) : JOUER_EDIT, bouton * DT, a);
}

static void panneau_libre(float a)
{
    const TablesMenu *l = &tables->menu;
    const Chanson *k = ligne_chanson(liste.choix);
    u32 c = opacite(a);
    int choisit = phase == P_CHOIX || (phase == P_SORT && liste.figee);
    plan_poser(&hab_libre, LIBRE_PANNEAU, l->panneau[LIBRE_PANNEAU], c, COIN);
    plan_poser(&hab_libre, LIBRE_VIGNETTE, l->panneau[LIBRE_VIGNETTE], c, COIN);
    if (!ouverte(liste.choix)) {
        vignette(&hab_absente, 0, l->vignette, c);
        return;
    }
    if (k->numero > DLC)
        vignette_dlc(k, l->vignette, c);
    else if (k->numero > PERSO)
        vignette(&a_moi, k->numero - PERSO - 1, l->vignette, c);
    else
        vignette(&vignettes[k->numero > 32], (k->numero - 1) % 32, l->vignette, c);
    int rang = records_rang(k->numero, choisit && !clip ? niveau : -1);
    if (rang >= 2)
        plan_poser(&hab_libre, LIBRE_ETOILE, l->panneau[LIBRE_ETOILE], c, COIN);
    if (rang >= 3)
        plan_poser(&hab_libre, LIBRE_GREAT, l->panneau[LIBRE_GREAT], c, COIN);
    if (rang == 4)
        plan_poser(&hab_libre, LIBRE_PERFECT, l->panneau[LIBRE_PERFECT], c, COIN);
    if (k->numero > DLC) {
        panneau_dlc(k, choisit, a);
        return;
    }
    char s[40];
    int total = niveau_ouvert(k, 2) ? 3 : 2, n = choisit && !clip ? 3 : 1 + total;
    float pas = 72.0f / (n + 1);
    sprintf(s, hab_texte(T_BPM), k->tempo);
    fen_texte(hab_milieu(s), (int)(136 + pas), c, 0, s);
    if (choisit && !clip) {
        sprintf(s, hab_texte(T_SCORE), (int)records_de(k->numero)[niveau].score);
        fen_texte(hab_milieu(s), (int)pas + (int)(136 + pas), c, 0, s);
    }
    for (int i = 0; i < total; i++) {
        int e = 0;
        if (choisit && !clip && i != niveau)
            continue;
        for (; e < 7 && (e < 5 || e < k->etoiles[i]); e++)
            s[e] = e < k->etoiles[i] ? 129 : 128;  // full or empty star
        s[e] = 0;
        float y = (int)(pas * (choisit && !clip ? 2 : i + 1)) + (int)(136 + pas);
        if (choisit && !clip) {
            fen_texte(hab_milieu(s), y, c, 0, s);
            continue;
        }
        const char *nom = hab_texte(T_NIVEAUX + i);
        fen_texte(l->milieu - plan_largeur(&fen_police, nom), y, c, 0, nom);
        fen_texte(l->milieu + 6, y, c, 0, s);
    }
    if (!choisit)
        return;
    if (clip) {
        hab_bouton(hab_texte(T_ENJOY), bouton * DT, a);
        return;
    }
    static const s16 X[2][3] = {{-28, 30}, {-56, 0, 56}};
    for (int i = 0; i < total; i++) {
        float x = l->boutons_x[1] + X[total - 2][i];
        plan_image(&hab_libre, i == niveau ? LIBRE_CHOISI : LIBRE_AUTRE, x, l->boutons_y, 1, c, COIN);
        if (i == niveau)
            plan_image(&hab_libre, LIBRE_CHOISI_LUEUR, x, l->boutons_y, 1, opacite(a * (1 - fmodf(bouton * DT, 0.6f) / 0.6f)), COIN);
        fen_texte_centre(x + 31, l->noms_y, c, c & 0xff000000, hab_texte(T_NIVEAUX + i));
    }
}

static void panneau_module(float a)
{
    const Lieu *l = hab_donnees->lieux;
    int n = tenue_de(liste.choix), ouvert = progres_ouvert(G_COSTUME, n);
    a *= infos_a;
    u32 c = opacite(a);
    if (a <= 0)
        return;
    plan_poser(&hab_libre, LIBRE_PANNEAU, tables->menu.panneau[LIBRE_PANNEAU], c, COIN);
    plan_poser(&hab_libre, LIBRE_TENUE, l[L_TENUE], c, COIN);
    vignette(ouvert ? &portraits : &hab_absente, ouvert ? n : 1, l[L_PORTRAIT], c);
    if (phase == P_CHOIX)
        hab_bouton(hab_texte(T_DECIDE), bouton * DT, a);
    const Condition *k = tables->gains.costumes[n];
    int blocs = !*DANS(hab_donnees, hab_donnees->conditions[n][0][1], char) && !*DANS(hab_donnees, hab_donnees->conditions[n][1][1], char) ? 0 :
                k->chanson < 0 || k->costume >= 0 ? 1 : 2;
    for (int b = 0; b < blocs; b++) {
        const char *u = DANS(hab_donnees, hab_donnees->conditions[n][b][0], char), *v = DANS(hab_donnees, hab_donnees->conditions[n][b][1], char);
        const char *lignes[3];
        char s[64];
        int t = 0;
        if (!progres_montree(n, b))
            lignes[t++] = hab_texte(T_CONDITION + b);
        else {
            snprintf(s, sizeof s, "%s%s", u, v);
            lignes[t++] = k[b].chanson >= 0 ? menu_chanson(k[b].chanson + 1)->titre : u;
            if (k[b].costume >= 0)
                lignes[t++] = k[b].chanson == CES_DEUX ? hab_texte(T_CONDITION + 2) : costume_nom(k[b].costume);
            lignes[t++] = k[b].chanson >= 0 ? s : v;
        }
        float y = 150 + (int)(14.4f * (blocs == 1 ? 2 : 1 + 2 * b));
        for (int i = 0; i < t; i++)
            fen_texte(hab_milieu(lignes[i]), y - 6 * t + 12 * i, c, 0, lignes[i]);
    }
}

static void panneau_aide(float a, const char *(*ligne)(int))
{
    const Lieu *l = hab_donnees->lieux;
    int n = 0;
    while (n < 4 && ligne(n) && *ligne(n))
        n++;
    plan_poser(&hab_libre, LIBRE_AIDE, l[L_AIDE], opacite(a), COIN);
    for (int i = 0; i < n; i++)
        plan_texte(&fen_police, l[L_AIDE_TEXTE].x, l[L_AIDE_TEXTE].y - 6 * n + 12 * i, 1, opacite(a), AU_MILIEU, ligne(i));
}
static const char *aide_accueil(int i) { return hab_texte(T_AIDE + 4 * liste.choix + i); }
static const char *aide_options(int i) { return options_aide(liste.choix, i); }

static void dessiner_edition(void)
{
    static const char *const NOTRE[N_MODES][6] = {
        {"Left and Right move in the song.", "Each button places its own note.", "L2 and R2 place the slides."},
        {"Pick up where you stopped.", "", "Triangle, in the list of songs,", "deletes a level."}, {"Scores are kept", "for your own levels too."}, {"The clip alone, without the notes."}};
    const float debut = 90;
    plan_fond(&fond_edition, 0, BLANC);
    hab_bandeau(&bandeaux[1]);
    if (phase == P_QUESTION || (edition_sort && edition_a <= 0 && bout >= RESTE)) {
        hab_defilant(NULL);
        return;
    }
    hab_defilant(hab_texte(page == PG_MODES ? T_MODES_AIDE + 1 + mode : T_CHOISIR + 1));
    hab_lame_entre(hab_texte(page == PG_MODES ? T_MODES_AIDE : T_CHOISIR), edition_sort ? GLISSE : (bout + 2) * DT);
    cadre_opacite(edition_a);
    if (page == PG_CHOIX)
        cadre_onglet(8, 54, 464, hab_texte(T_MUSIQUE + 1), 0, 0);
    else if (edition_sort || bout > 2) {
        plan_rectangle(226, 86, 249, 102, 0x40000000, AU_MILIEU);
        for (int i = 0; i < 6 && NOTRE[mode][i]; i++)
            fen_texte(240, debut + 16 * i, BLANC, 0, NOTRE[mode][i]);
    }
    if (edition_a > 0)
        cadre_dessiner(&cadre);
}

static void aides(void)
{
    static const u8 ACCUEIL[] = {AIDE_BOUGER, AIDE_OK}, SAUVE[] = {AIDE_BOUGER, AIDE_EFFACER, AIDE_OK}, LIBRE[] = {AIDE_BOUGER, AIDE_ECOUTER, AIDE_CLIP, AIDE_OK, AIDE_RETOUR},
                    MODULE[] = {AIDE_BOUGER, AIDE_INFOS, AIDE_OK, AIDE_RETOUR}, OPTIONS[] = {AIDE_MONTER, AIDE_REGLER, AIDE_RETOUR},
                    MODES[] = {AIDE_BOUGER, AIDE_OK, AIDE_RETOUR}, CHOIX[] = {AIDE_BOUGER, AIDE_ECOUTER, AIDE_OK, AIDE_RETOUR},
                    CONTINUER[] = {AIDE_BOUGER, AIDE_ECOUTER, AIDE_EFFACER, AIDE_OK, AIDE_RETOUR};
    if (page == PG_ACCUEIL)
        hab_aides(liste.choix == H_SAUVER ? 3 : 2, liste.choix == H_SAUVER ? SAUVE : ACCUEIL);
    else if (page == PG_LIBRE)
        hab_aides(5, LIBRE);
    else if (page == PG_MODULE)
        hab_aides(4, MODULE);
    else if (page == PG_OPTIONS && !options_valeur(liste.choix))
        hab_aides(3, MODES);
    else if (page == PG_OPTIONS)
        hab_aides(3, OPTIONS);
    else if (page == PG_MODES)
        hab_aides(3, MODES);
    else
        hab_aides(mode == MODE_CONTINUER ? 5 : 4, mode == MODE_CONTINUER ? CONTINUER : CHOIX);
}

void accueil_dessiner(Chaine *c)
{
    float t = bout * DT, a = liste_panneau(&liste);
    if (noire && (phase == P_QUESTION || phase == P_CARTE)) {
        hab_aides_absentes();
        plan_debut(c);
        plan_voile(0x80000000);
        if (phase == P_QUESTION)
            question_dessiner(&question);
        plan_fin();
        return;
    }
    if (page < PG_MODES) {
        Mat4 m, vp;
        vue(m, vp);
        dessiner_fond(c, vp, m, images / 60.0f);
        if (!(phase == P_ENVOL && t >= 0.6f))
            pv_flotter_dessiner(c, vp, (images - depart_miku) * (SECONDE / 60));
        if (phase == P_ENVOL)
            effet(c, vp, &saut, -1, t);
        else if (phase == P_TENUE)
            effet(c, vp, &tenues, tenue_etape, tenue_etape == T_CHARGE ? fmodf(t, 1.2667f) : t);
    }
    plan_debut(c);
    if (page >= PG_MODES)
        dessiner_edition();
    if (page >= PG_MODES && (phase == P_QUESTION || (edition_sort && edition_a <= 0 && bout >= RESTE && apres >= N_PAGES)))
        hab_aides_absentes();
    else
        aides();
    if (page < PG_MODES) {
        hab_bandeau(&bandeaux[0]);
        if ((page == PG_LIBRE || page == PG_MODULE) && phase != P_QUESTION)
            hab_part(page == PG_LIBRE ? hab_ouverts(G_CHANSON, 0, N_CHANSONS) : hab_ouverts(G_COSTUME, 0, N_COSTUMES), 1);
        if (a > 0 && page == PG_LIBRE)
            panneau_libre(a);
        else if (a > 0 && page == PG_MODULE)
            panneau_module(a);
        else if (a > 0)
            panneau_aide(a, page == PG_OPTIONS ? aide_options : aide_accueil);
        liste_dessiner(&liste);
    }
    if (phase == P_QUESTION)
        question_dessiner(&question);
    if (phase == P_ECRAN)
        options_dessiner();
    plan_fin();
}
