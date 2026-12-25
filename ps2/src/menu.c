// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "menu.h"
#include "camera.h"
#include "fenetre.h"
#include "fichiers.h"
#include "options.h"
#include "progres.h"
#include "records.h"
#include "sauvegarde.h"
#include "scene.h"
#include "son.h"
#include "tables.h"
#include <stdio.h>
#include <string.h>

#define N_MAX (N_CHANSONS + N_PERSO)
enum { PRESSER = 6, PRESSER_2, LOGO };                                         // title
enum { INFOS, CADRE_VIGNETTE = 4, VICTOIRE = 6, COURONNE, ETOILE, FENETRE_VIGNETTE, CHOISI = 11, CHOISI_LUEUR, AUTRE };  // menu_common

const char *const NIVEAUX[3] = {"EASY", "NORMAL", "HARD"};

static Scene decor;
static Planche titre, fond, libre, vignettes[2], a_moi, absente;  // a_moi: thumbnails of the added songs
static Chanson chansons[N_MAX];
static int n_chansons;
static int images;                 // since entering the screen
static Liste liste;
static int niveau, reglage;        // reglage: 1 while choosing the level
static int spectacle, editeur;     // MENU_SPECTACLE, MENU_EDITEUR
static int action;                 // of the editor: A_JOUER...
enum { A_JOUER, A_ECRIRE, A_EFFACER, A_CERTAIN };

int menu_charger(void)
{
    ListeFichier *l = fichier_charger("chansons.dat", NULL);
    if (!l || memcmp(l->magie, "LST1", 4))
        return 0;
    const TitreFichier *t = DANS(l, l->titres, TitreFichier);
    n_chansons = l->n < N_MAX ? l->n : N_MAX;
    for (int i = 0; i < n_chansons; i++)
        chansons[i] = (Chanson){t[i].numero, t[i].tempo, {t[i].etoiles[0], t[i].etoiles[1], t[i].etoiles[2]}, t[i].costume - 1, DANS(l, t[i].titre, char)};
    return scene_charger(&decor, "titre.scn") && planche_charger(&titre, "titre.pln") && planche_charger(&fond, "fond.pln") &&
           planche_charger(&libre, "libre.pln") && planche_charger(&vignettes[0], "vignette.pln") && planche_charger(&vignettes[1], "vignette2.pln") &&
           (!fichier_present("vignette3.pln", NULL) || planche_charger(&a_moi, "vignette3.pln")) && planche_charger(&absente, "absente.pln");
}

const Chanson *menu_chanson(int numero)
{
    for (int i = 0; i < n_chansons; i++)
        if (chansons[i].numero == numero)
            return &chansons[i];
    return &chansons[0];
}

int menu_costume(int numero)
{
    int c = menu_chanson(numero)->costume;
    if (c >= COSTUME_CONSEILLE)  // the costume of this song, as long as the player has not chosen one other than the original
        return options.costume ? progres_costume() : c - COSTUME_CONSEILLE;
    return c < 0 ? progres_costume() : c;
}

int menu_numero(void) { return chansons[liste.choix].numero; }
int menu_niveau(void) { return niveau; }
int menu_ecrire(void) { return action != A_JOUER; }

// ---- title screen ----
void titre_debut(void) { images = 0; }

int titre_avancer(const Manette *m)
{
    images++;
    if (images > 30 && m->appuis & (PAD_START | PAD_CIRCLE)) {
        bruit_jouer(BRUIT_OK);
        return MENU_SUITE;
    }
    return MENU_RIEN;
}

static void decor_titre(Chaine *c)
{
    Mat4 m, vp;
    float t = images / 60.0f, d = decor.f->duree;
    const CameraFichier *cam = decor.f->n_cameras ? scene_camera(&decor, decor.cameras[0].numero, d > 0 ? fmodf(t, d) : t, m) : NULL;
    if (cam)
        camera_matrice(vp, m, cam->fov * 0.017453293f, cam->pres, cam->loin);
    else {
        camera_regard(m, (float[]){0, 4, 14}, (float[]){0, 4, 0}, 0);
        camera_matrice(vp, m, FOV_JEU, PRES_JEU, LOIN_JEU);
    }
    scene_ecran(c);
    scene_oeil(m);
    aff_test(c, TEST_SANS_ALPHA);
    scene_dessiner(&decor, c, vp, &(Dessin){-1, d > 0 ? fmodf(t, d) : t, NULL, NULL, 1});
    scene_transparents(c);
}

