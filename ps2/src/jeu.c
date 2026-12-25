// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "jeu.h"
#include "affichage.h"
#include "camera.h"
#include "chambre.h"
#include "costume.h"
#include "editeur.h"
#include "fenetre.h"
#include "fichiers.h"
#include "galerie.h"
#include "generique.h"
#include "interface.h"
#include "menu.h"
#include "niveau.h"
#include "notes.h"
#include "options.h"
#include "partie.h"
#include "progres.h"
#include "pv.h"
#include "records.h"
#include "resultats.h"
#include "sauvegarde.h"
#include "son.h"
#include "tables.h"
#include "video.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INACTIF 20       // seconds without a button on the title screen before the video or the demo
#define DUREE_DEMO 25
#define S(x) ((int)((x) * 60 + 0.5f))  // seconds -> frames
#define NOIR_ 0x000000u
#define BLANC_ 0xFFFFFFu

// pieces of pv_start_XX
enum { D_FOND, D_TITRE, D_INFOS, D_START, D_RETURN, D_CHIFFRES, D_ETOILE_VIDE = 15, D_ETOILE, D_ECLAT, D_ROND, D_CROIX, D_NIVEAUX = 22, D_BRUITS = 25 };

static const char *const CHOIX_PAUSE[3] = {"Continue", "Start over", "Quit"};
static const char *const CHOIX_ACCUEIL[] = {"Play", "Watch clips", "Level Editor", "Costumes", "Room", "Gallery", "Settings"};
static const char *const CHOIX_GAIN[1] = {"OK"};
static const char *const GAINS[N_GENRES] = {"New song unlocked", "HARD unlocked", "New clip unlocked", "New costume unlocked", "New room item", ""};
static const char *const CHOIX_FORMATER[2] = {"Format", "Not now"};

enum { F_AUCUNE, F_FORMATER, F_ACCUEIL, F_OPTIONS };  // window open on the title screen
enum { A_JEU, A_SPECTACLE, A_EDITEUR, A_COSTUME, A_CHAMBRE, A_GALERIE, A_OPTIONS, N_ACCUEIL };  // lines of the home menu

EssaiJeu jeu_essai;
static int etat, images, compteur;         // images: since entering the state
static int suivant = -1, reste;            // state to take at the end of the fade
static struct { u32 couleur; float de, vers; int debut, duree; } voile;
static int numero = 1, niveau = 1, chargee, rang;
static Planche lettres, attente, depart, invitation;
static Choix pause, accueil;
static int fenetre, demandee;              // demandee: formatting the card has already been offered
static int spectacle;                      // PV Viewing: the clip alone
static int atelier;                        // Level Editor: the song is played with niveau_joueur
static int essai;                          // the play is a test started from the editor
static int ecrire = 1;                     // open the editor; 0: play the written level
static int d_ou;                           // screen that opened the costume screen
static int ligne;                          // the last one chosen on the home menu
static int inactif;                        // frames without a button on the title screen
static int demo, demo_suivante, au_tour_demo, garde_numero, garde_niveau;  // demo: a demo is running
static int a_charger;                      // J_PARTIE: a song, J_CHAMBRE
static s32 virtuel, atteint;
static int panneau;                        // the results panel is there
static int gain, apres;                    // "obtained" window open (-1: none); screen that will follow
static int merite;                         // all the songs have just been cleared: time for the credits
static s32 vu;                             // music time at the last frame of the credits

int jeu_charger(void)
{
    return tables_charger() && fenetre_charger() && notes_charger() && interface_charger() && pv_init() && menu_charger() && resultats_charger() &&
           planche_charger(&lettres, "attente.pln") && planche_charger(&invitation, "invite.pln") && editeur_charger() && bruits_charger();
}

int jeu_etat(void) { return etat; }

static void voiler(u32 couleur, float de, float vers, float duree)
{
    voile.couleur = couleur;
    voile.de = de;
    voile.vers = vers;
    voile.debut = compteur;
    voile.duree = S(duree);
}

static float opacite_voile(void)
{
    int n = compteur - voile.debut;
    return n >= voile.duree ? voile.vers : voile.de + (voile.vers - voile.de) * n / voile.duree;
}

