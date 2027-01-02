// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The shop of extend and its points (see boutique.h).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "jeu.h"
#include "menus.h"
#include "boutique.h"
#include "sauvegarde.h"
#define MAXIMUM 9999999
Article *articles; int n_articles; static const u8 *extend_; static s16 ou[N_GENRES][PERSOS * 128];   // extend_: the numbers of its songs, ended by 0
static int rang_de(int n, int niveau) { return s_.marques[n & 127][niveau & 3].rang; }
static int atteint(int n, int niveau) { for (; niveau < 4; niveau++) if (rang_de(n, niveau)) return 1; return 0; }   // a level also opens what the easier ones open (checked on 303 articles of extend)
static int bit(const u32 *m, int k) { return m[k >> 5] >> (k & 31) & 1; }
Article *boutique_article(int genre, int cle) { return cle < 0 || cle >= PERSOS * 128 || !ou[genre][cle] ? NULL : &articles[ou[genre][cle] - 1]; }
const char *const originaux[PERSOS] = {"Hatsune Miku Original", "Kagamine Rin Original", "Kagamine Len Original", "Megurine Luka Original", "KAITO Original", "MEIKO Original", "Akita Neru Original", "Yowane Haku Original", "Sakine Meiko Original"};
const char *boutique_module(const char *c)
{
    int p = atoi(c) % PERSOS; const Article *a = boutique_article(G_MODULES, CLE_MODULE(p, atoi(c + 3))); return a ? a->nom : originaux[p];   // the name alone, as in the lists of the game
}
int boutique_max(const Article *a) { return a->genre == G_OBJETS || a->genre == G_AIDES ? 9 : 1; }
int boutique_epuise(void) { return s_.boutique.verrou && !s_.boutique.tout; }
enum { DEJA = 128 };                                     // in the count of an object: they had it once, even if the last one was given away
static int reste(int o)                                  // of an object: without the ones that stand in the rooms
{
    int n = s_.boutique.objets[o] & ~DEJA; if (!boutique_epuise()) return n;
    for (int q = -1; q < PERSOS; q++) if (q < 0 || (q != s_.suite.salle - 1 && s_.suite.salles[q].pleine)) { const u8 *p = q < 0 ? s_.chambre.objets : s_.suite.salles[q].objets; for (int i = 0; i < N_ELEMENTS(s_.chambre.objets); i++) n -= p[i] == o + 1; }   // the room of now has an old copy among the others
    return n < 0 ? 0 : n;
}
static int aides_de(int o) { const u8 *a = s_.boutique.aides; return o >= O2_AIDE ? a[o - O2_AIDE + 1] >> 4 : a[o] & 15; }   // the ones of 2nd are in the other halves of the same bytes: nine at most
int boutique_nombre(int genre, int cle)
{
    if (!boutique_article(genre, cle)) return 1;
    return genre == G_MODULES ? bit(s_.boutique.modules, cle) : genre == G_STYLES ? bit(s_.boutique.styles, cle) : genre == G_OBJETS ? reste(cle) : aides_de(cle);
}
int boutique_connu(int genre, int cle) { return genre == G_OBJETS && boutique_article(genre, cle) ? s_.boutique.objets[cle] > 0 : boutique_nombre(genre, cle) > 0; }
int boutique_libre(int genre, int cle) { return !s_.boutique.verrou || boutique_connu(genre, cle); }
void boutique_donner(int o) { u8 *n = &s_.boutique.objets[o]; if (boutique_epuise() && *n & ~DEJA) *n = (*n - 1) | DEJA; }
void boutique_prendre(int o) { if (aides_de(o)) s_.boutique.aides[o >= O2_AIDE ? o - O2_AIDE + 1 : o] -= o >= O2_AIDE ? 16 : 1; }
int boutique_reussie(int n, int niveau) { return s_.boutique.tout || atteint(n, niveau); }
int boutique_remplie(const Article *a)
{
    const u16 *j = s_.boutique.jouees; int q = a->chansons[0]; if (s_.boutique.tout) return 1;
    switch (a->condition) {
    case C_CHANSONS: case C_CERTAINES: for (int i = 0; i < 4 && a->chansons[i]; i++) if (!atteint(a->chansons[i], a->niveau)) return 0; return 1;
    case C_TOUTES: for (const u8 *n = extend_; *n; n++) if (!atteint(*n, a->niveau)) return 0; return 1;
    case C_JOUEE: return j[q] >= 20 || (q == 1 && j[2] >= 20);                    // Rin or Len
    case C_EXTREME: for (int i = 0; i < TOUT; i++) if (rang_de(i, 3) == 4) return 1; return j[0] >= 100;      // a PERFECT: an EXCELLENT opens nothing (94 and 84 played in the real game)
    }
    return 1;
}
int boutique_montree(const Article *a) { return !s_.boutique.verrou || boutique_remplie(a); }
static void ranger(const Article *a)                     // one more on their shelf
{
    int k = a->cle; if (a->genre == G_MODULES) s_.boutique.modules[k >> 5] |= 1u << (k & 31); else if (a->genre == G_STYLES) s_.boutique.styles[k >> 5] |= 1u << (k & 31); else if (a->genre == G_OBJETS) s_.boutique.objets[k]++; else s_.boutique.aides[k >= O2_AIDE ? k - O2_AIDE + 1 : k] += k >= O2_AIDE ? 16 : 1;
}
int boutique_acheter(const Article *a)
{
    if (boutique_nombre(a->genre, a->cle) >= boutique_max(a) || !boutique_remplie(a) || s_.boutique.points < a->prix) return 0;
    s_.boutique.points -= a->prix; ranger(a);
    sauvegarde_ecrire(); DIRE("shop: %s bought for %d, %u left\n", a->nom, a->prix, (unsigned)s_.boutique.points); return 1;
}
void boutique_tout(void)
{
    s_.boutique.tout = 1; for (int i = 0; i < n_articles; i++) { const Article *a = &articles[i]; for (int n = boutique_nombre(a->genre, a->cle); n < boutique_max(a); n++) ranger(a); s_.boutique.vus[i >> 5] |= 1u << (i & 31); }
    memset(s_.suite.scenes, 255, sizeof s_.suite.scenes);
}
void boutique_compter(const char *quand)                  // in the journal, for the tests
{
#ifdef JOURNAL
    static const char *const g[N_GENRES] = {"modules", "objects", "rooms", "items"}; int neufs = 0, faits = 0, scenes = 0; for (int i = 0; i < 256; i++) scenes += bit(s_.suite.scenes, i);
    for (int k = 0; k < N_GENRES; k++) { int n = 0, a = 0, l = 0, p = 0; for (int i = 0; i < n_articles; i++) if (articles[i].genre == k) { int q = boutique_nombre(k, articles[i].cle); n++; a += q > 0; p += q >= boutique_max(&articles[i]); l += boutique_libre(k, articles[i].cle); } DIRE("count %s: %s owned %d, complete %d, usable %d, of %d\n", quand, g[k], a, p, l, n); }
    for (int i = 0; i < n_articles; i++) neufs += boutique_nouveau(&articles[i]), faits += boutique_remplie(&articles[i]);
    u32 h = 0; for (int i = 0; i < TOUT; i++) for (int k = 0; k < 4; k++) { const Marque *q = &s_.marques[i][k]; h = h * 31 + q->score + q->combo * 7 + q->rang * 3 + q->pour_cent + s_.suite.reussites[i][k] * 5 + s_.suite.jouees[i][k] * 11; }
    DIRE("count %s: conditions %d of %d, NEW %d, scenes %d, setting %s, points %u, records %08x\n", quand, faits, n_articles, neufs, scenes, s_.boutique.verrou ? "Unlock" : "Open", (unsigned)s_.boutique.points, (unsigned)h);
#endif
}
static u8 *marque_de(const Article *a, int *m)            // one bit for each thing, in two spare places of the save. In the shop: its line was chosen once; bought: not chosen yet in the room, or in Module Convert
{
    int i = a - articles; *m = 1 << (i & 7); return i < 288 ? &s_.biblio.reserve[i >> 3] : (u8 *)&s_.boutique.vus[12] + ((i - 288) >> 3);
}
static int marquee(const Article *a) { int m; return (*marque_de(a, &m) & m) != 0; }
int boutique_frais(const Article *a) { return s_.boutique.verrou && a->genre != G_AIDES && marquee(a) && boutique_connu(a->genre, a->cle); }
void boutique_regarder(const Article *a) { int m; u8 *o = marque_de(a, &m); if (boutique_connu(a->genre, a->cle)) *o &= ~m; else *o |= m; }
int boutique_nouveau(const Article *a) { return a->genre != G_AIDES && a->condition != C_RIEN && !boutique_connu(a->genre, a->cle) && boutique_remplie(a) && !marquee(a); }
int boutique_annoncer(void) { int n = 0; for (int i = 0; i < n_articles; i++) if (boutique_nouveau(&articles[i]) && !bit(s_.boutique.vus, i)) { s_.boutique.vus[i >> 5] |= 1u << (i & 31); n++; } return n; }
int points_gain(const Chanson *c, int niveau, int issue, int objet)
{
    static const u16 k[2][4][6] = {{{2, 4, 30, 60, 80, 108}, {2, 6, 60, 100, 140, 180}, {2, 8, 100, 140, 220, 440}, {2, 10, 140, 200, 280, 720}},   // in halves: extend, then 2nd, each measured in its game
        {{1, 4, 20, 30, 50, 60}, {1, 6, 30, 50, 70, 100}, {1, 8, 50, 70, 120, 240}, {1, 10, 70, 110, 150, 400}}};   // the CHEAP of 2nd is the one of extend
    int e = c->etoiles >> (28 - 4 * niveau) & 15; return (e ? 90 + 10 * e : 100) * k[c->jeu != 0][niveau][issue] / 2 * (objet == O_COOL_FINE ? 2 : objet == O_SURVIE ? 4 : 1);
}
static u8 *const gagnes = s_.suite.libre + 28;            // a number of 32 bits in the spare bytes of the save
u32 points_gagnes(void) { u32 t; memcpy(&t, gagnes, 4); return t; }
static void gagner(u32 n) { n += points_gagnes(); if (n > MAXIMUM) n = MAXIMUM; memcpy(gagnes, &n, 4); }
void points_ajouter(int n) { u32 p = s_.boutique.points + n; s_.boutique.points = p > MAXIMUM ? MAXIMUM : p; gagner(n); }
void boutique_cadeau(void) { u8 *n = &s_.boutique.objets[124]; if (!*n) *n = 1; }   // the real game gives this one with the data carried over from 2nd: here 2nd is on the disc from the start
int boutique_preparer(void)
{
    u8 *p = charger("boutique.bin", NULL); if (!p) return -1;
    n_articles = *(u32 *)p; extend_ = p + 4; articles = (Article *)(p + 44); for (int i = 0; i < n_articles; i++) { Article *a = &articles[i]; if (a->genre < N_GENRES && a->cle < PERSOS * 128) ou[a->genre][a->cle] = i + 1; }
    boutique_ouvrir(); return 0;
}
void boutique_ouvrir(void)
{
    if (s_.boutique.ouverte) {
        if (!points_gagnes()) { gagner(s_.boutique.points); if (!s_.boutique.tout) for (int i = 0; i < n_articles; i++) { const Article *a = &articles[i]; gagner(a->prix * (a->genre == G_OBJETS ? s_.boutique.objets[a->cle] & ~DEJA : boutique_nombre(a->genre, a->cle))); } }   // a save from before this count: what is left and what was bought
        boutique_cadeau(); return;
    }
    int t = 0; s_.boutique.ouverte = 1;
#ifdef RANGS                                              // for the tests: easy and normal cleared everywhere
    for (int i = 1; i < TOUT; i++) for (int k = 0; k < 2; k++) if (!s_.marques[i][k].rang) s_.marques[i][k].rang = 1;
#endif
    for (int i = 0; i < n_chansons; i++) for (int k = 0; k < 4; k++) { int r = rang_de(chansons[i].numero, k); if (r) t += points_gain(&chansons[i], k, r + 1, 0); }
#ifdef ARGENT                                             // for the tests: points to spend
    t += ARGENT;
#endif
    points_ajouter(t); boutique_cadeau(); DIRE("shop: %d points for the old records\n", t);
}