void titre_dessiner(Chaine *c, int logo, int invite)
{
    decor_titre(c);
    plan_debut(c);
    if (logo)
        plan_poser(&titre, LOGO, tables->menu.logo, BLANC, 0);
    if (invite)
        plan_poser(&titre, images / 30 & 1 ? PRESSER_2 : PRESSER, tables->menu.presser, BLANC, EN_BAS);
    plan_fin();
}

// ---- song selection ----
static int ouverte(int i) { return chansons[i].numero > PERSO || progres_ouvert(spectacle ? G_CLIP : G_CHANSON, chansons[i].numero - 1); }
static const char *titre_de(int i) { return ouverte(i) ? chansons[i].titre : FERME; }
static int niveau_ouvert(int n)
{
    int k = chansons[liste.choix].numero;
    return n < 2 || k > PERSO || progres_ouvert(G_DIFFICILE, k - 1);
}

void menu_debut(int numero, int n, int mode)
{
    images = reglage = 0;
    spectacle = mode == MENU_SPECTACLE;
    editeur = mode == MENU_EDITEUR;
    niveau = n;
    int choix = 0;
    for (int i = 0; i < n_chansons; i++)
        if (chansons[i].numero == numero)
            choix = i;
    for (int i = 0; i < n_chansons && !ouverte(choix); i++)
        if (ouverte(i))
            choix = i;
    liste_debut(&liste, n_chansons, choix, titre_de);
}

int menu_avancer(const Manette *m)
{
    images++;
    liste_defiler(&liste);
    if (reglage && editeur) {
        int n = action + (m->appuis & PAD_LEFT ? -1 : m->appuis & PAD_RIGHT ? 1 : 0);
        n = action == A_CERTAIN && m->appuis & (PAD_LEFT | PAD_RIGHT) ? A_ECRIRE : n;
        if (n != action && n >= A_JOUER && n <= A_EFFACER) {
            action = n;
            bruit_jouer(BRUIT_CURSEUR);
        }
        if (m->appuis & PAD_CROSS) {
            reglage = 0;
            bruit_jouer(BRUIT_RETOUR);
        } else if (m->appuis & (PAD_CIRCLE | PAD_START)) {
            bruit_jouer(BRUIT_OK);
            if (action < A_EFFACER)
                return MENU_SUITE;
            if (action++ == A_CERTAIN) {
                sauvegarde_niveau_effacer(menu_numero());
                reglage = 0;
            }
        }
        return MENU_RIEN;
    }
    if (reglage) {
        int n = niveau + (m->appuis & PAD_LEFT ? -1 : m->appuis & PAD_RIGHT ? 1 : 0);
        if (n != niveau && n >= 0 && n < 3 && niveau_ouvert(n)) {
            niveau = n;
            bruit_jouer(BRUIT_CURSEUR);
        }
        if (m->appuis & PAD_CROSS) {
            reglage = 0;
            bruit_jouer(BRUIT_RETOUR);
        } else if (m->appuis & (PAD_CIRCLE | PAD_START)) {
            bruit_jouer(BRUIT_OK);
            return MENU_SUITE;
        }
        return MENU_RIEN;
    }
    liste_avancer(&liste, m);
    if (m->appuis & (PAD_CIRCLE | PAD_START)) {
        if (!ouverte(liste.choix)) {
            bruit_jouer(BRUIT_RETOUR);
            return MENU_RIEN;
        }
        action = A_ECRIRE;
        if (spectacle || (editeur && !sauvegarde_niveau_existe(menu_numero()))) {
            bruit_jouer(BRUIT_OK);
            return MENU_SUITE;
        }
        reglage = 1;
        if (!niveau_ouvert(niveau))
            niveau = 1;
        images = 0;
        bruit_jouer(BRUIT_OK);
    } else if (m->appuis & PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        return MENU_RETOUR;
    } else if (m->appuis & PAD_SQUARE) {
        bruit_jouer(BRUIT_OK);
        return MENU_COSTUME;
    }
    return MENU_RIEN;
}