static void partir(int vers, u32 couleur, float duree)  // fade, then change of state
{
    suivant = vers;
    reste = S(duree);
    voiler(couleur, opacite_voile(), 1, duree);
}

void jeu_musique(const char *nom)
{
    if (jeu_essai.muet)
        return;
    if (!nom)
        musique_fermer();
    else if (musique_ouvrir(nom, 0)) {
        musique_boucle(1);
        musique_depart(0);
    }
}

// Position in the song. After a pause, the sound already queued plays first: time waits, it does not go back.
s32 jeu_temps(void)
{
    s32 t = jeu_essai.muet ? virtuel : musique_temps() - RETARD(options.retard_son) + partie.avance;
    if (t > atteint)
        atteint = t;
    return atteint;
}

void jeu_horloge(s32 t) { virtuel = atteint = t; }

static void lancer(void)
{
    partie.spectacle = spectacle;
    partie.edition = atelier;
    partie.muette = options.muet;
    partie.avance = jeu_essai.muet ? 0 : RETARD(options.retard_image);
    partie_debut();
    virtuel = -SECONDE / 2;
    atteint = -SECONDE;
    float saut = jeu_essai.saut;
    if (essai && editeur_depart() > 0) {  // the first notes have time to arrive
        saut = editeur_depart() - grille_vol((int)grille_temps((s32)(editeur_depart() * SECONDE))) - 0.5f;
        saut = saut > 0.1f ? saut : 0;
        partie_aller((s32)(saut * SECONDE), (s32)(editeur_depart() * SECONDE) - SECONDE / 100);
        jeu_horloge((s32)((saut - 0.5f) * SECONDE));
    } else if (saut > 0)
        virtuel = saut * SECONDE;
    if (!jeu_essai.muet) {
        partie_ouvrir_musique(saut);
        musique_depart(0.5f);
    }
}

// ---- loading ----
static void image_attente(void)
{
    const TablesMenu *k = &tables->menu;
    Chaine *c = aff_debut(0, 0, 0);
    plan_debut(c);
    if (attente.f)
        plan_couvrir(&attente, 0, 0.5f);
    for (int i = 0; i < 10; i++) {
        float s = compteur / 60.0f - i * 0.08f;
        plan_image(&lettres, k->lettres[i], k->lettres_x[i], k->lettres_y, 1, opacite(s < 0 ? 0 : 0.35f + 0.65f * fen_pulsation(s, BATTEMENT)), EN_BAS);
    }
    plan_voile(voile.couleur | (u32)(opacite_voile() * 128) << 24);
    plan_fin();
    aff_fin();
}

static void pendant_lecture(void)
{
    compteur++;
    images++;
    image_attente();
}

static int charger_niveau(void)  // 0: there is one, but it cannot be read from the card; opening an empty one would erase it
{
    if (!grille_charger())
        return 0;
    int lu = sauvegarde_niveau_lire(numero);
    if (lu <= 0)
        niveau_vider(numero);
    niveau_effacer(grille.fin, 0x10000);
    return lu >= 0;
}

static void charger(void)
{
    fichiers_pendant = pendant_lecture;
    chargee = a_charger == J_CHAMBRE ? chambre_charger() : partie_charger(numero, atelier ? 1 : niveau, menu_costume(numero));
    if (chargee && atelier && a_charger == J_PARTIE && !charger_niveau()) {
        partie_liberer();
        chargee = 0;
    }
    fichiers_pendant = NULL;
    if (a_charger == J_CHAMBRE) {
        if (!chargee)
            chambre_liberer();
    } else if (chargee)
        planche_charger(&depart, "depart.pln");
    else
        printf("ERROR: song %d\n", numero);
}

static void decharger(void)
{
    if (!chargee)
        return;
    aff_attendre();
    if (a_charger == J_CHAMBRE)
        chambre_liberer();
    else {
        planche_liberer(&depart);
        partie_liberer();
    }
    chargee = 0;
}

static void ouvrir_accueil(int choix)
{
    fenetre = F_ACCUEIL;
    choix_debut(&accueil, CHOIX_ACCUEIL, N_ACCUEIL, 130);
    accueil.choix = choix;
    accueil.x = 125;
    accueil.y = 108;  // to the left of the logo
}

