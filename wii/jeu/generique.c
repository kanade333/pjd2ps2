// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The staff credits of both games, which can be played: the names cross the image and push each other aside; Hachune Miku walks, runs and jumps, pushes them all, and cuts them with her leek.
// Each game has its own lines, skies, landscapes, gestures and music (wii/outils/generique.py). The real ones draw 30 images per second and count in images: each of them
// is a step here, done in the same order; the display goes from one step to the next. Dots of a 480 x 272 image for the names, units of the scene for her.
// The one of extend is a game too: points, hits in a row, a giant now and then, a page of results and a best score. Its rules were measured on the real one, press by press.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "temps.h"
#include <wiiuse/wpad.h>
#include "generique.h"
#include "jeu.h"
#include "miku.h"
#include "musique.h"
#include "sauvegarde.h"
#include "scene.h"
enum { TEXTE_ARRET, TEXTE, LOGO_ARRET, LOGO, CIEL, MERCI, FINI = 8, RESULTATS, RANGER };   // what a line is; the ones that stop at their place first; RESULTATS, RANGER: the page of the results comes, then goes
typedef struct { f32 attente; s32 genre, numero; f32 pause, vitesse, x, y, l, h; u32 couleur, texte, n; } Ligne;
typedef struct { f32 de[2], a[2]; } Cadre;                                              // top left and bottom right corners
typedef struct { Cadre la, avant; f32 but, v, pas, passe, attendu; u8 visible, fini, pousse, chaine; u64 coupees; } Nom;   // but: where it should be; pousse: moved by another one during this step, chaine: by her, through others too; coupees: the letters it has lost
typedef struct { f32 x, y, vx, vy; u32 pas, couleur; const u16 *c; } Chute;              // a letter that the leek has cut off
static const f32 PAS = 1001 / 30000.f, VITESSE = 150, ENTREE = 480, SORTIE = 960, RAPPEL = .1f, BOITE[2][2] = {{30, 84}, {50, 100}};   // a name comes back to its place by a tenth of its speed at most; BOITE: what pushes them, above her feet, in each game
static const f32 GAUCHE = -16, DROITE = 2.5f, LARGEUR = 18.5f, RALENTI = .5f, ARRET = .01f, CAP = 40, CAP_PAS = 20, CAP_PENTE = 3, MILIEU = -6.75f, SAUT = 2, SAUT_VITESSE = 4, VRILLE = 1080;
static const struct { f32 vitesse, elan, retour; } MARCHE = {.13f, .04f, .12f}, COURSE = {.4f, .08f, .16f};               // units per step; added at each one, going that way already or not
static const f32 OEIL[3] = {-6.741f, 4.217f, 16.8904f}, ANGLE = 54.432224f;                                             // the camera of the files, which does not move
static const u8 REPOS[6] = {1, 2, 3, 4, 5, 6}, COUP = 7, MARCHES[2] = {8, 11}, COURSES[2] = {9, 13}, VRILLES[2] = {10, 12}, SAUTS[2] = {5, 4};   // SAUTS: how many before she has to land, in each game
static const u32 SAUTER[N_MANETTES] = {WPAD_BUTTON_2, WPAD_BUTTON_A, WPAD_CLASSIC_BUTTON_B, PAD_BUTTON_A, WPAD_CLASSIC_BUTTON_B}, COURIR[N_MANETTES] = {WPAD_BUTTON_1, WPAD_BUTTON_B, WPAD_CLASSIC_BUTTON_Y, PAD_BUTTON_B, WPAD_CLASSIC_BUTTON_Y},
                 FRAPPER[N_MANETTES] = {WPAD_BUTTON_A, WPAD_NUNCHUK_BUTTON_Z, WPAD_CLASSIC_BUTTON_X, PAD_BUTTON_X, WPAD_CLASSIC_BUTTON_X};
static const int COUP_DURE = 9, CHUTE_DURE = 30; static const f32 PORTEE = 96, CHUTE = 1;    // the leek: steps that a swing lasts on the ground, how far it reaches in front of her, and above her feet; the letters: steps until they are gone, half of what their fall gains at each step
static const f32 POIREAU = 50, GEANTE = 2.2f, GRANDIR = .7f, RESTER = 20, SUITE = 3, SCORE_X = 324, SCORE_Y = 42.2f;   // extend: how far the leek goes beyond what pushes the names, up to the left edge of a letter; the giant: her size, how long she grows, when she shrinks; the next hit in a row comes before 3 seconds; what she hides when she is above and beyond it
int generique_du; enum { NOMS_GEANTE = 20, GESTE_GEANTE = 17 }; static const u64 PLEIN = 99999999999ull;
enum { RIEN, QUITTER, BLANCHIR, ATTENDRE, ECLAIRCIR, MONTRER, TERMINER, TERMINE };        // the ending
static struct {
    u8 *f, *gestes[3]; const Ligne *lignes; int n, jeu; Nom *noms; Image lettres, ciels[4], logos, sega, nombres; u8 *decors[5]; Scene *paysages[5]; Perso *elle;
    u32 pas; int premier, suivant; f32 attente; Cadre boite, boite_avant;                 // pas: the last step done; the names on their way, `suivant` excluded
    int ciel, ciel_avant, fin, image, remercie; f32 ciel_date, ciel_duree, merci; u32 depuis; struct { f32 de, vers, t, duree, part; int va; } voile; Chute chutes[96]; u32 n_chutes;
} g;
static struct { f32 x, y, cap, x_, y_, cap_, bond, v, face, vrille, haut, depart, t; int sauts, tourne, marche, saut, marche_vue, saut_vu, geste, prochain, coup; f32 date, date_; } moi;   // x_, y_, cap_: one step earlier; face: where she looks, without the spin
enum { NORMALE, ATTEND, GRANDIT, GRANDE, RAPETISSE };
static struct {
    u64 total, meilleur, fin; f32 vu, de, monte, taille, taille_, voile, page, range; int etat, combo, record, noms, lettres, toutes, pour_cent, fois; u32 dernier, debut;   // total: the points; vu: the ones on the screen, that go up from `de` for a second; combo: hits in a row, the last one at the step `dernier`; noms: cut with the leek since she was a giant; voile: how much of the score is seen; page, range: when the results came and went; fois: ten times what multiplies the points
    struct { int n; f32 x, y; } mots[32]; u32 n_mots, dits, dit;                         // the count over each hit: one more at each step, only the last one is seen
} pt;                                                                                   // the game of extend; 2nd leaves it at rest
static int saute, frappe, quitte;
// One rounding for each operation: it decides whether two names pushed side by side still touch at the next step
static __attribute__((noinline)) f32 plus(f32 a, f32 b) { return a + b; }
static __attribute__((noinline)) f32 fois(f32 a, f32 b) { return a * b; }

