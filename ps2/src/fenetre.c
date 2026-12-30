// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "fenetre.h"
#include "habillage.h"
#include "son.h"
#include "tables.h"
#include <math.h>
#include <string.h>

enum { LAME, LIGNE, LIGNE_FLECHES, FENETRE, ONGLET = 12, RAIE = 17, OUI = 26, COINS = 29, GLISSIERE = 38 };   // pieces of menu_basic
enum { GRANDE = 4, FLECHE_HAUT = 12, FLECHE_BAS, FIN_HAUT, FIN_BAS, COTE, PETITE_FLECHE = 20, MARQUE = 24, LUEUR = 27 };   // of menu_basic04
#define NOIR 0x80000000u
#define OMBRE(c) (((c) & 0xff000000u) | 0x262626u)
#define MARGE 16          // from the edge of the screen to the text of a list
#define PAS_CADRE 25

Planche fen_cadre, fen_barre, fen_police, fen_grande;

int fenetre_charger(void)
{
    return planche_charger(&fen_cadre, "fenetre.pln") && planche_charger(&fen_barre, "barre.pln") && planche_charger(&fen_police, "police12.pln") &&
           planche_charger(&fen_grande, "police.pln") && hab_charger();
}

void fen_boite(float x, float y, float l, float h)
{
    float bord = h < 48 ? h / 2 : 24;
    const float xs[4] = {x, x + 24, x + l - 24, x + l}, ys[4] = {y, y + bord, y + h - bord, y + h};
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

void fen_lueur(float x, float y, float l, float s)
{
    for (int k = 1; k >= 0; k--) {
        u32 c = k ? BLANC : opacite(fen_pulsation(s, 1.2f));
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

int fen_couper(const Planche *police, const char *texte, float large, char lignes[][FEN_COUPE], int maxi)
{
    for (int mots = 1;; mots = 0) {         // between the words, unless that takes too many lines
        const char *p = texte;
        int n = 0;
        while (*p && n < maxi)
            p = plan_couper(police, p, large, mots, lignes[n++]);
        if (!*p || !mots)
            return n;
    }
}

// ---- windows: a thin bar grows from the middle, then opens up and down ----
#define PENTE_L (0.2f / 300)     // seconds per point of width, then of height
#define PENTE_H (0.2f / 180)
#define DT (1 / 60.0f)

static float ouvrir(float s, int ouverte, float l, float h, const Manette *m)   // s at the next frame
{
    const float fin = l * PENTE_L + h * PENTE_H;
    if (s > 0 && s < fin && m->appuis & FEN_PASSER)
        return ouverte ? fin : 0;
    s += ouverte ? DT : -DT;
    return s < 0 ? 0 : s > fin ? fin : s;
}

// A row of three pieces, the two corners at their width times a
static void rangee(int n, float x, float y, float l, float a, float v0, float v1)
{
    const float xs[4] = {x - l / 2 * a, x + (24 - l / 2) * a, x + (l / 2 - 24) * a, x + l / 2 * a};
    for (int i = 0; i < 3; i++)
        plan_tranche(&fen_cadre, n + i, xs[i], y, xs[i + 1] - xs[i], v0, v1, BLANC, AU_MILIEU);
}
// The bar at the top widens; then the top and the bottom part, showing more and more of themselves, and the inside grows between them
float fen_ouverte(float s, float x, float y, float l, float h)
{
    float a = s / (l * PENTE_L), b = (s - l * PENTE_L) / (h * PENTE_H);
    if (s <= 0)
        return 0;
    if (a < 1) {
        rangee(COINS, x, y - 3, l, a, 0, 0.25f);
        return 0;
    }
    if (b > 0.999f) {
        fen_boite(x - l / 2, y - h / 2, l, h);
        return 1;
    }
    const float vu = b > 0.25f ? b : 0.25f, dedans = (b + 0.03f) * (h - 48);
    const float xs[4] = {x - l / 2, x - l / 2 + 24, x + l / 2 - 24, x + l / 2};
    for (int i = 0; i < 3; i++)
        plan_boite(&fen_cadre, COINS + 3 + i, xs[i], y - dedans / 2, xs[i + 1] - xs[i], dedans, BLANC, AU_MILIEU);
    rangee(COINS, x, y + b * (12 - h / 2) - 3 * (1 - b) - 12 * vu, l, 1, 0, vu);
    rangee(COINS + 6, x, y + b * (h / 2 - 12) - 12 * vu, l, 1, 1 - vu, 1);
    return b;
}

static float largeur_de(const char *const *lignes, int n, float mini)
{
    for (int i = 0; i < n; i++)
        mini = fmaxf(mini, lignes[i] ? plan_largeur(&fen_police, lignes[i]) : 0);
    return mini;
}

// ---- choice ----
void choix_debut(Choix *f, const char *const *lignes, int n, int l)
{
    *f = (Choix){lignes, n, 0, 1, 0, 0, 0, 0, {NULL, NULL}, 240, 136, largeur_de(lignes, n, l - FEN_COTES) + FEN_COTES, FEN_PAS * n + FEN_HAUTS};
}

void choix_message(Choix *f, const char *a, const char *b)
{
    f->message[0] = a;
    f->message[1] = b;
    f->l = largeur_de(f->message, 2, f->l - FEN_COTES) + FEN_COTES;
    f->h = FEN_PAS * (f->n + !!a + !!b) + FEN_HAUTS;
}

void choix_fermer(Choix *f) { f->ouverte = 0; }

int choix_avancer(Choix *f, const Manette *m)
{
    f->t += DT;
    float avant = f->ouverture;
    f->ouverture = ouvrir(avant, f->ouverte, f->l, f->h, m);
    if (!f->ouverte || f->ouverture > avant)
        return -1;
    // up and down repeat, but only a new press goes from one end to the other; left and right: straight to the ends
    int v = manette_repete(m, &f->tenue, PAD_UP, PAD_DOWN), p = v ? 0 : manette_repete(m, &f->tenue_page, PAD_LEFT, PAD_RIGHT);
    int k = f->choix + v;
    if (p && !(m->boutons & (PAD_UP | PAD_DOWN)))
        k = p < 0 ? 0 : f->n - 1;
    if (k < 0 || k >= f->n)
        k = m->appuis & (PAD_UP | PAD_DOWN) ? (k + f->n) % f->n : f->choix;
    if (k != f->choix)
        bruit_jouer(BRUIT_CURSEUR);
    f->choix = k;
    if (m->appuis & PAD_CIRCLE) {
        bruit_jouer(BRUIT_OK);
        return k;
    }
    if (m->appuis & PAD_CROSS)
        bruit_jouer(BRUIT_RETOUR);
    return m->appuis & (PAD_CROSS | PAD_START) ? -2 : -1;
}

void choix_dessiner(const Choix *f)
{
    float a = fen_ouverte(f->ouverture, f->x, f->y, f->l, f->h), x = f->x - f->l / 2, y = f->y - f->h / 2 + 25;
    if (a <= 0)
        return;
    for (int i = 0; i < 2 && f->message[i]; i++, y += FEN_PAS)
        fen_texte_centre(f->x, y, opacite(a), 0, f->message[i]);
    if (a >= 1)
        fen_lueur(x + 3, y + FEN_PAS * f->choix - 11, f->l - 5, f->t);
    for (int i = 0; i < f->n; i++)
        fen_texte_centre(f->x, y + FEN_PAS * i, opacite(a), i == f->choix && a >= 1 ? NOIR : 0, f->lignes[i]);
}

// ---- question, or simple message ----
void question_debut(Question *q, int genre, int n, const char *const *lignes)
{
    memset(q, 0, sizeof *q);
    q->genre = genre;
    q->n = n;
    memcpy(q->lignes, lignes, n * sizeof *lignes);
    q->l = largeur_de(lignes, n, genre == Q_OUI_NON ? 126 : 0) + FEN_COTES;
    q->h = FEN_PAS * n + FEN_HAUTS + (genre == Q_OUI_NON ? FEN_PAS : 0);
    q->ouverte = 1;
}

void question_largeur(Question *q, float l) { q->l = l + FEN_COTES; }
void question_editeur(Question *q)
{
    q->l = fmaxf(q->l, 300);
    q->h = fmaxf(q->h, 150);
    q->claire = 1;
}

int question_avancer(Question *q, const Manette *m)
{
    float avant = q->ouverture;
    q->reste += !q->ouverte && avant <= 0;
    q->ouverture = ouvrir(avant, q->ouverte, q->l, q->h, m);
    if (!q->ouverte || q->ouverture > avant || !(m->appuis & (PAD_CIRCLE | PAD_CROSS)))
        return 0;
    int oui = m->appuis & PAD_CIRCLE || q->genre == Q_MESSAGE;
    bruit_jouer(oui ? BRUIT_OK : BRUIT_RETOUR);
    q->ouverte = 0;
    q->oui = oui;
    return oui ? 1 : -1;
}

int question_finie(const Question *q) { return !q->ouverte && q->ouverture <= 0 && (q->claire || q->reste >= 4); }   // the veil stays a little longer

void question_dessiner(const Question *q)
{
    if (question_finie(q))
        return;
    if (!q->claire)
        plan_voile((u32)(0.7f * 128) << 24);
    if (!q->ouverte && q->ouverture <= 0)
        return;
    float a = fen_ouverte(q->ouverture, 240, 136, q->l, q->h), y = 136 - q->h / 2;
    for (int i = 0; i < q->n; i++)
        fen_texte_centre(240, y + 25 + FEN_PAS * i, opacite(a), 0, q->lignes[i]);
    if (q->genre == Q_OUI_NON) {
        float l = fen_cadre.m[OUI].l + 16 + fen_cadre.m[OUI + 1].l, x = (int)(240 - l / 2);
        plan_image(&fen_cadre, OUI, x, y + q->h - 39, 1, opacite(a), COIN);
        plan_image(&fen_cadre, OUI + 1, x + fen_cadre.m[OUI].l + 16, y + q->h - 39, 1, opacite(a), COIN);
    }
}

// ---- the list of the home screen: the chosen line stays in place, the others go by ----
#define ENTREE 1.06f
#define PANNEAU 0.2f
#define RAPPROCHE 0.1835f        // the original covers a third of the way at each of its frames, thirty a second: the same curve at sixty
#define FIGEE (51 / 255.0f)      // opacity of the other lines while the choice goes on elsewhere
static const u8 RETARDS[9] = {5, 5, 4, 3, 0, 3, 4, 5, 5};   // in tenths of a second, from top to bottom

void liste_debut(Liste *l, const char *titre, int n, int choix, const char *(*nom)(int))
{
    *l = (Liste){.titre = titre, .n = n, .choix = choix, .defile = choix * tables->liste.pas, .nom = nom, .gonfle = 1, .depuis = 1};
    bruit_jouer(BRUIT_LISTE);
}

void liste_sortir(Liste *l, int panneau)
{
    if (l->phase >= L_PANNEAU_PART)
        return;
    l->phase = panneau ? L_PANNEAU_PART : L_SORT;
    l->t = 0;
    if (!panneau)
        bruit_jouer(BRUIT_LISTE);
}

void liste_figer(Liste *l, int figee)
{
    l->figee = figee;
    l->gonfle = 0;
}

int liste_prete(const Liste *l) { return l->phase == L_PRETE; }
int liste_partie(const Liste *l) { return l->phase == L_PARTIE; }
float liste_panneau(const Liste *l)
{
    return l->phase == L_PRETE ? 1 : l->phase == L_PANNEAU_VIENT ? l->t / PANNEAU : l->phase == L_PANNEAU_PART ? 1 - l->t / PANNEAU : 0;
}

void liste_image(Liste *l, const Manette *m)
{
    static const float DUREES[] = {ENTREE, PANNEAU, 0, PANNEAU, ENTREE, 0};
    l->battement += DT;
    l->gonfle += DT;
    l->depuis += DT;
    l->fige = l->figee ? fminf(1, l->fige + DT / PANNEAU) : 0;     // the lines come back at once
    float d = l->choix * tables->liste.pas - l->defile, pas = d * RAPPROCHE;
    l->defile += d > -0.3f && d < 0.3f ? d : pas > 40 ? 40 : pas < -40 ? -40 : pas;
    if (l->t > 0 && m->appuis & FEN_PASSER && (l->phase == L_ENTRE || l->phase == L_SORT)) {    // no need to wait for the lines
        l->phase = l->phase == L_SORT ? L_PARTIE : L_PANNEAU_VIENT;
        l->t = 0;
        return;
    }
    if (l->phase == L_PRETE || l->phase == L_PARTIE || (l->t += DT) < DUREES[l->phase])
        return;
    l->t = 0;
    if (++l->phase == L_SORT)
        bruit_jouer(BRUIT_LISTE);
}

static void une_ligne(int n, const Manette *m)          // the other end of a list of one line: the same line, with the noise
{
    if (n == 1 && m->appuis & (PAD_UP | PAD_DOWN))
        bruit_jouer(BRUIT_CURSEUR);
}

int liste_avancer(Liste *l, const Manette *m)
{
    if (l->phase != L_PRETE)
        return 0;
    int k = l->choix + manette_repete(m, &l->tenue, PAD_UP, PAD_DOWN);
    if (l->n && (k < 0 || k >= l->n))        // the other end, for a new press only
        k = m->appuis & (PAD_UP | PAD_DOWN) ? (k + l->n) % l->n : l->choix;
    if (!l->valeur && !(m->boutons & (PAD_UP | PAD_DOWN))) {
        k += 3 * manette_repete(m, &l->tenue_page, PAD_LEFT, PAD_RIGHT);
        k = k < 0 ? 0 : k >= l->n ? l->n - 1 : k;
    }
    if (k == l->choix) {
        une_ligne(l->n, m);
        return 0;
    }
    l->choix = k;
    l->gonfle = l->depuis = 0;
    bruit_jouer(BRUIT_CURSEUR);
    return 1;
}

float fen_glisser(float l, float reste)   // reste: seconds left before being in place
{
    reste = reste < 0 ? 0 : reste > GLISSE ? 1 : reste / GLISSE;
    return -l * reste * reste * reste;
}

void liste_dessiner(const Liste *l)
{
    const TablesListe *k = &tables->liste;
    float ici = (int)l->defile / k->pas, t = l->phase == L_ENTRE ? l->t : ENTREE;
    int sort = l->phase == L_SORT, partie = l->phase == L_PARTIE;
    float lame = fen_cadre.m[LAME].l, lx = partie ? -lame : sort ? fen_glisser(lame, l->t - (ENTREE - GLISSE)) : fen_glisser(lame, GLISSE - t);
    hab_lame(l->titre, lx, 1);
    if (partie)
        return;
    int retiens = l->phase == L_ENTRE || sort;
    for (int i = 0; i < l->n; i++) {
        float p = i - ici + 5;
        if (p < 1 || p >= 9)
            continue;
        int n = (int)p;
        float reste = p - n, ecart = k->lignes[n].ecart * (1 - reste) + k->lignes[n + 1].ecart * reste;
        float a = (k->lignes[n].opacite * (1 - reste) + k->lignes[n + 1].opacite * reste) / 255, large = fen_cadre.m[LIGNE].l;
        float y = k->ligne.y + k->pas * (p - 1) + ecart, d = RETARDS[(int)(p + 0.5f) - 1] * 0.1f;
        float x = !retiens ? 0 : sort ? fen_glisser(large, l->t + d - 0.4f) : fen_glisser(large, 0.66f + d - t);
        u32 ci = opacite(a), c = ci;
        if (i != l->choix && a > FIGEE) {      // the writing gets there before its line
            ci = opacite(FIGEE + (a - FIGEE) * (1 - l->fige));
            c = opacite(fmaxf(FIGEE, a * (1 - l->fige)));
        }
        const char *valeur = l->valeur ? l->valeur(i) : NULL;
        plan_image(&fen_cadre, valeur ? LIGNE_FLECHES : LIGNE, x, y, 1, ci, COIN);
        if (i == l->choix && l->fige < 1) {
            float g = l->gonfle < 0.4f && !valeur ? 1 + 1.5f * (0.16f - l->gonfle * l->gonfle) : 1;
            for (int j = 1; j >= 0; j--) {
                const MorceauFichier *m = &fen_barre.m[(valeur ? 0 : 2) + j];
                plan_boite(&fen_barre, (valeur ? 0 : 2) + j, x - m->l * (g - 1) / 2, y - 8, m->l * g, m->h,
                           opacite((1 - l->fige) * (j ? 1 : fen_pulsation(l->battement, 1.2f))), AU_MILIEU);
            }
        }
        int icone = l->icone ? l->icone(i) : -1;
        if (icone >= 0)
            plan_image(&hab_icones, icone, x + (icone < ICONE_COULEUR ? 2 : 0), y + (icone < ICONE_COULEUR ? 3 : 0), 1, ci, COIN);
        x += MARGE;
        if (i == l->choix) {
            plan_texte(&fen_police, x, y + 3, 1, OMBRE(c), AU_MILIEU, l->nom(i));
            x--, y--;
        }
        plan_texte(&fen_police, x, y + 3, 1, c, AU_MILIEU, l->nom(i));
        if (!valeur)
            continue;
        x = (int)(x - MARGE + 142 - plan_largeur(&fen_police, valeur) / 2);
        if (i == l->choix)
            plan_texte(&fen_police, x + 1, y + 4, 1, OMBRE(c), AU_MILIEU, valeur);
        plan_texte(&fen_police, x, y + 3, 1, c, AU_MILIEU, valeur);
    }
    float a = l->phase == L_ENTRE ? (t - 0.76f) / 0.3f : sort ? 1 - l->t / 0.3f : 1;
    for (int i = 0; i < 2; i++) {
        int bout = l->choix == (i ? l->n - 1 : 0);
        plan_image(&fen_barre, FIN_HAUT + i, 5, i ? 223 : 73, 1, opacite(a), COIN);
        if (!bout)
            plan_image(&fen_barre, FLECHE_HAUT + i, 2, i ? 220 : 70, 1, opacite(a * (1 - l->fige)), COIN);
    }
}

// ---- the list in a frame, with its slider: Miku's room, the editor ----
void cadre_debut(Cadre *l, float x, float y, float large, int visibles, int n, int choix, const char *(*nom)(int))
{
    *l = (Cadre){.x = x, .y = y, .l = large, .h = PAS_CADRE * visibles + 17, .visibles = visibles, .n = n, .choix = choix, .nom = nom, .porte = -1};
    l->haut = choix - visibles / 2;
    l->haut = l->haut > n - visibles ? n - visibles : l->haut;
    l->haut = l->haut < 0 ? 0 : l->haut;
}

int cadre_avancer(Cadre *l, const Manette *m)
{
    int page = l->n < l->visibles ? l->n : l->visibles, k = l->choix + manette_repete(m, &l->tenue, PAD_UP, PAD_DOWN), haut = l->haut;
    int saut = page * manette_repete(m, &l->tenue_page, PAD_LEFT, PAD_RIGHT);
    if (l->n && (k < 0 || k >= l->n))
        k = m->appuis & (PAD_UP | PAD_DOWN) ? (k + l->n) % l->n : l->choix;
    if (saut && !(m->boutons & (PAD_UP | PAD_DOWN))) {    // the lines go by with the choice, which keeps its place among them
        k += saut;
        haut += saut;
        k = k >= l->n ? l->n - 1 : k;
        haut = haut > l->n - page ? l->n - page : haut;
        k = k < 0 ? 0 : k;
        haut = haut < 0 ? 0 : haut;
    }
    if (k == l->choix) {
        une_ligne(l->n, m);
        return 0;
    }
    l->choix = k;
    l->haut = k < haut ? k : k >= haut + page ? k - page + 1 : haut;
    bruit_jouer(BRUIT_CURSEUR);
    return 1;
}

static void neuf(int premier, float x, float y, float l, float h, u32 c)   // nine pieces of 16 points
{
    const float xs[4] = {x, x + 16, x + l - 16, x + l}, ys[4] = {y, y + 16, y + h - 16, y + h};
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++)
            plan_boite(&fen_cadre, premier + 3 * j + i, xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j], c, AU_MILIEU);
}

static float voile = 1;      // how much the framed list and its tab are there
void cadre_opacite(float a) { voile = a; }

void cadre_dessiner(const Cadre *l)
{
    u32 blanc = opacite(voile);
    float h = l->h, x = l->x, y = l->y, droite = x + l->l;
    neuf(FENETRE, x, y, l->l, h, blanc);
    for (int i = 0; i < l->visibles; i++) {
        float yi = y + 17 + PAS_CADRE * i;
        plan_boite(&fen_cadre, RAIE, x + 6, yi, 2, 16, blanc, AU_MILIEU);
        plan_boite(&fen_cadre, RAIE + 1, x + 8, yi, l->l - 21, 16, blanc, AU_MILIEU);
        plan_boite(&fen_cadre, RAIE + 2, droite - 13, yi, 2, 16, blanc, AU_MILIEU);
    }
    // the slider
    float glissiere = droite - 9, tx = droite - 6, th = h - 26;
    plan_boite(&fen_cadre, GLISSIERE, glissiere, y + 13, 7, 8, blanc, AU_MILIEU);
    plan_boite(&fen_cadre, GLISSIERE + 1, glissiere, y + 21, 7, th - 16, blanc, AU_MILIEU);
    plan_boite(&fen_cadre, GLISSIERE + 2, glissiere, y + 5 + th, 7, 8, blanc, AU_MILIEU);
    const int caches = l->n - l->visibles;
    float tl = caches > 0 ? fmaxf(2, (int)((h - 34) * l->visibles / l->n)) : h - 34, ty = y + 14 + (caches > 0 ? (h - 34 - tl) * l->haut / caches : 0);
    plan_boite(&fen_barre, MARQUE, tx - 2, ty, 5, 3, blanc, AU_MILIEU);
    plan_boite(&fen_barre, MARQUE + 1, tx - 2, ty + 3, 5, tl, blanc, AU_MILIEU);
    plan_boite(&fen_barre, MARQUE + 2, tx - 2, ty + 3 + tl, 5, 3, blanc, AU_MILIEU);
    plan_image(&fen_barre, PETITE_FLECHE + (l->haut > 0 ? 2 : 0), tx + 0.5f, y + 7, 1, blanc, 0);
    plan_image(&fen_barre, PETITE_FLECHE + 1 + (l->haut + l->visibles < l->n ? 2 : 0), tx + 0.5f, y + h - 7, 1, blanc, 0);
    for (int i = 0; i < l->visibles && l->haut + i < l->n; i++) {
        int k = l->haut + i;
        float yi = y + 19 + PAS_CADRE * i, xt = x + 24;
        if (k == l->choix && !l->figee)
            for (int j = 1; j >= 0; j--) {
                u32 cj = opacite(voile * (j ? 1 : fen_pulsation(hab_temps(), 1.2f)));
                float g = x - 9, large = l->l + 13;
                plan_boite(&fen_barre, GRANDE + j, g, yi - 10, 96, 31, cj, AU_MILIEU);
                plan_boite(&fen_barre, GRANDE + 2 + j, g + 96, yi - 10, large - 189, 31, cj, AU_MILIEU);
                plan_boite(&fen_barre, GRANDE + 4 + j, g + large - 93, yi - 10, 93, 31, cj, AU_MILIEU);
            }
        if (k == l->porte)
            plan_image(&hab_icones, ICONE_PORTE, x + 8, yi, 1, blanc, COIN);
        else if (l->neuf && l->neuf(k))
            plan_image(&hab_icones, ICONE_NOUVEAU, x + 8, yi, 1, blanc, COIN);
        fen_texte(xt, yi, blanc, k == l->choix && !l->figee ? OMBRE(blanc) : 0, l->nom(k));
    }
}

void cadre_onglet(float x, float y, float l, const char *titre, int gauche, int droite)
{
    u32 blanc = opacite(voile);
    const MorceauFichier *m = fen_cadre.m + ONGLET;
    plan_image(&fen_cadre, ONGLET, x, y, 1, blanc, COIN);
    plan_boite(&fen_cadre, ONGLET + 1, x + m[0].l, y, l - m[0].l - m[2].l, m[1].h, blanc, AU_MILIEU);
    plan_image(&fen_cadre, ONGLET + 2, x + l - m[2].l, y, 1, blanc, COIN);
    plan_image(&fen_barre, COTE + 2 * gauche, x + 11, y + 11, 1, blanc, 0);
    plan_image(&fen_barre, COTE + 1 + 2 * droite, x + l - 11, y + 11, 1, blanc, 0);
    fen_texte_centre(x + l / 2 + 2, y + 5, blanc, OMBRE(blanc), titre);
}