// The title screen is left alone: the intro video, then the next time a demo, and so on
static void attirer(void)
{
    au_tour_demo |= !video_presente("intro.m2v");
    musique_fondu(0.5f);
    if (au_tour_demo) {
        demo = 1;
        garde_numero = numero;
        garde_niveau = niveau;
        demo_suivante = (demo_suivante + 1 + rand() % 5) % 6;
        numero = tables->gains.demos[demo_suivante] + 1;
        niveau = 1;
        spectacle = atelier = 0;
        a_charger = J_PARTIE;
        partie.demonstration = 1;
    }
    d_ou = J_TITRE;
    partir(au_tour_demo ? J_CHARGE : J_VIDEO, NOIR_, 0.5f);
    au_tour_demo ^= 1;
}

static void lancer_video(void)
{
    musique_fermer();
    aff_textures_vider();
    virtuel = 0;
    if (!video_ouvrir("intro.m2v"))
        suivant = d_ou;
    else if (!jeu_essai.muet && musique_ouvrir("intro.mus", 0))
        musique_depart(0.1f);
    voiler(NOIR_, 0, 0, 0);
}

static void lancer_generique(void)
{
    float debut = jeu_essai.generique ? jeu_essai.generique - 1 : 0;
    jeu_essai.generique = 0;
    if (!generique_charger()) {
        suivant = d_ou;
        return;
    }
    generique_debut(debut);
    if (!jeu_essai.muet && musique_ouvrir("bgm54.mus", debut))
        musique_depart(0.1f);
    vu = -1;
    voiler(BLANC_, 1, 0, 0.5f);
}

// The time elapsed since the last frame, following the music as long as it plays
static float temps_generique(void)
{
    s32 t = jeu_essai.muet ? -1 : musique_temps(), avant = vu;
    vu = t;
    return avant >= 0 && t > avant && t - avant < SECONDE / 5 ? (t - avant) / (float)SECONDE : 1 / 60.0f;
}

static s32 temps_video(void) { return jeu_essai.muet ? virtuel : musique_temps() - RETARD(options.retard_son) + RETARD(options.retard_image); }

