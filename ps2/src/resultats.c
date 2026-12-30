// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "resultats.h"
#include "fenetre.h"
#include "habillage.h"
#include "notes.h"
#include "partie.h"
#include "son.h"
#include "tables.h"
#include <string.h>

// pieces of menu_result
enum { ENTETE, PIED, BOUTON, BOUTON_LUEUR, RANGS, GRANDS = 14, NIVEAUX = 24, BANDE = 27, REUSSI, RATE, ETOILE, ETOILE_VIDE, PETITS };
enum { COMBO = 5, CHANCE, POINTS, LIGNES };     // after the five judgements
#define PAS 2         // frames per step of the count: the original draws thirty a second
#define ARRIVEE 34    // frames from the start of the rank to CLEAR: it slides for half a second, and the original notices it a little late
#define AVANCE 2      // CLEAR and the buttons are already that far in their beat when they appear

static Planche feuille, cadre, cadre_dlc;
static struct {
    int valeurs[LIGNES], niveau, etoiles, rang;
    int n, total;     // frames elapsed, and length of the count, in steps
    int fini;         // frames since the end of the count, -1 before
    int allume;       // frames since the buttons are lit
    int choix;
} r;

static int absente(int i) { return r.niveau == 4 && i == CHANCE; }      // no Chance Time in the PSP's editor: its line takes no time either

int resultats_charger(void)
{
    return planche_charger(&feuille, "resultat.pln") && planche_charger(&cadre, "resfond.pln");
}

// The count changes one digit at a time, units first.
// Steps needed to show `v` completely; or, if restant >= 0, the digits visible after that number of steps
static int decompte(int v, int restant, int *chiffres, int *n)
{
    int images = 0;
    *n = 0;
    do {
        int d = v % 10;
        if (restant < 0 || restant >= images)
            chiffres[(*n)++] = restant < 0 || restant - images > d ? d : restant - images;
        images += d + 2;
    } while ((v /= 10) > 0);
    return images;
}

void resultats_debut(int niveau, int etoiles, int rang)
{
    const int *k = partie.compte;
    int bidon[9], b;
    memset(&r, 0, sizeof r);
    int v[LIGNES] = {k[COOL] + k[4], k[FINE] + k[5], k[SAFE] + k[6], k[SAD] + k[7], k[WORST], [COMBO] = partie.combo_max, [CHANCE] = partie.chance_points, [POINTS] = partie.score};
    memcpy(r.valeurs, v, sizeof v);
    r.niveau = niveau;
    r.etoiles = etoiles;
    r.rang = rang;
    r.fini = -1;
    for (int i = 0; i < LIGNES; i++)
        r.total += absente(i) ? 0 : decompte(v[i], -1, bidon, &b);
    if (niveau == 4)
        planche_charger(&cadre_dlc, "cadre.pln");       // in the pack of the level
}

void resultats_image(void)
{
    r.fini += r.fini >= 0;
    r.allume += r.allume > 0;
}

int resultats_avancer(const Manette *m, int allumes)
{
    if (r.fini < 0) {
        r.n++;
        if (r.n >= r.total * PAS || m->boutons & PAD_CIRCLE || m->appuis & PAD_CROSS) {
            for (int i = 0; i < 3 && r.n + i * PAS <= r.total * PAS; i++)    // the steps that are left, all at once
                bruit_jouer(BRUIT_COMPTE);
            r.fini = 0;
            bruit_jouer(r.rang < 3 ? BRUIT_RANG : BRUIT_BON_RANG);
        } else if (r.n % PAS == 0)
            bruit_jouer(BRUIT_COMPTE);
        return RES_COMPTE;
    }
    if (++r.fini < ARRIVEE)
        return RES_COMPTE;
    if (!allumes)
        return RES_RIEN;
    r.allume++;
    if (m->appuis & (PAD_LEFT | PAD_RIGHT)) {
        r.choix ^= 1;
        bruit_jouer(BRUIT_CURSEUR);
    } else if (m->appuis & PAD_CIRCLE) {
        bruit_jouer(BRUIT_OK);
        return r.choix ? RES_QUITTER : RES_REJOUER;
    }
    return RES_RIEN;
}

