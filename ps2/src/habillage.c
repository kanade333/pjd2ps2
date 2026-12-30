// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "habillage.h"
#include "fenetre.h"
#include "fichiers.h"
#include "progres.h"
#include "tables.h"
#include <math.h>
#include <string.h>

enum { BANDE_BAS = 44, TRAIT_BAS };
enum { BANDE_AIDE = 15 };       // of fen_cadre: behind the help of the editor
enum { P_BANDEAU, P_PART = 6, P_POUR_CENT, P_GRAND = 15, P_GRAND_LUEUR, P_GRAND_TEXTE };
#define ENTREE 0.3f     // seconds, for the bar to reach its place; the hints fade out, then in, in half of that
#define N_AIDES 6
#define OMBRE_ 0x80262626u

Planche hab_icones, hab_libre, hab_absente;
const AccueilFichier *hab_donnees;
static Planche aide;            // menu_basic02
static struct {
    u8 avant[N_AIDES], ici[N_AIDES];
    int n_avant, n;
    float de, t, bande;         // where the bar comes from; seconds; opacity of the line at the bottom
    int posee;                  // the next hints do not slide in
    int page;                   // they are those of another page
} bas;

int hab_charger(void)
{
    hab_donnees = fichier_charger("accueil.dat", NULL);
    hab_aides_absentes();
    return hab_donnees && !memcmp(hab_donnees->magie, "ACC1", 4) && planche_charger(&aide, "aide.pln") && planche_charger(&hab_icones, "icones.pln") &&
           planche_charger(&hab_libre, "libre.pln") && planche_charger(&hab_absente, "absente.pln");
}

const char *hab_texte(int n) { return DANS(hab_donnees, hab_donnees->textes[n], char); }

void hab_bandeau(const Planche *p)
{
    if (!p->f)
        return;
    for (int i = 0; i < 4; i++)
        plan_poser(p, i, hab_donnees->lieux[P_BANDEAU + i], BLANC, COIN | EN_HAUT);
}

void hab_lame(const char *titre, float x, float a)
{
    const u32 plein = opacite(a) & 0xff000000;
    plan_image(&fen_cadre, 0, x, 32, 1, BLANC, COIN | EN_HAUT);
    if (!titre)
        return;
    plan_texte(&fen_police, x + 8, 36, 1, (OMBRE_ & 0xffffff) | plein, EN_HAUT, titre);
    plan_texte(&fen_police, x + 7, 35, 1, (BLANC & 0xffffff) | plein, EN_HAUT, titre);
}

void hab_part(int pour_cent, float a)
{
    char s[8];
    Lieu l = hab_donnees->lieux[P_POUR_CENT];
    char *p = s + 7;
    *p = 0;
    *--p = '%';
    int v = pour_cent;
    do
        *--p = '0' + v % 10;
    while (v /= 10);
    l.x += pour_cent < 10 ? 6 : pour_cent < 100 ? 3 : 0;
    plan_poser(&hab_icones, ICONE_PART, hab_donnees->lieux[P_PART], opacite(a), COIN | EN_HAUT);
    plan_texte(&fen_police, l.x, l.y, 1, opacite(a), EN_HAUT, p);
}

static int moitie(const char *s) { return (int)(plan_largeur(&fen_police, s) / 12 + 0.01f); }   // whole characters on each side of the middle

void hab_bouton(const char *nom, float s, float a)
{
    const Lieu *l = hab_donnees->lieux;
    const u32 c = opacite(a);
    plan_poser(&hab_libre, LIBRE_GRAND, l[P_GRAND], c, COIN);
    plan_poser(&hab_libre, LIBRE_GRAND_LUEUR, l[P_GRAND_LUEUR], opacite(a * (1 - fmodf(s, 0.6f) / 0.6f)), COIN);
    fen_texte(l[P_GRAND_TEXTE].x - 6 * moitie(nom), l[P_GRAND_TEXTE].y, c, c & 0xff000000, nom);
}

int hab_pour_cent(int v, int n) { return (v * 200 + n) / (2 * n); }

int hab_ouverts(int genre, int premier, int n)
{
    int v = 0;
    for (int i = 0; i < n; i++)
        v += progres_ouvert(genre, premier + i);
    return hab_pour_cent(v, n);
}

float hab_milieu(const char *s) { return tables->menu.milieu - 6 * moitie(s); }

void hab_vignette(const Planche *p, int n, Lieu l, u32 c, float s)
{
    plan_image(p, n, l.x + p->m[n].l / 2.0f, l.y + p->m[n].h / 2.0f, 0.7f + 0.3f * (s < 0.2f ? s / 0.2f : 1), c, 0);
}