static void entrer(int e)
{
    int avant = etat;
    printf("PORTAGE: screen %d -> %d\n", etat, e);
    etat = e;
    images = 0;
    suivant = -1;
    if (avant == J_EDITEUR)
        partie.edition = partie.demonstration = 0;
    if (avant == J_COSTUME)
        costume_fin();
    if (avant == J_GALERIE)
        galerie_liberer();
    if (avant == J_VIDEO) {
        printf("PORTAGE: video, longest frame %u us, skipped %u, waits %u, underruns %u\n", (unsigned)(video_mesures.decodage / 295),
               (unsigned)video_mesures.sautees, (unsigned)video_mesures.attentes, (unsigned)son_mesures.ruptures);
        video_fermer();
        musique_fermer();
    }
    if (avant == J_GENERIQUE) {
        printf("PORTAGE: credits at %d ms, music at %d ms of %d ms, underruns %u\n", (int)(generique_instant() * 1000), (int)(musique_temps() / 100),
               (int)(musique_duree() / 100), (unsigned)son_mesures.ruptures);
        generique_liberer();
        musique_fermer();
    }
    switch (e) {
    case J_TITRE:
        titre_debut();
        fenetre = F_AUCUNE;
        inactif = 0;
        if (avant == J_CHAMBRE || demo)
            decharger();
        if (demo) {
            demo = partie.demonstration = 0;
            numero = garde_numero;
            niveau = garde_niveau;
        } else if (avant != J_TITRE && avant != J_VIDEO)
            ouvrir_accueil(ligne);
        if (avant != J_COSTUME && avant != J_GALERIE)
            jeu_musique("bgm00.mus");
        voiler(BLANC_, 1, 0, 0.5f);
        break;
    case J_MENU:
        sauvegarde_regarder();
        decharger();
        a_charger = J_PARTIE;
        menu_debut(numero, niveau, spectacle ? MENU_SPECTACLE : atelier ? MENU_EDITEUR : MENU_JEU);
        essai = 0;
        if (avant != J_COSTUME)
            jeu_musique("bgm37.mus");
        voiler(BLANC_, 1, 0, 0.25f);
        break;
    case J_COSTUME:
        d_ou = avant;
        costume_debut();
        voiler(BLANC_, 1, 0, 0.25f);
        break;
    case J_CHARGE: {
        char nom[20];
        if (!demo) {
            sauvegarde_chanson = numero;
            sauvegarde_niveau = niveau;
        }
        musique_fermer();
        aff_attendre();
        planche_liberer(&attente);
        int k = (jeu_essai.muet ? numero : rand()) % N_ATTENTES;
        sprintf(nom, "att%02d.pln", k);
        if (!demo)
            progres_ouvrir(G_IMAGE, 2 + k);  // seen: it enters the gallery
        planche_charger(&attente, nom);
        voiler(NOIR_, 1, 0, 0.25f);
        break;
    }
    case J_DEPART:
        aff_attendre();
        planche_liberer(&attente);
        voiler(NOIR_, 1, 0, 0.25f);
        break;
    case J_PARTIE:
        aff_attendre();
        planche_liberer(&attente);
        lancer();
        voiler(demo ? NOIR_ : BLANC_, 1, 0, demo ? 0.5f : tables->rythme.entree);
        break;
    case J_EDITEUR:
        if (avant == J_CHARGE) {
            aff_attendre();
            planche_liberer(&attente);
            essai = 1;
            for (int i = 0; jeu_essai.editeur == 2 && i < NIVEAU_NOTES; i++) {  // the worst case: everything, held, on every eighth note
                int k = niveau_poser(i / 6 * 6 + grille.divisions * 2, i % 6);
                if (k >= 0)
                    niveau_joueur.notes[k].tenue = 5;
            }
            editeur_debut(!niveau_joueur.n);
        } else {
            musique_fermer();
            editeur_retour();
        }
        voiler(BLANC_, 1, 0, 0.25f);
        break;
    case J_CHAMBRE:
        aff_attendre();
        planche_liberer(&attente);
        chambre_debut();
        voiler(BLANC_, 1, 0, 0.5f);
        break;
    case J_GALERIE:
        if (!galerie_charger())
            suivant = J_TITRE;
        if (avant == J_VIDEO || avant == J_GENERIQUE)
            jeu_musique("bgm00.mus");
        voiler(BLANC_, 1, 0, 0.25f);
        break;
    case J_VIDEO:
        lancer_video();
        break;
    case J_GENERIQUE:
        musique_fermer();
        decharger();
        lancer_generique();
        break;
    case J_PAUSE:
        choix_debut(&pause, CHOIX_PAUSE, 3, tables->partie.pause);
        break;
    case J_FIN:
        musique_fondu(tables->rythme.noir);
        voiler(NOIR_, opacite_voile(), 1, tables->rythme.noir);
        break;
    case J_RESULTATS:
        rang = jeu_essai.rang ? jeu_essai.rang - 1 : partie_rang();
        gain = -1;
        n_gains = 0;
        if (!partie.demonstration || jeu_essai.rang) {
            records_noter(atelier ? &niveau_joueur.record : &records_de(numero)[niveau], partie.score, partie.combo_max, rang);
            merite = !progres_acquis(G_IMAGE, 1);
            if (numero <= N_CHANSONS && !atelier)
                progres_noter(numero - 1, niveau, menu_costume(numero), rang);
            merite = merite && progres_acquis(G_IMAGE, 1);
            if (atelier)
                sauvegarde_niveau_ecrire();
            else
                sauvegarde_ecrire();
        }
        musique_fermer();
        pv_fin(rang);
        panneau = 0;
        break;
    }
}

