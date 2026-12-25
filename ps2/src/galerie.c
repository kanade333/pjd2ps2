// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "galerie.h"
#include "camera.h"
#include "fenetre.h"
#include "fichiers.h"
#include "planche.h"
#include "progres.h"
#include "sauvegarde.h"
#include "son.h"
#include "tables.h"
#include "video.h"
#include <stdio.h>
#include <stdlib.h>

#define SPECIALES 2         // the intro video and the credits, at the head; the pictures come after
#define N_VUES (SPECIALES + 196)
#define COLONNES 6
#define PAR_PAGE (COLONNES * 4)
#define AIDE_IMAGES 240
#define FONDU (1 / 12.0f)   // from one picture to the next, per screen frame

enum { INFO_BARRE, INFO_CURSEUR, INFO_GAUCHE, INFO_DROITE, INFO_FERMEE, INFO_NOUVELLE };

static const char *const GENRES[3] = {"Loading picture", "Drawing", "Poster"};

static Planche titre, infos, feuilles[4], vue;
static int choix, ouverte, entiere, montree, lu, tenue, tenue_page, images, aide;  // montree: picture in memory, lu: being read; -1 = none
static float clarte;
static int debuts[5];  // first picture of each thumbnail sheet: those of the loading screens, then the others

static int avec_video;  // the disc can be made without the intro video

int galerie_charger(void)
{
    int bon = paquet_charger(PAQUET_ACTE, "galerie.pak") && planche_charger(&titre, "titregal.pln") && planche_charger(&infos, "infos.pln");
    for (int i = 0; i < 4; i++) {
        char nom[12];
        sprintf(nom, "vues%d.pln", i);
        bon = bon && planche_charger(&feuilles[i], nom);
        debuts[i + 1] = !i ? N_ATTENTES : bon ? debuts[i] + (int)feuilles[i].f->n_morceaux : 0;
    }
    ouverte = tenue = tenue_page = images = 0;
    entiere = 1;
    avec_video = video_presente("intro.m2v");
    montree = lu = -1;
    if (!bon)
        printf("ERROR: gallery\n");
    return bon;
}

static void recevoir(void)  // the requested picture has been read
{
    void *f = fichier_recu();
    aff_attendre();
    planche_liberer(&vue);
    montree = planche_ouvrir(&vue, f) ? lu : -2;  // -2: unreadable
    lu = -1;
}