// ---- her ----
static void decoller(int maniere) { if (maniere == 2 && moi.coup) moi.saut_vu = -1; moi.sauts++; moi.t = -1; moi.depart = moi.haut; moi.saut = maniere; son_jouer(0, V_BRUITS); }
static f32 profil(int sens) { return sens * CAP - CAP_PENTE * (moi.x - MILIEU); }        // the same side of her, wherever she is seen from
static void marcher(int sens, int court)
{
    f32 v = sens * moi.v, limite = court ? COURSE.vitesse : MARCHE.vitesse, pas = v >= 0 ? court ? COURSE.elan : MARCHE.elan : court ? COURSE.retour : MARCHE.retour;
    if (!moi.tourne) { f32 but = profil(sens); moi.face += sens * CAP_PAS; if (sens * moi.face >= sens * but) moi.face = but; }
    moi.marche = 1 + !!court;
    if (court) v = fminf(plus(v, pas), limite);
    else {
        if (v < limite) { v = plus(v, pas); if (sens > 0 ? v > limite : v < limite) v = limite; }                     // to the left she walks at full speed at once
        if (moi.haut > 0) v = fminf(v, COURSE.vitesse); else if (v > limite) v = fmaxf(v * RALENTI, limite);
    }
    moi.v = sens * v;
}
static void diriger(u32 dir, int court)
{
    static const u32 cote[2] = {2, 8};
    if (moi.sauts) {
        if (saute && moi.sauts < SAUTS[g.jeu]) decoller(2);
        moi.t = plus(moi.t, fois(SAUT_VITESSE, PAS)); moi.haut = moi.depart + SAUT * (1 - moi.t * moi.t); if (moi.haut < .001f) moi.haut = moi.sauts = 0;
    } else if (saute) { moi.haut = 0; decoller(1); }
    else { moi.saut = moi.tourne = 0; moi.vrille = 0; }
    moi.bond = moi.x > DROITE ? -LARGEUR : moi.x < GAUCHE ? LARGEUR : 0; moi.x = plus(moi.x, moi.bond);                    // out by one side, back by the other
    for (int i = 0, sens = 1; i < 2; i++, sens = -1) if (moi.bond && !moi.tourne && dir & cote[i]) moi.face = profil(sens);
    for (int i = 0, sens = 1; i < 2; i++, sens = -1)
        if (dir & cote[i]) marcher(sens, court);
        else if (moi.haut <= 0 && sens * moi.v > 0) { moi.v *= RALENTI; if (sens * moi.v < ARRET) moi.v = moi.marche = 0; }
    moi.x = plus(moi.x, moi.v); moi.y = moi.haut; if (moi.tourne) moi.vrille += VRILLE * PAS; moi.cap = moi.face + moi.vrille;
}
static void jouer(const u8 *choix, int n) { int k = choix[rand() % n]; if (k != moi.prochain) moi.date_ = (g.pas + 1) * PAS; moi.prochain = k; }
static void suivre_marche(void)
{
    if (moi.marche == moi.marche_vue) return;
    moi.marche_vue = moi.marche; if (moi.marche == 2) jouer(COURSES, sizeof COURSES); else if (moi.marche) jouer(MARCHES, sizeof MARCHES); else jouer(REPOS, sizeof REPOS);
}
static void choisir_geste(void)                                                         // it changes with what she does; a single jump keeps the one she had, the next ones spin, once more after a swing of the leek
{
    if (moi.saut != moi.saut_vu) {
        moi.saut_vu = moi.saut; if (moi.saut != 1) moi.coup = 0;                          // the leek stays low until she lands
        if (moi.saut == 2) { jouer(VRILLES, sizeof VRILLES); moi.tourne = 1; moi.vrille = 0; } else { if (!moi.saut) moi.marche_vue = -1; if (!moi.coup) suivre_marche(); }
    }
    if (moi.coup && !moi.saut && moi.coup++ >= COUP_DURE) { moi.coup = 0; moi.marche_vue = -1; }                      // on the ground, for a while only
    if (!moi.saut && !moi.coup) suivre_marche();
}
static void prendre_geste(int k)                                                        // with its face, its eyebrows and its hands: right, then left; 255: as the model is
{
    static const u8 FORMES[20][4] = {{2, 255, 255, 255}, {2, 255, 0, 1}, {0, 255, 0, 0}, {2, 255, 1, 1}, {1, 255, 1, 1}, {2, 0, 1, 1}, {0, 255, 1, 1}, {2, 0, 1, 0}, {2, 255, 1, 1}, {0, 255, 1, 1}, {2, 255, 0, 0}, {1, 255, 0, 1}, {1, 0, 1, 1}, {0, 0, 0, 0}, {0, 255, 1, 1},
                                      {0, 255, 1, 1}, {0, 255, 1, 1}, {0, 255, 1, 1}, {0, 255, 1, 1}, {0, 255, 1, 1}};
    static const u8 COUP_EXTEND[4] = {2, 0, 0, 1};                                      // seen in the real one: the leek is in the hand that goes up, the right one
    moi.geste = k; perso_formes(g.elle, k == COUP ? COUP_EXTEND : FORMES[g.pas ? k : 0]); perso_danser(g.elle, g.gestes[(k - 1) / 7], (k - 1) % 7, k != COUP && k != GESTE_GEANTE);
}
static void frapper(void) { moi.coup = 1; moi.prochain = COUP; moi.date = moi.date_ = g.pas * PAS; moi.tourne = 0; moi.vrille = 0; prendre_geste(COUP); }      // seen at once, from the start at each press