void jeu_debut(int chanson, int n)
{
    srand(cycles());
    niveau = n;
    progres_debut();
    if (!jeu_essai.manette || jeu_essai.carte) {
        sauvegarde_init();
        if (menu_chanson(sauvegarde_chanson)->numero == sauvegarde_chanson && sauvegarde_niveau >= 0 && sauvegarde_niveau < 3 && !chanson) {
            numero = sauvegarde_chanson;
            niveau = sauvegarde_niveau;
        }
    }
    if (jeu_essai.costume)
        options.costume = jeu_essai.costume - 1;
    if (jeu_essai.deblocage)
        options.deblocage = 1;
    options_appliquer();
    a_charger = jeu_essai.chambre ? J_CHAMBRE : J_PARTIE;
    atelier = jeu_essai.editeur;
    spectacle = jeu_essai.clip;
    if (chanson > 0)
        numero = chanson;
    d_ou = J_TITRE;
    if (jeu_essai.generique)
        entrer(J_GENERIQUE);
    else if (chanson > 0 || jeu_essai.chambre)
        entrer(J_CHARGE);
    else
        entrer(J_TITRE);
}

static const char *nom_gain(const Gain *g)
{
    static const struct { u32 n; char noms[N_LOTS][48]; } *lots;
    if (g->genre == G_COSTUME)
        return costume_nom(g->n);
    if (g->genre != G_OBJET)
        return menu_chanson(g->n + 1)->titre;
    if (!lots)
        lots = fichier_charger("lots.dat", NULL);
    return lots ? lots->noms[g->n] : "";
}

// The "obtained" windows, one after the other, then the next screen
static void montrer_gain(int n)
{
    gain = options.deblocage && n < n_gains ? n : -1;
    if (gain < 0 && merite) {
        merite = 0;
        d_ou = J_MENU;
        partir(J_GENERIQUE, BLANC_, 1);
        return;
    }
    if (gain < 0) {
        partir(apres, BLANC_, apres == J_PARTIE ? 0.2f : 1);
        return;
    }
    choix_debut(&pause, CHOIX_GAIN, 1, 260);
    choix_message(&pause, GAINS[gains[gain].genre], nom_gain(&gains[gain]));
    bruit_jouer(BRUIT_BON_RANG);
}

static void avancer_depart(const Manette *m)
{
    if (partie.demonstration && !jeu_essai.manette && images > S(1)) {
        partir(J_PARTIE, BLANC_, 0.25f);
        return;
    }
    if (m->appuis & (PAD_LEFT | PAD_RIGHT)) {
        partie.muette = options.muet ^= 1;
        bruit_jouer(BRUIT_CURSEUR);
    }
    if (m->appuis & (PAD_CIRCLE | PAD_START)) {
        bruit_jouer(BRUIT_OK);
        partir(J_PARTIE, BLANC_, 0.25f);
    } else if (m->appuis & PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        partir(J_MENU, BLANC_, 0.25f);
    }
}

static void avancer_titre(const Manette *m)
{
    int r = fenetre == F_FORMATER || fenetre == F_ACCUEIL ? choix_avancer(&accueil, m) : -1;
    int fermee = !accueil.ouverte && accueil.ouverture <= 0;
    if (fenetre == F_AUCUNE) {
        if (!titre_avancer(m)) {
            inactif = m->boutons ? 0 : inactif + 1;
            if (inactif >= S(INACTIF))
                attirer();
            return;
        }
        if (sauvegarde_carte() == CARTE_VIERGE && !demandee) {
            demandee = 1;
            fenetre = F_FORMATER;
            choix_debut(&accueil, CHOIX_FORMATER, 2, 240);
            choix_message(&accueil, "The memory card is not formatted.", "Format it to save your scores?");
            accueil.choix = 1;
        } else
            ouvrir_accueil(0);
    } else if (fenetre == F_FORMATER) {
        if (r == 0)
            sauvegarde_formater();
        if (r != -1)
            choix_fermer(&accueil);
        if (fermee)
            ouvrir_accueil(0);
    } else if (fenetre == F_ACCUEIL) {
        if (r >= 0)
            ligne = r;
        if (r == A_JEU || r == A_SPECTACLE || r == A_EDITEUR) {
            spectacle = r == A_SPECTACLE;
            atelier = r == A_EDITEUR;
            partir(J_MENU, BLANC_, 0.25f);
        } else if (r == A_COSTUME) {
            partir(J_COSTUME, BLANC_, 0.25f);
        } else if (r == A_CHAMBRE) {
            a_charger = J_CHAMBRE;
            musique_fondu(0.25f);
            partir(J_CHARGE, NOIR_, 0.25f);
        } else if (r == A_GALERIE) {
            partir(J_GALERIE, BLANC_, 0.25f);
        } else if (r != -1)
            choix_fermer(&accueil);
        if (fermee) {
            fenetre = accueil.choix == A_OPTIONS ? F_OPTIONS : F_AUCUNE;
            if (fenetre == F_OPTIONS)
                options_debut();
        }
    } else {
        if (options_avancer(m)) {
            sauvegarde_ecrire();
            ouvrir_accueil(A_OPTIONS);
        }
        if (options_silence())
            jeu_musique("bgm00.mus");
    }
}

