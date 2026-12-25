// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "costume.h"
#include "fenetre.h"
#include "fichiers.h"
#include "options.h"
#include "progres.h"
#include "pv.h"
#include "son.h"
#include <graph.h>
#include <stdio.h>
#include <string.h>

#define ATTENTE 15  // frames without moving before reading the chosen costume

typedef struct {
    char magie[4];  // COS2
    u32 n;
    char noms[N_COSTUMES][48];
} NomsFichier;

static const NomsFichier *noms;
static Liste liste;
static int present = -1, lu = -1, mauvais = -1;  // in the pack; being read; unreadable
static int images, immobile, montre;             // montre: frames since the mannequin appeared, 0 = absent
static int a_la_main;                            // the player turned it by hand
static float angle;

const char *costume_nom(int n)
{
    if (!noms)
        noms = fichier_charger("costumes.dat", NULL);
    return noms->noms[n];
}

static const char *nom(int i) { return progres_ouvert(G_COSTUME, i) ? costume_nom(i) : FERME; }

static const char *fichier(int n)
{
    static char s[16];
    sprintf(s, "cost%02d.pak", n);
    return s;
}

static void recevoir(void)
{
    paquet_poser(PAQUET_COSTUME, fichier_recu());
    present = fichier_present("corps.mdl", NULL) ? lu : -1;
    if (present < 0)
        mauvais = lu;
    lu = -1;
}

int costume_installer(int n)
{
    if (lu >= 0) {
        aff_attendre();  // graph_wait_vsync also clears the end-of-frame event
        while (fichier_attendu())
            graph_wait_vsync();
        recevoir();
    }
    if (present != n)
        present = paquet_charger(PAQUET_COSTUME, fichier(n)) ? n : -1;
    return present == n;
}

void costume_debut(void)
{
    liste_debut(&liste, N_COSTUMES, progres_costume(), nom);
    images = a_la_main = 0;
    immobile = ATTENTE;
    angle = 0;
    montre = lu < 0 && present >= 0 && pv_mannequin(1);
}

void costume_fin(void) { pv_mannequin(0); }

int costume_avancer(const Manette *m)
{
    images++;
    liste_defiler(&liste);
    immobile = liste_avancer(&liste, m) ? 0 : immobile + 1;
    if (lu >= 0 && !fichier_attendu()) {
        pv_mannequin(0);
        recevoir();
        montre = present >= 0 && pv_mannequin(1);
        if (!a_la_main)
            angle = 0;
    }
    int ferme = !progres_ouvert(G_COSTUME, liste.choix);
    if (ferme && montre) {
        pv_mannequin(0);
        montre = 0;
    } else if (!ferme && !montre && lu < 0 && present == liste.choix)
        montre = pv_mannequin(1);
    if (!ferme && lu < 0 && liste.choix != present && liste.choix != mauvais && immobile >= ATTENTE) {
        lu = liste.choix;
        fichier_demander(fichier(lu));
    }
    float v = (m->boutons & PAD_RIGHT ? 1 : m->boutons & PAD_LEFT ? -1 : 0) + m->dx;
    if (v > 0.2f || v < -0.2f) {
        angle += v * 0.05f;
        a_la_main = 1;
    } else if (montre && ++montre > 90 && !a_la_main)
        angle += 0.012f;  // one turn in 9 seconds
    if (m->appuis & (PAD_CIRCLE | PAD_START) && ferme)
        bruit_jouer(BRUIT_RETOUR);
    else if (m->appuis & (PAD_CIRCLE | PAD_START)) {
        options.costume = liste.choix;
        bruit_jouer(BRUIT_OK);
        return 1;
    }
    if (m->appuis & PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        return 1;
    }
    return 0;
}

void costume_dessiner(Chaine *c)
{
    pv_mannequin_dessiner(c, images * (SECONDE / 60), angle);
    plan_debut(c);
    plan_degrade(0, 300, 0x60401000, 0x00401000);
    liste_dessiner(&liste, "Costume", 0);
    char a[64], b[40];
    if (!progres_ouvert(G_COSTUME, liste.choix)) {
        fen_texte_centre(375, 118, BLANC, 0x80000000, "Not obtained yet.");
        if (progres_condition(liste.choix, a, b)) {
            fen_texte_centre(375, 142, BLANC, 0x80000000, a);
            fen_texte_centre(375, 158, BLANC, 0x80000000, b);
        }
    } else if (lu >= 0 || !montre)
        fen_texte_centre(432, 228, BLANC, 0x80000000, liste.choix == mauvais ? "Not found" : "Loading...");
    fen_aide(AIDE_BOUGER);
    plan_fin();
}