// ---- the names ----
static int est_nom(int i) { return g.lignes[i].genre <= LOGO; }
static f32 taille(int i, int k) { return k ? g.lignes[i].h : g.lignes[i].l; }
static void placer(Cadre *c, int k, f32 debut, f32 t) { c->de[k] = debut; c->a[k] = plus(debut, t); }
static int cote(int k, const Cadre *a, const Cadre *b) { return a->de[k] >= b->a[k] ? 1 : a->a[k] <= b->de[k] ? -1 : 0; }      // a after b, before it, or level with it
static int touche_(const Cadre *a, const Cadre *b, int bord) { for (int k = 0; k < 2; k++) if (bord ? a->de[k] > b->a[k] || a->a[k] < b->de[k] : cote(k, a, b)) return 0; return 1; }   // do they overlap; bord: or only touch
static f32 eloignement(const Nom *n)                                                    // from her, one step earlier: width plus height
{
    const Cadre *a = &n->avant, *b = &g.boite_avant; f32 d[2]; for (int k = 0; k < 2; k++) d[k] = a->de[k] > b->a[k] ? plus(a->de[k], -b->a[k]) : a->a[k] < b->de[k] ? plus(b->de[k], -a->a[k]) : 0;
    return plus(d[0], d[1]);
}
enum { A_CEDE = 1, B_CEDE, A_REVIENT, B_REVIENT };                                       // which one of two gives way: pushed against the other, or back to where it was
static int qui_cede(const Nom *a, const Nom *b)
{
    f32 u = eloignement(a), v = eloignement(b); int loin = u < v ? B_CEDE : u > v ? A_CEDE : 0; if (a->chaine != b->chaine) return a->chaine ? B_CEDE : A_CEDE;
    if (!a->chaine) { if (!touche_(&a->avant, &b->la, 1)) return A_REVIENT; if (!touche_(&a->la, &b->avant, 1)) return B_REVIENT; } else if (loin) return loin;
    return !a->pousse ? A_CEDE : !b->pousse ? B_CEDE : loin;
}
static int separer(int i)                                                               // from the first one that it overlaps among those that started after it -> which one, 0: none
{
    Nom *a = &g.noms[i]; if (!a->visible || !est_nom(i)) return 0;
    for (int j = i + 1; j < g.suivant; j++) {
        Nom *b = &g.noms[j]; int cede, c[2]; if (!b->visible || !est_nom(j) || !touche_(&a->la, &b->la, 0) || !(cede = qui_cede(a, b))) continue;
        for (int k = 0; k < 2; k++) c[k] = cote(k, &a->avant, cede >= A_REVIENT ? &b->la : &b->avant);                 // where they were says on which side each of them stays
        if (!c[0] && !c[1]) continue;
        for (int k = 1; k >= 0; k--) {
            if (!c[k]) continue;
            if (cede == A_REVIENT) placer(&a->la, k, a->avant.de[k], taille(i, k)); else if (cede == B_REVIENT) placer(&b->la, k, b->avant.de[k], taille(j, k));
            else {
                Cadre *bouge = cede == A_CEDE ? &a->la : &b->la, *reste = cede == A_CEDE ? &b->la : &a->la; f32 t = taille(cede == A_CEDE ? i : j, k); int apres = (cede == A_CEDE) == (c[k] > 0);
                placer(bouge, k, apres ? reste->a[k] : plus(reste->de[k], -t), t); if (!k && !apres && bouge->a[k] < 0) placer(bouge, k, plus(bouge->de[k], -1), t);
            }
        }
        a->pousse = b->pousse = 1; if (cede == B_CEDE || cede == B_REVIENT) b->chaine |= a->chaine; else a->chaine |= b->chaine; return j;
    }
    return 0;
}
static void ses_pieds(f32 *x, f32 *y) { f32 e = 240 / (tanf(ANGLE * .00872664626f) * OEIL[2]); *x = plus(240, fois(plus(moi.x, -OEIL[0]), e)); *y = plus(136 + OEIL[1] * e, -fois(moi.y, e)); }   // in dots
static void couper(void)                                                                // the letters on the side where she looks, as high as she is, leave their names: the ones of a same name together; none while she looks straight ahead
{
    f32 x, y; const int vers = (moi.face > 0) - (moi.face < 0); int noms = 0; ses_pieds(&x, &y); if (!vers) return; if (vers < 0) x -= PORTEE;
    for (int i = g.premier; i < g.suivant; i++) {
        const Ligne *l = &g.lignes[i]; Nom *a = &g.noms[i]; if (!a->visible || l->genre > TEXTE || a->la.de[1] >= y || a->la.a[1] <= y - PORTEE) continue;               // the ones that she carries on her head stay whole
        const u16 (*c)[3] = (const void *)(g.f + l->texte); f32 u = a->la.de[0], vx = 0, vy = 1; int touches = 0;
        for (u32 j = 0; j < l->n; u += c[j++][2]) {
            if (!c[j][0] || u >= x + PORTEE || u + c[j][2] <= x || (++touches, a->coupees >> j & 1)) continue;
            if (vy > 0) { vx = (rand() % 1001 - 500) * .01f; vy = rand() % 1001 * -.016f; }
            a->coupees |= 1ull << j; g.chutes[g.n_chutes++ % N_ELEMENTS(g.chutes)] = (Chute){u, a->la.de[1], vx, vy, g.pas, l->couleur, c[j]};
        }
        noms += vers < 0 ? touches > 0 : vy <= 0;                                    // to the left, the real one makes its noise again for letters that are gone
    }
    if (noms) son_jouer(3, V_BRUITS * noms);                                             // one for each name, all at the same time
}
static void gagner(int n, int valeur, f32 x, f32 y)                                     // n letters of one name at once, spaces too: each is worth more and more, with all the letters gone so far and with the hits in a row
{
    pt.lettres += n; pt.combo = pt.combo && (int)(g.pas - pt.dernier - 1) * PAS < SUITE ? pt.combo + 1 : 1; pt.dernier = g.pas; if (pt.combo > pt.record) pt.record = pt.combo;
    u64 gain = (u64)valeur * pt.lettres * n * pt.combo; pt.total += gain; if (pt.total > PLEIN) pt.total = PLEIN; pt.de = pt.vu; pt.monte = 0; if (valeur == 10) pt.noms++;
    f32 l = 29; for (int c = pt.combo; c; c /= 10) l += 9; pt.mots[pt.n_mots++ % N_ELEMENTS(pt.mots)] = (typeof(*pt.mots)){pt.combo, x - l / 2, y - 15}; DIRE("credits hit %u: %d of %d letters, %d in a row, worth %d\n", (unsigned)g.pas, n, pt.lettres, pt.combo, valeur);
}
static void prendre(f32 a, f32 b, f32 y, f32 h, int valeur)                             // extend: the letters between a and b, less than h above her feet, leave their names (their left edges count), the ones of a same name together
{
    int noms = 0;
    for (int i = g.premier; i < g.suivant; i++) {
        const Ligne *l = &g.lignes[i]; Nom *q = &g.noms[i]; if (!q->visible || l->genre > TEXTE || q->la.de[1] >= y || q->la.a[1] <= y - h) continue;
        const u16 (*c)[3] = (const void *)(g.f + l->texte); f32 u = q->la.de[0], de = 0, fin = 0, vx = (rand() % 1001 - 500) * .01f, vy = rand() % 1001 * -.016f; int n = 0;
        for (u32 j = 0; j < l->n; u += c[j++][2]) {
            if (u >= b || u <= a || q->coupees >> j & 1) continue;
            q->coupees |= 1ull << j; if (!n++) de = u; fin = u + c[j][2]; if (c[j][0]) g.chutes[g.n_chutes++ % N_ELEMENTS(g.chutes)] = (Chute){u, q->la.de[1], vx, vy, g.pas, l->couleur, c[j]};
        }
        if (n) { gagner(n, valeur, (de + fin) / 2, q->la.de[1]); noms++; }
    }
    if (noms) son_jouer(3, V_BRUITS * noms);
}
static void bousculer(void)
{
    f32 x, y; ses_pieds(&x, &y); u16 heurts[40][2]; int n = 0;
    g.boite_avant = g.boite; const f32 *q = BOITE[g.jeu]; placer(&g.boite, 0, plus(x, -q[0]), 2 * q[0]); placer(&g.boite, 1, plus(y, -q[1]), q[1]);
    for (int i = g.premier; i < g.suivant; i++) {
        Nom *a = &g.noms[i]; if (!est_nom(i)) continue; a->pousse = a->chaine = 0; a->avant = a->la;
        for (int k = 0; k < 2; k++) { f32 but = k ? g.lignes[i].y : a->but, reste = plus(but, -a->la.de[k]); if (reste) placer(&a->la, k, fabsf(reste) <= a->pas ? but : plus(a->la.de[k], reste < 0 ? -a->pas : a->pas), taille(i, k)); }
        if (pt.etat >= GRANDIT || !touche_(&g.boite, &a->la, 0)) continue;              // the giant pushes nothing, she breaks
        a->chaine = 1; for (int k = 0; k < 2; k++) { int c = cote(k, &g.boite_avant, &a->avant); if (c) placer(&a->la, k, c < 0 ? g.boite.a[k] : plus(g.boite.de[k], -taille(i, k)), taille(i, k)); }
    }
    for (int i = g.premier; i < g.suivant;) {
        int j = separer(i); if (!j) { i++; continue; }
        for (int k = 0; k < n; k++) if (heurts[k][0] == i && heurts[k][1] == j) return;                                // going round in circles: enough for this step
        if (n == N_ELEMENTS(heurts)) return; heurts[n][0] = i; heurts[n++][1] = j; i = g.premier;
    }
}
static void faire_le_compte(f32 date)                                                             // the results: a tenth more for each hundred hits in a row at best, and for each tenth of the letters destroyed
{
    pt.page = date; pt.pour_cent = pt.toutes ? pt.lettres * 100 / pt.toutes : 0; pt.fois = 10 + pt.record / 100 + pt.pour_cent / 10; pt.fin = pt.total * pt.fois / 10; if (pt.fin > PLEIN) pt.fin = PLEIN;
    DIRE("credits results: %u%09u points, %d letters of %d, %d%%, %d in a row, x %d\n", (unsigned)(pt.total / 1000000000), (unsigned)(pt.total % 1000000000), pt.lettres, pt.toutes, pt.pour_cent, pt.record, pt.fois);
}
static void defiler(void)                                                               // the names of the next image, and what happens in it
{
    f32 date = (g.pas + 1) * PAS; for (g.attente = plus(g.attente, PAS); g.suivant < g.n && g.attente >= g.lignes[g.suivant].attente; g.suivant++) { g.attente = plus(g.attente, -g.lignes[g.suivant].attente); g.noms[g.suivant].visible = 1; }
    for (int i = g.premier; i < g.suivant; i++) {
        const Ligne *l = &g.lignes[i]; Nom *a = &g.noms[i]; if (a->fini) continue;
        if (est_nom(i)) {
            a->passe = plus(a->passe, PAS); f32 chemin = fois(a->v, a->passe);
            if ((l->genre == TEXTE_ARRET || l->genre == LOGO_ARRET) && chemin >= ENTREE) { if (a->attendu > l->pause) chemin = fois(a->v, plus(a->passe, -a->attendu)); else { chemin = ENTREE; a->attendu = plus(a->attendu, PAS); } }
            a->but = plus(l->x + ENTREE, -chemin); a->fini = chemin >= SORTIE; a->visible = !a->fini; continue;
        }
        a->fini = 1; if (l->genre == CIEL && l->numero != g.ciel) { g.ciel_avant = g.ciel; g.ciel = l->numero & 3; g.ciel_date = date; g.ciel_duree = l->pause; } else if (l->genre == MERCI) g.merci = date + PAS; else if (l->genre == FINI && !g.fin) { g.fin = BLANCHIR; if (pt.fin > pt.meilleur) for (int i = 0; i < 5; i++) s_.chambre.generique[i] = pt.fin >> (8 * i); } else if (l->genre == RESULTATS) faire_le_compte(date); else if (l->genre == RANGER) pt.range = date;
    }
    while (g.premier < g.suivant && g.noms[g.premier].fini) g.premier++;
    bousculer();
}