static void boutons(int choisi, const char *const *noms, int fermes)
{
    const TablesMenu *l = &tables->menu;
    for (int i = 0; i < 3; i++) {
        plan_image(&libre, i == choisi ? CHOISI : AUTRE, l->boutons_x[i], l->boutons_y, 1, opacite(fermes >> i & 1 ? 0.4f : 1), COIN);
        if (i == choisi)
            plan_image(&libre, CHOISI_LUEUR, l->boutons_x[i], l->boutons_y, 1, opacite(fen_pulsation(images / 60.0f, BATTEMENT)), COIN);
    }
    for (int i = 0; i < 3; i++)
        fen_texte_centre(l->noms_x[i], l->noms_y, BLANC, i == choisi ? 0x80000000 : 0, fermes >> i & 1 ? FERME : noms[i]);
}

static void morceau(int n) { plan_poser(&libre, n, tables->menu.panneau[n], BLANC, COIN); }

static void panneau(void)
{
    const float milieu = tables->menu.milieu;
    const Lieu image = tables->menu.vignette;
    const Chanson *k = &chansons[liste.choix];
    const Record *r = &records_de(k->numero)[niveau];
    int rang = records_rang(k->numero, reglage ? niveau : -1), n = 0;
    char lignes[4][40];
    morceau(INFOS);
    morceau(CADRE_VIGNETTE);  // its glow goes under the picture
    if (!ouverte(liste.choix)) {
        plan_poser(&absente, 0, image, BLANC, COIN);
        fen_texte_centre(milieu, 156, BLANC, 0x80000000, "Still locked");
        fen_texte_centre(milieu, 174, BLANC, 0x80000000, spectacle ? "Finish this song first." : "Finish other songs first.");
        return;
    }
    if (k->numero > PERSO)
        plan_poser(&a_moi, k->numero - PERSO - 1, image, BLANC, COIN);
    else
        plan_poser(&vignettes[k->numero > 32], (k->numero - 1) % 32, image, BLANC, COIN);
    if (rang >= 2)
        morceau(ETOILE);
    if (rang >= 3)
        morceau(VICTOIRE);
    if (rang == 4)
        morceau(COURONNE);
    sprintf(lignes[n++], "%d BPM", k->tempo);
    if (editeur)
        strcpy(lignes[n++], !sauvegarde_niveau_existe(k->numero) ? "No level yet: write it!" :
                            sauvegarde_niveau_illisible() == k->numero ? "This level can't be read!" : "You wrote a level.");
    if (reglage && !editeur)
        sprintf(lignes[n++], "Best: %d", (int)r->score);
    for (int i = 0; i < 3 && !spectacle && !editeur; i++) {
        if (reglage && i != niveau)
            continue;
        char *p = lignes[n];
        if (!reglage)
            p += sprintf(p, "%-7s", NIVEAUX[i]);
        for (int j = 0; j < 7 && (j < 5 || j < k->etoiles[i]); j++)
            *p++ = j < k->etoiles[i] ? 129 : 128;  // full or empty star
        *p = 0;
        if (!niveau_ouvert(i))
            strcpy(p - (k->etoiles[i] > 5 ? k->etoiles[i] : 5), FERME);
        n++;
    }
    for (int i = 0; i < n; i++) {  // each line is centered, but the three levels start from the edge of the first one: their stars line up
        float large = plan_largeur(&fen_police, lignes[i && !reglage ? 1 : i]);
        fen_texte((int)(milieu - large / 2), 170 + 17 * i - 8.5f * (n - 1), BLANC, 0x80000000, lignes[i]);
    }
    if (!reglage)
        return;
    if (editeur)
        boutons(action > A_EFFACER ? A_EFFACER : action, (const char *[]){"PLAY", "EDIT", action == A_CERTAIN ? "SURE?" : "DELETE"}, 0);
    else
        boutons(niveau, NIVEAUX, (niveau_ouvert(0) ? 0 : 1) | (niveau_ouvert(1) ? 0 : 2) | (niveau_ouvert(2) ? 0 : 4));
}

void menu_dessiner(Chaine *c)
{
    plan_debut(c);
    plan_couvrir(&fond, 0, 1);
    plan_degrade(0, 300, 0x58401000, 0x00401000);
    liste_dessiner(&liste, spectacle ? "Watch clips" : editeur ? "Level Editor" : "Play", reglage);
    panneau();
    fen_aide(reglage ? AIDE_CHANGER : AIDE_BOUGER);
    if (!reglage) {  // square: costume
        plan_boite_vide(225, 257, 10, 10, 0x80908000, EN_BAS);
        plan_texte(&fen_police, 238, 256, 1, 0x80343434, EN_BAS, ":Costume");
    }
    plan_fin();
}