static void nombres(void)
{
    const TablesResultats *l = &tables->resultats;
    int reste = r.fini < 0 ? r.n / PAS - 1 : 1 << 20;     // the table is empty for one step
    for (int i = 0; i < LIGNES && reste >= 0; i++) {
        if (absente(i))
            continue;
        int c[9], n, grand = i == POINTS;
        int images = decompte(r.valeurs[i], reste, c, &n);
        float pas = grand ? l->grands_pas : l->petits_pas, y = l->nombres.y + l->lignes_pas * i + (grand ? l->grands_bas : 0);
        for (int k = 0; k < n; k++)
            plan_image(&feuille, (grand ? GRANDS : PETITS) + c[k], l->nombres.x - pas * k, y, 1, BLANC, COIN);
        reste -= images;
    }
}

void resultats_dessiner(void)
{
    const char *const CHOIX[2] = {hab_texte(T_RESULTATS), hab_texte(T_RESULTATS + 1)};
    const TablesResultats *l = &tables->resultats;
    plan_image(&feuille, ENTETE, 0, 0, 1, BLANC, COIN | EN_HAUT);
    plan_etendre(&feuille, ENTETE, 0, BLANC, EN_HAUT);
    plan_poser(&feuille, PIED, l->pied, BLANC, COIN | EN_BAS);
    plan_poser(r.niveau == 4 ? &cadre_dlc : &cadre, 0, l->cadre, BLANC, COIN);
    if (r.niveau < 3)
        plan_poser(&feuille, NIVEAUX + r.niveau, l->niveau, BLANC, 0);
    else if (r.niveau == 3)
        fen_texte(l->niveau.x - feuille.m[NIVEAUX].l / 2.0f, l->niveau.y - 6.5f, BLANC, 0x80000000, "MY LEVEL");
    for (int i = 0; i < 5 && r.niveau < 4; i++)
        plan_image(&feuille, i < r.etoiles ? ETOILE : ETOILE_VIDE, l->etoiles.x + l->etoiles_pas * i, l->etoiles.y, 1, BLANC, 0);
    for (int i = 5; i < r.etoiles; i++)
        plan_image(&feuille, ETOILE, l->etoiles.x - l->etoiles_pas * (i - 4), l->etoiles.y, 1, BLANC, 0);
    const char *titre = partie_titre();
    float large = plan_largeur(&fen_police, titre), place = 480 - l->cadre.x - l->titre.x;  // a title that is too long is squeezed on its line
    float e = large > place ? place / large : 1, y = l->titre.y + 6 * (1 - e);
    plan_texte(&fen_police, l->titre.x + 1, y + 1, e, 0x80000000, EN_HAUT, titre);
    plan_texte(&fen_police, l->titre.x, y, e, BLANC, EN_HAUT, titre);
    nombres();
    int choisi = r.allume ? r.choix : -1;
    if (choisi >= 0) {
        Lieu bouton = {l->bouton.x + l->boutons_pas * r.choix, l->bouton.y};
        plan_poser(&feuille, BOUTON, bouton, BLANC, EN_BAS);
        plan_poser(&feuille, BOUTON_LUEUR, bouton, opacite(1 - fen_pulsation((r.allume + AVANCE - 1) / 60.0f, 1)), EN_BAS);
    }
    for (int i = 0; i < 2; i++) {
        if (i == choisi)
            plan_texte(&fen_police, l->choix[i].x + 1, l->choix[i].y + 1, 1, 0x80000000, EN_BAS, CHOIX[i]);
        plan_texte(&fen_police, l->choix[i].x, l->choix[i].y, 1, BLANC, EN_BAS, CHOIX[i]);
    }
    if (r.fini < 0)
        return;
    float s = r.fini / 60.0f, duree = tables->rythme.rang, a = s < duree ? s / duree : 1;
    plan_image(&feuille, RANGS + 2 * r.rang, l->rang_debut.x + (l->rang.x - l->rang_debut.x) * a, l->rang_debut.y + (l->rang.y - l->rang_debut.y) * a, 1,
               opacite(a), 0);
    if (r.fini < ARRIVEE)
        return;
    s -= (ARRIVEE - AVANCE) / 60.0f;
    plan_poser(&feuille, RANGS + 2 * r.rang + 1, l->rang, opacite(1 - fen_pulsation(s, 1)), 0);
    plan_poser(&feuille, BANDE, l->bande, BLANC, 0);
    plan_poser(&feuille, r.rang > 1 ? REUSSI : RATE, l->bande, opacite(1 - 0.5f * fen_pulsation(s, 1)), 0);
}
