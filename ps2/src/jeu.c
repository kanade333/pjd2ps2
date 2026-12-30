// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "jeu.h"
#include "accueil.h"
#include "affichage.h"
#include "camera.h"
#include "chambre.h"
#include "costume.h"
#include "disque.h"
#include "editeur.h"
#include "fenetre.h"
#include "fichiers.h"
#include "galerie.h"
#include "generique.h"
#include "habillage.h"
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
#include "scene.h"
#include "sauvegarde.h"
#include "son.h"
#include "tables.h"
#include "video.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INACTIF 15       // seconds without a button on the title screen before the video or the demo
#define DUREE_DEMO 30
#define APPARITION 0.75f // seconds for the start sheet to replace the loading screen
#define REPRISE 12       // more frames of white before a level of the PSP's editor starts again
#define S(x) ((int)((x) * 60 + 0.5f))  // seconds -> frames
#define NOIR_ 0x000000u
#define BLANC_ 0xFFFFFFu

// pieces of pv_start_XX
enum { D_FOND, D_TITRE, D_INFOS, D_START, D_RETURN, D_CHIFFRES, D_ETOILE_VIDE = 15, D_ETOILE, D_ECLAT, D_ROND, D_CROIX, D_CLIP, D_NIVEAUX = 22, D_BRUITS = 25 };

static const char *const CHOIX_FORMATER[2] = {"The memory card is not formatted.", "Format it to save your scores?"};
static const char *const CHOIX_NOUVELLE[2] = {"Start a new game?", "Your scores will be erased."};
static const char *const PAS_DE_PARTIE[1] = {"There is no saved data."};
static const char *const BRAVO[1] = {"      nice.      "};
static const char *const PAS_GARDE = "Memory card full: score not saved.";      // of an added level

enum { F_AUCUNE, F_FORMATER, F_NOUVELLE, F_VIDE, F_BRAVO };  // question open on the title screen
#define N_LOGOS 4

EssaiJeu jeu_essai;
static int etat, images, compteur;         // images: since entering the state
static int suivant = -1, reste;            // state to take at the end of the fade
static struct { u32 couleur; float de, vers; int debut, duree; } voile;
static int numero = 1, niveau = 1, rang;
static int joue = 1;                       // level of the last song played: Free Play offers it again, even after a clip
static int chargee;                        // what is in memory: J_PARTIE, J_CHAMBRE, J_ACCUEIL; 0: nothing
static Planche lettres, attente, depart, invitation;
static Choix pause;
static const char *choix_pause[3];
static int decision;                       // taken in the pause window, once it is closed
static int fin_clip;                       // the start sheet is shown after the clip
static Question question;
static int fenetre, demandee;              // demandee: formatting the card has already been offered
static int nouvelle, en_cours;             // NEW GAME has been chosen; a game has been started since power-on
static int tout;                           // the code has been entered: the next game has everything
static Planche logos[N_LOGOS];
static int logo, film;                     // the one on the screen; the first picture of the video has been shown
static int page;                           // of the home screen, when it opens: PG_
static int noir;                           // the next loading screen has no picture
static int clair, chambre_vue;             // clair: it is nothing but white, between Home and the room, except the first time that it opens
static int lettres_vues;                   // frames since the letters of the loading screen began, when the start sheet came
static u32 lettres_date;                   // the time at which they began, for a read holds the frames back
static int voix_fin = -1;                  // channel of the voice of the results
static Scene tunnel;                       // a new game
static int spectacle;                      // PV Viewing: the clip alone
static int atelier;                        // Level Editor: the song is played with niveau_joueur
static int essai;                          // the play is a test started from the editor
static int ecrire = 1;                     // open the editor; 0: play the written level
static int neuf;                           // the level starts from nothing, even if there is already one
static int d_ou;                           // screen that opened the video or the credits
static int inactif;                        // frames without a button on the title screen
#define N_DEMOS 6
static int demo, rang_demo = N_DEMOS, au_tour_demo, garde_numero, garde_niveau;  // demo: a demo is running; rang_demo: in the draw
static int a_charger;                      // J_PARTIE: a song, J_CHAMBRE, J_ACCUEIL, J_GALERIE
static s32 virtuel, atteint;
static int panneau;                        // the results panel is there
static int gain, montre;                   // next prize to announce; montre: its window is open
static int famille, attente_gain;          // GAIN_ whose turn it is, and the frames spent on it
#define ALLUMES (GAIN_FINI + 2)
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
    // a short veil that ends something in a level of the PSP's editor gets there one picture of the PSP early
    const int tot = numero > DLC && etat >= J_DEPART && etat <= J_RESULTATS && etat != J_PARTIE && voile.duree < 60 ? 2 : 0;
    const int n = compteur - voile.debut;
    return n < 0 ? voile.de : n >= voile.duree - tot ? voile.vers : voile.de + (voile.vers - voile.de) * n / voile.duree;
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

// The sounds of the buttons, 1: off. For a level of the PSP's editor, as in the original game: on again at each start sheet
static u8 muet_dlc;
static u8 *bruits(void) { return numero > DLC ? &muet_dlc : &options.muet; }