void jeu_avancer(const Manette *m)
{
    static u16 poussee_avant;
    const u16 poussee = (m->gx < -0.55f || m->dx < -0.55f ? PAD_L1 : 0) | (m->gx > 0.55f || m->dx > 0.55f ? PAD_R1 : 0);  // a stick counts as a trigger
    int r;
    compteur++;
    images++;
    sauvegarde_image();
    if (etat == J_PARTIE || etat == J_FIN || etat == J_VIDEO || etat == J_EDITEUR)
        virtuel += SECONDE / 60;
    if (suivant >= 0) {
        if (etat == J_PARTIE)
            partie_avancer(jeu_temps(), 0, 0);
        if (etat == J_CHAMBRE)
            chambre_avancer(&(Manette){1});
        if (etat == J_VIDEO)
            video_avancer(temps_video());
        if (etat == J_GENERIQUE)
            generique_avancer(&(Manette){1}, temps_generique());
        if (--reste <= 0)
            entrer(suivant);
        return;
    }
    switch (etat) {
    case J_TITRE:
        avancer_titre(m);
        break;
    case J_MENU:
        r = menu_avancer(m);
        numero = menu_numero();
        niveau = menu_niveau();
        ecrire = menu_ecrire();
        if (r == MENU_SUITE) {
            musique_fondu(0.25f);
            partir(J_CHARGE, NOIR_, 0.25f);
        } else if (r != MENU_RIEN)
            partir(r == MENU_COSTUME ? J_COSTUME : J_TITRE, BLANC_, 0.25f);
        break;
    case J_COSTUME:
        r = options.costume;
        if (costume_avancer(m)) {
            if (r != options.costume)
                sauvegarde_ecrire();
            partir(d_ou, BLANC_, 0.25f);
        }
        break;
    case J_CHARGE:
        if (images == S(0.25f))
            charger();
        if (images >= S(1.2f))
            partir(a_charger == J_CHAMBRE ? chargee ? J_CHAMBRE : J_TITRE : !chargee ? demo ? J_TITRE : J_MENU : spectacle || demo ? J_PARTIE :
                   atelier && (ecrire || !niveau_joueur.n) ? J_EDITEUR : J_DEPART,
                   spectacle || a_charger == J_CHAMBRE ? BLANC_ : NOIR_, 0.25f);
        break;
    case J_CHAMBRE:
        if (chambre_avancer(m))
            partir(J_TITRE, BLANC_, 0.25f);
        break;
    case J_GALERIE:
        r = galerie_avancer(m);
        if (r == 1)
            partir(J_TITRE, BLANC_, 0.25f);
        else if (r == 2) {
            d_ou = J_GALERIE;
            musique_fondu(0.5f);
            partir(J_VIDEO, NOIR_, 0.5f);
        } else if (r == 3) {
            d_ou = J_GALERIE;
            musique_fondu(0.5f);
            partir(J_GENERIQUE, BLANC_, 0.5f);
        }
        break;
    case J_GENERIQUE:
        if (generique_avancer(m, temps_generique()))
            partir(d_ou, BLANC_, 0.1f);
        else if (m->appuis & PAD_START) {
            musique_fondu(0.5f);
            partir(d_ou, BLANC_, 0.5f);
        }
        break;
    case J_VIDEO:
        if (!video_avancer(temps_video()))
            partir(d_ou, BLANC_, 0.5f);
        else if (m->appuis & (PAD_START | PAD_CIRCLE | PAD_CROSS)) {
            musique_fondu(0.25f);
            partir(d_ou, BLANC_, 0.25f);
        }
        break;
    case J_DEPART:
        avancer_depart(m);
        break;
    case J_PARTIE:
        // when coming back from a pause, the finger has half a second to take up a held note again
        partie_avancer(jeu_temps(), m->appuis | (poussee & ~poussee_avant), m->boutons | poussee | (images < S(1.5f) ? notes_a_tenir() : 0));
        poussee_avant = poussee;
        if (demo) {
            if (m->appuis || images >= S(DUREE_DEMO)) {
                musique_fondu(0.5f);
                partir(J_TITRE, BLANC_, 0.5f);
            }
            break;
        }
        if (partie.finie || (partie.perdue && !essai))
            entrer(J_FIN);
        else if (m->appuis & PAD_START && images > S(tables->rythme.pause)) {
            musique_pause(1);
            bruit_jouer(BRUIT_OK);
            entrer(J_PAUSE);
        }
        break;
    case J_PAUSE:
        r = choix_avancer(&pause, m);
        if (r == 0 || r == -2)
            choix_fermer(&pause);
        else if (r > 0)
            partir(r == 1 ? J_PARTIE : essai ? J_EDITEUR : J_MENU, BLANC_, 0.25f);
        if (!pause.ouverte && pause.ouverture <= 0) {
            musique_pause(0);
            etat = J_PARTIE;
            images = S(1);
        }
        break;
    case J_EDITEUR:
        r = editeur_avancer(m);
        if (r == EDITEUR_ESSAI)
            partir(J_PARTIE, BLANC_, 0.25f);
        else if (r == EDITEUR_QUITTER)
            partir(J_MENU, BLANC_, 0.25f);
        break;
    case J_FIN:
        partie_avancer(jeu_temps(), 0, m->boutons | poussee);  // a note still held stays held
        if (images >= S(tables->rythme.fin))
            entrer(spectacle ? J_MENU : essai ? J_EDITEUR : J_RESULTATS);
        break;
    case J_RESULTATS:
        if (images == 3) {
            voiler(NOIR_, 0, 0, 0);
            bruit_jouer(BRUIT_VOIX + rang);
        }
        if (!panneau && images >= 3 + S(tables->clip.attentes[rang])) {
            panneau = 1;
            resultats_debut(atelier ? 3 : niveau, atelier ? niveau_joueur.etoiles : menu_chanson(numero)->etoiles[niveau], rang);
        } else if (panneau && gain >= 0) {
            if (choix_avancer(&pause, m) != -1)
                choix_fermer(&pause);
            if (!pause.ouverte && pause.ouverture <= 0)
                montrer_gain(gain + 1);
        } else if (panneau) {
            r = resultats_avancer(m);
            if (partie.demonstration && !jeu_essai.manette && images > S(jeu_essai.saut ? 5 : 12)) {  // next song
                printf("PORTAGE: song %d finished, score %d, rank %d, sound underruns %u, late frames %u\n", numero, partie.score, rang,
                       (unsigned)son_mesures.ruptures, (unsigned)aff_mesures.retards);
                numero = numero % N_CHANSONS + 1;
                decharger();
                entrer(J_CHARGE);
                break;
            }
            if (r == RES_REJOUER || r == RES_QUITTER) {
                apres = r == RES_REJOUER ? J_PARTIE : J_MENU;
                montrer_gain(0);
            }
        }
        break;
    }
}

