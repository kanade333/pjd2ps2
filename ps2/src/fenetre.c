// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "fenetre.h"
#include "son.h"
#include "tables.h"
#include <math.h>
#include <string.h>

enum { LAME, LIGNE, COINS = 29 };                                        // pieces of menu_basic
enum { FLECHE_HAUT = 12, FLECHE_BAS, FIN_HAUT, FIN_BAS, LUEUR = 27 };    // of menu_basic04
#define NOIR 0x80000000u
#define ECLAT 0.5f        // of the bar at the brightest of its pulse: any more, and the white text gets lost in it
#define MARGE 16          // from the edge of the screen to the text of a list
#define VISIBLE 0.9f      // share of a plate or of the bar that shows: its end fades out

Planche fen_cadre, fen_barre, fen_police;
static Planche aide;  // menu_basic02

int fenetre_charger(void)
{
    return planche_charger(&fen_cadre, "fenetre.pln") && planche_charger(&fen_barre, "barre.pln") && planche_charger(&fen_police, "police12.pln") &&
           planche_charger(&aide, "aide.pln");
}

void fen_boite(float x, float y, float l, float h)
{
    const float xs[4] = {x, x + 24, x + l - 24, x + l}, ys[4] = {y, y + 24, y + h - 24, y + h};
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++)
            plan_boite(&fen_cadre, COINS + 3 * j + i, xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j], BLANC, AU_MILIEU);
}

float fen_pulsation(float s, float periode)
{
    s = s / periode;
    s = 1 - 2 * (s - (int)s);
    return s < 0 ? -s : s;
}

float fen_ligne(float y, int i) { return y + FEN_BORD + 4 + FEN_LIGNE * i; }

void fen_choisie(float x, float y, float l, int i, float s) { fen_lueur(x + 3, fen_ligne(y, i) - 9, l - 6, s); }

void fen_lueur(float x, float y, float l, float s)
{
    for (int k = 1; k >= 0; k--) {
        u32 c = k ? BLANC : opacite(ECLAT * fen_pulsation(s, BATTEMENT));
        int n = LUEUR + k;
        plan_boite(&fen_barre, n, x, y, 39, 34, c, AU_MILIEU);
        plan_boite(&fen_barre, n + 2, x + 39, y, l - 69, 34, c, AU_MILIEU);
        plan_boite(&fen_barre, n + 4, x + l - 30, y, 30, 34, c, AU_MILIEU);
    }
}

void fen_texte(float x, float y, u32 couleur, u32 ombre, const char *texte)
{
    if (ombre)
        plan_texte(&fen_police, x + 1, y + 1, 1, ombre, AU_MILIEU, texte);
    plan_texte(&fen_police, x, y, 1, couleur, AU_MILIEU, texte);
}

void fen_texte_centre(float x, float y, u32 couleur, u32 ombre, const char *texte)
{
    fen_texte((int)(x - plan_largeur(&fen_police, texte) / 2), y, couleur, ombre, texte);
}

float fen_ouverture(float o, int ouverte)
{
    o += (ouverte ? 1 : -1) / (60 * 0.2f);
    return o < 0 ? 0 : o > 1 ? 1 : o;
}

int fen_centree(float o, float x, float y, float l, float h)
{
    float k = 1 - (1 - o) * (1 - o);  // it grows more and more slowly
    if (o <= 0)
        return 0;
    l = 48 + (l - 48) * k;
    h = 48 + (h - 48) * k;
    fen_boite(x - l / 2, y - h / 2, l, h);
    return o >= 1;
}

void choix_debut(Choix *f, const char *const *lignes, int n, int l)
{
    *f = (Choix){lignes, n, l, 0, 1, 0, 0, {NULL, NULL}, 240, 136};
}

void choix_message(Choix *f, const char *a, const char *b)
{
    f->message[0] = a;
    f->message[1] = b;
    for (int i = 0; i < 2 && f->message[i]; i++) {  // a long title widens the window
        int l = (int)plan_largeur(&fen_police, f->message[i]) + 2 * FEN_BORD;
        f->l = l > f->l ? l : f->l;
    }
}

void choix_fermer(Choix *f) { f->ouverte = 0; }

#define MESSAGE 42  // the two lines above the choices
static float hauteur(const Choix *f) { return f->n * FEN_LIGNE + 2 * FEN_BORD + (f->message[0] ? MESSAGE : 0); }

int choix_avancer(Choix *f, const Manette *m)
{
    f->t += 1 / 60.0f;
    f->ouverture = fen_ouverture(f->ouverture, f->ouverte);
    if (!f->ouverte || f->ouverture < 1)
        return -1;
    int avant = f->choix;
    if (m->appuis & PAD_UP)
        f->choix = (f->choix + f->n - 1) % f->n;
    if (m->appuis & PAD_DOWN)
        f->choix = (f->choix + 1) % f->n;
    if (f->choix != avant)
        bruit_jouer(BRUIT_CURSEUR);
    if (m->appuis & PAD_CIRCLE) {
        bruit_jouer(BRUIT_OK);
        return f->choix;
    }
    if (m->appuis & (PAD_CROSS | PAD_START)) {
        bruit_jouer(BRUIT_RETOUR);
        return -2;
    }
    return -1;
}