void galerie_liberer(void)
{
    while (lu >= 0 && fichier_attendu())
        aff_attendre();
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

static int rang(int i) { return i < SPECIALES ? i : i - SPECIALES + 2; }  // among those that can be won
static int visible(int i) { return (i || avec_video) && progres_ouvert(G_IMAGE, rang(i)); }

static int a_noter;  // a picture marked NEW has been looked at: to be written to the card when leaving

static void demander(void)
{
    char nom[24];
    int n = choix - SPECIALES;
    if (n < debuts[1])
        sprintf(nom, "att%02d.pln", n);
    else
        sprintf(nom, "gal%03d.pln", n - debuts[1]);
    lu = choix;
    fichier_demander(nom);
}

static void aller(int k)
{
    int premiere = ouverte ? SPECIALES : 0, n = N_VUES - premiere;  // in full view, one only goes from picture to picture
    int sens = k < choix ? -1 : 1;
    do {
        choix = premiere + (k - premiere + n) % n;
        k = choix + sens;
    } while (ouverte && !visible(choix));
    bruit_jouer(BRUIT_CURSEUR);
}

static void plus_nouvelle(void)  // removes the NEW mark from the one being opened
{
    if (progres_nouvelle(rang(choix))) {
        progres_vue(rang(choix));
        a_noter = 1;
    }
}

int galerie_avancer(const Manette *m)
{
    images++;
    if (lu >= 0 && !fichier_attendu())
        recevoir();
    int page = manette_repete(m, &tenue_page, PAD_L1, PAD_R1);
    if (ouverte) {
        int pas = manette_repete(m, &tenue, PAD_LEFT | PAD_UP, PAD_RIGHT | PAD_DOWN);
        if (pas || page)
            aller(choix + pas + page);
        if (m->appuis & (entiere ? PAD_TRIANGLE : PAD_SQUARE)) {
            entiere ^= 1;
            bruit_jouer(BRUIT_OK);
        }
        aide = m->boutons ? AIDE_IMAGES : aide - (aide > 0);
        int bonne = montree == choix;
        clarte += bonne ? FONDU : -FONDU;  // the old one fades out while the next one is being read
        clarte = clarte < 0 ? 0 : clarte > 1 ? 1 : clarte;
        if (!bonne && lu < 0 && (clarte <= 0 || montree < 0) && !(montree == -2 && !pas && !page))
            demander();
        plus_nouvelle();
        if (m->appuis & (PAD_CROSS | PAD_CIRCLE)) {
            bruit_jouer(BRUIT_RETOUR);
            ouverte = 0;
        }
        return 0;
    }
    int x = manette_repete(m, &tenue, PAD_LEFT | PAD_UP, PAD_RIGHT | PAD_DOWN);
    if (x)
        aller(choix + (m->boutons & (PAD_UP | PAD_DOWN) ? x * COLONNES : x));
    if (page)
        aller(choix / PAR_PAGE + page < 0 ? N_VUES - 1 : choix + page * PAR_PAGE < N_VUES ? choix + page * PAR_PAGE :
              choix / PAR_PAGE < (N_VUES - 1) / PAR_PAGE ? N_VUES - 1 : 0);
    if (m->appuis & PAD_CIRCLE) {
        if (!visible(choix)) {
            bruit_jouer(BRUIT_RETOUR);
            return 0;
        }
        bruit_jouer(BRUIT_OK);
        if (choix < SPECIALES) {
            plus_nouvelle();
            return 2 + choix;
        }
        ouverte = 1;
        clarte = 0;
        aide = AIDE_IMAGES;
        if (montree == -2)
            montree = -1;
    }
    if (m->appuis & PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        if (a_noter)
            sauvegarde_ecrire();
        a_noter = 0;
        return 1;
    }
    return 0;
}

static void vignette(int i, float x, float y)
{
    int f = 0, n = rang(i);
    if (!visible(i)) {
        plan_image(&infos, INFO_FERMEE, x, y, 1, BLANC, 0);
        return;
    }
    if (i >= SPECIALES) {
        for (i -= SPECIALES; i >= debuts[f + 1]; f++)
            ;
        i += f ? -debuts[f] : 2;  // the first two thumbnails: the video and the credits
    }
    plan_image(&feuilles[f], i, x, y, 1, BLANC, 0);
    if (progres_nouvelle(n))
        plan_image(&infos, INFO_NOUVELLE, x - feuilles[f].m[i].l / 2.0f, y - feuilles[f].m[i].h / 2.0f, 1, BLANC, COIN);
}

void galerie_dessiner(Chaine *c)
{
    static const u8 AIDES[3] = {AIDE_BOUGER, AIDE_OK, AIDE_RETOUR};
    char texte[24];
    float s = images / 60.0f;
    plan_debut(c);
    if (ouverte) {
        plan_voile(0x80000000);
        if (montree >= 0 && entiere)
            plan_image(&vue, 0, 0, 0, 1, BLANC, COIN);
        else if (montree >= 0)
            plan_couvrir(&vue, 0, 0.5f);
        plan_voile((u32)((1 - clarte) * 128) << 24);
        if (montree == -2)
            fen_texte_centre(240, 130, BLANC, 0x80000000, "Not found");
        if (aide)  // in 16:9 the picture already fills the screen
            fen_aides(ecran_aspect < 1.5f ? 3 : 2, (u8[]){AIDE_CHANGER, AIDE_RETOUR, entiere ? AIDE_ZOOM : AIDE_DEZOOM});
        plan_fin();
        return;
    }
    plan_voile(0x80402008);
    plan_degrade(0, 480, 0x40603010, 0x40A07020);
    int page = choix / PAR_PAGE;
    plan_image(&infos, INFO_CURSEUR, 60 + 72 * (choix % COLONNES), 92 + 37 * (choix / COLONNES % 4), 1, opacite(0.6f + 0.4f * fen_pulsation(s, BATTEMENT)), 0);
    for (int i = page * PAR_PAGE; i < (page + 1) * PAR_PAGE && i < N_VUES; i++)
        vignette(i, 60 + 72 * (i % COLONNES), 92 + 37 * (i / COLONNES % 4));
    plan_image(&infos, INFO_GAUCHE, 13, 148, 1, opacite(0.4f + 0.6f * fen_pulsation(s, BATTEMENT)), 0);
    plan_image(&infos, INFO_DROITE, 467, 148, 1, opacite(0.4f + 0.6f * fen_pulsation(s, BATTEMENT)), 0);
    for (int i = 0; i < 4; i++)  // these pieces are already in place on their sheet, which is 32 pixels wider
        plan_image(&titre, i, titre.m[i].x - 32, titre.m[i].y, 1, BLANC, COIN | EN_HAUT);
    plan_image(&infos, INFO_BARRE, 10, 226, 1, BLANC, COIN);
    int n = choix - SPECIALES;
    if (n >= 0)
        sprintf(texte, "Image %d", n + 1);
    fen_texte(22, 229, BLANC, 0x80000000, !visible(choix) ? FERME : choix == 0 ? "Intro video" : n < 0 ? "Credits" : texte);
    sprintf(texte, "%d/%d", page + 1, (N_VUES - 1) / PAR_PAGE + 1);
    fen_texte_centre(240, 229, BLANC, 0x80000000, texte);
    fen_texte(287, 229, BLANC, 0x80000000, n < 0 ? "Video" : GENRES[n < N_ATTENTES ? 0 : SPECIALES + n < tables->gains.poster + tables->gains.poster_image ? 1 : 2]);
    fen_aides(3, AIDES);
    plan_fin();
}