static void lancer(void)
{
    partie.spectacle = spectacle;
    partie.edition = atelier;
    partie.muette = *bruits();
    partie.avance = jeu_essai.muet ? 0 : RETARD(options.retard_image);
    if (!spectacle && numero <= DLC)
        partie.fond = partie.karaoke = 0;
    partie_debut();
    virtuel = 0;        // with the very first picture, under the veil
    atteint = -SECONDE;
    float silence = 0, saut = jeu_essai.saut;
    if (essai && editeur_depart() > 0) {  // the first notes have time to arrive
        saut = editeur_depart() - grille_vol((int)grille_temps((s32)(editeur_depart() * SECONDE))) - 0.5f;
        saut = saut > 0.1f ? saut : 0;
        silence = 0.5f;
        partie_aller((s32)(saut * SECONDE), (s32)(editeur_depart() * SECONDE) - SECONDE / 100);
        jeu_horloge((s32)((saut - silence) * SECONDE));
    } else if (saut > 0)
        virtuel = saut * SECONDE;
    if (!jeu_essai.muet) {
        partie_ouvrir_musique(saut);
        musique_voix(partie.karaoke ? 0 : 100);
        musique_depart(silence);
    }
}

// ---- loading ----
static void dessiner_attente(int n)  // n: frames since the letters began
{
    const TablesMenu *k = &tables->menu;
    if (attente.f)
        plan_couvrir(&attente, 0, 0.5f, BLANC);
    if (!jeu_essai.muet)
        n = disque_heure - lettres_date;
    n = n % 190 / 9;  // one more letter every 0.15 s, then the whole word for a while; the original takes half a second for each, but it loads for longer
    for (int i = 0; i < n && i < 10; i++)
        plan_image(&lettres, k->lettres[i], k->lettres_x[i], k->lettres_y, 1, BLANC, EN_BAS);
}

static void image_attente(void)
{
    Chaine *c = aff_debut(0, 0, 0);
    plan_debut(c);
    dessiner_attente(images);
    plan_voile(voile.couleur | (u32)(opacite_voile() * 128) << 24);
    plan_fin();
    aff_fin();
}

static void pendant_lecture(void)
{
    compteur++;
    images++;
    musique_image();
    image_attente();
}

static int charger_niveau(void)  // 0: there is one, but it cannot be read from the card; opening an empty one would erase it
{
    if (!grille_charger())
        return 0;
    int lu = neuf ? 0 : sauvegarde_niveau_lire(numero);
    if (lu <= 0)
        niveau_vider(numero);
    niveau_effacer(grille.fin, 0x10000);
    return lu >= 0;
}

static void decharger(void)
{
    if (!chargee)
        return;
    aff_attendre();
    if (chargee == J_CHAMBRE)
        chambre_liberer();
    else if (chargee == J_ACCUEIL)
        accueil_liberer();
    else if (chargee == J_GENERIQUE)
        generique_liberer();
    else {
        planche_liberer(&depart);
        partie_liberer();
    }
    chargee = 0;
}

static void charger(void)
{
    fichiers_pendant = pendant_lecture;
    int bon, quoi = a_charger == J_GALERIE ? J_ACCUEIL : a_charger;  // the gallery is in front of the same background
    if (chargee == quoi && quoi == J_ACCUEIL)
        bon = 1;
    else {
        decharger();
        bon = quoi == J_CHAMBRE ? chambre_charger() : quoi == J_ACCUEIL ? accueil_charger() : quoi == J_GENERIQUE ? generique_charger() : partie_charger(numero, atelier ? 1 : niveau, demo ? 0 : menu_costume(numero));
    }
    if (bon && atelier && quoi == J_PARTIE && !charger_niveau()) {
        partie_liberer();
        bon = 0;
    }
    fichiers_pendant = NULL;
    chargee = bon ? quoi : 0;
    if (!bon)
        printf("ERROR: song %d\n", numero);
    if (!bon && quoi == J_CHAMBRE)
        chambre_liberer();
    else if (!bon && quoi == J_ACCUEIL)
        accueil_liberer();
    else if (!bon && quoi == J_GENERIQUE)
        generique_liberer();
    else if (bon && quoi == J_PARTIE)
        planche_charger(&depart, "depart.pln");
}

static void vers_accueil(int p, u32 couleur, float duree)  // through the loading screen
{
    page = p;
    a_charger = J_ACCUEIL;
    partir(J_CHARGE, couleur, duree);
}
static void vers_liste(u32 couleur, float duree) { vers_accueil(atelier ? PG_MODES : PG_LIBRE, couleur, duree); }

// Every song of the demo goes by once before any of them comes back, and never twice in a row
static int tirer_demo(void)
{
    static u8 sac[N_DEMOS] = {0, 1, 2, 3, 4, 5};
    static int derniere = -1;
    if (rang_demo >= N_DEMOS) {
        rang_demo = 0;
        do
            for (int i = N_DEMOS - 1; i > 0; i--) {
                int k = rand() % (i + 1), g = sac[i];
                sac[i] = sac[k];
                sac[k] = g;
            }
        while (sac[0] == derniere);
    }
    derniere = sac[rang_demo++];
    return tables->gains.demos[derniere] + 1;
}

static void entrer(int e);

// The title screen is left alone: the intro video, then the next time a demo, and so on
static void attirer(void)
{
    d_ou = J_TITRE;
    if (au_tour_demo || !video_presente("intro.m2v")) {
        demo = spectacle = partie.demonstration = 1;
        garde_numero = numero;
        garde_niveau = niveau;
        numero = tirer_demo();
        niveau = 1;
        atelier = 0;
        a_charger = J_PARTIE;
        entrer(J_CHARGE);
    } else {
        musique_fondu(0.5f);
        partir(J_VIDEO, BLANC_, 0.5f);
    }
    au_tour_demo ^= 1;
}

static void finir_demo(void)
{
    decharger();
    if (!demo)
        return;
    demo = spectacle = partie.demonstration = 0;
    numero = garde_numero;
    niveau = garde_niveau;
}