void choix_dessiner(const Choix *f)
{
    float l = f->l, h = hauteur(f), x = f->x - l / 2, y = f->y - h / 2;
    if (!fen_centree(f->ouverture, f->x, f->y, l, h))
        return;
    if (f->message[0]) {
        for (int i = 0; i < 2 && f->message[i]; i++)
            fen_texte(x + FEN_BORD, y + FEN_BORD + 17 * i, BLANC, 0, f->message[i]);
        y += MESSAGE;
    }
    fen_choisie(x, y, l, f->choix, f->t);
    for (int i = 0; i < f->n; i++)
        fen_texte(x + FEN_BORD, fen_ligne(y, i), BLANC, i == f->choix ? NOIR : 0, f->lignes[i]);
}

// ---- scrolling list ----
void liste_debut(Liste *l, int n, int choix, const char *(*nom)(int)) { *l = (Liste){n, choix, 0, 0, choix * tables->liste.pas, nom}; }

void liste_defiler(Liste *l)
{
    l->images++;
    float d = l->choix * tables->liste.pas - l->defile;
    l->defile += d > -0.5f && d < 0.5f ? d : d * 0.2f;
}

int liste_avancer(Liste *l, const Manette *m)
{
    int sens = manette_repete(m, &l->tenue, PAD_UP | PAD_L1, PAD_DOWN | PAD_R1);
    int k = l->choix + sens * (m->boutons & (PAD_L1 | PAD_R1) ? 7 : 1);
    k = k < 0 ? 0 : k >= l->n ? l->n - 1 : k;
    if (k == l->choix)
        return 0;
    l->choix = k;
    bruit_jouer(BRUIT_CURSEUR);
    return 1;
}

static float largeur(const Liste *l, int i)  // of a line: that of its plate, longer if the name goes past it
{
    float plaque = fen_cadre.m[LIGNE].l, nom = i < l->n ? (MARGE + plan_largeur(&fen_police, l->nom(i))) / VISIBLE : 0;
    return nom > plaque ? nom : plaque;
}

void liste_dessiner(const Liste *l, const char *titre, int figee)
{
    // the lines get closer and fade toward the ends of the list: settings given for ten places, the fifth in the middle
    const TablesListe *k = &tables->liste;
    float s = l->images / 60.0f, ici = l->defile / k->pas;
    plan_poser(&fen_cadre, LAME, k->titre, BLANC, COIN);
    fen_texte(k->titre.x + MARGE, k->titre.y + 3, BLANC, NOIR, titre);
    if (!figee) {
        int n = (int)ici;
        float barre = largeur(l, n) + (largeur(l, n + 1) - largeur(l, n)) * (ici - n);
        for (int i = 0; i < 2; i++)
            plan_boite(&fen_barre, 3 - i, k->barre.x, k->barre.y, barre, fen_barre.m[3 - i].h, i ? opacite(ECLAT * fen_pulsation(s, BATTEMENT)) : BLANC, AU_MILIEU);
    }
    for (int i = 0; i < l->n; i++) {
        float p = i - ici + 5;
        if (p < 1 || p >= 9)
            continue;
        int n = (int)p;
        float reste = p - n, ecart = k->lignes[n].ecart * (1 - reste) + k->lignes[n + 1].ecart * reste;
        float a = (k->lignes[n].opacite * (1 - reste) + k->lignes[n + 1].opacite * reste) / 255;
        float y = k->ligne.y + k->pas * (p - 1) + ecart, texte = a * 5, x = k->ligne.x + MARGE;
        if (figee && i != l->choix)
            a = a < 0.2f ? a : 0.2f, texte = texte < 0.5f ? texte : 0.5f;
        plan_boite(&fen_cadre, LIGNE, k->ligne.x, y, largeur(l, i), fen_cadre.m[LIGNE].h, opacite(a), AU_MILIEU);
        if (i == l->choix) {
            plan_texte(&fen_police, x, y + 3, 1, NOIR, AU_MILIEU, l->nom(i));
            x--, y--;
        } else
            plan_texte(&fen_police, x + 1, y + 4, 1, opacite(texte * 0.8f) & 0xff000000, AU_MILIEU, l->nom(i));
        plan_texte(&fen_police, x, y + 3, 1, opacite(texte), AU_MILIEU, l->nom(i));
    }
    if (figee)
        return;
    for (int i = 0; i < 2; i++) {  // an arrow, or the mark for the end of the list
        int bout = l->choix == (i ? l->n - 1 : 0);
        Lieu place = bout ? k->bouts[i] : k->fleches[i];
        if (!bout)
            place.y += (i ? 2 : -2) * fen_pulsation(s, 1);
        plan_poser(&fen_barre, (bout ? FIN_HAUT : FLECHE_HAUT) + i, place, BLANC, COIN);
    }
}

static float bande_aides(void)  // returns the height at which to place the button hints
{
    float y = 272 - aide.m[AIDE_BANDE].h;
    plan_image(&aide, AIDE_BANDE, 0, y, 1, BLANC, COIN | EN_BAS);
    return y + 9;
}

void fen_aide(int action)
{
    const int aides[3] = {AIDE_RETOUR, AIDE_OK, action};
    static const float places[3] = {425, 380, 300};  // further left if the pictures of this disc are wider
    float x = 476, y = bande_aides();
    for (int i = 0; i < 3; i++) {
        x = fminf(places[i], x - aide.m[aides[i]].l);
        plan_image(&aide, aides[i], x, y, 1, BLANC, COIN | EN_BAS);
        x -= 5;
    }
}

void fen_aides(int n, const u8 *actions)
{
    float x = 470, y = bande_aides();
    while (n--) {
        x -= aide.m[actions[n]].l;
        plan_image(&aide, actions[n], x, y, 1, BLANC, COIN | EN_BAS);
        x -= 12;
    }
}
