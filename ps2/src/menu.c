// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "menu.h"
#include "camera.h"
#include "habillage.h"
#include "fichiers.h"
#include "options.h"
#include "progres.h"
#include "records.h"
#include "scene.h"
#include "son.h"
#include "tables.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { NOUVELLE, CHARGER = 2, PRESSER = 6, DROITS, LOGO };        // title
enum { L_NOUVELLE = 19, L_CHARGER };                             // places

static Scene decor, danse;         // the background, and what Miku does in front of it
static Planche titre;
static Chanson chansons[N_CHANSONS_MAX];
static int n_chansons;
static const DlcFichier *dlc;      // NULL: the disc has none
static int images, depart_decor;   // since entering the screen; when the background started
static int etape, choix;           // of the title: 0 PRESS START, 1 the menu

int menu_charger(void)
{
    ListeFichier *l = fichier_charger("chansons.dat", NULL);
    if (!l || memcmp(l->magie, "LST1", 4))
        return 0;
    const TitreFichier *t = DANS(l, l->titres, TitreFichier);
    n_chansons = l->n < N_CHANSONS_MAX ? l->n : N_CHANSONS_MAX;
    for (int i = 0; i < n_chansons; i++)
        chansons[i] = (Chanson){t[i].numero, t[i].tempo, {t[i].etoiles[0], t[i].etoiles[1], t[i].etoiles[2]}, t[i].costume - 1, DANS(l, t[i].titre, char)};
    dlc = fichier_present("dlc.dat", NULL);
    if (dlc && memcmp(dlc->magie, "DLC1", 4))
        return 0;
    return scene_charger(&decor, "titre.scn") && planche_charger(&titre, "titre.pln");
}

int menu_nombre(void) { return n_chansons; }
const Chanson *menu_rang(int i) { return &chansons[i]; }

const Chanson *menu_chanson(int numero)
{
    for (int i = 0; i < n_chansons; i++)
        if (chansons[i].numero == numero)
            return &chansons[i];
    return &chansons[0];
}

const DlcFiche *menu_dlc(int numero) { return DANS(dlc, dlc->fiches, DlcFiche) + numero - DLC - 1; }
const char *menu_edition(int numero) { return DANS(dlc, menu_dlc(numero)->edition, char); }

int menu_costume(int numero)
{
    int c = menu_chanson(numero)->costume;
    if (c >= COSTUME_CONSEILLE)  // the costume of this song, as long as the player has not chosen one other than the original
        return options.costume ? progres_costume() : c - COSTUME_CONSEILLE;
    return c < 0 ? progres_costume() : c;
}

// ---- title screen ----
// One of the five things Miku does there: the first one at power-on, then at random, the last one being rare
void titre_debut(void)
{
    static int deja;
    char nom[16];
    int k = !deja ? 0 : rand() % 25 == 0 ? 4 : rand() % 4;
    deja = 1;
    titre_fermer();
    sprintf(nom, "titre%d.scn", k + 1);
    scene_charger(&danse, nom);
    images = etape = depart_decor = 0;
    choix = 1;
}

void titre_fermer(void)
{
    if (!danse.f)
        return;
    aff_attendre();
    scene_liberer(&danse);
}

int titre_avancer(const Manette *m)
{
    images++;
    if (!etape) {
        if (images <= 30 || !(m->appuis & (PAD_START | PAD_CIRCLE)))
            return TITRE_RIEN;
        bruit_jouer(BRUIT_TITRE);
        etape = choix = 1;
        return TITRE_BOUGE;
    }
    if (m->appuis & (PAD_CIRCLE | PAD_START)) {   // one thing at a time; only the first button on the PSP, but PRESS START makes people press START again
        bruit_jouer(BRUIT_TITRE);
        return choix ? TITRE_CHARGER : TITRE_NOUVEAU;
    }
    if (m->appuis & PAD_CROSS)
        etape = 0;
    else if (m->appuis & (PAD_UP | PAD_DOWN)) {
        choix ^= 1;
        bruit_jouer(BRUIT_CURSEUR);
    }
    return TITRE_BOUGE;
}

void titre_image(void) { images++; }
void titre_reprendre(void) { depart_decor = images; }

static void decor_titre(Chaine *c)
{
    Mat4 m, vp;
    float t = (images - depart_decor) / 60.0f, d = decor.f->duree;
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
    t = images / 60.0f;
    if (danse.f)
        scene_dessiner(&danse, c, vp, &(Dessin){-1, danse.f->duree > 0 ? fmodf(t, danse.f->duree) : t, NULL, NULL, 1});
    scene_transparents(c);
}

void titre_dessiner(Chaine *c, int devant)
{
    const Lieu *l = hab_donnees->lieux;
    decor_titre(c);
    if (!devant)
        return;
    plan_debut(c);
    plan_poser(&titre, LOGO, tables->menu.logo, BLANC, 0);
    plan_poser(&titre, etape ? DROITS : PRESSER, tables->menu.presser, BLANC, EN_BAS);
    if (etape) {
        plan_poser(&titre, NOUVELLE + 1, l[L_NOUVELLE], BLANC, EN_BAS);
        plan_poser(&titre, CHARGER + 1, l[L_CHARGER], BLANC, EN_BAS);
        plan_poser(&titre, choix ? CHARGER : NOUVELLE, l[choix ? L_CHARGER : L_NOUVELLE], BLANC, EN_BAS);
    }
    plan_fin();
}