// ---- drawing ----
static void nombre(int v, int n, float x, float y)
{
    for (int i = n - 1; i >= 0; i--, v /= 10)
        plan_image(&depart, D_CHIFFRES + v % 10, x + tables->depart.chiffres_pas * i, y, 1, BLANC, 0);
}

static void dessiner_depart(void)
{
    static const u8 TOUCHES[4] = {D_ROND, D_START, D_CROIX, D_RETURN};
    const TablesDepart *l = &tables->depart;
    const Chanson *k = menu_chanson(numero);
    const Record *r = atelier ? &niveau_joueur.record : &records_de(numero)[niveau];
    int n = atelier ? niveau_joueur.etoiles : k->etoiles[niveau];
    plan_fond(&depart, D_FOND);
    plan_poser(&depart, D_TITRE, l->morceaux[D_TITRE], BLANC, 0);
    plan_poser(&depart, D_INFOS, l->morceaux[D_INFOS], BLANC, 0);
    if (atelier)
        fen_texte(l->morceaux[D_INFOS].x + depart.m[D_INFOS].l / 2.0f - plan_largeur(&fen_police, "MY LEVEL"), l->morceaux[D_NIVEAUX].y - 6, BLANC, 0x80000000,
                  "MY LEVEL");  // held on the right, like the other names
    else
        plan_poser(&depart, D_NIVEAUX + niveau, l->morceaux[D_NIVEAUX + niveau], BLANC, 0);
    for (int i = 0; i < 7 && (i < 5 || i < n); i++) {
        Lieu e = {l->etoiles.x + l->etoiles_pas * i, l->etoiles.y};
        plan_poser(&depart, i < n ? D_ETOILE : D_ETOILE_VIDE, e, BLANC, 0);
        if (i < n)
            plan_poser(&depart, D_ECLAT, e, opacite(1 - fen_pulsation(images / 60.0f, 1.5f)), 0);
    }
    nombre(r->score > 9999999 ? 9999999 : r->score, 7, l->score.x, l->score.y);
    nombre(r->combo > 999 ? 999 : r->combo, 3, l->combo.x, l->combo.y);
    nombre(r->reussites, 3, l->reussites.x, l->reussites.y);
    plan_poser(&depart, D_BRUITS + options.muet, l->morceaux[D_BRUITS], BLANC, COIN | EN_BAS);
    for (int i = 0; i < 4; i++)
        plan_poser(&depart, TOUCHES[i], l->morceaux[TOUCHES[i]], BLANC, EN_BAS);
}