static float place(int n, const u8 *a)   // left edge of the bar that holds these hints
{
    float l = 32;
    for (int i = 0; i < n; i++)
        l += aide.m[a[i]].l + 12;
    return !n ? 512 : l > 500 ? -20 : 480 - l;
}

static float ici(void)
{
    float but = place(bas.n, bas.ici), r = bas.t < ENTREE ? 1 - bas.t / ENTREE : 0;
    return but - (but - bas.de) * r * r * r;
}

void hab_aides_absentes(void)
{
    memset(&bas, 0, sizeof bas);
    bas.de = 512;
    bas.t = ENTREE;
}

void hab_aides_posees(void)
{
    hab_aides_absentes();
    bas.posee = 1;
}

void hab_aides_page(void) { bas.page = 1; }

float hab_aides_opacite(void) { return bas.bande; }

static void rangee(int n, const u8 *a, float o, int n_sauf, const u8 *sauf)     // at their places in the bar, once it stands still
{
    float x = place(n, a) + 32;
    for (int i = 0; i < n; x += aide.m[a[i]].l + 12, i++)
        if (!memchr(sauf, a[i], n_sauf))
            plan_image(&aide, a[i], x, 258, 1, opacite(o), COIN | EN_BAS);
}

static int images;
void hab_image(void) { images++; }
float hab_temps(void) { return images / 60.0f; }

void hab_lame_entre(const char *titre, float s) { hab_lame(titre, fen_glisser(fen_cadre.m[0].l, GLISSE - s), 1); }

void hab_aides(int n, const u8 *actions)
{
    static int avant, premiere = 1;
    float pas = (images - avant) / 60.0f;
    avant = images;
    n = n > N_AIDES ? N_AIDES : n;
    if (n != bas.n || memcmp(actions, bas.ici, n)) {
        bas.de = premiere ? 480 : ici();       // less far the very first time
        premiere = 0;
        memcpy(bas.avant, bas.ici, sizeof bas.avant);
        bas.n_avant = bas.page ? 0 : bas.n;      // only those of the same page fade out
        if (n)
            memcpy(bas.ici, actions, n);
        bas.n = n;
        bas.t = bas.posee ? ENTREE : 0;
        bas.bande = bas.posee ? 1 : bas.bande;
        bas.posee = 0;
    }
    bas.page = 0;
    bas.t += pas;
    bas.bande += (n ? pas : -pas) / ENTREE;
    bas.bande = bas.bande < 0 ? 0 : bas.bande > 1 ? 1 : bas.bande;
    if (bas.bande <= 0)
        return;
    float x = ici(), b = plan_y(276, EN_BAS), a = bas.t / (ENTREE / 2);
    plan_image(&aide, TRAIT_BAS, 0, 259, 1, opacite(bas.bande), COIN | EN_BAS);
    if (b < HAUTEUR)
        plan_etendre(&aide, TRAIT_BAS, 259, opacite(bas.bande), EN_BAS);
    plan_image(&aide, BANDE_BAS, x - 32, 254, 1, BLANC, COIN | EN_BAS);
    plan_image(&aide, AIDE_BANDE, x, 247, 1, BLANC, COIN | EN_BAS);
    if (a < 1)
        rangee(bas.n_avant, bas.avant, 1 - a, bas.n, bas.ici);  // those that come back vanish at once
    else
        rangee(bas.n, bas.ici, a - 1, 0, bas.ici);
}

void hab_defilant(const char *texte)     // stays put if it fits, otherwise goes by from right to left
{
    static const char *avant;
    static int debut;
    const float gauche = 170;
    if (texte != avant)
        debut = images;
    avant = texte;
    if (!texte)
        return;
    plan_boite(&fen_cadre, BANDE_AIDE, 0, 32, 480, fen_cadre.m[BANDE_AIDE].h, BLANC, EN_HAUT);
    const float l = plan_largeur(&fen_police, texte), x0 = gauche + 90 - (images - debut) * 1.5f;
    const int passe = l >= 480 - gauche;
    for (int i = 0; texte[i]; i++) {        // plain letters: six points each; each one comes back half a screen after the last
        char s[2] = {texte[i], 0};
        float x = (passe ? x0 : gauche) + 6 * i, a = 1;
        if (passe) {
            while (x < gauche)
                x += l + 240;
            a = (x - gauche) / 36;
        }
        if (x < 480)
            plan_texte(&fen_police, x, 34, 1, opacite(a), EN_HAUT, s);
    }
}