static void lancer_video(void)  // on white, until its first picture
{
    musique_fermer();
    aff_textures_vider();
    virtuel = film = 0;
    voiler(BLANC_, 1, 1, 0);
    if (!video_ouvrir("intro.m2v"))
        suivant = d_ou;
    else if (!jeu_essai.muet && musique_ouvrir("intro.mus", 0))
        musique_depart(0.1f);
}

// ---- the logos, at power-on and after the whole intro video: half a second to come, two seconds, half a second to leave ----
static void lancer_logos(void)
{
    char nom[12];
    int bon = paquet_charger(PAQUET_ACTE, "logos.pak");
    for (int i = 0; i < N_LOGOS && bon; i++) {
        sprintf(nom, "logo%d.pln", i);
        bon = planche_charger(&logos[i], nom);
    }
    bruits_logos();
    logo = 0;
    if (!bon)
        suivant = J_TITRE;
    voiler(BLANC_, 0, 0, 0);
}

static int avancer_logos(const Manette *m)  // 1: they are over
{
    static int voix;
    if (images == S(0.5f) && !logo) {
        bruit_jouer(BRUIT_LOGOS + voix);
        voix ^= 1;
    }
    int passe = m->appuis & PAD_CIRCLE && images >= S(0.5f) && images < S(2.5f);
    if (passe && !logo)
        bruits_taire();
    if (!passe && images < S(3))
        return 0;
    images = 0;
    return ++logo == N_LOGOS;
}

static void dessiner_logos(void)
{
    float t = images / 60.0f, a = t < 0.5f ? t * 2 : t < 2.5f ? 1 : (3 - t) * 2;
    plan_voile(0x80FFFFFF);
    if (logo < N_LOGOS)
        plan_image(&logos[logo], 0, 0, 0, 1, opacite(a), COIN);
}

