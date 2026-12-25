// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "resultats.h"
#include "fenetre.h"
#include "notes.h"
#include "partie.h"
#include "son.h"
#include "tables.h"
#include <string.h>

// pieces of menu_result
enum { ENTETE, PIED, BOUTON, BOUTON_LUEUR, RANGS, GRANDS = 14, NIVEAUX = 24, BANDE = 27, REUSSI, RATE, ETOILE, ETOILE_VIDE, PETITS };
#define LIGNES 8

static Planche feuille, cadre;
static struct {
    int valeurs[LIGNES], niveau, etoiles, rang;
    int n, total;     // frames elapsed, and length of the count
    int fini;         // frames since the end of the count, -1 before
    int choix;
} r;

int resultats_charger(void)
{
    return planche_charger(&feuille, "resultat.pln") && planche_charger(&cadre, "resfond.pln");
}

// The count changes one digit at a time, units first, by one step per frame.
// Frames needed to show `v` completely; or, if restant >= 0, the digits visible after that number of frames
static int decompte(int v, int restant, int *chiffres, int *n)
{
    int images = 0;
    *n = 0;
    do {
        int d = v % 10;
        if (restant < 0 || restant >= images)
            chiffres[(*n)++] = restant < 0 || restant - images > d ? d : restant - images;
        images += d + 1;
    } while ((v /= 10) > 0);
    return images;
}

void resultats_debut(int niveau, int etoiles, int rang)
{
    const int *k = partie.compte;
    int bidon[9], b;
    memset(&r, 0, sizeof r);
    int v[LIGNES] = {k[COOL] + k[4], k[FINE] + k[5], k[SAFE] + k[6], k[SAD] + k[7], k[WORST], partie.combo_max, partie.chance_points, partie.score};
    memcpy(r.valeurs, v, sizeof v);
    r.niveau = niveau;
    r.etoiles = etoiles;
    r.rang = rang;
    r.fini = -1;
    for (int i = 0; i < LIGNES; i++)
        r.total += decompte(v[i], -1, bidon, &b);
}

int resultats_avancer(const Manette *m)
{
    r.n++;
    if (r.fini < 0) {
        if (r.n >= r.total || m->boutons & PAD_CIRCLE || m->appuis & PAD_CROSS) {
            r.fini = 0;
            r.n = 0;
            bruit_jouer(r.rang < 3 ? BRUIT_RANG : BRUIT_BON_RANG);
        } else if (!(r.n & 1))
            bruit_jouer(BRUIT_COMPTE);
        return RES_RIEN;
    }
    if (++r.fini < (int)(tables->rythme.rang * 60 + 0.5f))
        return RES_RIEN;
    if (m->appuis & (PAD_LEFT | PAD_RIGHT)) {
        r.choix ^= 1;
        bruit_jouer(BRUIT_CURSEUR);
    }
    if (m->appuis & (PAD_CIRCLE | PAD_START)) {
        bruit_jouer(BRUIT_OK);
        return r.choix ? RES_QUITTER : RES_REJOUER;
    }
    return RES_RIEN;
}

static void nombres(void)
{
    const TablesResultats *l = &tables->resultats;
    int reste = r.fini < 0 ? r.n : 1 << 20;
    for (int i = 0; i < LIGNES && reste >= 0; i++) {
        int c[9], n, grand = i == LIGNES - 1;
        int images = decompte(r.valeurs[i], reste, c, &n);
        float pas = grand ? l->grands_pas : l->petits_pas, y = l->nombres.y + l->lignes_pas * i + (grand ? l->grands_bas : 0);
        for (int k = 0; k < n; k++)
            plan_image(&feuille, (grand ? GRANDS : PETITS) + c[k], l->nombres.x - pas * k, y, 1, BLANC, COIN);
        reste -= images;
    }
}

void resultats_dessiner(void)
{
    static const char *const CHOIX[2] = {"Again", "Songs"};
    const TablesResultats *l = &tables->resultats;
    plan_image(&feuille, ENTETE, 0, 0, 1, BLANC, COIN | EN_HAUT);
    plan_etendre(&feuille, ENTETE, 0, BLANC, EN_HAUT);
    plan_poser(&feuille, PIED, l->pied, BLANC, COIN | EN_BAS);
    plan_poser(&cadre, 0, l->cadre, BLANC, COIN);
    if (r.niveau < 3)
        plan_poser(&feuille, NIVEAUX + r.niveau, l->niveau, BLANC, 0);
    else
        fen_texte(l->niveau.x - feuille.m[NIVEAUX].l / 2.0f, l->niveau.y - 6.5f, BLANC, 0x80000000, "MY LEVEL");
    for (int i = 0; i < 5; i++)
        plan_image(&feuille, i < r.etoiles ? ETOILE : ETOILE_VIDE, l->etoiles.x + l->etoiles_pas * i, l->etoiles.y, 1, BLANC, 0);
    for (int i = 5; i < r.etoiles; i++)
        plan_image(&feuille, ETOILE, l->etoiles.x - l->etoiles_pas * (i - 4), l->etoiles.y, 1, BLANC, 0);
    const char *titre = partie_titre();
    float large = plan_largeur(&fen_police, titre), place = 480 - l->cadre.x - l->titre.x;  // a title that is too long is squeezed on its line
    float e = large > place ? place / large : 1, y = l->titre.y + 6 * (1 - e);
    plan_texte(&fen_police, l->titre.x + 1, y + 1, e, 0x80000000, EN_HAUT, titre);
    plan_texte(&fen_police, l->titre.x, y, e, BLANC, EN_HAUT, titre);
    nombres();
    if (r.fini < 0)
        return;
    float s = r.fini / 60.0f, duree = tables->rythme.rang, a = s < duree ? s / duree : 1;
    plan_image(&feuille, RANGS + 2 * r.rang, l->rang_debut.x + (l->rang.x - l->rang_debut.x) * a, l->rang_debut.y + (l->rang.y - l->rang_debut.y) * a, 1,
               opacite(a), 0);
    if (s < duree)
        return;
    s -= duree;
    plan_poser(&feuille, RANGS + 2 * r.rang + 1, l->rang, opacite(1 - fen_pulsation(s, 1)), 0);
    plan_poser(&feuille, BANDE, l->bande, BLANC, 0);
    plan_poser(&feuille, r.rang > 1 ? REUSSI : RATE, l->bande, opacite(0.5f + 0.5f * fen_pulsation(s, 1)), 0);
    Lieu bouton = {l->bouton.x + l->boutons_pas * r.choix, l->bouton.y};
    plan_poser(&feuille, BOUTON, bouton, BLANC, EN_BAS);
    plan_poser(&feuille, BOUTON_LUEUR, bouton, opacite(1 - fen_pulsation(s, 1)), EN_BAS);
    for (int i = 0; i < 2; i++) {
        if (i == r.choix)
            plan_texte(&fen_police, l->choix[i].x + 1, l->choix[i].y + 1, 1, 0x80000000, EN_BAS, CHOIX[i]);
        plan_texte(&fen_police, l->choix[i].x, l->choix[i].y, 1, BLANC, EN_BAS, CHOIX[i]);
    }
}