void jeu_image(void)
{
    if (etat == J_CHARGE) {
        image_attente();
        return;
    }
    Chaine *c = aff_debut(0, 0, 0);
    if (etat == J_TITRE)
        titre_dessiner(c, fenetre == F_AUCUNE || fenetre == F_ACCUEIL, fenetre == F_AUCUNE);
    else if (etat == J_MENU)
        menu_dessiner(c);
    else if (etat == J_COSTUME)
        costume_dessiner(c);
    else if (etat == J_CHAMBRE)
        chambre_dessiner(c);
    else if (etat == J_GALERIE)
        galerie_dessiner(c);
    else if (etat == J_GENERIQUE)
        generique_dessiner(c);
    else if (etat == J_EDITEUR)
        editeur_dessiner(c);
    else if (etat == J_RESULTATS)
        pv_fin_dessiner(c, (images - 3) * (SECONDE / 60));
    else if (etat != J_DEPART && etat != J_VIDEO)
        partie_dessiner(c);
    plan_debut(c);
    if (etat == J_DEPART)
        dessiner_depart();
    else if (etat == J_VIDEO)
        plan_video(video_image());
    else if (etat == J_PARTIE && demo)
        plan_poser(&invitation, 0, tables->menu.invitation, BLANC, EN_BAS);
    else if (etat == J_PAUSE) {
        plan_voile((u32)(tables->rythme.voile * 128 + 0.5f) << 24);
        choix_dessiner(&pause);
    } else if (etat == J_RESULTATS && panneau) {
        resultats_dessiner();
        if (gain >= 0) {
            plan_voile((u32)(tables->rythme.voile * 128 + 0.5f) << 24);
            choix_dessiner(&pause);
        }
    }
    else if (etat == J_TITRE && fenetre == F_OPTIONS)
        options_dessiner();
    else if (etat == J_TITRE && fenetre != F_AUCUNE) {
        choix_dessiner(&accueil);
        if (fenetre == F_ACCUEIL && sauvegarde_carte() == CARTE_ABSENTE)
            fen_texte_centre(tables->menu.logo.x, 190, 0x80301800, 0, "No memory card: scores will not be saved.");
    }
    if (sauvegarde_occupee())
        fen_texte(390, 24, BLANC, 0x80000000, "Saving...");
    plan_voile(voile.couleur | (u32)(opacite_voile() * 128) << 24);
    plan_fin();
    aff_fin();
}