// ---- what happens ----
static void blanchir(f32 vers, f32 duree) { g.voile.de = g.voile.part = 1 - vers; g.voile.vers = vers; g.voile.t = 0; g.voile.duree = duree; g.voile.va = 1; }
static f32 voile_apres(int faire)                                                       // one step further
{
    f32 p = g.voile.part, t = g.voile.t; if (!g.voile.va) return p;
    p = g.voile.de + (g.voile.vers - g.voile.de) * t / g.voile.duree; t += PAS; int la = t > g.voile.duree - PAS / 2; if (la) p = g.voile.vers; if (faire) { g.voile.part = p; g.voile.t = t; g.voile.va = !la; } return p;
}
static void terminer(void)
{
    if (g.fin == QUITTER || g.fin == BLANCHIR) { f32 s = g.fin == QUITTER ? .5f : 1; g.premier = g.suivant = g.n; blanchir(1, s); musique_baisser(s); g.fin = g.fin == QUITTER ? TERMINER : ATTENDRE; }   // the names go at once
    else if (g.fin == MONTRER) { if ((g.pas - g.depuis) * PAS > 3 - PAS / 2) { blanchir(1, 1); g.fin = TERMINER; } }
    else if (g.fin && !g.voile.va) { if (g.fin == ATTENDRE) { g.image = 1; blanchir(0, 1); } else if (g.fin == ECLAIRCIR) { son_jouer(1, V_BRUITS); g.depuis = g.pas; } g.fin++; }
}
static void grandir(void)                                                               // extend, 20 names after the last time: as soon as she stands she grows, deaf to the buttons, then all that touches her breaks; she shrinks again 20 seconds later
{
    pt.taille_ = pt.taille; if (!pt.etat && pt.noms >= NOMS_GEANTE) pt.etat = ATTEND;
    if (pt.etat == ATTEND && !moi.sauts && !moi.saut) { pt.etat = GRANDIT; pt.debut = g.pas; moi.coup = 0; moi.prochain = GESTE_GEANTE; moi.date_ = (g.pas + 1) * PAS; DIRE("credits giant %u\n", (unsigned)g.pas); }
    if (pt.etat < GRANDIT) return;
    f32 s = (g.pas - pt.debut + 1) * PAS, u = (pt.etat == RAPETISSE ? s - RESTER : s) / GRANDIR; if (u > .999f) u = 1; else if (u < 0) u = 0;
    if (pt.etat == GRANDIT) { pt.taille = 1 + (GEANTE - 1) * u; if (u == 1) { pt.etat = GRANDE; moi.saut_vu = moi.saut; moi.marche_vue = moi.marche; } }                // the last pose stays until she does something else
    else if (pt.etat == GRANDE && s > RESTER) pt.etat = RAPETISSE; else if (pt.etat == RAPETISSE) { pt.taille = GEANTE + (1 - GEANTE) * u; if (u == 1) { pt.etat = NORMALE; pt.noms = 0; } }
    f32 x, y; ses_pieds(&x, &y); prendre(x - BOITE[0][0] * pt.taille, x + BOITE[0][0] * pt.taille, y, BOITE[0][1] * pt.taille, 5);
}
static void couper_noms(void)                                                           // extend: the leek, on the side where she looks
{
    f32 x, y, l = BOITE[0][0] * pt.taille + POIREAU; const int vers = (moi.face > 0) - (moi.face < 0); ses_pieds(&x, &y); if (vers) prendre(vers < 0 ? x - l : x, vers < 0 ? x : x + l, y, BOITE[0][1] * pt.taille, 10);
}
static void compter(void)                                                               // extend: the points go up in a second, and fade while she is in front of them
{
    f32 x, y; ses_pieds(&x, &y); pt.monte = plus(pt.monte, PAS); pt.vu = pt.monte >= 1 ? pt.total : pt.de + ((f32)pt.total - pt.de) * pt.monte; if (pt.dits < pt.n_mots) { pt.dits++; pt.dit = g.pas; }
    int devant = y - BOITE[0][1] * pt.taille < SCORE_Y && x + BOITE[0][0] * pt.taille > SCORE_X; pt.voile += devant ? -.2f : .2f; pt.voile = pt.voile < .2f ? .2f : pt.voile > 1 ? 1 : pt.voile;
}
static void faire_un_pas(u32 dir, int court)
{
    g.pas++; if (g.merci >= 0 && !g.remercie && g.pas * PAS > g.merci + 2 - PAS / 2) { son_jouer(g.jeu ? 2 : "\2\4\5\6"[rand() % 4], s_.son_bruits * 35 / 2); g.remercie = 1; }
    if (moi.geste != moi.prochain || g.pas == 1) prendre_geste(moi.prochain); moi.date = moi.date_;
    moi.x_ = moi.x; moi.y_ = moi.y; moi.cap_ = moi.cap; if (g.pas * PAS <= .5f - PAS / 2 || g.voile.part > 1 / 255.f) saute = frappe = quitte = dir = 0;      // nobody listens while the image is even a little white
    if (pt.etat == GRANDIT) saute = frappe = dir = 0;
    if (!g.image) diriger(dir, court); if (quitte && !g.fin) g.fin = QUITTER;
    terminer(); voile_apres(1); defiler(); if (!g.jeu) grandir(); if (pt.etat != GRANDIT) choisir_geste(); if (frappe && !g.image) { frapper(); if (g.jeu) couper(); else couper_noms(); } if (!g.jeu) compter(); saute = frappe = quitte = 0;
}
static f32 entre(f32 a, f32 b, f32 k) { return a + (b - a) * k; }
static void dessiner_nom(int i, f32 k)
{
    const Ligne *l = &g.lignes[i]; const Nom *a = &g.noms[i]; const u16 (*c)[3] = (const void *)(g.f + l->texte); f32 x = entre(a->avant.de[0], a->la.de[0], k), y = entre(a->avant.de[1], a->la.de[1], k); if (!a->visible || x >= 480 || x + l->l <= 0) return;
    if (l->genre >= LOGO_ARRET) { coin(&g.logos, 0, l->numero == 2 ? 64 : 0, 256, 64, x, y, 0xFFFFFFFF); return; }
    for (u32 j = 0; j < l->n; x += c[j++][2]) if (c[j][0] && !(a->coupees >> j & 1) && x < 480 && x + c[j][2] > 0) coin(&g.lettres, c[j][0], c[j][1], c[j][2], 16, x, y, l->couleur);
}
static void dessiner_chutes(f32 k)                                                      // up, then down, and gone after a second
{
    for (u32 i = g.n_chutes > N_ELEMENTS(g.chutes) ? g.n_chutes - N_ELEMENTS(g.chutes) : 0; i < g.n_chutes; i++) {
        const Chute *a = &g.chutes[i % N_ELEMENTS(g.chutes)]; f32 n = g.pas - a->pas - 1 + k; if (n < CHUTE_DURE) coin(&g.lettres, a->c[0], a->c[1], a->c[2], 16, a->x + a->vx * n, a->y + a->vy * n + CHUTE * n * n, (a->couleur & 0xFFFFFF00) | (int)((a->couleur & 255) * (1 - fmaxf(n, 0) / CHUTE_DURE)));
    }
}
static int en_chiffres(u64 v, int n, f32 x, f32 y, u32 c)                                    // in n figures at least, the last one at x; after the eighth each one has its colour. How many there are
{
    int k = 0; for (; k < n || v; k++, v /= 10) coin(&g.nombres, 2 + 18 * ((v % 10 + 9) % 10), k < 8 ? 23 : k < 10 ? 19 * k - 110 : 80, 14, 13, x - 15 * k, y, c); return k;
}
static int chiffres_de(u64 v) { int n = 0; for (; v; v /= 10) n++; return n < 8 ? 8 : n; }
static void dessiner_points(f32 k)                                                      // extend: under the names, but in front of her: the count of the last hit, the points, the results
{
    const f32 s = (g.pas - 1 + k) * PAS, p = pt.page < 0 ? -1 : g.pas * PAS - pt.page + .001f; const u32 b = 0xFFFFFFFF;
    if (pt.dits) {
        const typeof(*pt.mots) *q = &pt.mots[(pt.dits - 1) % N_ELEMENTS(pt.mots)]; f32 u = fmaxf(s - pt.dit * PAS, 0), a = u < 1.5f ? 1 : 2 - u / 1.5f, x = q->x; char w[12]; snprintf(w, sizeof w, "%d", q->n);
        if (a > 0) { u32 c = 0xFFFFFF00 | (int)(255 * a); for (char *i = w; *i; i++, x += 9) coin(&g.nombres, 12 * ((*i - '0' + 9) % 10) + 1, 0, 11, 17, x, q->y - 15 * u, c); coin(&g.nombres, 122, 0, 32, 17, x, q->y - 15 * u, c); }
    }
    if (pt.range >= 0) return;
    const u64 v = pt.monte >= 1 ? pt.total : (u64)pt.vu, fin = p < 4 ? v : p >= 5 ? pt.fin : (u64)((f32)pt.total + ((f32)pt.fin - (f32)pt.total) * (p - 4)), haut = pt.meilleur > fin ? pt.meilleur : fin;   // the best ones follow once they are beaten, and stay above the results
    const int bas = pt.meilleur ? 18 : 0, n = chiffres_de(bas ? haut : v); const f32 x = -15 * (n - 8); u32 c = 0xFFFFFF00 | (int)(255 * pt.voile); if (bas) { coin(&g.nombres, 192, 15, 49, 10, x + 305, 5, c); en_chiffres(haut, n, 462, 2, c); }
    if (p < 1) { c = 0xFFFFFF00 | (int)(255 * pt.voile * (p < 0 ? 1 : 1 - p)); coin(&g.nombres, 192, 25, 31, 11, x + 324, 5 + bas, c); en_chiffres(v, n, 462, 2 + bas, c); }
    if (p < 0) return;
    coin(&g.nombres, 340, 18, 152, 38, 165, 23, b); coin(&g.nombres, 243, 31, 67, 15, 145, 65, b); coin(&g.nombres, 243, 50, 91, 18, 145, 79, b); coin(&g.nombres, 243, 73, 93, 15, 145, 97, b); coin(&g.nombres, 341, 0, 119, 18, 177, 120, b);
    if (p >= 2) { en_chiffres(pt.pour_cent, 1, 307, 66, b); coin(&g.nombres, 181, 80, 14, 14, 321, 66, b); }
    if (p >= 2.5f) en_chiffres(pt.record, 1, 307, 82, b);
    if (p >= 3) { en_chiffres(pt.fois % 10, 1, 307, 98, b); coin(&g.nombres, 199, 88, 7, 6, 300, 106, b); en_chiffres(pt.fois / 10, 1, 286, 98, b); }
    if (p >= 4) { int n = chiffres_de(fin); en_chiffres(fin, n, floorf(222 + 7.5f * n), 142, b); }
}
static void dessiner(f32 t, f32 k)                                                      // k: how far between the step before and the last one
{
    f32 voile = entre(g.voile.part, voile_apres(0), k); a_plat();
    if (g.image) coin(&g.sega, 0, 0, 480, 272, 0, 0, 0xFFFFFFFF);
    else {
        int change = t < g.ciel_date; f32 reste = change ? 1 : g.ciel_duree > 0 ? 1 - (t - g.ciel_date) / g.ciel_duree : 0; if (!change) coin(&g.ciels[g.ciel], 0, 0, 480, 272, 0, 0, 0xFFFFFFFF); if (reste > 0) coin(&g.ciels[g.ciel_avant], 0, 0, 480, 272, 0, 0, 0xFFFFFF00 | (int)(255 * reste));
        M44 o = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {OEIL[0], OEIL[1], OEIL[2], 1}}; scene_regarder(o, ANGLE, 6.3f, 1500); scene_dessiner(g.paysages[change ? g.ciel_avant : g.ciel], 0, t, 0, 1); if (g.merci >= 0 && t >= g.merci) scene_dessiner(g.paysages[4], 0, t - g.merci, 0, 1); scene_transparents(1);
        f32 tour = moi.cap - moi.cap_, q[3] = {entre(moi.x_, moi.x - moi.bond, k), entre(moi.y_, moi.y, k), 0}; perso_placer(g.elle, q, moi.cap_ + (moi.bond || fabsf(tour) > 60 ? 0 : tour * k)); if (pt.etat || pt.taille_ > 1) perso_grandir(g.elle, entre(pt.taille_, pt.taille, k)); f32 s = t - moi.date; perso_poser(g.elle, s > 0 ? s : 0, t); perso_dessiner(g.elle); a_plat(); if (!g.jeu) dessiner_points(k);
        for (int texte = 0; texte < 2; texte++) for (int i = g.premier; i < g.suivant; i++) if (est_nom(i) && (g.lignes[i].genre < LOGO_ARRET) == texte) dessiner_nom(i, k);      // the logos are under the names
        dessiner_chutes(k);
    }
    blanc = voile; montrer(); blanc = 0;
}
static void rendre(void)
{
    GX_DrawDone(); sons_liberer(); image_rendre(&g.lettres); for (int i = 0; i < 4; i++) image_rendre(&g.ciels[i]); image_rendre(&g.logos); image_rendre(&g.sega); image_rendre(&g.nombres); for (int i = 0; i < 5; i++) { if (g.paysages[i]) scene_fermer(g.paysages[i]); free(g.decors[i]); }
    perso_liberer(g.elle); for (int i = 0; i < 3; i++) free(g.gestes[i]); free(g.noms); free(g.f); memset(&g, 0, sizeof g);
}
static int charger_tout(int j)
{
    char f[24]; memset(&g, 0, sizeof g); g.jeu = j; int r = 0;
    #define NOM(...) (snprintf(f, sizeof f, __VA_ARGS__), f)
    if (!(g.f = charger(NOM("gen%d.dat", j), NULL)) || memcmp(g.f, "GEN1", 4)) return -1; g.n = ((u32 *)g.f)[2]; g.lignes = (const Ligne *)(g.f + ((u32 *)g.f)[3]); if (!(g.noms = calloc(g.n, sizeof *g.noms))) return -2;
    r |= image(&g.lettres, NOM("gen%d.tex", j)) | image(&g.logos, NOM("gen%d_l.tex", j)) | image(&g.sega, NOM("gen%d_s.tex", j)); if (!j) r |= image(&g.nombres, "gen0_n.tex"); for (int i = 0; i < 4; i++) r |= image(&g.ciels[i], NOM("gen%d_f%d.tex", j, i));
    for (int i = 0; i < 5; i++) if (!(g.decors[i] = charger(NOM("gen%d_%d.dcw", j, i), NULL)) || !(g.paysages[i] = scene_ouvrir(g.decors[i]))) r = -1;
    for (int i = 0; i < (j ? 2 : 3); i++) if (!(g.gestes[i] = charger(NOM("gen%d_%d.dan", j, i), NULL))) r = -1;
    if (!(g.elle = perso_charger(NOM("hachune%d", j), charger))) r = -1;
    for (int i = 0; i < (j ? 4 : 7); i++) { u32 t = 0; u8 *d = charger(NOM("gen%d.adx", i + 1), &t); if (son_preparer(i, d, t)) r = -1; }
    #undef NOM
    return r;
}
int generique(int j)
{
    char m[16]; int r = 0; son_musique(NULL); musique_fermer(); DIRE("page credits %d\n", j); if (charger_tout(j)) { DIRE("credits fail\n"); rendre(); return -1; }
    for (int i = 0; i < g.n; i++) { const Ligne *l = &g.lignes[i]; Nom *a = &g.noms[i]; a->but = l->x + ENTREE; a->v = fois(VITESSE, l->vitesse); a->pas = fois(a->v, RAPPEL); placer(&a->la, 0, a->but, l->l); placer(&a->la, 1, l->y, l->h); a->avant = a->la; }
    memset(&pt, 0, sizeof pt); pt.taille = pt.taille_ = pt.voile = pt.monte = 1; pt.page = pt.range = -1; for (int i = 0; i < g.n; i++) if (g.lignes[i].genre <= TEXTE) pt.toutes += g.lignes[i].n; for (int i = 4; i >= 0; i--) pt.meilleur = pt.meilleur << 8 | s_.chambre.generique[i];
    memset(&moi, 0, sizeof moi); moi.geste = moi.prochain = 1; g.merci = -1; saute = frappe = quitte = 0; prendre_geste(1); srand(gettime()); defiler(); fondu = 0; fondu_blanc = 0; blanc = 0;
    snprintf(m, sizeof m, "m_staff%d.adx", j); int la = !musique_ouvrir(m, 0, 0); const int tot = la && !j; if (attente_la()) { attente_tenir(generique_du ? 4 : 3); if (tot) musique_lancer(0, 0, V_CHANSON); montrer(); } else if (tot) musique_lancer(0, 0, V_CHANSON);   // extend: the music comes with the first white over the loading picture, 2nd: when the white goes
    if (!la) DIRE("credits: no music\n"); else if (!tot) musique_lancer(0, 0, V_CHANSON); sortir_du_blanc(0, 30); u64 debut = gettime(); derniere = depart = debut;
#ifdef CREDITS_DEBUT                                                                    // trial: the beginning is run through at once
    debut -= secs_to_ticks((u32)CREDITS_DEBUT);
#endif
    while (g.fin != TERMINE) {
        musique_remplir(); lire_manettes(); f32 t = ticks_to_microsecs(gettime() - debut) * 1e-6f; int a = manette.active;
#ifdef CREDITS_T                                                                        // trial: stops at these times, long enough for a photo
        static const f32 arrets[] = {CREDITS_T}; static int ici; static u64 vu; if (!g.pas) ici = 0; if (ici < N_ELEMENTS(arrets)) { t = arrets[ici]; if (!vu) { vu = gettime(); DIRE("credits photo %d\n", ici); } else if (ticks_to_millisecs(gettime() - vu) > 1500) { vu = 0; ici++; } } else break;
#endif
        if (manette.b & SAUTER[a]) saute = 1; if (manette.b & FRAPPER[a]) frappe = 1; if (manette.menu & (A_PAUSE | A_QUITTER)) { quitte = 1; r = 1; }
#if !defined CREDITS_T && !defined CREDITS_DEBUT
        if (t > (g.pas + 1) * PAS + .25f) { debut += millisecs_to_ticks((u32)((t - (g.pas + 1) * PAS) * 1000)); t = (g.pas + 1) * PAS; }   // the disc has slept: the music has waited too, nothing is run through
#endif
        while (g.fin != TERMINE && t >= (g.pas + 1) * PAS) {
            int d = manette.dir_h, c = manette.h & COURIR[a];
#ifdef CREDITS_APPUIS                                                                   // trial: the presses of a film of the real game {from, to, button}, each at its own step
            static const struct { f32 de, a; char b; } A[] = {
#include CREDITS_APPUIS
            }; f32 u = (g.pas + 1) * PAS; d = c = 0;
            for (int i = 0; i < N_ELEMENTS(A); i++) if (A[i].de <= u && u < A[i].a + PAS) { if (u < A[i].a) { if (A[i].b == 'g') d |= 8; if (A[i].b == 'd') d |= 2; if (A[i].b == 'c') c = 1; } if (A[i].de > u - PAS) { if (A[i].b == 'x') saute = 1; if (A[i].b == 'k') frappe = 1; } }
#endif
            faire_un_pas(d, c);
        }
        f32 k = (t - g.pas * PAS) / PAS; dessiner(t, g.fin == TERMINE || k > 1 ? 1 : k < 0 ? 0 : k);
    }
    DIRE("credits %d over at %d s\n", j, (int)(g.pas * PAS)); blanc = 1; musique_fermer(); rendre(); if (!j) sauvegarde_ecrire(); return r;
}