static void lancer_generique(void)
{
    float debut = jeu_essai.generique ? jeu_essai.generique - 1 : 0;
    jeu_essai.generique = 0;
    if (chargee != J_GENERIQUE) {
        a_charger = J_GENERIQUE;
        charger();
    }
    if (!chargee) {
        a_charger = J_ACCUEIL;
        suivant = d_ou;
        return;
    }
    generique_debut(debut);
    if (!jeu_essai.muet && musique_ouvrir("bgm54.mus", debut))
        musique_depart(0);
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
    lettres_vues = avant == J_CHARGE ? images : 0;
    if (e == J_CHARGE)
        lettres_date = disque_heure;
    images = 0;
    suivant = -1;
    if (avant == J_EDITEUR)
        partie.edition = partie.demonstration = 0;
    if (avant == J_TITRE)
        titre_fermer();
    if (avant == J_LOGOS) {
        aff_attendre();
        for (int i = 0; i < N_LOGOS; i++)
            planche_liberer(&logos[i]);
        paquet_liberer(PAQUET_ACTE);
    }
    if (avant == J_OUVERTURE) {
        aff_attendre();
        scene_liberer(&tunnel);
    }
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
        decharger();
        musique_fermer();
    }
    if (avant == J_RESULTATS)
        bruit_couper(voix_fin);
    switch (e) {
    case J_TITRE:
        fenetre = F_AUCUNE;
        inactif = -S(0.5f);     // the wait starts once the veil is gone
        finir_demo();
        titre_debut();
        options_volumes(0);
        if (avant == J_VIDEO && !jeu_essai.muet)
            musique_changer("bgm00.mus", 0, 0, 0, 0.5f);
        else
            jeu_musique("bgm00.mus");
        voiler(BLANC_, 1, 0, 0.5f);
        break;
    case J_OUVERTURE:
        musique_fermer();
        if (!scene_charger(&tunnel, "tunnel.scn"))
            suivant = J_CHARGE;
        bruit_jouer(BRUIT_TUNNEL);
        voiler(BLANC_, 1, 0, 0.5f);
        break;
    case J_ACCUEIL:
        aff_attendre();
        planche_liberer(&attente);
        en_cours = 1;
        essai = neuf = 0;
        accueil_choisir(numero, joue);
        accueil_debut(page);
        voiler(avant == J_CHARGE && noir ? NOIR_ : BLANC_, 1, 0, page == PG_MODES ? 0.2f : 0.5f);
        noir = 0;
        break;
    case J_CHARGE: {
        char nom[20];
        if (!demo && a_charger == J_PARTIE) {
            sauvegarde_chanson = numero;
            sauvegarde_niveau = numero > DLC ? joue : niveau;
        }
        if (a_charger == J_PARTIE)
            merite = 0;
        if (numero > DLC)
            niveau = 0;                     // their only one
        if (avant != J_ACCUEIL && avant != J_GALERIE && avant != J_CHAMBRE)
            musique_fermer();
        aff_attendre();
        planche_liberer(&attente);
        voiler(BLANC_, clair, clair, 0);    // its picture is there at once
        if (a_charger != J_PARTIE)
            spectacle = 0;                  // not before: the sheet of the clip stays as it is under the veil
        if (clair)
            break;
        noir |= demo;
        if (noir)
            break;
        int k = (jeu_essai.muet ? numero : rand()) % N_ATTENTES;
        sprintf(nom, "att%02d.pln", k);
        if (!demo)
            progres_ouvrir(G_IMAGE, 2 + k);  // seen: it enters the gallery
        planche_charger(&attente, nom);
        break;
    }
    case J_DEPART:
        muet_dlc = 0;
        fin_clip = avant == J_FIN;
        voiler(NOIR_, 0, 0, 0);
        break;
    case J_PARTIE:
        aff_attendre();
        planche_liberer(&attente);
        noir = 0;
        lancer();
        voiler(demo ? NOIR_ : BLANC_, 1, 0, demo ? 0.5f : tables->rythme.entree);
        voile.debut += demo || numero > DLC ? 0 : VEILLE;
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
        aff_attendre();
        planche_liberer(&attente);
        a_charger = J_GALERIE;
        if (chargee != J_ACCUEIL) {  // back from the credits
            chargee = accueil_charger() ? J_ACCUEIL : 0;
            if (!chargee)
                accueil_liberer();
        }
        if (!galerie_charger())
            suivant = J_TITRE;
        if (!jeu_essai.muet)
            musique_changer("bgm57.mus", 0, 0, 0, avant == J_VIDEO ? 0.5f : 0);
        voiler(BLANC_, 1, 0, 0.5f);
        break;
    case J_LOGOS:
        finir_demo();
        options_volumes(0);
        lancer_logos();
        break;
    case J_VIDEO:
        lancer_video();
        break;
    case J_GENERIQUE:
        musique_fermer();
        lancer_generique();
        break;
    case J_PAUSE:
        for (int i = 0; i < 3; i++)
            choix_pause[i] = hab_texte(T_PAUSE + i + (i == 2 && atelier));
        choix_debut(&pause, choix_pause, 3, atelier ? 128 : 92);
        break;
    case J_FIN:
        musique_fondu(partie.perdue || numero <= N_CHANSONS || numero > DLC ? 0 : tables->rythme.noir);  // cut, except for the added songs
        partie_arreter();
        voiler(NOIR_, opacite_voile(), 1, tables->rythme.noir);
        break;
    case J_RESULTATS:
        rang = jeu_essai.rang ? jeu_essai.rang - 1 : partie_rang();
        gain = montre = attente_gain = 0;
        famille = rang ? 0 : GAIN_FINI + 1;
        n_gains = 0;
        if (!partie.demonstration || jeu_essai.rang) {
            records_noter(atelier ? &niveau_joueur.record : records_place(numero, niveau), partie.score, partie.combo_max, rang);
            int fini = progres_ouvert(G_IMAGE, 1);
            if (numero <= N_CHANSONS && !atelier && rang)
                progres_noter(numero - 1, niveau, menu_costume(numero), rang);
            merite |= jeu_essai.merite || (!fini && progres_ouvert(G_IMAGE, 1));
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
    joue = niveau;
    if (jeu_essai.costume)
        options.costume = jeu_essai.costume - 1;
    if (jeu_essai.manette && !jeu_essai.deblocage)
        progres_tout();
    options_appliquer();
    a_charger = jeu_essai.chambre ? J_CHAMBRE : jeu_essai.accueil == N_PAGES + 1 ? J_GALERIE : jeu_essai.accueil ? J_ACCUEIL : J_PARTIE;
    page = jeu_essai.accueil ? jeu_essai.accueil - 1 : PG_ACCUEIL;
    noir = jeu_essai.accueil > 0;
    atelier = jeu_essai.editeur;
    spectacle = jeu_essai.clip;
    if (chanson > 0)
        numero = chanson;
    d_ou = J_TITRE;
    if (jeu_essai.generique)
        entrer(J_GENERIQUE);
    else if (chanson > 0 || jeu_essai.chambre || jeu_essai.accueil)
        entrer(J_CHARGE);
    else
        entrer(jeu_essai.manette && !jeu_essai.logos ? J_TITRE : J_LOGOS);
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

static void montrer_gain(void)
{
    static char nom[96];
    int genre = gains[gain].genre;
    snprintf(nom, sizeof nom, hab_texte(T_CROCHETS), nom_gain(&gains[gain]));
    question_debut(&question, Q_MESSAGE, 2, (const char *const[]){hab_texte(T_GAINS + genre), nom});
    question_largeur(&question, fmaxf(12 * atoi(hab_texte(T_LARGEURS + genre)), plan_largeur(&fen_police, nom)));
}

// Once the rank is there: each kind of prize has its turn, thirty a second, with a window for each one; then the buttons light up
static void avancer_gains(const Manette *m)
{
    if (montre) {
        question_avancer(&question, m);
        if (!question_finie(&question))
            return;
        montre = attente_gain = 0;      // everything is clear again until the next one
        if (++gain >= n_gains || gains[gain].famille != famille)
            famille = famille >= GAIN_LOT ? GAIN_FINI : famille + 1;
    } else if (++attente_gain >= 2) {
        attente_gain = 0;
        montre = gain < n_gains && gains[gain].famille == famille;
        if (montre)
            montrer_gain();
        else
            famille++;
    }
}

static void quitter_chanson(float duree)    // the credits come first when all the songs have just been cleared
{
    if (!merite) {
        vers_liste(BLANC_, duree);
        return;
    }
    merite = 0;
    page = PG_LIBRE;
    a_charger = J_GENERIQUE;
    d_ou = J_CHARGE;
    partir(J_CHARGE, BLANC_, duree);
}

static void avancer_depart(const Manette *m)
{
    // PV Viewing: L held down with one of these gives a plain background, R takes the voice away. A level of the PSP's editor, played or not:
    // only the background, for its music is in one piece
    static const struct { u16 touche; u32 fond; } FONDS[] = {{PAD_RIGHT, 0x00FFFF}, {PAD_DOWN, 0x0033FF}, {PAD_LEFT, 0x00FF99}, {PAD_UP, 0xFF0000}};
    if (attente.f && images > S(APPARITION)) {
        aff_attendre();
        planche_liberer(&attente);
    }
    if (partie.demonstration && !jeu_essai.manette && images > S(1.5f) && !fin_clip) {
        partir(J_PARTIE, BLANC_, 0.5f);
        return;
    }
    if (images < S(APPARITION) && !fin_clip)
        return;
    if (m->appuis & PAD_CIRCLE) {
        partie.fond = partie.karaoke = 0;
        for (int i = 0; i < 4 && (spectacle || numero > DLC) && m->boutons & PAD_L1; i++)
            if (m->boutons & FONDS[i].touche)
                partie.fond = FONDS[i].fond;
        partie.karaoke = spectacle && numero <= DLC && m->boutons & PAD_R1;
        partir(J_PARTIE, BLANC_, fin_clip ? 0.2f : 0.5f);
        reste = (fin_clip ? S(0.25f) : reste) + (numero <= DLC ? 0 : fin_clip ? REPRISE : 2);
    } else if (m->appuis & PAD_CROSS) {
        vers_liste(BLANC_, fin_clip ? 1 : 0.5f);
        reste = fin_clip ? S(1.1f) : reste;
    } else if (m->appuis & (PAD_LEFT | PAD_RIGHT) && !spectacle)
        partie.muette = *bruits() ^= 1;
}

static void nouvelle_partie(void)  // the settings of the console and the television stay
{
    progres_debut();
    records_vider();
    options.costume = options.piece = options.musique = options.muet = 0;
    memset(options.volumes, 0, sizeof options.volumes);
    memset(options.objets, 0, sizeof options.objets);
    numero = niveau = joue = 1;
}

static void commencer(void)
{
    page = PG_ACCUEIL;
    accueil_nouvelle_partie(nouvelle);
    au_tour_demo = 0;
    rang_demo = N_DEMOS;
    a_charger = J_ACCUEIL;
    noir = nouvelle;
    if (nouvelle)
        nouvelle_partie();
    if (tout) {
        progres_tout();
        if (!nouvelle)
            sauvegarde_ecrire();
    }
    tout = 0;
    options_appliquer();
    if (!nouvelle)
        musique_fermer();
    partir(nouvelle ? J_OUVERTURE : J_CHARGE, nouvelle ? BLANC_ : NOIR_, nouvelle ? 0.5f : 0);
}

// Down, Down, Right, Up, Up, Left, then Triangle: opens everything
static int code_entre(u16 appuis)
{
    static const u16 CODE[] = {PAD_DOWN, PAD_DOWN, PAD_RIGHT, PAD_UP, PAD_UP, PAD_LEFT, PAD_TRIANGLE};
    static u16 derniers[sizeof CODE / sizeof *CODE];
    if (!appuis)
        return 0;
    memmove(derniers, derniers + 1, sizeof derniers - sizeof *derniers);
    derniers[sizeof CODE / sizeof *CODE - 1] = appuis;
    return !memcmp(derniers, CODE, sizeof CODE);
}

static void choisir_partie(void)
{
    if (sauvegarde_carte() == CARTE_VIERGE && !demandee) {
        demandee = 1;
        fenetre = F_FORMATER;
        question_debut(&question, Q_OUI_NON, 2, CHOIX_FORMATER);
    } else if (nouvelle && (en_cours || sauvegarde_presente())) {
        fenetre = F_NOUVELLE;
        question_debut(&question, Q_OUI_NON, 2, CHOIX_NOUVELLE);
    } else if (!nouvelle && !en_cours && !sauvegarde_presente()) {
        fenetre = F_VIDE;
        musique_fermer();
        question_debut(&question, Q_MESSAGE, 1, PAS_DE_PARTIE);
    } else
        commencer();
}

static void avancer_titre(const Manette *m)
{
    if (fenetre != F_AUCUNE) {
        Manette n = *m;
        if (question.genre == Q_MESSAGE && n.appuis & PAD_START)    // START closes a message too, but never answers a question
            n.appuis |= PAD_CIRCLE;
        question_avancer(&question, &n);
        if (!question_finie(&question))
            return;
        int f = fenetre;
        fenetre = F_AUCUNE;
        if (f == F_FORMATER) {
            if (question.oui)
                sauvegarde_formater();
            choisir_partie();
        } else if (f == F_NOUVELLE && question.oui)
            commencer();
        else if (f == F_VIDE) {
            titre_reprendre();
            jeu_musique("bgm00.mus");
        }
        return;
    }
    if (code_entre(m->appuis)) {
        tout = 1;
        bruit_jouer(BRUIT_BON_RANG);
        fenetre = F_BRAVO;
        question_debut(&question, Q_MESSAGE, 1, BRAVO);
        return;
    }
    int r = titre_avancer(m);
    inactif = r == TITRE_RIEN ? inactif + 1 : 0;
    if (inactif >= S(INACTIF))
        attirer();
    if (r < TITRE_NOUVEAU)
        return;
    nouvelle = r == TITRE_NOUVEAU;
    choisir_partie();
}

// The voice of the one on the stage; the others say nothing
static void voix(int costume)
{
    enum { HAKU = 1, NERU, RIN = 40, LEN, LUKA, KAITO = 45, RIN_ETE = 48, LEN_ETE, LUKA_ETE };
    if (costume == HAKU || costume == NERU || (costume >= LUKA && costume <= KAITO) || costume >= LUKA_ETE)
        return;
    voix_fin = bruit_jouer((costume == RIN || costume == RIN_ETE ? BRUIT_RIN : costume == LEN || costume == LEN_ETE ? BRUIT_LEN : BRUIT_VOIX) + rang);
}

static void avancer_accueil(const Manette *m)
{
    int r = accueil_avancer(m);
    if (r == ACC_RIEN)
        return;
    numero = accueil_chanson();
    niveau = accueil_niveau();
    page = PG_ACCUEIL;
    atelier = r == ACC_NIVEAU;
    spectacle = r == ACC_CHANSON ? accueil_clip() : atelier && accueil_mode() == MODE_REGARDER;
    ecrire = accueil_mode() <= MODE_CONTINUER;
    if (r == ACC_CHANSON && !spectacle && numero <= DLC)
        joue = niveau;
    neuf = atelier && accueil_mode() == MODE_CREER;
    clair = r == ACC_CHAMBRE && chambre_vue;
    chambre_vue = r == ACC_CHAMBRE;
    if (r == ACC_TITRE) {
        partir(J_TITRE, BLANC_, 0.5f);
        return;
    }
    if (r == ACC_EDITEUR)
        page = PG_MODES;
    a_charger = r == ACC_CHAMBRE ? J_CHAMBRE : r == ACC_GALERIE ? J_GALERIE : r == ACC_CHANSON || r == ACC_NIVEAU ? J_PARTIE : J_ACCUEIL;
    if (clair)
        partir(J_CHARGE, BLANC_, 0.5f);
    else
        entrer(J_CHARGE);
}

void jeu_reprendre(void)
{
    if (etat == J_PARTIE && !demo && suivant < 0) {
        musique_pause(1);
        entrer(J_PAUSE);
    }
}

void jeu_avancer(const Manette *m)
{
    static u16 poussee_avant;
    static const Manette RIEN = {1};
    int r;
    compteur++;
    images++;
    if (opacite_voile() >= 1 / 255.0f && etat != J_VIDEO && etat != J_FIN)  // nothing answers while there is a veil, except over the video
        m = &RIEN;
    // a stick counts as a trigger
    const u16 poussee = (m->gx < -0.55f || m->dx < -0.55f ? options_glissade(0) : 0) | (m->gx > 0.55f || m->dx > 0.55f ? options_glissade(1) : 0);
    sauvegarde_image();
    musique_image();
    hab_image();
    if (etat == J_PARTIE || etat == J_FIN || etat == J_VIDEO || etat == J_EDITEUR)
        virtuel += SECONDE / 60;
    if (suivant >= 0) {
        if (etat == J_PARTIE)
            partie_avancer(jeu_temps(), 0, 0);
        if (etat == J_TITRE && suivant == J_OUVERTURE)     // it goes on under the veil, except before the video
            titre_image();
        if (etat == J_ACCUEIL)
            accueil_image();
        if (etat == J_RESULTATS)
            resultats_image();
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
    case J_OUVERTURE:
        if (!tunnel.f || images >= S(tunnel.f->duree))
            entrer(J_CHARGE);
        break;
    case J_ACCUEIL:
        avancer_accueil(m);
        break;
    case J_CHARGE:
        if (images == (clair ? 1 : S(0.25f)))
            charger();
        if (images < S(1.2f) && !clair)
            break;
        if (clair && chargee) {
            clair = 0;
            entrer(a_charger);
            break;
        }
        clair = 0;
        if (!chargee)
            partir(J_TITRE, NOIR_, 0.25f);
        else if (a_charger != J_PARTIE) {
            if (a_charger == J_ACCUEIL && page != PG_LIBRE)
                accueil_musique(page);      // it comes in with the veil
            partir(a_charger, noir ? NOIR_ : BLANC_, 0.5f);
        }
        else if (demo)
            partir(J_PARTIE, NOIR_, 0.5f);
        else if (atelier && !spectacle && (ecrire || !niveau_joueur.n))
            partir(J_EDITEUR, BLANC_, 0.5f);
        else
            entrer(J_DEPART);
        break;
    case J_CHAMBRE:
        if (chambre_avancer(m)) {
            clair = 1;
            vers_accueil(PG_ACCUEIL, BLANC_, 0.5f);
        }
        break;
    case J_GALERIE:
        r = galerie_avancer(m);
        if (r == 1) {
            musique_fondu(0.5f);
            page = PG_ACCUEIL;
            a_charger = J_ACCUEIL;
            entrer(J_CHARGE);
        } else if (r == 2) {
            d_ou = J_GALERIE;
            musique_fondu(0.5f);
            partir(J_VIDEO, BLANC_, 0.5f);
            reste = S(0.6f);
        } else if (r == 3) {
            d_ou = J_GALERIE;
            musique_fondu(0.5f);
            a_charger = J_GENERIQUE;
            entrer(J_CHARGE);
        }
        break;
    case J_GENERIQUE:
        if (m->boutons & PAD_START && d_ou != J_CHARGE)  // they are seen in full when they come by themselves
            generique_quitter();
        if (generique_avancer(m, temps_generique())) {
            a_charger = d_ou == J_CHARGE ? J_ACCUEIL : J_GALERIE;
            partir(J_CHARGE, BLANC_, 0.1f);
        }
        break;
    case J_LOGOS:
        if (avancer_logos(m))
            entrer(J_TITRE);
        break;
    case J_VIDEO:
        r = video_avancer(temps_video());
        if (r && !(m->appuis & (PAD_START | PAD_CIRCLE | PAD_CROSS)))
            break;
        musique_fermer();
        partir(d_ou == J_TITRE && !r ? J_LOGOS : d_ou, BLANC_, 0.1f);
        voiler(BLANC_, 1, 1, 0);
        break;
    case J_DEPART:
        avancer_depart(m);
        break;
    case J_PARTIE:
        // when coming back from a pause, the finger has half a second to take up a held note again
        partie_avancer(jeu_temps(), m->appuis | (poussee & ~poussee_avant), m->boutons | poussee | (images < S(1.5f) ? notes_a_tenir() : 0));
        poussee_avant = poussee;
        if (demo) {
            r = images >= S(DUREE_DEMO);
            if (r || m->appuis & (PAD_START | PAD_CIRCLE | PAD_CROSS | PAD_SQUARE | PAD_TRIANGLE | PAD_L1 | PAD_R1)) {
                musique_fondu(0.75f);
                partir(r ? J_LOGOS : J_TITRE, BLANC_, 1);
                reste = S(1.1f);
            }
            break;
        }
        if (partie.finie || (partie.perdue && !essai))
            entrer(J_FIN);
        else if (m->appuis & PAD_START) {
            musique_pause(1);
            entrer(J_PAUSE);
        }
        break;
    case J_PAUSE:
        r = choix_avancer(&pause, m);
        if (r != -1) {
            decision = r;
            choix_fermer(&pause);
        }
        if (pause.ouverte || pause.ouverture > 0) {
            images = 0;
            break;
        }
        if (numero > DLC && images < 4)     // the veil stays a little longer
            break;
        if (decision == 1)
            entrer(J_PARTIE);
        else if (decision == 2 && essai)
            partir(J_EDITEUR, BLANC_, 0.25f);
        else if (decision == 2) {
            quitter_chanson(0.25f);
            voile.debut += numero > DLC ? 3 : 0;
            reste += numero > DLC ? 4 : 0;
        } else {
            musique_pause(0);
            etat = J_PARTIE;
            images = S(1);
        }
        break;
    case J_EDITEUR:
        r = editeur_avancer(m);
        if (r == EDITEUR_ESSAI)
            partir(J_PARTIE, BLANC_, 0.25f);
        else if (r == EDITEUR_QUITTER) {
            page = PG_MODES;
            a_charger = J_ACCUEIL;
            entrer(J_CHARGE);
        }
        break;
    case J_FIN:
        partie_avancer(jeu_temps(), 0, m->boutons | poussee);  // a note still held stays held
        if (images < S(tables->rythme.fin))
            break;
        entrer(spectacle ? J_DEPART : essai ? J_EDITEUR : J_RESULTATS);
        break;
    case J_RESULTATS:
        if (images == 3) {
            voiler(NOIR_, 0, 0, 0);
            voix(menu_costume(numero));
        }
        if (!panneau && images >= 3 + S(tables->clip.attentes[rang])) {
            panneau = 1;
            resultats_debut(numero > DLC ? 4 : atelier ? 3 : niveau, atelier ? niveau_joueur.etoiles : menu_chanson(numero)->etoiles[niveau], rang);
        } else if (panneau) {
            r = resultats_avancer(m, famille >= ALLUMES);     // the lights go on beating behind the windows
            if (r != RES_COMPTE && famille < ALLUMES)
                avancer_gains(m);
            if (partie.demonstration && !jeu_essai.manette && images > S(jeu_essai.saut ? 5 : 12)) {  // next song
                printf("PORTAGE: song %d finished, score %d, rank %d, sound underruns %u, late frames %u\n", numero, partie.score, rang,
                       (unsigned)son_mesures.ruptures, (unsigned)aff_mesures.retards);
                numero = numero % N_CHANSONS + 1;
                decharger();
                entrer(J_CHARGE);
                break;
            }
            if (r == RES_REJOUER) {
                partir(J_PARTIE, BLANC_, 0.2f);
                reste = S(0.25f) + (numero > DLC ? REPRISE : 0);
            } else if (r == RES_QUITTER) {
                quitter_chanson(1);
                reste = S(1.1f);
            }
        }
        break;
    }
}

// ---- drawing ----
static void nombre(int v, int n, float x, float y, u32 c)  // held on the right, n digits at most
{
    int i = n - 1;
    do
        plan_image(&depart, D_CHIFFRES + v % 10, x + tables->depart.chiffres_pas * i, y, 1, c, 0);
    while (--i >= 0 && (v /= 10));
}

static void dessiner_records(u32 c)  // the level, its stars and what has been done on it
{
    const TablesDepart *l = &tables->depart;
    const Chanson *k = menu_chanson(numero);
    const Record *r = atelier ? &niveau_joueur.record : &records_de(numero)[niveau];
    int n = atelier ? niveau_joueur.etoiles : k->etoiles[niveau];
    // the stars light up one after the other, then all their glows rise together
    const float s = images / 60.0f - APPARITION - 0.25f, pas = 4 / 30.0f, fini = s - pas * (n - 1);
    const int allumees = s < 0 ? 0 : fini < 0 ? 1 + (int)(s / pas) : n;
    plan_poser(&depart, D_INFOS, l->morceaux[D_INFOS], c, 0);
    if (atelier)
        fen_texte(l->morceaux[D_INFOS].x + depart.m[D_INFOS].l / 2.0f - plan_largeur(&fen_police, "MY LEVEL"), l->morceaux[D_NIVEAUX].y - 6, c, c & 0xff000000,
                  "MY LEVEL");  // held on the right, like the other names
    else
        plan_poser(&depart, D_NIVEAUX + niveau, l->morceaux[D_NIVEAUX + niveau], c, 0);
    for (int i = 0; i < 7 && (i < 5 || i < n); i++) {
        Lieu e = {l->etoiles.x + l->etoiles_pas * i, l->etoiles.y};
        if (i < 5 || i < allumees)      // the last two show only once lit
            plan_poser(&depart, i < allumees ? D_ETOILE : D_ETOILE_VIDE, e, c, 0);
        if (i < allumees && fini >= 0)
            plan_poser(&depart, D_ECLAT, e, opacite(1 - fen_pulsation(fini, 2)), 0);
    }
    nombre(r->score > 9999999 ? 9999999 : r->score, 7, l->score.x, l->score.y, c);
    nombre(r->combo > 999 ? 999 : r->combo, 3, l->combo.x, l->combo.y, c);
    nombre(r->reussites, 3, l->reussites.x, l->reussites.y, c);
    plan_poser(&depart, D_BRUITS + options.muet, l->morceaux[D_BRUITS], c, COIN | EN_BAS);
}

// The sheet of a level of the PSP's editor: the game writes its title and its name of edition there, and nothing of what was done on it
static void dessiner_dlc(u32 c)
{
    const TablesDepart *l = &tables->depart;
    const char *const textes[2] = {*partie_titre() ? menu_chanson(numero)->titre : "", menu_edition(numero)};     // the list gives a name to one without a title
    plan_poser(&depart, spectacle ? D_CLIP : D_TITRE, l->morceaux[D_CLIP], c, 0);    // its piece "Play Edit" is where the title of a song is
    if (!spectacle)
        plan_poser(&depart, D_BRUITS + muet_dlc, l->morceaux[D_BRUITS], c, COIN | EN_BAS);
    for (int i = 0; i < 2 && (!fin_clip || suivant < 0); i++)   // after the clip, they leave as soon as a button is pressed
        plan_texte(&fen_grande, (int)(240 - plan_largeur(&fen_grande, textes[i]) / 2), 24 + 36 * i, 1, c, 0, textes[i]);
}

static void dessiner_depart(void)
{
    static const u8 TOUCHES[4] = {D_ROND, D_START, D_CROIX, D_RETURN};
    const TablesDepart *l = &tables->depart;
    const float s = images / 60.0f - (fin_clip ? 0 : APPARITION);
    // each piece comes in over the loading picture, whose letters go on being written
    const u32 c = opacite(attente.f && s < 0 ? 1 + s / APPARITION : 1);
    if (attente.f)
        dessiner_attente(lettres_vues + images);
    plan_fond(&depart, D_FOND, c);
    if (numero > DLC)
        dessiner_dlc(c);
    else {
        plan_poser(&depart, D_TITRE, l->morceaux[D_TITRE], c, 0);
        if (spectacle)
            plan_poser(&depart, D_CLIP, l->morceaux[D_CLIP], c, 0);
        else
            dessiner_records(c);
    }
    for (int i = 0; i < 4; i++)
        plan_poser(&depart, TOUCHES[i], l->morceaux[TOUCHES[i]], i & 1 || s < 0 ? c : opacite(0.5f + 0.5f * fen_pulsation(s, 2)), EN_BAS);
}

static void dessiner_tunnel(Chaine *c)
{
    Mat4 m, vp;
    const float t = images / 60.0f;
    const CameraFichier *cam = tunnel.f && tunnel.f->n_cameras ? scene_camera(&tunnel, tunnel.cameras[0].numero, t, m) : NULL;
    if (!cam)
        return;
    camera_matrice(vp, m, cam->fov * 0.017453293f, cam->pres, cam->loin);
    scene_ecran(c);
    scene_oeil(m);
    aff_test(c, TEST_SANS_ALPHA);
    scene_dessiner(&tunnel, c, vp, &(Dessin){-1, t < tunnel.f->duree ? t : tunnel.f->duree - 0.001f, NULL, NULL, 1});
    scene_transparents(c);
}

void jeu_image(void)
{
    if (etat == J_CHARGE) {
        image_attente();
        return;
    }
    const u32 fond = etat == J_PARTIE || etat == J_PAUSE || etat == J_FIN || etat == J_RESULTATS ? partie.fond : 0;
    Chaine *c = aff_debut(fond, fond >> 8, fond >> 16);
    if (etat == J_TITRE && fenetre != F_VIDE)
        titre_dessiner(c, 1);
    else if (etat == J_OUVERTURE)
        dessiner_tunnel(c);
    else if (etat == J_ACCUEIL)
        accueil_dessiner(c);
    else if (etat == J_CHAMBRE)
        chambre_dessiner(c);
    else if (etat == J_GALERIE) {
        accueil_fond(c);
        galerie_dessiner(c);
    }
    else if (etat == J_GENERIQUE)
        generique_dessiner(c);
    else if (etat == J_EDITEUR)
        editeur_dessiner(c);
    else if (etat == J_RESULTATS)
        pv_fin_dessiner(c, (images - 3) * (SECONDE / 60));
    else if (etat == J_PARTIE || etat == J_PAUSE || etat == J_FIN)
        partie_dessiner(c, etat == J_PAUSE);
    plan_debut(c);
    if (etat == J_DEPART)
        dessiner_depart();
    else if (etat == J_LOGOS)
        dessiner_logos();
    else if (etat == J_VIDEO) {
        const u8 *im = video_image();
        if (im && !film && suivant < 0) {
            film = 1;
            voiler(BLANC_, 0, 0, 0);
        }
        if (film)
            plan_video(im);
    } else if (etat == J_PARTIE && demo)
        plan_poser(&invitation, 0, tables->menu.invitation, BLANC, EN_BAS);
    else if (etat == J_PAUSE && suivant < 0) {
        plan_voile((u32)(tables->rythme.voile * 128 + 0.5f) << 24);
        choix_dessiner(&pause);
    } else if (etat == J_RESULTATS && panneau) {
        resultats_dessiner();
        if (montre)
            question_dessiner(&question);
    }
    else if (etat == J_TITRE && fenetre != F_AUCUNE)
        question_dessiner(&question);
    if (sauvegarde_occupee())
        fen_texte(390, 24, BLANC, 0x80000000, "Saving...");
    else if (etat == J_RESULTATS && numero > DLC && sauvegarde_carte() == CARTE_SANS_DLC)
        fen_texte(460 - plan_largeur(&fen_police, PAS_GARDE), 24, BLANC, 0x80000000, PAS_GARDE);
    plan_voile(voile.couleur | (u32)(opacite_voile() * 128) << 24);
    plan_fin();
    aff_fin();
}
