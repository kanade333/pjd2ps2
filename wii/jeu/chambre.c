// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// DIVA Room: a room of Extend with its furniture, the character who lives there, a guest now and then, the activities written in the scripts of the game, and the pages of its menu.
#include <math.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include "temps.h"
#include <asndlib.h>
#include "jeu.h"
#include "accueil.h"
#include "menus.h"
#include "boutique.h"
#include "chambre.h"
#include "creation.h"
#include "disque.h"
#include "musique.h"
#include "sauvegarde.h"
#include "scene.h"
#define RAD .017453293f
#define VOILE (30 / 14.f)                                 // how fast the screen turns white, and back
enum { MEUBLES = 7, POSES = 9, PLEINE = 8, TENUS = 4, BULLES = 4, DANSES = 24 };
enum { O_MOUV = 1, O_PLACE, O_ANGLE, O_VOIR, O_ALLER, O_TOURNER, O_VISAGE, O_OEIL, O_CIBLE, O_LOIN, O_VERS, O_ORBITE, O_ZOOM, O_BORNE, O_CHAISE, O_CHAISE_A, O_OBJET, O_MAIN, O_POSE, O_POSE_P, O_POSE_A, O_BULLE, O_BULLE_P, O_BULLE_F, O_NOIR, O_LIBRE, O_MODE, O_ANGLES, O_SON, O_HAUT };   // wii/outils/chambre.py
enum { G_JAUNE = 3, G_VERT, GRILLES };                    // models of the cells: first those of the floor, of the shelf and of the walls, then one alone, yellow, and green
enum { V_ACTIVITE, V_LARGE, V_DEBOUT, V_VIDE, V_BOITE };  // what is seen: the activity; the whole room around it; its character, standing; the room alone; the same, as the activity has left it
typedef struct { char magie[4]; u32 styles, places, objets, mouvements, activites, ordres, conditions; } Entete;
typedef struct { char nom[16]; f32 haut[9]; } Style;
typedef struct { f32 b[3][2]; char nom[24]; } Boite;         // smallest and biggest x, y, z
typedef struct { char nom[32]; u32 hotes; s32 invite; f32 duree; u32 ordre, ordres; } Activite;   // invite: -1 nobody, -2 anybody, else this character
typedef union { s32 i; f32 f; } Mot;
typedef struct { f32 t; s32 code; Mot p[5]; } Ordre;
typedef struct { u8 activite, qui[2], nombres, h[2][2]; } Condition;   // of a scene with a guest, in the order of the game: who (0 the host, 1 the guest; 255: anybody) and in which mood (0 BAD, 1 GOOD, 2 HAPPY), or, with nombres, between which numbers
typedef struct { Scene *s; u8 *f; } Chose;
static const Entete *e; static const Style *styles; static const Boite *boites; static const u16 (*mouvements)[2]; static const Activite *activites; static const Ordre *ordres; static const Condition *conditions;
static Chose meubles[MEUBLES], objets[POSES], tenus[TENUS], bulles, grilles[GRILLES], porte;   // porte: the object that is being placed
static struct { Perso *p; char costume[8]; int visible; f32 place[3], angle, date, de[3], vers[3], va, vd, a0, a1, ta, td; } act[2];
static struct { u8 *d; int n; } danses[DANSES];
static struct { int id, main, acteur, pose; f32 p[3], a[3]; } tenu[TENUS];             // main: 0 left, 1 right
static struct { int genre, acteur; f32 date, p[3], haut[3]; } bulle[BULLES];   // haut: where its top points
static struct { f32 p[3], a; } chaise[2];
static struct { int mode, neuf, libre, actif[4]; f32 oeil[3], cible[3], yaw, haut, loin, ecart, borne[4][2], dit[2]; int vise, tourne; struct { f32 d, duree, a[3], b[3]; } vers, tour, zoom; f32 dyaw, dhaut, dloin, sens; } cam;
static struct { int genre; f32 o[3], yaw, haut; } vue;       // and, but for the activity, from where
static struct { int zone, c, r, l, h, choix, fait, main; } curs = {-1};   // main: its place in the list, or -1; the cells under the object that is being placed, or (choix) one over what stands there; fait: it has just been placed
static int fige, theme_neuf;                                         // nothing moves in the empty room, under a question
static struct { u8 *d[2]; int joie; f32 t; } debout;         // the character who waits for a present: the two motions, whether the present is there, since when
enum { LISTES = 3, MORCEAUX = 70 };                       // playlists, and songs in each
static struct { int etat, repete, c, n, k, boucle, melange, signes; f32 t; u64 d; u16 l[MORCEAUX], m[MORCEAUX][2]; } lec;   // the player of the Music Box: 0 stopped, 1 waiting, 2 playing; its button; how many songs, the one of now; how a playlist is read: again and again, in any order, with the signs of it or not; how far the song was, since when; the songs, and the modules of their clips
typedef struct { char nom[18]; u16 n, c[MORCEAUX], m[MORCEAUX][2]; } Recueil;   // a playlist: its name; how many songs, their numbers; in the PV Gallery, the modules of the two who dance (0: the usual ones)
static int galerie_;                                      // the PV Gallery and not the Music Box: the same pages, over the background of the menus
static struct {
    const char *titre, *sous, *tete; int points, fleches, vues; f32 haut, large;   // sous: where we are in the page; tete: title of the list; fleches: 1 a tab before, 2 a tab after; haut: the middle of the title of the list
    Liste *l; void (*ligne)(int i, f32 y, int choisie); void (*cote)(void); int compte, tourne; u64 change; void (*barre)(void); const Aide *a; int na;   // cote: draws what stands beside it; compte: with how many songs there are; tourne: the stick is for the character who stands there; change: since when it is this one; barre: the help after the tabs, NULL = choose, back
} pg;
static struct { int genre, champ, h, m, la; Fenetre f; } mt;   // the page of a timer; champ: 1 the minutes; la: its dial is there; f: its text
static int activite, suivant, convive = -1; static u32 prochain; static f32 temps, monde_t; static u32 hasard_;
static f32 dt, voile, voile_v, plein, repos, vu_aide, bandes_u;   // voile: how white the screen is; plein: still so white for so many seconds; repos: since the player last moved the camera; convive: who comes to the next scene for anybody, -1 = by chance; bandes_u: the black bands of a scene with a guest, from 0 to 1
static const char *PREMIERS[PERSOS] = {"00_000", "01_000", "02_000", "03_000", "04_000", "05_001", "06_002", "07_001", "08_000"};
static const char *const noms_persos[PERSOS] = {"Hatsune Miku", "Kagamine Rin", "Kagamine Len", "Megurine Luka", "KAITO", "MEIKO", "Akita Neru", "Yowane Haku", "Sakine Meiko"};

static f32 secondes(u64 d) { return ticks_to_microsecs(gettime() - d) * 1e-6f; }
static f32 borner(f32 v, f32 a, f32 b) { return v < a ? a : v > b ? b : v; }
static u32 hasard(u32 n) { hasard_ = hasard_ * 1103515245 + 12345; return (hasard_ >> 16) % n; }
static f32 part(f32 d, f32 duree) { f32 u = duree > 0 ? (temps - d) / duree : 1; return u < 0 ? 0 : u > 1 ? 1 : u; }
static int ici(void) { int q = s_.suite.salle - 1; return q >= 0 && q < PERSOS ? q : 0; }   // whose room it is
static void fermer(Chose *c) { scene_fermer(c->s); free(c->f); c->s = NULL; c->f = NULL; }
static void ouvrir(Chose *c, const char *f, int n, int k) { char nom[24]; fermer(c); snprintf(nom, sizeof nom, f, n, k); if ((c->f = charger(nom, NULL))) c->s = scene_ouvrir(c->f); if (!c->s) DIRE("room: %s fails\n", nom); }
static void mettre_theme(void)                            // one for the whole room: its own or one of the shop, never the one of another character
{
    int s = s_.chambre.meubles[0]; if (s >= (int)e->styles || s < PERSOS) s = ici(); memset(s_.chambre.meubles, s, MEUBLES); GX_DrawDone(); for (int k = 0; k < MEUBLES; k++) ouvrir(&meubles[k], "s%02d_%d.dcw", s, k);
}
// --- where the objects stand: cells at the foot of the walls, on the big shelf, on the walls ------------------------
#define CASE 1.5f
#define LEVE 5.0f                                         // how high the object in hand is over a cell which is taken, on the floor and on the shelf
enum { SOL, ETAGERE, MUR };                               // the shelves 11 to 13 of the shop
enum { COIN = 4, BANDES = 9 };
static const struct { f32 x, y, z; s16 angle; u8 zone, n; } bandes[BANDES] = {   // n cells in a row, from the left of somebody who looks at the wall; an object never stands on two rows
    {-6, 0, -13.5f, 0, SOL, 13}, {13.5f, 0, 12, 180, SOL, 3}, {-4.5f, 0, 12, 180, SOL, 6}, {-18, 0, 7.5f, 90, SOL, 8}, {-18, 0, -6, 90, SOL, 2},   // the last one, in the corner behind the bed, is for the presents
    {7.5f, 4.5f, 12, 180, ETAGERE, 7}, {4.5f, 5, -13.49f, 0, MUR, 6}, {15, 5, 11.99f, 180, MUR, 5}, {-4.5f, 5, 11.99f, 180, MUR, 6}};
static const u8 rangees[3] = {2, 1, 3};                   // the first one: against the wall, or the highest
static const char *const noms_zones[3] = {"Floor", "Shelf", "Wall"};
static int debut_de(int b) { int c = 0; for (int i = 0; i < b; i++) if (bandes[i].zone == bandes[b].zone) c += bandes[i].n; return c; }   // its first column
static int bande_de(int zone, int c) { for (int b = 0; b < BANDES; b++) if (bandes[b].zone == zone && c < debut_de(b) + bandes[b].n) return b; return COIN; }
static int zone_de(int o) { const Article *a = boutique_article(G_OBJETS, o); return a ? a->rayon - 11 : SOL; }
static void taille(int o, int *l, int *h)                 // how many cells it takes
{
    const f32 (*b)[2] = boites[o].b; int z = zone_de(o), m = z == SOL ? 13 : z == MUR ? 6 : 7;
    *l = ceilf(fmaxf(-b[0][0], b[0][1]) / (CASE / 2) - .03f); *h = ceilf(z == SOL ? fmaxf(-b[2][0], b[2][1]) / (CASE / 2) - .02f : b[1][1] / CASE - .2f);
    if (*l < 1) *l = 1; if (*l > m) *l = m; if (*h < 1) *h = 1; if (*h > rangees[z]) *h = rangees[z];
}
static f32 ou(int zone, int c, int r, int l, int h, f32 *p)   // the middle of these cells, at the foot of what stands there; -> how it is turned
{
    int b = bande_de(zone, c); f32 a = bandes[b].angle * RAD, d = CASE * (c - debut_de(b) + l / 2.f), n = zone == MUR ? 0 : CASE * (r + h / 2.f);
    p[0] = bandes[b].x + cosf(a) * d + sinf(a) * n; p[1] = bandes[b].y + (zone == MUR ? CASE * (3 - r - h) : 0); p[2] = bandes[b].z - sinf(a) * d + cosf(a) * n; return bandes[b].angle;
}
static int glisser(int zone, int c, int l, int d, int coin)   // the column after (d = 1) or before (d = -1), for something l cells wide; coin: the corner counts too
{
    int b = bande_de(zone, c), k = c - debut_de(b) + d, a = zone == SOL ? 0 : zone == MUR ? 6 : 5, z = zone == SOL ? 3 + coin : zone == MUR ? 8 : 5; if (k >= 0 && k + l <= bandes[b].n) return c + d;
    if (zone == ETAGERE) return c;
    do { b += d; if (b < a) b = z; if (b > z) b = a; } while (bandes[b].n < l); return debut_de(b) + (d > 0 ? 0 : bandes[b].n - l);
}
static int prise(int zone, int c, int r, int l, int h, int sauf)   // what stands on these cells, but for this one: its place in the list, or -1
{
    for (int k = 0; k < POSES; k++) if (k != sauf && s_.chambre.objets[k] && zone_de(s_.chambre.objets[k] - 1) == zone) { int m, n, C = s_.chambre.reserve[k] & 63, R = s_.chambre.reserve[k] >> 6; taille(s_.chambre.objets[k] - 1, &m, &n); if (c < C + m && C < c + l && r < R + n && R < r + h) return k; }
    return -1;
}
static int place_libre(int o, int coin)                   // the first cells where it can stand, as they are kept in the save, or -1. coin: in the corner of the presents, else anywhere but there
{
    int z = zone_de(o), l, h; taille(o, &l, &h);
    for (int b = 0; b < BANDES; b++) if (bandes[b].zone == z && (b == COIN) == coin) for (int k = 0; k + l <= bandes[b].n; k++) for (int r = 0; r + h <= rangees[z]; r++) if (prise(z, debut_de(b) + k, r, l, h, -1) < 0) return r << 6 | (debut_de(b) + k);
    return -1;
}
static int poses(void) { int n = 0; for (int k = 0; k < POSES; k++) n += s_.chambre.objets[k] > 0; return n; }
static void mettre_objet(int k) { if (s_.chambre.objets[k]) ouvrir(&objets[k], "o_%03d.dcw", s_.chambre.objets[k] - 1, 0); else fermer(&objets[k]); }
static void oter(int k) { GX_DrawDone(); s_.chambre.objets[k] = 0; fermer(&objets[k]); }
static void ranger(void)                                  // chambre.reserve: the cells of the objects, then 2. A save from before had nine places of our own: each object goes to the first free cells
{
    u8 o[POSES], *c = s_.chambre.reserve; for (int k = 0; k < POSES; k++) if (s_.chambre.objets[k] > e->objets) s_.chambre.objets[k] = 0;
    if (c[POSES] == 2) return; c[POSES] = 2; memcpy(o, s_.chambre.objets, POSES); memset(s_.chambre.objets, 0, POSES);
    for (int k = 0; k < POSES; k++) if (o[k]) { int p = place_libre(o[k] - 1, 0); if (p >= 0) { s_.chambre.objets[k] = o[k]; c[k] = p; } DIRE("room: object %d of an older save goes to %d\n", o[k] - 1, p); }
}
static void tenue_de(int q, char *c)                      // what this character wears here, at home or as a guest: the last module chosen for them in Character Select (seen in 2nd), or the usual one
{
    int n = s_.chambre.reserve[POSES + 1 + q]; if (n) snprintf(c, 8, "%02d_%03d", q, n - 1); else strcpy(c, PREMIERS[q]); if (s_.accueil.perso == q + 1) snprintf(c, 8, "%02d_%03d", q, s_.accueil.module); else if (s_.accueil.perso2 == q + 1) snprintf(c, 8, "%02d_%03d", q, s_.accueil.module2);
}
static int habiller(int i, const char *c)                  // 1 = fine
{
    if (act[i].p && !strcmp(c, act[i].costume)) return 1;
    GX_DrawDone(); perso_liberer(act[i].p); act[i].p = perso_charger(c, charger); if (!act[i].p) { DIRE("room: character %s fails\n", c); act[i].costume[0] = 0; return 0; } snprintf(act[i].costume, 8, "%s", c); perso_taille(act[i].p, GRANDEURS[perso_carrure(atoi(c))]); return 1;
}
static u8 *danse(int n) { for (int i = 0; i < DANSES; i++) if (danses[i].d && danses[i].n == n) return danses[i].d; return NULL; }
static int possible(int a) { return activites[a].hotes >> atoi(act[0].costume) & 1 && activites[a].invite != atoi(act[0].costume); }

static s8 son[N_SONS][2];
static int son_de(const Mot *p, int lire)                 // the slot of a sound: who (-1 an effect, 0 to 8 this character, 10 and 11 who plays this part), which one
{
    int c = p[0].i, k = p[1].i; if (c >= 10) c = atoi(act[(c - 10) & 1].costume); else if (c >= 0 && atoi(act[0].costume) != c && !(act[1].p && atoi(act[1].costume) == c)) c = atoi(act[0].costume);   // somebody else does it: with their own voice
    for (int i = 0; i < N_SONS; i++) if (son[i][0] == c && son[i][1] == k) return i;
    if (lire) for (int i = 0; i < N_SONS; i++) if (son[i][1] < 0) { char f[16]; u32 t = 0; if (c < 0) snprintf(f, sizeof f, "ne_%02d.adx", k); else snprintf(f, sizeof f, "n%02d_%02d.adx", c, k); u8 *d = charger(f, &t); int r = son_preparer(i, d, t); son[i][0] = c; son[i][1] = k; DIRE("room sound %s: %d\n", f, r); (void)r; return i; }
    return -1;
}
// --- one activity --------------------------------------------------------------------------------------------------
static void lancer(int a)                                 // everything it needs, then its first instant
{
    const Activite *q = &activites[a]; const Ordre *o = ordres + q->ordre; int garde[DANSES] = {0}; GX_DrawDone(); u64 t0 __attribute__((unused)) = gettime();
    if (q->invite != -1) {
        int h = atoi(act[0].costume), k = q->invite; if (k < 0 && convive != h) k = convive; if (k < 0) { k = hasard(PERSOS - 1); k += k >= h; } convive = -1; char c[8]; tenue_de(k, c); if (!habiller(1, c)) habiller(1, PREMIERS[k]);
    } else if (act[1].p) { perso_liberer(act[1].p); act[1].p = NULL; act[1].costume[0] = 0; }
    for (u32 i = 0; i < q->ordres; i++) if (o[i].code == O_MOUV) for (int k = 0; k < DANSES; k++) if (danses[k].d && danses[k].n == o[i].p[1].i) garde[k] = 1;
    for (int k = 0; k < DANSES; k++) if (danses[k].d && !garde[k]) { free(danses[k].d); danses[k].d = NULL; }
    for (int k = 0; k < TENUS; k++) { fermer(&tenus[k]); memset(&tenu[k], 0, sizeof tenu[k]); tenu[k].id = tenu[k].acteur = -1; }
    for (u32 i = 0; i < q->ordres; i++) {
        const Mot *p = o[i].p;
        if (o[i].code == O_MOUV && !danse(p[1].i)) for (int k = 0; k < DANSES; k++) if (!danses[k].d) { char nom[24]; snprintf(nom, sizeof nom, "m%02d_%02d.dan", mouvements[p[1].i][0], mouvements[p[1].i][1]); danses[k].d = charger(nom, NULL); danses[k].n = p[1].i; if (!danses[k].d) DIRE("room: %s fails\n", nom); break; }
        if (o[i].code == O_OBJET && (u32)p[0].i < TENUS && tenu[p[0].i].id != p[1].i) { tenu[p[0].i].id = p[1].i; ouvrir(&tenus[p[0].i], "a_%02d.dcw", p[1].i, 0); }
    }
    sons_liberer(); memset(son, -1, sizeof son); for (u32 i = 0; i < q->ordres; i++) if (o[i].code == O_SON) son_de(o[i].p, 1);
    for (int i = 0; i < 2; i++) { act[i].visible = 0; act[i].va = act[i].td = act[i].angle = 0; act[i].vd = act[i].td = 0; memset(act[i].place, 0, 12); if (act[i].p) perso_visage_debut(act[i].p); }
    for (int i = 0; i < BULLES; i++) bulle[i].genre = -1;
    memset(chaise, 0, sizeof chaise); memset(&cam, 0, sizeof cam); cam.libre = 1; cam.vers.d = cam.tour.d = cam.zoom.d = -1; cam.sens = hasard(2) ? 1 : -1; bandes_u = 0; if (a < 256) s_.suite.scenes[a >> 5] |= 1u << (a & 31); activite = a; prochain = 0; temps = 0; suivant = -1;
    DIRE("room activity %d %s with %s, %u ms\n", a, q->nom, act[1].costume[0] ? act[1].costume : "nobody", (unsigned)ticks_to_millisecs(gettime() - t0));
}
static void regler_camera(void)                           // from what the script has just written
{
    if (!cam.neuf) return;
    int points = 0;
    if (cam.mode == 1 || cam.vise) {                      // the angles come from the two points. But somebody alone: from the script (its pitch is upwards: often the other way round than the points, and the real game does look from below), around the point it aims at, as far as the other point; what it says of the distance (O_LOIN) counts for nothing (measured on thirty pictures of extend, 15 scenes)
        f32 x = cam.cible[0] - cam.oeil[0], y = cam.oeil[1] - cam.cible[1], z = cam.cible[2] - cam.oeil[2], h = sqrtf(x * x + z * z), l = sqrtf(h * h + y * y); cam.yaw = atan2f(x, z) * 57.29578f; cam.haut = atan2f(y, h) * 57.29578f; cam.tourne = cam.mode == 1 && activites[activite].invite == -1; if (cam.tourne) { cam.haut = -cam.dit[0]; cam.yaw = cam.dit[1]; cam.ecart = l; }
        if (cam.borne[0][1] - cam.borne[0][0] > .1f || cam.borne[0][0] < -.1f) { if (cam.haut < -cam.borne[0][1]) cam.haut = -cam.borne[0][1]; if (cam.haut > -cam.borne[0][0]) cam.haut = -cam.borne[0][0]; }
        if (cam.ecart < 3) cam.ecart = l; cam.loin = cam.ecart; cam.ecart = 0; cam.vise = 0; points = 1;
        if (cam.tourne && cam.actif[3]) { f32 z = borner(0, cam.borne[3][0], cam.borne[3][1]); cam.loin += z; cam.borne[3][0] -= z; cam.borne[3][1] -= z; }   // the distance too is held to its bounds from the start (1 and 32: half a step and a step nearer)
    }
    cam.neuf = 0; f32 a = cam.yaw * .017453293f, p = cam.haut * .017453293f, d[3] = {sinf(a) * cosf(p), -sinf(p), cosf(a) * cosf(p)};
    if (!points) { f32 s = 0; for (int i = 0; i < 3; i++) s += (cam.cible[i] - cam.oeil[i]) * (cam.cible[i] - cam.oeil[i]); cam.loin = sqrtf(s); for (int i = 0; i < 3; i++) cam.cible[i] = cam.oeil[i] + d[i] * cam.loin; }
    cam.vers.d = cam.tour.d = cam.zoom.d = -1;
}
static void bouger_camera(void)
{
    if (cam.vers.d >= 0) { f32 u = part(cam.vers.d, cam.vers.duree); for (int i = 0; i < 3; i++) cam.cible[i] = cam.vers.a[i] + (cam.vers.b[i] - cam.vers.a[i]) * u; if (u >= 1) cam.vers.d = -1; }
    if (cam.tour.d >= 0) { f32 u = part(cam.tour.d, cam.tour.duree); cam.haut = cam.tour.a[0] + cam.tour.b[0] * u; cam.yaw = cam.tour.a[1] + cam.tour.b[1] * u; if (u >= 1) cam.tour.d = -1; }
    if (cam.zoom.d >= 0) { f32 u = part(cam.zoom.d, cam.zoom.duree); cam.loin = cam.zoom.a[0] + (cam.zoom.b[0] - cam.zoom.a[0]) * u; if (u >= 1) cam.zoom.d = -1; }
}
static void executer(const Ordre *o)
{
    const Mot *p = o->p; int c = p[0].i == 1, k = p[0].i & 3; f32 t = o->t;
    switch (o->code) {
    case O_MOUV: { u8 *d = danse(p[1].i); if (act[c].p && d) { perso_fondre(act[c].p, p[2].f); perso_danser(act[c].p, d, 0, !p[3].i); act[c].date = t; } break; }   // some motions start over, the others stay on their last pose
    case O_PLACE: for (int i = 0; i < 3; i++) act[c].place[i] = p[1 + i].f; act[c].vd = 0; break;
    case O_ANGLE: act[c].angle = p[1].f; act[c].td = 0; break;
    case O_VOIR: act[c].visible = p[1].i; break;
    case O_ALLER: memcpy(act[c].de, act[c].place, 12); for (int i = 0; i < 3; i++) act[c].vers[i] = p[2 + i].f; act[c].va = t; act[c].vd = p[1].f; break;
    case O_TOURNER: act[c].a0 = act[c].angle; act[c].a1 = p[2].f; act[c].ta = t; act[c].td = p[1].f; break;
    case O_VISAGE: { s32 a[4] = {p[1].i == 1, p[2].i, p[3].i, p[4].i}; perso_ordre(act[a[0]].p, p[0].i, a, t); break; }
    case O_OEIL: for (int i = 0; i < 3; i++) cam.oeil[i] = p[i].f; cam.neuf = 1; break;
    case O_CIBLE: for (int i = 0; i < 3; i++) cam.cible[i] = p[i].f; cam.neuf = cam.vise = 1; break;
    case O_ANGLES: cam.haut = p[0].f > 180 ? p[0].f - 360 : p[0].f; cam.yaw = p[1].f; cam.dit[0] = cam.haut; cam.dit[1] = cam.yaw; cam.neuf = 1; break;
    case O_LOIN: cam.ecart = p[0].f; cam.neuf = 1; break;
    case O_MODE: cam.mode = p[0].i; break;
    case O_VERS: { regler_camera(); f32 a = cam.yaw * .017453293f, h = cam.haut * .017453293f, d[3] = {sinf(a) * cosf(h), -sinf(h), cosf(a) * cosf(h)}; for (int i = 0; i < 3; i++) { cam.vers.a[i] = cam.cible[i]; cam.vers.b[i] = p[1 + i].f + d[i] * cam.loin; } cam.vers.d = t; cam.vers.duree = p[0].f; break; }   // the eye goes there, looking the same way
    case O_ORBITE: regler_camera(); cam.tour.a[0] = cam.haut; cam.tour.a[1] = cam.yaw; cam.tour.b[0] = p[2].f; cam.tour.b[1] = p[3].f; cam.tour.d = t; cam.tour.duree = p[1].f; break;
    case O_ZOOM: regler_camera(); cam.zoom.a[0] = cam.loin; cam.zoom.b[0] = p[1].f; cam.zoom.d = t; cam.zoom.duree = p[0].f; break;
    case O_BORNE: cam.actif[k] = p[1].i; cam.borne[k][0] = p[2].f; cam.borne[k][1] = p[3].f; break;
    case O_CHAISE: for (int i = 0; i < 3; i++) chaise[k & 1].p[i] = p[1 + i].f; break;
    case O_CHAISE_A: chaise[k & 1].a = p[1].f; break;
    case O_MAIN: tenu[k].acteur = p[1].i & 1; tenu[k].main = p[2].i; tenu[k].pose = 0; break;
    case O_POSE: tenu[k].pose = p[1].i; if (p[1].i) tenu[k].acteur = -1; break;
    case O_POSE_P: for (int i = 0; i < 3; i++) tenu[k].p[i] = p[1 + i].f; break;
    case O_POSE_A: for (int i = 0; i < 3; i++) tenu[k].a[i] = p[1 + i].f; break;
    case O_BULLE: bulle[k].acteur = p[1].i & 1; bulle[k].genre = p[2].i; bulle[k].date = t; break;
    case O_BULLE_P: bulle[k].haut[0] = bulle[k].haut[2] = 0; bulle[k].haut[1] = 1; bulle[k].acteur = -1; bulle[k].genre = p[1].i; bulle[k].date = t; for (int i = 0; i < 3; i++) bulle[k].p[i] = p[2 + i].f; break;
    case O_HAUT: for (int i = 0; i < 3; i++) bulle[k].haut[i] = p[1 + i].f; break;
    case O_BULLE_F: bulle[k].genre = -1; break;
    case O_NOIR: voile_v = (p[0].i ? 1 : -1) / (p[2].f > .05f ? p[2].f : .05f); break;
    case O_LIBRE: cam.libre = p[0].i; break;
    case O_SON: { int i = son_de(p, 0); son_jouer(i, s_.son_bruits * (p[0].i < 0 ? 89 : 126) / 7); DIRE("room plays %d at %d ms\n", i, (int)(t * 1000)); break; }
    }
}
static void avancer(f32 dt)
{
    const Activite *q = &activites[activite]; const Ordre *o = ordres + q->ordre; temps += dt; monde_t += dt; bouger_camera(); if (!cam.libre && voile <= 0) bandes_u = borner(bandes_u + dt / .233f, 0, 1);   // once the white has gone
    for (; prochain < q->ordres && o[prochain].t <= temps; prochain++) executer(&o[prochain]);
    regler_camera();
    for (int i = 0; i < 2; i++) {
        if (act[i].vd > 0) { f32 u = part(act[i].va, act[i].vd); for (int k = 0; k < 3; k++) act[i].place[k] = act[i].de[k] + (act[i].vers[k] - act[i].de[k]) * u; if (u >= 1) act[i].vd = 0; }
        if (act[i].td > 0) { f32 u = part(act[i].ta, act[i].td); act[i].angle = act[i].a0 + (act[i].a1 - act[i].a0) * u; if (u >= 1) act[i].td = 0; }
    }
}
static int va(const Condition *c, int k, int q)           // this character can be the host (k = 0) or the guest (k = 1) of this scene
{
    static const u8 h[3] = {1, 2, 0}; return (c->qui[k] == 255 || c->qui[k] == q) && !c->nombres && h[s_.suite.libre[q] % 3] == c->h[k][0];   // three scenes ask for numbers: what they count was never seen in the real game, they do not come
}
static int au_hasard(int seul)                            // what comes next by itself: once in ten a scene with a guest (48 for about 450 others in extend), one of the first ten that the moods of both allow (it never shows the next ones); none: alone. For anybody, the first one in their order who has the mood (in extend, always Rin at Miku's, 8 times; in 2nd, always Miku at Rin's, 6 times). The same one may come again, and two guests in a row too (seen in extend)
{
    int h = atoi(act[0].costume), n = 0, r = activite; convive = -1;
#ifdef SUITE                                              // for the tests: these ones, in this order, with this guest
#ifndef CONVIVE
#define CONVIVE -1
#endif
    static const s16 suite[] = {SUITE}; static u32 k_; if (!seul && k_ < N_ELEMENTS(suite)) { convive = CONVIVE; return suite[k_++]; }
#endif
    if (!seul && !hasard(10)) for (u32 i = 0; i < e->conditions && n < 10; i++) { const Condition *c = &conditions[i]; int k = -1; if (va(c, 0, h)) for (int q = PERSOS - 1; q >= 0; q--) if (q != h && va(c, 1, q)) k = q; if (k >= 0 && !hasard(++n)) { r = c->activite; convive = k; } }
    if (!n) for (u32 i = 0; i < e->activites; i++) if (possible(i) && activites[i].invite == -1 && !hasard(++n)) r = i;
    return r;
}

// --- the picture ----------------------------------------------------------------------------------------------------
static void tourner(M44 m, const f32 *p, f32 ax, f32 ay, f32 az)
{
    const f32 k = .017453293f; f32 cx = cosf(ax * k), sx = sinf(ax * k), cy = cosf(ay * k), sy = sinf(ay * k), cz = cosf(az * k), sz = sinf(az * k);
    M44 r = {{cy * cz, cy * sz, -sy, 0}, {sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy, 0}, {cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy, 0}, {p[0], p[1], p[2], 1}}; memcpy(m, r, sizeof r);
}
static void poser_scene(Scene *s, int groupe, f32 t, const f32 *p, f32 ax, f32 ay, f32 az)
{
    static M44 m[240]; static int n; n = (n + 1) % N_ELEMENTS(m); tourner(m[n], p, ax, ay, az); scene_placer(m[n]); scene_dessiner(s, groupe, t, 0, 1); scene_placer(NULL);
}
static f32 oeil[3];
static void regarder(const f32 *o, f32 yaw, f32 haut)     // from there; degrees: yaw 0 towards +z, haut downwards
{
    f32 a = yaw * RAD, p = haut * RAD, z[3] = {-sinf(a) * cosf(p), sinf(p), -cosf(a) * cosf(p)}, x[3] = {-cosf(a), 0, sinf(a)}; memcpy(oeil, o, sizeof oeil);
    M44 m = {{x[0], 0, x[2], 0}, {z[1] * x[2], z[2] * x[0] - z[0] * x[2], -z[1] * x[0], 0}, {z[0], z[1], z[2], 0}, {o[0], o[1], o[2], 1}}; scene_regarder(m, 54.43f, .3f, 300);
}
static void parler(int k, const f32 *o)                   // a bubble, over the head or where the script puts it: it always faces the camera, from above too
{
    static M44 m[2 * BULLES]; static int n; f32 y[3] = {0, 1, 0}, z[3], d = 0, l = 0; if (!o) { memcpy(y, bulle[k].haut, sizeof y); o = bulle[k].p; }
    for (int i = 0; i < 3; i++) { z[i] = oeil[i] - o[i]; l += z[i] * z[i]; } if (l < 1e-6f) return; l = 1 / sqrtf(l); for (int i = 0; i < 3; i++) z[i] *= l; l = 0; for (int i = 0; i < 3; i++) d += y[i] * z[i]; for (int i = 0; i < 3; i++) { y[i] -= d * z[i]; l += y[i] * y[i]; }
    if (l < 1e-6f) return; l = 1 / sqrtf(l); for (int i = 0; i < 3; i++) y[i] *= l;
    M44 r = {{y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0], 0}, {y[0], y[1], y[2], 0}, {z[0], z[1], z[2], 0}, {o[0], o[1], o[2], 1}};
    n = (n + 1) % N_ELEMENTS(m); memcpy(m[n], r, sizeof r); scene_placer(m[n]); scene_dessiner(bulles.s, bulle[k].genre, temps - bulle[k].date, 0, 1); scene_placer(NULL);
}
static int tenir_camera(void)                             // what the player adds to the camera stays within the bounds of the script; 1 = it was at one end of its turn
{
    f32 a = -cam.borne[0][1], b = -cam.borne[0][0], v = cam.haut, d = cam.dyaw; if (v < a) a = v; if (v > b) b = v; cam.dhaut = cam.actif[0] ? borner(cam.dhaut, a - v, b - v) : borner(cam.dhaut, -89 - v, 89 - v);   // never a jump when the activity begins outside of them
    cam.dloin = borner(cam.dloin, cam.borne[3][0] < 0 ? cam.borne[3][0] : 0, cam.borne[3][1] > 0 ? cam.borne[3][1] : 0);
    if (!cam.actif[1]) return 0;
    a = cam.borne[1][0]; b = cam.borne[1][1]; v = cam.yaw + 180; if (cam.tourne) { cam.dyaw = borner(d, a - v, b - v); return cam.dyaw != d; }   // the angles of the script are held to the bounds as plain numbers: outside of them the camera jumps to one end as soon as it moves, by itself or not (seen in extend: 16, 19, 22, 27)
    while (v > b) v -= 360; while (v < a) v += 360; if (v > b) { if (v - b < a + 360 - v) b = v; else { v -= 360; a = v; } }
    cam.dyaw = borner(d, a - v, b - v); return cam.dyaw != d;
}
static void viser(void)                                   // the camera of the script, moved by the player
{
    static const f32 mur[3][2] = {{-17, 16.5f}, {.6f, 12.4f}, {-12.6f, 11.4f}}; f32 yaw = cam.yaw + cam.dyaw, haut = cam.haut + cam.dhaut, loin = cam.loin + cam.dloin; if (loin < 3) loin = 3;
    f32 a = yaw * RAD, p = haut * RAD, z[3] = {-sinf(a) * cosf(p), sinf(p), -cosf(a) * cosf(p)}, o[3];
    if (fabsf(cam.dyaw) + fabsf(cam.dhaut) + fabsf(cam.dloin) > .01f) for (int i = 0; i < 3; i++) { f32 v = cam.cible[i] + z[i] * loin; if (fabsf(z[i]) > .001f && (v < mur[i][0] || v > mur[i][1])) { f32 l = (borner(v, mur[i][0], mur[i][1]) - cam.cible[i]) / z[i]; if (l > 2 && l < loin) loin = l; } }   // stops at the walls
    for (int i = 0; i < 3; i++) o[i] = cam.cible[i] + z[i] * loin; regarder(o, yaw, haut);
}
static void viser_case(void)                              // in front of the cells of the cursor
{
    static const f32 loin[3] = {17, 10, 10}, bas[3] = {60, 30, 0}; f32 p[3], a = ou(curs.zone, curs.c, curs.r, curs.l, curs.h, p), l = loin[curs.zone], b = bas[curs.zone] * RAD; if (curs.zone == MUR) p[1] += CASE * curs.h / 2;
    vue.genre = V_VIDE; vue.o[0] = p[0] + sinf(a * RAD) * l * cosf(b); vue.o[1] = p[1] + l * sinf(b); vue.o[2] = p[2] + cosf(a * RAD) * l * cosf(b); vue.yaw = a + 180; vue.haut = bas[curs.zone];
}
static int genant(const f32 *b, const f32 *p, f32 angle)  // an object against the camera, or between it and what it looks at or a face
{
    f32 a = angle * .017453293f, c = cosf(a), s = sinf(a), q[4][3]; int n = 2; const f32 *vu[4] = {oeil, cam.cible}; f32 part[4] = {0, .75f};
    for (int i = 0; i < 2; i++) { const f32 *o = act[i].p && act[i].visible ? perso_os(act[i].p, "head") : NULL; if (o) { vu[n] = o + 12; part[n++] = .92f; } }
    for (int i = 0; i < n; i++) { f32 d[3]; for (int k = 0; k < 3; k++) d[k] = oeil[k] + (vu[i][k] - oeil[k]) * part[i] - p[k]; q[i][0] = d[0] * c - d[2] * s; q[i][1] = d[1]; q[i][2] = d[0] * s + d[2] * c; }
    int dans = 1; for (int k = 0; k < 3; k++) if (q[0][k] < b[2 * k] - .8f || q[0][k] > b[2 * k + 1] + .8f) dans = 0; if (dans) return 1;
    for (int i = 1; i < n; i++) {
        f32 u = 0, v = 1; for (int k = 0; k < 3; k++) { f32 d = q[i][k] - q[0][k]; if (fabsf(d) < .0001f) { if (q[0][k] < b[2 * k] || q[0][k] > b[2 * k + 1]) { v = -1; break; } continue; } f32 x = (b[2 * k] - q[0][k]) / d, y = (b[2 * k + 1] - q[0][k]) / d; if (x > y) { f32 z = x; x = y; y = z; } if (x > u) u = x; if (y < v) v = y; }
        if (u < v) return 1;
    }
    return 0;
}
static void cellule(int g, int z, int c, int r) { f32 p[3], a = ou(z, c, r, 1, 1, p); if (z == MUR) p[1] += CASE / 2; if (grilles[g].s) poser_scene(grilles[g].s, 0, monde_t, p, z == MUR ? 90 : 0, a, 0); }
static void cellules(void)
{
    for (int z = SOL; z <= MUR; z++) if ((curs.choix || z == curs.zone) && grilles[z].s) scene_dessiner(grilles[z].s, 0, monde_t, 0, 1);
    for (int k = 0; k < POSES; k++) { int o = s_.chambre.objets[k] - 1, l, h; if (o < 0 || !objets[k].s || (!curs.choix && zone_de(o) != curs.zone)) continue; taille(o, &l, &h); for (int i = 0; i < l * h; i++) cellule(G_VERT, zone_de(o), (s_.chambre.reserve[k] & 63) + i % l, (s_.chambre.reserve[k] >> 6) + i / l); }
    if (!curs.fait) for (int i = 0; i < curs.l * curs.h; i++) cellule(G_JAUNE, curs.zone, curs.c + i % curs.l, curs.r + i / curs.l);
    if (porte.s) { f32 p[3], a = ou(curs.zone, curs.c, curs.r, curs.l, curs.h, p); if (curs.zone == MUR) { p[0] += .5f * sinf(a * RAD); p[2] += .5f * cosf(a * RAD); } else p[1] += prise(curs.zone, curs.c, curs.r, curs.l, curs.h, curs.main) < 0 ? .5f : LEVE; poser_scene(porte.s, 0, monde_t, p, 0, a, 0); }   // in hand: away from its place
}
static void dessiner(void)
{
    static const f32 coin_[3]; static M44 mains[TENUS]; if (vue.genre) regarder(vue.o, vue.yaw, vue.haut); else viser(); if (vue.genre > V_LARGE && !fige && theme_neuf) monde_t += dt; int range = vue.genre == V_DEBOUT || vue.genre == V_VIDE;   // range: the chairs are back in their places
   
    for (int k = 0; k < MEUBLES; k++) if (meubles[k].s) { if (k == 3 || k == 4) poser_scene(meubles[k].s, 0, monde_t, range ? coin_ : chaise[k - 3].p, 0, range ? 0 : chaise[k - 3].a, 0); else scene_dessiner(meubles[k].s, 0, monde_t, 0, 1); }
    for (int k = 0; k < POSES; k++) if (objets[k].s) {
        int o = s_.chambre.objets[k] - 1, l, h; f32 p[3]; taille(o, &l, &h); f32 a = ou(zone_de(o), s_.chambre.reserve[k] & 63, s_.chambre.reserve[k] >> 6, l, h, p);
        if (vue.genre || !genant((f32 *)&boites[o], p, a)) poser_scene(objets[k].s, 0, monde_t, p, 0, a, 0);
    }
    if (curs.zone >= 0) cellules();
    if (vue.genre == V_DEBOUT) {
        static const f32 p[3] = {0, 0, -4.79f}; debout.t += dt; perso_placer(act[0].p, p, 0); perso_poser(act[0].p, debout.t, debout.t); perso_ombre(act[0].p, .06f); perso_dessiner(act[0].p);
        const f32 *o = debout.joie && bulles.s ? perso_os(act[0].p, "head") : NULL; if (o) poser_scene(bulles.s, 5, debout.t, o + 12, 0, vue.yaw + 180, 0);
    } else if (vue.genre <= V_LARGE) {
        for (int i = 0; i < 2; i++) if (act[i].p && act[i].visible) { perso_placer(act[i].p, act[i].place, act[i].angle); perso_poser(act[i].p, temps - act[i].date, temps); }
        for (int i = 0; i < 2; i++) if (act[i].p && act[i].visible && fabsf(act[i].place[1]) < .6f) perso_ombre(act[i].p, .06f);
        for (int i = 0; i < 2; i++) if (act[i].p && act[i].visible) perso_dessiner(act[i].p);
        for (int k = 0; k < TENUS; k++) if (tenus[k].s) {
            if (tenu[k].acteur < 0) { if (tenu[k].pose) poser_scene(tenus[k].s, 0, temps, tenu[k].p, tenu[k].a[0], tenu[k].a[1], tenu[k].a[2]); continue; }
            const f32 *o = act[tenu[k].acteur].visible ? perso_os(act[tenu[k].acteur].p, tenu[k].main ? "R_hand" : "L_hand") : NULL; if (!o) continue;
            memcpy(mains[k], o, sizeof(M44)); for (int i = 0; i < 3; i++) mains[k][i][3] = 0; mains[k][3][3] = 1; scene_placer(mains[k]); scene_dessiner(tenus[k].s, 0, temps, 0, 1); scene_placer(NULL);
        }
        for (int k = 0; k < BULLES; k++) if (bulles.s && bulle[k].genre >= 0) {   // above the head, facing the camera
            const f32 *o = bulle[k].acteur >= 0 ? perso_os(act[bulle[k].acteur].p, "head") : NULL; if (bulle[k].acteur >= 0 && (!o || !act[bulle[k].acteur].visible)) continue;
            parler(k, o ? o + 12 : NULL);
        }
    }
    scene_transparents(1); a_plat();
}

// --- the timers: one at a time, they run while the room is there ----------------------------------------------------
#ifndef MINUTE
#define MINUTE 60                                         // seconds; shorter for the tests
#endif
enum { T_SOMMEIL = 1, T_RAPPEL, T_REVEIL };
static const char *const noms_minuteries[4] = {"", "Sleep timer", "Navigate timer", "Wake-up timer"};
static struct { int genre, minutes; u64 fin; } minuterie; static int coups, reveille; static u64 coup_d; static Fenetre bonjour; static int sonne;   // coups: how many times the alarm is still heard; reveille: the minute that has rung; sonne: the window of the morning is there
static void musique_chambre(void) { musique_arreter(); son_musique(NULL); son_musique("m_room.adx"); }   // from its beginning
static void musique_suivante(const char *nom, f32 total) { musique_passage(0, .65f, total); son_musique(NULL); son_musique(nom); }   // the one of now goes down first (extend, when it rings and when it is answered)
static int regle(char *t)                                 // which one is set, and to what
{
    int g = s_.suite.reveil ? T_REVEIL : minuterie.genre; if (t) { if (g == T_REVEIL) sprintf(t, "%02d:%02d", s_.suite.heure % 24, s_.suite.minute % 60); else sprintf(t, "%02d:00", minuterie.minutes); } return g;
}
static void minuteries(void)
{
    u64 t = gettime(); time_t h = time(NULL); struct tm *j = localtime(&h); int m = j->tm_hour * 60 + j->tm_min;
    if (minuterie.genre && t >= minuterie.fin) {
        int g = minuterie.genre; minuterie.genre = 0; if (g == T_SOMMEIL) { DIRE("room goes to sleep\n"); quitter_console(SYS_POWEROFF); }
        coups = 75; coup_d = t; DIRE("room rings\n");
    }
    if (coups && t >= coup_d) { coups--; coup_d += microsecs_to_ticks(133500); son_bruit(B_ALARME); if (!coups) DIRE("room rang\n"); }
    if (s_.suite.reveil && m == s_.suite.heure * 60 + s_.suite.minute && m != reveille) {
        char g[16]; snprintf(g, sizeof g, "%02u.adx", (unsigned)s_.suite.reserve[1]); s_.suite.reveil = 0; lec.etat = 0; bonjour = (Fenetre){gettime()}; sonne = 1; musique_suivante(g, .65f); DIRE("room wakes up with %s\n", g);
    }
    reveille = m;
}

// --- every image of the room and of its pages -----------------------------------------------------------------------
static f32 vu_l, vu_v; static u64 avant; static Image chambre_img, articles_img;   // vu_l: how visible the list of a page is; vu_v: whether it comes or goes
static void debut(int libre)                              // libre: the stick moves the camera
{
    musique_remplir(); manettes_perso = libre; lire_manettes(); manettes_perso = 0; if (!e && !galerie_) return;
    u64 t = gettime(); dt = ticks_to_microsecs(t - avant) * 1e-6f; avant = t; if (dt > .1f) dt = 1 / 60.f;
    vu_l = borner(vu_l + vu_v * dt, 0, 1); if (plein > 0) plein -= dt; else voile = borner(voile + voile_v * dt, 0, 1);
    if (e) minuteries(); if (sonne && fenetre_prete(&bonjour) && manette.menu & (A_OK | A_RETOUR | A_QUITTER)) { son_bruit(B_OK); fenetre_fermer(&bonjour); musique_suivante("m_room.adx", .93f); }
    if (sonne || voile >= 1) manette.menu = manette.b = manette.dir_b = manette.dir_h = manette.px = manette.py = 0;   // nothing is heard from the buttons then
}
static void fin(void)
{
    if (!e && !galerie_) { montrer(); return; }
    if (sonne) { f32 y, a = fenetre_cadre(&bonjour, 132, 2, &y); if (a > 0) { u32 c = 0xFFFFFF00 | (int)(255 * a); ecrire(0, 240, y, 12, 1, c, "Good morning!"); ecrire(0, 240, y + 20, 12, 1, c, "It is %02d:%02d.", s_.suite.heure, s_.suite.minute); } if (a < 0) sonne = 0; }
    blanc = voile; montrer();
}
static void eclaircir(f32 s) { voile = 1; plein = s; voile_v = -VOILE; avant = gettime(); }   // the next images come out of the white, after so long
static void durer(void (*page_)(void), f32 s) { u64 d = gettime(); while (secondes(d) < s) { debut(0); page_(); fin(); } }
void blanchir(void (*page_)(void))
{
    if (!e && !galerie_) { for (int i = 1; i <= BLANC; i += pas60) { debut(0); page_(); blanc = (f32)i / BLANC; montrer(); } return; }
    plein = 0; voile_v = VOILE; while (voile < 1) { debut(0); page_(); fin(); }
}
void illustration(void)
{
    static Image im; char f[24]; snprintf(f, sizeof f, "image_%03d.tex", image_au_hasard()); attente(image_relire(&im, f) ? NULL : &im);
}
static int sans_titre, vite, seul_ok;                     // with a yes: the title and its band go away; the white comes at once. seul_ok: 1 only OK in the bar, 2 the bar of the page stays
static u64 repondu;                                       // when the last question was answered
f32 demander_large;
int demander_clair, demander_sombre;                      // the page keeps its light under the next question; or stays dark until its window is gone, after a yes
static void (*repondre)(void);                           // done once, when the next window is answered
void (*demander_dessus)(void);
int demander(void (*page_)(void), int oui, const char *l1, const char *l2, const char *l3)
{
    static const Aide au_choix[] = {{A_OK, "Choose"}, {A_RETOUR, "Cancel"}}, a0[] = {{A_OK, "OK"}, {A_RETOUR, "Cancel"}}; const Aide *a1 = e && (galerie_ || vue.genre == V_BOITE) ? a0 : au_choix; const char *l[3] = {l1, l2, l3}; int n = l3 ? 3 : l2 ? 2 : 1, r = 0; f32 w = 0, y; for (int i = 0; i < n; i++) if (6 * strlen(l[i]) > w) w = 6 * strlen(l[i]);
    Fenetre f = {gettime()}; f.clair = demander_clair; if (l3) { f.l = demander_large > 0 ? demander_large : 296; f.serre = !oui; } demander_large = 0; if (e && vue.genre >= V_VIDE) fige = 1; DIRE("page question: %s\n", *l1 ? l1 : l2);   // three lines: always the same window
    for (;;) {
        debut(0); if (fenetre_prete(&f) && manette.menu & (oui ? A_OK | A_RETOUR | A_QUITTER : A_OK)) { r = (manette.menu & A_OK) != 0; son_bruit(r ? B_OK : B_RETOUR); fenetre_fermer(&f); f.clair = !(r && demander_sombre); repondu = f.d; if (r && sans_titre) pg.titre = NULL; if (repondre) { repondre(); repondre = NULL; } }   // the page is bright again at once
        if (r && vite && secondes(f.d) > .025f) { plein = 0; voile_v = VOILE; } page_(); f32 s = f.ferme ? secondes(f.d) * 10 : 0; if (s < 1 && seul_ok < 2) { opacite(1 - s); aide(oui && !seul_ok ? a1 : a0, 1 + (oui && !seul_ok)); opacite(1); } f32 a = fenetre_cadre(&f, w, l3 ? 4 : n + oui, &y); if (a >= 0 && !f.clair && demander_dessus) demander_dessus();
        if (a > 0) { for (int i = 0; i < n; i++) ecrire(0, 240, y + 20 * i, 12, 1, 0xFFFFFF00 | (int)(255 * a), "%s", l[i]); if (oui) oui_non(n + 1, a, "Yes", "No"); }
        fin(); if (a < 0) { if (!oui || !r) fige = 0; return r; }
    }
}
int taper(void (*page_)(void), char *t, int maxi)         // 1 = changed
{
    static const char *const k[7] = {"ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", "abcdefghijklm", "nopqrstuvwxyz", "0123456789 .,", "!?'\"-_+*/=()&", "#%:;<>[]@$~^|"};
    static const Aide q[] = {{15, "Move"}, {A_OK, "Type"}, {A_AUTRE, "Delete"}, {A_APRES, "Done"}, {A_RETOUR, "Cancel"}}; char w[40]; snprintf(w, sizeof w, "%.*s", maxi, t); int x = 0, y = 0; DIRE("page keyboard\n");
    for (int im = 0;; im++) {
        debut(0); u32 m = manette.menu; int n = strlen(w); if (m & 15) son_bruit(B_CURSEUR); x = (x + (m & A_DROITE ? 1 : m & A_GAUCHE ? 12 : 0)) % 13; y = (y + (m & A_BAS ? 1 : m & A_HAUT ? 6 : 0)) % 7;
        if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); return 0; } if (m & (A_APRES | A_PAUSE)) { son_bruit(B_OK); strcpy(t, w); return 1; } if (m & A_OK && n < maxi) { w[n] = k[y][x]; w[n + 1] = 0; son_bruit(B_OK); } if (m & A_AUTRE && n) { w[n - 1] = 0; son_bruit(B_RETOUR); }
        page_(); rectangle(60, 48, 360, 24, 0x101828E0); ecrire(0, 70, 60, 14, 0, 0xFFFFFFFF, "%s%s", w, im % 40 < 20 && n < maxi ? "_" : ""); ecrire(0, 412, 60, 10, 2, 0xC8E8FFFF, "%d / %d", n, maxi);
        for (int j = 0; j < 7; j++) for (int i = 0; i < 13; i++) { f32 X = 72 + i * 28, Y = 92 + j * 22; rectangle(X - 12, Y - 10, 24, 20, i == x && j == y ? 0x2098E0FF : 0x182238C0); if (k[j][i] == ' ') ecrire(0, X, Y, 8, 1, 0xC8E8FFFF, "Space"); else ecrire(0, X, Y, 13, 1, 0xFFFFFFFF, "%c", k[j][i]); }
        aide(q, 5); fin();
    }
}
static int bonus_du(void) { return s_.boutique.verrou && s_.suite.reserve[0] != s_.parties % 255 + 1; }   // the first use of the room since the last song
static void icone(void)                                   // a timer runs, or a bonus waits; then how a playlist is read
{
    int g = regle(NULL) != 0; f32 x = 451; if (!galerie_ && bonus_du()) { coin(&chambre_img, 125, 88, 20, 20, x, 23, 0xFFFFFFFF); x -= 23; } if (!galerie_ && g) { coin(&chambre_img, 185, 88, 20, 20, x, 23, 0xFFFFFFFF); x -= 23; } if (!lec.signes) return;
    if (lec.boucle) { coin(&chambre_img, 165, 88, 20, 20, x, 23, 0xFFFFFFFF); x -= 23; } if (lec.melange) coin(&chambre_img, 145, 88, 20, 20, x, 23, 0xFFFFFFFF);
}
static void page_vue(void)                                // the activity as it is now
{
    dessiner(); if (!cam.libre) { rectangle(480 - 480 * bandes_u, 0, 480 * bandes_u, 22, 0x000000FF); rectangle(0, 250, 480 * bandes_u, 22, 0x000000FF); } if (!pg.titre) icone();
}

// --- the pages of the menu: a title, a list with its tabs on the left, an article on the right ----------------------
enum { PROPRE = 0xFFFF };                                 // among the themes: the one of the room itself, which is not in the shop
static u16 rayon_[80]; static const char *const *lignes_;
static void entete(void)
{
    if (!pg.titre) return; poser(&fond, 0, 0, 480, 20, 240, 10, 480, 20, 0xFFFFFFFF); poser(&titre_img, 208, 0, 16, 16, 11, 9, 16, 16, 0xFFFFFFFF); ecrire(1, 24, 9, 13, 0, 0xDEFAFCFF, "%s", pg.titre); if (pg.points) points_titre(s_.boutique.points); if (!mt.genre) icone();
}
static void page_nue(void) { if (galerie_) { page_nue_ = !pg.titre; camera_pres(0, 0); page_avec("PV Gallery", 1); page_nue_ = 0; icone(); return; } if (vue.genre) { dessiner(); if (!pg.titre) icone(); } else page_vue(); entete(); }   // what is seen under a question
int liste_bouger(Liste *q, int vues)
{
    u32 m = manette.menu; int a = q->c, neuf = (manette.dir_b & (A_HAUT | A_BAS)) != 0, v = m & A_BAS ? 1 : m & A_HAUT ? -1 : 0; if (q->n < 1) return 0;
    if (v) { q->c += v; if (q->c < 0) q->c = neuf ? q->n - 1 : 0; if (q->c >= q->n) q->c = neuf ? 0 : q->n - 1; }
    if (m & (A_GAUCHE | A_DROITE)) { v = m & A_DROITE ? vues : -vues; q->c = borner(q->c + v, 0, q->n - 1); q->h += v; }
    if (q->h > q->c) q->h = q->c; if (q->h > q->n - vues) q->h = q->n - vues; if (q->h < q->c - vues + 1) q->h = q->c - vues + 1; if (q->h < 0) q->h = 0;
    if (q->c == a) return 0; son_bruit(B_CURSEUR); return 1;
}
static void ligne_texte(f32 y, int choisie, const char *t) { ecrire(0, 31, y, 12, 0, choisie ? 0xFFFFFFFF : 0xFFFFFF80, "%s", t); }
static void ligne_menu(int i, f32 y, int choisie) { ligne_texte(y, choisie, lignes_[i]); }
static int ouvert(int i) { return i == PROPRE || boutique_libre(articles[i].genre, articles[i].cle); }
static void ligne_article(int i, f32 y, int choisie) { int k = rayon_[i]; if (k != PROPRE && boutique_frais(&articles[k])) coin(&petits, 0, 82, 20, 8, 17, y - 7, choisie ? 0xFFFFFFFF : 0xFFFFFF80); ligne_texte(y, choisie, !ouvert(k) ? FERME : k == PROPRE ? "Cyber spot" : articles[k].nom); }
static void ligne_morceau(int i, f32 y, int choisie) { titre_chanson(rayon_[i], pg.large > 400 ? 32 : 31, y, pg.large - 64, 0, choisie ? 0xFFFFFFFF : 0xFFFFFF80); }
void liste_dessiner(const Liste *q, f32 y0, f32 L, int vues, const char *tete, int fleches, void (*ligne)(int i, f32 y, int choisie))
{
    static const u8 ba[3] = {74, 12, 100}, bb[3] = {30, 12, 30}, lb[3] = {4, 12, 4}, hb[3] = {10, 12, 10}, ra[3] = {10}, rb[3] = {10, 8, 10};   // every piece is put point for point where the real game has it
    f32 x0 = L > 400 ? 8 : 7, H = 20 * vues - 8, t = q->n > vues ? H * vues / q->n : H, d = q->n > vues ? (H - t) * q->h / (q->n - vues) : 0, x = x0 + L - 9; int apres = q->h + vues < q->n;
    if (tete) { cadre(0, 0, ba, hb, x0, y0 - 13.5f, L, 32, 0xFFFFFFFF); ecrire(0, x0 + L / 2 - 7, y0, 12, 1, 0xFFFFFFFF, "%s", tete); poser_tourne(&cadres, fleches & 1 ? 197 : 213, 71, 14, 14, x0 + 16, y0 + .5f, 14, 14, -90 * RAD, 0xFFFFFFFF); poser_tourne(&cadres, fleches & 2 ? 197 : 213, 71, 14, 14, x - 7, y0 + .5f, 14, 14, 90 * RAD, 0xFFFFFFFF); }   // without the edge: there is a line of something else in it
    cadre(0, 32, ba, bb, x0, y0 + 14.5f, L, 20 * vues + 30, 0xFFFFFFFF);
    for (int k = 0; k < vues; k++) { f32 y = y0 + 39.5f + 20 * k; int i = q->h + k; cadre(0, 104, ba, lb, x0, y - 10, L, 20, 0xFFFFFFFF); if (i >= q->n) continue; if (i == q->c) curseur(x0 + 3, y - 10, L - 24); ligne(i, y, i == q->c); }
    cadre(186, 70, ra, rb, x - 5, y0 + 30.5f, 10, 20 * vues - 2, 0xFFFFFFFF); rectangle(x - 2, y0 + 33.5f + d, 4, t, 0x30C2FFFF);
    poser(&cadres, q->h ? 197 : 209, 87, 10, 10, x, y0 + 23.5f, 10, 10, 0xFFFFFFFF); poser(&cadres, apres ? 197 : 209, 87, 10, 10, x, y0 + 35.5f + 20 * vues, 10, -10, 0xFFFFFFFF);
}
static int possede(const Article *a) { return boutique_epuise() ? boutique_nombre(a->genre, a->cle) : boutique_max(a); }   // everything open: always as many as can be
static void boite_article(void)
{
    int k = rayon_[pg.l->c], la = ouvert(k), n = 206; const Article *a = k == PROPRE ? NULL : &articles[k]; f32 t = 64 * borner(.6f + secondes(pg.change) * 2, 0, 1);
    if (la) n = !a ? e->objets + ici() : a->genre == G_STYLES ? e->objets + a->cle : a->cle; coin(&vitrine, 186, 0, 258, 236, 233, 23, 0xFFFFFFFF); coin(&vitrine, 0, 0, 186, 218, 274, 17, 0xFFFFFFFF); if (articles_img.l) poser(&articles_img, n % 16 * 64, n / 16 * 64, 64, 64, 366, 79, t, t, 0xFFFFFFFF);   // 206: NO IMAGE
    ombre_texte = 0; if (!la) for (int i = 0; i < 3; i++) ecrire(0, 366, 156 + 18 * i, 12, 1, 0xFFFFFFFF, FERME); else if (a || (a = boutique_article(G_STYLES, ici()))) condition(a);   // the theme of the room itself: how this room was won, no words for the first one
    if (la) ecrire(0, 366, 214, 12, 1, 0xFFFFFFFF, "Owned %d / %d", k != PROPRE ? possede(a) : 1, k != PROPRE ? boutique_max(a) : 1); else ecrire(0, 366, 214, 12, 1, 0xFFFFFFFF, "Owned - / -"); ombre_texte = 1;
}
static void page_liste(void) { page_nue(); if (pg.sous) sous_titre(pg.sous); opacite(vu_l); if (pg.cote) pg.cote(); liste_dessiner(pg.l, pg.haut, pg.large, pg.vues, pg.tete, pg.fleches, pg.ligne); if (pg.compte) ecrire(0, pg.large - 22.5f, pg.haut + 24, 12, 2, 0xFFFFFFFF, "(%2d / %d)", pg.l->n, MORCEAUX); opacite(1); aide(pg.a, pg.na); }
static void page_barre(void) { page_nue(); aide(pg.a, pg.na); }
static void partir(void) { vu_v = -5; while (vu_l > 0) { debut(0); page_liste(); fin(); } }                 // the list goes
static void arriver(void) { fige = 0; vu_l = 0; vu_v = 5; pg.change = gettime(); }                                   // it comes back with the next images
static u32 appuis(void) { if (vu_l < 1) manette.menu = manette.dir_b = 0; return manette.menu; }           // only once it is there
static int demander_ici(int oui, const char *l1, const char *l2) { partir(); int r = demander(page_nue, oui, l1, l2, NULL); arriver(); return r; }
static void apres_oui(void (*page_)(void)) { while (secondes(repondu) < .367f) { debut(0); page_(); fin(); } }   // 22 images after the answer, however wide the window was
static int quitter_page(void) { sans_titre = galerie_ || strcmp(pg.titre, "DIVA Room"); vite = mt.genre || vue.genre == V_DEBOUT; int r = demander(page_nue, 1, "Return to the DIVA Room?", NULL, NULL); sans_titre = vite = 0; if (!r) return 0; apres_oui(page_nue); if (!galerie_) blanchir(page_nue); return 1; }   // 1: the screen is white, but after the PV Gallery: a loading picture comes at once
static int retourner(void) { partir(); if (quitter_page()) return 1; arriver(); return 0; }
static void preparer(const char *titre, const char *sous, int points, int vues, f32 haut, f32 large) { memset(&pg, 0, sizeof pg); pg.titre = titre; pg.sous = sous; pg.points = points; pg.vues = vues; pg.haut = haut; pg.large = large; }
static const char *nom_page(void) { return galerie_ ? "PV Gallery" : "Music Box"; }
static int choix(const char *sous, const char *const *noms, int n, int c)   // the menu of a page: a line, or -1 behind a white. sous: NULL = the Music Box or the PV Gallery, whose last line goes back
{
    static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; Liste l = {n, c, 0}; if (sous) preparer("DIVA Room", sous, 1, 7, 55.5f, 206); else preparer(nom_page(), NULL, 0, 6, 71.5f, 218); pg.tete = "Menu"; pg.l = &l; pg.ligne = ligne_menu; lignes_ = noms; pg.a = a; pg.na = 3; arriver(); DIRE("page %s\n", sous ? sous : pg.titre);
    for (;;) {
        debut(0); u32 m = appuis(); liste_bouger(&l, pg.vues);
        if (m & A_OK) { son_bruit(B_OK); if (sous || l.c < n - 1) { partir(); return l.c; } if (retourner()) return -1; }
        else if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); if (retourner()) return -1; }
        page_liste(); fin();
    }
}

// --- Layout: the themes, the objects ---------------------------------------------------------------------------------
enum { A_SELECT = 1 << 20, A_START = 1 << 21 };           // those of the PSP: other buttons on each controller
static const char *const noms_rayons[4] = {"Room theme", "Room items (Floor)", "Room items (Shelf)", "Room items (Wall)"};
static int onglet; static Liste rayons[4];                // the themes, then the objects on the floor, the shelf, the walls: each tab keeps its line
static Aide barre_[12]; static int n_barre;
static void a_droite(u32 action, const char *t) { barre_[n_barre].action = action; barre_[n_barre++].texte = t; }
static u32 select_(void) { return manette.active == M_GAMECUBE ? A_PAUSE : manette.active == M_WIIMOTE ? A_REMETTRE : A_ESSAI; }
static void a_select(const char *t) { if (manette.active == M_WIIMOTE) { a_droite(A_AUTRE, ""); a_droite(A_EDITER, t); } else a_droite(select_(), t); }   // the Wii Remote alone: two buttons at once
static u32 start_(void) { return EN_CLASSIQUE(manette.active) ? A_PAUSE : A_EDITER; }
static void barre_objets(void) { a_droite(A_EDITER, "Pick up"); a_droite(A_AUTRE, "Remove"); a_droite(A_OK, "Choose"); a_droite(A_RETOUR, "Back"); a_select("Clear"); }
static void remplir(int k)
{
    int n = 0; onglet = k; if (!k) rayon_[n++] = PROPRE; for (int i = 0; i < n_articles && n < N_ELEMENTS(rayon_); i++) if (articles[i].rayon == 10 + k) rayon_[n++] = i;
    rayons[k].n = n; pg.l = &rayons[k]; pg.tete = noms_rayons[k]; pg.fleches = k ? (k > 1) | (k < 3) << 1 : 0; pg.change = gettime();
}
static void remplir_chansons(int k);
static u32 lister(int de, int a, void (*aller)(int), u32 touches)   // the list of now, with its tabs, until one of these buttons: -> which one
{
    for (;;) {
        debut(pg.tourne || (touches & A_SELECT && manette.active == M_WIIMOTE)); u32 m = appuis(), s = touches & A_SELECT ? select_() : 0, d = touches & A_START ? start_() : 0; if (s && d && manette.active == M_GAMECUBE) { s = A_EDITER; d = A_PAUSE; }
        n_barre = 0; a_droite(mt.genre ? A_HAUT | A_BAS : 15, "Move"); if (a > de) { a_droite(A_AVANT, ""); a_droite(A_APRES, "Switch"); } if (pg.barre) pg.barre(); else { a_droite(A_OK, "Choose"); a_droite(A_RETOUR, "Back"); } pg.a = barre_; pg.na = n_barre;
        if (m & s) return A_SELECT; if (m & d) return A_START; if (m & touches) return m & touches;
        int k = onglet + (m & A_APRES ? 1 : m & A_AVANT ? -1 : 0); if (aller == remplir_chansons && !galerie_) k &= 1; if (k != onglet) { if (k >= de && k <= a) { aller(k); son_bruit(B_PAGE); } } else if (liste_bouger(pg.l, pg.vues)) pg.change = gettime();
        page_liste(); fin();
    }
}
static int pas(void)                                      // the cells: one at once, then ten a second after 0.2 s
{
    static f32 tenu_; if (manette.dir_b) { tenu_ = -.2f; return manette.dir_b; } if (!manette.dir_h || (tenu_ += dt) < 0) return 0; tenu_ -= .1f; return manette.dir_h;
}
static void piece_entiere(void) { static const f32 o[3] = {-17.13f, 6.31f, -9.49f}; vue.genre = V_VIDE; memcpy(vue.o, o, sizeof o); vue.yaw = 60.03f; vue.haut = 8.73f; }   // measured on the pictures of extend, to a third of a dot
static void page_cases(const Aide *a, int n, const char *sous) { viser_case(); page_nue(); sous_titre(sous); aide(a, n); fin(); }
static int poser_objet(int o, int k, const char *sous)     // it is in hand: a new one (k: -1), or the one of this place of the list. 1 = put somewhere
{
    static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int z = zone_de(o), l, h, p = k < 0 ? 0 : s_.chambre.reserve[k], fait = 0; taille(o, &l, &h); GX_DrawDone(); DIRE("page place %d\n", o);
    if (k < 0) ouvrir(&porte, "o_%03d.dcw", o, 0); else { porte = objets[k]; memset(&objets[k], 0, sizeof objets[k]); } curs.zone = z; curs.main = k; curs.c = p & 63; curs.r = p >> 6; curs.l = l; curs.h = h; curs.choix = curs.fait = 0;
    while (!fait) {
        debut(0); int d = pas(); if (d & (A_GAUCHE | A_DROITE)) curs.c = glisser(z, curs.c, l, d & A_DROITE ? 1 : -1, 0); if (d & (A_HAUT | A_BAS)) curs.r = borner(curs.r + (d & A_BAS ? 1 : -1), 0, rangees[z] - h);
        if (manette.menu & (A_RETOUR | A_QUITTER)) break;
        if (manette.menu & A_OK) {
            viser_case(); int j = prise(z, curs.c, curs.r, l, h, k), n = k; if (k < 0) for (n = 0; n < POSES && s_.chambre.objets[n]; n++) {}
            if (n == POSES && j < 0) { demander(page_nue, 0, "A room holds nine items.", NULL, NULL); continue; }
            seul_ok = j >= 0; int oui = demander(page_nue, 1, j < 0 ? "Place the item here?" : "Remove the item that is there", j < 0 ? NULL : "and place this one?", NULL); seul_ok = 0; if (oui) {
                durer(page_nue, .45f); for (; j >= 0; j = prise(z, curs.c, curs.r, l, h, k)) { if (n == POSES) n = j; oter(j); }
                s_.chambre.objets[n] = o + 1; s_.chambre.reserve[n] = curs.r << 6 | curs.c; objets[n] = porte; memset(&porte, 0, sizeof porte); curs.fait = fait = 1; son_bruit(B_POSE); DIRE("room object %d placed at %d %d %d, %d owned\n", o, z, curs.c, curs.r, boutique_nombre(G_OBJETS, o)); durer(page_nue, .53f); break;
            }
            continue;
        }
        page_cases(a, 3, sous);
    }
    if (!fait) { GX_DrawDone(); if (k < 0) fermer(&porte); else { objets[k] = porte; memset(&porte, 0, sizeof porte); } } curs.zone = -1; return fait;
}
static void reprendre(int retrait)                        // a cell to choose: what stands there is taken again, or away
{
    static const Aide a[] = {{15, "Move"}, {A_AVANT, ""}, {A_APRES, "Switch"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int z = SOL, c = 0, r = 0; char sous[40]; DIRE("page %s\n", retrait ? "remove" : "pick up");
    for (;;) {
        debut(0); u32 m = manette.menu; int d = pas(), coin_ = prise(SOL, debut_de(COIN), 0, 2, 2, -1) >= 0;
        if (m & (A_AVANT | A_APRES)) { z = (z + (m & A_APRES ? 1 : 2)) % 3; c = r = 0; } if (d & (A_GAUCHE | A_DROITE)) c = glisser(z, c, 1, d & A_DROITE ? 1 : -1, coin_); if (d & (A_HAUT | A_BAS)) r = borner(r + (d & A_BAS ? 1 : -1), 0, rangees[z] - 1);
        snprintf(sous, sizeof sous, "%s an item (%s)", retrait ? "Remove" : "Pick up", noms_zones[z]); curs.zone = z; curs.c = c; curs.r = r; curs.l = curs.h = curs.choix = 1; curs.fait = 0; if (m & (A_RETOUR | A_QUITTER)) break;
        int k = m & A_OK ? prise(z, c, r, 1, 1, -1) : -1; if (k < 0) { page_cases(a, 5, sous); continue; }
        if (!retrait) { if (poser_objet(s_.chambre.objets[k] - 1, k, sous)) break; } else { viser_case(); if (demander(page_nue, 1, "Remove this item?", NULL, NULL)) { oter(k); break; } }
    }
    curs.zone = -1;
}
static void amenager(int quoi)                            // 0: the themes; 1: the objects
{
    memset(rayons, 0, sizeof rayons); preparer("DIVA Room", "Layout", 1, 7, 55.5f, 206); pg.ligne = ligne_article; pg.cote = boite_article; pg.barre = barre_objets; remplir(quoi); arriver(); DIRE("page %s\n", quoi ? "room items" : "room themes");
    for (;;) {
        u32 m = lister(quoi, quoi ? 3 : 0, remplir, A_OK | A_RETOUR | A_QUITTER | A_EDITER | A_AUTRE | A_SELECT); int k = rayon_[pg.l->c];
        if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); partir(); return; }
        if (m & A_OK) {
            if (!ouvert(k)) { son_bruit(B_REFUS); continue; } son_bruit(B_OK); if (k != PROPRE) boutique_regarder(&articles[k]);
            if (!quoi) { blanchir(page_liste); u64 d = gettime(); s_.chambre.meubles[0] = k == PROPRE ? ici() : articles[k].cle; mettre_theme(); monde_t = 0; theme_neuf = 1; DIRE("room theme %d\n", s_.chambre.meubles[0]); eclaircir(.87f - secondes(d)); continue; }
            if (!possede(&articles[k])) continue; if (poses() >= PLEINE) { partir(); seul_ok = 2; demander(page_barre, 0, "No more items", "can be placed here.", NULL); seul_ok = 0; arriver(); continue; } partir(); poser_objet(articles[k].cle, -1, "Place an item");
        } else {
            partir(); if (!poses()) demander(page_nue, 0, "Place at least one item.", NULL, NULL);
            else if (m & A_SELECT) { if (demander(page_nue, 1, "Remove all the items?", NULL, NULL)) for (int i = 0; i < POSES; i++) oter(i); }
            else reprendre((m & A_AUTRE) != 0);
        }
        piece_entiere(); arriver();
    }
}
static void amenagement(void)                             // these pages begin behind a white, and end so
{
    static const char *const noms[] = {"Room theme", "Room items"}; piece_entiere(); eclaircir(1.67f); for (int c = 0; (c = choix("Layout", noms, 2, c)) >= 0;) amenager(c); theme_neuf = 0;
}

// --- Present ---------------------------------------------------------------------------------------------------------
static void attitude(int joie)                            // the one who lives here waits, or jumps for joy, each in their own way
{
    s32 v[4] = {0, joie, 0, 0}; debout.joie = joie; debout.t = 0; if (!debout.d[joie]) return; perso_visage_debut(act[0].p); perso_danser(act[0].p, debout.d[joie], 0, 1); perso_ordre(act[0].p, 22, v, 0);
}
static f32 devant_[3];
static void debout_encore(void) { vue.genre = V_DEBOUT; memcpy(vue.o, devant_, sizeof devant_); vue.yaw = 180; vue.haut = 0; fige = 0; }
static void cadeau(int o)                                 // it is given
{
    int q = atoi(act[0].costume), z = zone_de(o), l, h, pose = 0; taille(o, &l, &h); if (s_.suite.cadeaux[q] < 60000) s_.suite.cadeaux[q]++; humeur_suit(q, H_CADEAU);
    attitude(1); demander(page_nue, 0, "The present was received.", NULL, NULL);
    if (z == SOL && l <= 2 && h <= 2) {                   // she puts it in the corner by herself; the last one that stood there goes elsewhere
        int c = debut_de(COIN), k = prise(SOL, c, 0, 2, 2, -1), n = 0; if (k >= 0) { int p = place_libre(s_.chambre.objets[k] - 1, 0); if (p >= 0) s_.chambre.reserve[k] = p; else oter(k); }
        while (n < POSES && s_.chambre.objets[n]) n++; if (n < POSES) { s_.chambre.objets[n] = o + 1; s_.chambre.reserve[n] = c; mettre_objet(n); pose = 1; }
    }
    DIRE("room present %d to %d, %s, %d left\n", o, q, pose ? "placed" : "kept", boutique_nombre(G_OBJETS, o) - !pose); if (!pose) boutique_donner(o); sauvegarde_ecrire(); attitude(0); if (!pose) return;
    static const f32 oc[3] = {-5.85f, 14.27f, -3.61f}; memcpy(devant_, vue.o, sizeof devant_); vue.genre = V_VIDE; memcpy(vue.o, oc, sizeof oc); vue.yaw = -90; vue.haut = 54; repondre = debout_encore; demander(page_nue, 0, "The present was placed", "in the room.", NULL);
}
static void offrir(void)
{
    static const char *const noms[] = {"Room items"}; static const f32 o[3] = {0, 5.794f, 3.82f}; int q = atoi(act[0].costume); char f[24]; u64 d = gettime();
    for (int i = 0; i < 2; i++) { snprintf(f, sizeof f, "m28_%02d.dan", (i ? 1 : 10) + q); if (!(debout.d[i] = charger(f, NULL))) DIRE("room: %s fails\n", f); }
    vue.genre = V_DEBOUT; memcpy(vue.o, o, sizeof o); vue.yaw = 180; vue.haut = 0; attitude(0); eclaircir(.33f - secondes(d));
    while (choix("Present", noms, 1, 0) >= 0) {
        memset(rayons, 0, sizeof rayons); preparer("DIVA Room", "Present", 1, 7, 55.5f, 206); pg.ligne = ligne_article; pg.cote = boite_article; remplir(1); arriver(); DIRE("page room presents\n");
        for (;;) {
            u32 m = lister(1, 3, remplir, A_OK | A_RETOUR | A_QUITTER); int k = rayon_[pg.l->c]; char t[48];
            if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); partir(); break; }
            if (!ouvert(k)) { son_bruit(B_REFUS); continue; } son_bruit(B_OK); if (!possede(&articles[k])) continue;
            snprintf(t, sizeof t, "Item: %s", articles[k].nom); if (demander_ici(1, t, "Give it as a present?")) { cadeau(articles[k].cle); break; }
        }
    }
    GX_DrawDone(); for (int i = 0; i < 2; i++) { free(debout.d[i]); debout.d[i] = NULL; }
}
static void poursuivre(void)                               // then the activity goes on where it was: the gesture and the face of the one who stood there
{
    const Ordre *o = ordres + activites[activite].ordre; perso_visage_debut(act[0].p);
    for (int i = 0; i < (int)prochain; i++) { if (o[i].code == O_MOUV && o[i].p[0].i != 1) perso_danser(act[0].p, danse(o[i].p[1].i), 0, !o[i].p[3].i); if (o[i].code == O_VISAGE && o[i].p[1].i != 1) executer(&o[i]); }
}

// --- the room lives, the camera moves, with the player of the Music Box or not ---------------------------------------
enum { J_REPETER, J_AVANT, J_STOP, J_PAUSE, J_LIRE, J_APRES, N_BOUTONS };
static void lire_chanson(void)                            // the one of now, from its beginning
{
    char f[16]; snprintf(f, sizeof f, "%02u.adx", (unsigned)chansons[lec.l[lec.k]].numero); musique_arreter(); son_musique(NULL); lec.etat = 0; if (musique_ouvrir(f, 0, 0)) { DIRE("room: %s fails\n", f); return; }
    musique_lancer(0, 0, V_CHANSON); lec.etat = 2; lec.d = gettime(); DIRE("room plays %s, %d of %d\n", f, lec.k + 1, lec.n);
}
static void arreter_chanson(void) { musique_arreter(); lec.etat = 0; }
static void passer(int d)                                 // to another song of the playlist: it plays if this one does
{
    int k = lec.k + d, joue = lec.etat == 2; if (k >= lec.n) return; if (k >= 0) lec.k = k; if (joue) lire_chanson(); else arreter_chanson();
}
static void appuyer(int c)
{
    int non = (c == J_PAUSE && !lec.etat) || (c == J_APRES && lec.k + 1 >= lec.n); son_bruit(c == J_STOP ? B_RETOUR : non ? B_REFUS : B_OK);   // the real player has these three noises
    f32 t = lec.etat == 2 ? secondes(lec.d) : lec.etat ? lec.t : 0; if (c == J_REPETER) lec.repete ^= 1; else if (c == J_APRES) passer(1); else if (c == J_AVANT) passer(t < 1 ? -1 : 0); else if (c == J_LIRE && lec.etat != 1) lire_chanson(); else if (c == J_STOP) arreter_chanson();
    else if (lec.etat == 2 && c == J_PAUSE) { lec.t = t; musique_pause(1); lec.etat = 1; } else if (lec.etat == 1) { musique_pause(0); lec.d = gettime() - millisecs_to_ticks((u64)(lec.t * 1000)); lec.etat = 2; }
}
static void lecteur_la(void)                              // its panel, its title, its six buttons
{
    static const s16 b[N_BOUTONS][5] = {{198, 0, 336, 20, 46}, {244, 0, 244, 0, 46}, {290, 0, 290, 0, 46}, {336, 0, 382, 0, 46}, {198, 20, 244, 20, 46}, {244, 0, 244, 0, -46}};   // in the picture: as it is, lit; its width, < 0: turned round
    coin(&chambre_img, 0, 42, 371, 46, 54, 206, 0xFFFFFFFF);
    int n = lec.l[lec.k]; f32 l = chansons[n].x1 - chansons[n].x0, g; if (l > 300) l = 300; g = 222 - l / 2;   // its number and its title, together in the middle
    ombre_texte = 2; ecrire(0, lec.k < 9 ? g : g - 6, 216, 12, 0, 0xFFFFFFFF, "%d/%2d", lec.k + 1, lec.n); ecrire(0, g + 26, 216, 12, 0, 0xFFFFFFFF, ":"); titre_chanson(n, g + 36, 216, l, 0, 0xFFFFFFFF); ombre_texte = 1;
    for (int i = 0; i < N_BOUTONS; i++) {
        int oui = i == J_REPETER ? lec.repete : i == J_PAUSE ? lec.etat == 1 : i == J_LIRE && lec.etat == 2; f32 x = 98 + 56 * i;
        if (i == lec.c) poser(&chambre_img, 290, 20, 46, 20, x, 236, 46, 20, 0xFFFFFFFF); poser(&chambre_img, b[i][2 * oui], b[i][2 * oui + 1], 46, 20, x, 236, b[i][4], 20, i == lec.c ? 0xFFFFFFFF : 0xFFFFFF80);
    }
}
static void date_heure(void)
{
    time_t h = time(NULL); struct tm *j = localtime(&h); coin(&chambre_img, 0, 0, 198, 42, 3, 1, 0xFFFFFFFF);
    ecrire(0, 29, 22, 11.5f, 0, 0xFFFFFFFF, "%04d/%02d/%02d", j->tm_year + 1900, j->tm_mon + 1, j->tm_mday); ecrire(0, 173, 22, 11.5f, 2, 0xFFFFFFFF, "%02d:%02d:%02d", j->tm_hour, j->tm_min, j->tm_sec);
}
static void ici_encore(void) { vue.genre = V_ACTIVITE; pg.titre = NULL; vu_aide = 0; }   // back to the view
static void vie(void) { avancer(plein > 0 ? 0 : dt); page_vue(); }
static void changer(void)                                 // behind the white: the next activity
{
    page_vue(); fin(); u64 d = gettime(); int a = suivant; if (activites[a].invite == -1) { lancer(a); eclaircir(1.2f - secondes(d)); return; }
    illustration(); lancer(a); attente_tenir(2.3f); sortir_du_blanc(0, BLANC); voile = voile_v = plein = 0; avant = gettime();
}
static void reperes(int lecteur, int tout, f32 a)         // the bar of the life in the room, and the clock. tout: a scene with a guest leaves its buttons to the player, and nothing else
{
    n_barre = 0; if (tout) a_droite(A_HAUT | A_BAS, "Zoom"); if (lecteur) { a_droite(A_GAUCHE | A_DROITE, "Change"); a_droite(A_OK, "Choose"); } else a_droite(A_AUTRE, "Menu"); a_droite(A_RETOUR, "Back");
    if (tout && manette.active == M_WIIMOTE) { a_droite(A_AUTRE, ""); a_droite(A_EDITER, "Hold, tilt: look around"); } else if (tout) a_droite(A_STICK, "Look around"); opacite(a); if (tout && !vue.genre) date_heure(); aide(barre_, n_barre); opacite(1);
}
static u32 vivre(int lecteur)                             // -> A_AUTRE: the menu, never with the player; A_RETOUR
{
    for (;;) {
        debut(1); if (voile <= 0) vue.genre = V_ACTIVITE; u32 m = manette.menu, h = manette.dir_h; f32 a = cam.dyaw, b = cam.dhaut, c = cam.dloin; if (plein <= 0) repos += dt;
        if (cam.libre && !vue.genre) {
            cam.dyaw += manette.px * 57.3f * dt; cam.dhaut += manette.py * 57.3f * dt; cam.dloin += (h & A_BAS ? 7.5f : h & A_HAUT ? -7.5f : 0) * dt; if (m & select_()) { cam.dyaw = cam.dhaut = cam.dloin = 0; if (cam.tourne) { cam.haut = cam.actif[0] ? borner(0, -cam.borne[0][1], -cam.borne[0][0]) : 0; cam.yaw = (cam.actif[1] ? borner(0, cam.borne[1][0], cam.borne[1][1]) : 0) - 180; } } if (!cam.tourne || fabsf(cam.dyaw - a) + fabsf(cam.dhaut - b) + fabsf(cam.dloin - c) > .001f) tenir_camera();
            if (fabsf(cam.dyaw - a) + fabsf(cam.dhaut - b) + fabsf(cam.dloin - c) > .001f) repos = 0; if (m & select_()) repos = -.4f; if (repos >= 3) { if (repos - dt < 3) cam.sens = hasard(2) ? 1 : -1; cam.dyaw += cam.sens * 7.16f * dt; if (tenir_camera()) cam.sens = -cam.sens; }
        }
        if (voile <= 0 && suivant < 0) {
            if (lecteur) { int k = borner(lec.c + (m & A_DROITE ? 1 : m & A_GAUCHE ? -1 : 0), 0, N_BOUTONS - 1); if (k != lec.c) { lec.c = k; son_bruit(B_CURSEUR); } if (m & A_OK) appuyer(lec.c); }
            else if (m & A_AUTRE) return A_AUTRE;
            if (m & (A_RETOUR | A_QUITTER)) return A_RETOUR;
        }
        if (lecteur && lec.etat == 2 && secondes(lec.d) > musique_duree() + .1f) { int suite = lec.k + 1 < lec.n; if (!lec.repete) lec.k = suite ? lec.k + 1 : 0; if (lec.repete || suite || lec.boucle) lire_chanson(); else arreter_chanson(); }
        if (suivant < 0 && temps >= activites[activite].duree + 3) suivant = au_hasard(0); if (suivant >= 0) { if (voile >= 1) { changer(); continue; } voile_v = VOILE; }
        vie(); vu_aide = borner(vu_aide + (repos >= 3 && (cam.libre || lecteur) ? dt : -dt) / .13f, 0, 1); if (lecteur) lecteur_la(); if (vu_aide > 0) reperes(lecteur, cam.libre || !lecteur, vu_aide);
        fin();
    }
}

// --- the PV Gallery: clips and not songs, and the modules of the two who dance --------------------------------------
static struct { char magie[4]; u32 somme; Recueil r[LISTES]; u16 duo[2]; u32 ordre; u8 libre[8]; } rec ATTRIBUTE_ALIGN(32); static int n_rec;   // the playlists, in a file of their own: the first n_rec are there; duo: the two of the gallery, 0 = the ones of the player; ordre: one more each time it is written
static const Recueil *montre;                             // the one that is on the screen
static struct { u16 perso, numero; } *mods; static int n_mods;   // all the modules, one character after the other
static struct { Perso *p; u8 *d; f32 a; u64 t; } mannequin;   // who shows a module, on the right; a: how they are turned
static char tenues[2][8]; static int laquelle;             // the two that are being chosen, and the one of the page
#pragma weak clip_suite
extern int clip_suite;                                    // for clip(), in jeu.c: 1 there is another clip after this one, 2 one before; it gives 3 or 4 when the player asks for them
static u16 cle_de(const char *c) { return c[0] ? 1 + CLE_MODULE(atoi(c), atoi(c + 3)) : 0; }   // how a playlist keeps a module
static void costume_de(u16 v, const char *usuel, char *c) { if (v) snprintf(c, 8, "%02d_%03d", (v - 1) / 128 % PERSOS, (v - 1) % 128); else strcpy(c, usuel); }
static int qui_danse(int i, int k)                        // the first or the second one of the clip of this song, -1 = nobody
{
    static const u8 a_nous[8] = {0, 1, 2, 3, 6, 7, 4, 5}; int q = chansons[i].qui[k]; return q < 0 ? -1 : a_nous[q & 7];
}
static void tenue_clip(int i, u16 v, int k, char *c) { int q = qui_danse(i, k); costume_de(q < 0 ? 0 : v, q < 0 ? "" : PREMIERS[q], c); }   // "": nobody
static void tenue_joueur(int k, char *c)                  // the module A or B of the gallery
{
    char u[8]; int q = k ? s_.accueil.perso2 : s_.accueil.perso; if (!q || q > PERSOS) strcpy(u, PREMIERS[2 * k]); else snprintf(u, 8, "%02d_%03d", q - 1, k ? s_.accueil.module2 : s_.accueil.module); costume_de(rec.duo[k], u, c);
    if (k) { tenue_joueur(0, u); if (!strcmp(u, c)) strcpy(c, PREMIERS[!strcmp(c, PREMIERS[0])]); }   // never the same as A
}
static void cadre_modules(void)                           // who dances in the clip under the cursor
{
    char c[8]; int i = pg.l->c; coin(&chambre_img, 136, 116, 192, 114, 282, 78, 0xFFFFFFFF);
    for (int k = 0; k < 2; k++) { tenue_clip(rayon_[i], montre->m[i][k], k, c); int p = atoi(c); if (!c[0]) continue; coin(&chambre_img, 24 * (p % 5), 172 + 24 * (p / 5), 24, 24, 293, 110 + 28 * k, 0xFFFFFFFF); ecrire(0, 318, 122 + 28 * k, 12, 0, 0xFFFFFFFF, "%s", boutique_module(c)); }
}
static void image_page(void) { debut(0); page_liste(); fin(); }
static void retirer(void) { if (!mannequin.p) return; GX_DrawDone(); perso_liberer(mannequin.p); mannequin.p = NULL; }
static void essayer(const char *c)                        // this module comes on the right
{
    son_bruit(B_OK); retirer(); pendant = image_page; if (!mannequin.d) mannequin.d = charger("e_fin.dan", NULL); Perso *p = mannequin.d ? perso_charger(c, charger) : NULL; pendant = NULL; if (!p) { DIRE("gallery: %s fails\n", c); return; }
    perso_visage_debut(p); perso_danser(p, mannequin.d, 0, 1); mannequin.t = gettime(); mannequin.p = p; DIRE("gallery shows %s\n", c);
}
static void vitrine_module(void)
{
    static const f32 v[6] = {-3.03f, 5.47f, 0, 0, 0, 12.66f}; f32 o[3] = {0, 0, 0}, t = secondes(mannequin.t); mannequin.a += manette.px * 60 * dt; if (!mannequin.p) return;
    perso_placer(mannequin.p, o, mannequin.a); perso_poser(mannequin.p, t, t); camera_voir(v); perso_dessiner(mannequin.p); scene_transparents(1); a_plat();
}
static void barre_module(void)
{
    a_droite(A_EDITER, "Preview"); if (pg.l->n > 2) a_droite(A_AUTRE, "Next character"); a_droite(A_OK, "Choose"); a_droite(A_RETOUR, "Back"); a_select("Reset"); if (manette.active == M_WIIMOTE) { a_droite(A_AUTRE, ""); a_droite(A_EDITER, "Hold, tilt: turn"); } else a_droite(A_STICK, "Turn");
}
static void page_tenues(const char *tete, void (*ligne)(int i, f32 y, int choisie), int n, int c)
{
    preparer(nom_page(), "Module selection", 0, 6, 71.5f, 218); rayons[0] = (Liste){n, c, c}; pg.l = &rayons[0]; pg.tete = tete; pg.ligne = ligne; pg.barre = barre_module; pg.cote = vitrine_module; pg.tourne = 1; mannequin.a = 0; arriver(); DIRE("page %s\n", tete);
}
static void nom_de(int i, char *c) { snprintf(c, 8, "%02d_%03d", mods[i].perso, mods[i].numero); }
static int a_eux(int i) { return boutique_libre(G_MODULES, CLE_MODULE(mods[i].perso, mods[i].numero)); }
static void ligne_module(int i, f32 y, int choisie) { char c[8]; nom_de(i, c); if (!strcmp(c, tenues[laquelle])) coin(&petits, 0, 90, 20, 8, 17, y - 7, 0xFFFFFFFF); ligne_texte(y, choisie, a_eux(i) ? boutique_module(c) : FERME); }
static void ligne_tenue(int i, f32 y, int choisie) { if (i) coin(&petits, 33, 94, 11, 11, 18, y - 5.5f, 0xFFFFFFFF); ligne_texte(y, choisie, i ? "Confirm" : boutique_module(tenues[laquelle])); }
static void choisir_tenue(void)                           // among all of them. The two never wear the same: B cannot take the one of A, but A can take the one of B, which gets another one
{
    char c[8]; int i = 0; while (i < n_mods - 1 && (nom_de(i, c), strcmp(c, tenues[laquelle]))) i++; page_tenues("Modules", ligne_module, n_mods, i);
    for (;;) {
        u32 m = lister(0, 0, NULL, A_OK | A_RETOUR | A_QUITTER | A_EDITER | A_AUTRE | A_SELECT); i = pg.l->c; nom_de(i, c);
        if (m == A_SELECT) mannequin.a = 0;
        else if (m & A_AUTRE) { int q = mods[i].perso; while (mods[i].perso == q) i = (i + 1) % n_mods; pg.l->c = pg.l->h = i; son_bruit(B_OK); }
        else if (m & (A_EDITER | A_OK) && (!a_eux(i) || (m & A_OK && laquelle && !strcmp(c, tenues[0])))) son_bruit(B_REFUS);
        else if (m & A_EDITER) essayer(c);
        else {
            son_bruit(m & A_OK ? B_OK : B_RETOUR); retirer(); partir(); if (!(m & A_OK) || !strcmp(c, tenues[laquelle])) return; strcpy(tenues[laquelle], c); if (laquelle || strcmp(c, tenues[1])) return;
            for (i = 0; !a_eux(i) || (nom_de(i, tenues[1]), !strcmp(c, tenues[1])); i++) {} return;
        }
    }
}
static int page_tenue(int k)                              // 1 the next one, -1 the one before
{
    for (;;) {
        laquelle = k; page_tenues(k ? "Module B" : "Module A", ligne_tenue, 2, 0); u32 m; while ((m = lister(0, 0, NULL, A_OK | A_RETOUR | A_QUITTER | A_EDITER | A_SELECT)) & (A_EDITER | A_SELECT)) if (m == A_SELECT) mannequin.a = 0; else essayer(tenues[k]);
        son_bruit(m & A_OK ? B_OK : B_RETOUR); int c = pg.l->c; retirer(); partir(); if (!(m & A_OK)) return -1; if (c) return 1; choisir_tenue();
    }
}
static int changer_tenues(char (*c)[8])                   // of the two, or of the first one if it is alone. 1 = confirmed to the end
{
    memcpy(tenues, c, sizeof tenues); int k = 0, n = 1 + (tenues[1][0] != 0); while (k >= 0 && k < n) k += page_tenue(k); if (k > 0) memcpy(c, tenues, sizeof tenues); return k > 0;
}
static int clips(void)                                    // the ones of lec. 1: a loading picture is left on the screen, the next page comes out of it
{
    int r; partir(); blanchir(page_nue); image_rendre(&chambre_img);
    for (;;) {
        int i = lec.l[lec.k]; illustration(); jeu.chanson = i; jeu.regarder = 1; jeu.objet = jeu.niveau = 0; for (int k = 0; k < 2; k++) tenue_clip(i, lec.m[lec.k][k], k, jeu.costume[k]);
        if (&clip_suite) clip_suite = (lec.k + 1 < lec.n || (lec.boucle && lec.n > 1)) | (lec.k > 0) << 1; DIRE("gallery plays %d, %d of %d, with %s, %s\n", (int)chansons[i].numero, lec.k + 1, lec.n, jeu.costume[0], jeu.costume[1]);
        r = partie_charger(); if (!r) r = partie(); else { DIRE("loading fails %d\n", r); r = -1; } u64 d = gettime(); musique_fermer(); son_musique(NULL); GX_DrawDone(); pv_liberer(); while (secondes(d) < .4f) VIDEO_WaitVSync();
        if (r <= 0) break; if (r == 4) { if (lec.k) lec.k--; } else if (++lec.k == lec.n) { lec.k = 0; if (!lec.boucle) break; }
    }
    if (&clip_suite) clip_suite = 0; jeu.regarder = lec.signes = 0; attente_venir(chansons[jeu.chanson].jeu ? 30 : 0); illustration(); image(&chambre_img, "chambre.tex"); attente_fondre(27, 6); attente_tenir(1.9f); eclaircir(0); if (r < 0) demander(page_nue, 0, "This song cannot be read", "from the disc.", NULL); return 1;
}

// --- Music Box -------------------------------------------------------------------------------------------------------
static void remplir_chansons(int k)                       // the songs of extend, then those of 2nd; the one of the lesson comes first, but in the PV Gallery
{
    int n = 0; onglet = k; if (!k && !galerie_) rayon_[n++] = n_chansons; for (int i = 0; i < n_chansons && n < N_ELEMENTS(rayon_); i++) if (chansons[i].jeu == k) rayon_[n++] = i; rayons[k].n = n; pg.l = &rayons[k]; pg.tete = k ? "Songs of 2nd" : "Songs of extend"; pg.fleches = !galerie_ ? 3 : k ? 1 : 2;
}
static void preparer_chansons(const char *titre, const char *sous, int points) { memset(rayons, 0, sizeof rayons); preparer(titre, sous, points, 6, 71.5f, galerie_ ? 278 : 464); pg.ligne = ligne_morceau; remplir_chansons(0); arriver(); }
static int jouer(void)                                    // the songs of lec, back in the room, which goes on; it is seen whole at first. 1: the next page comes out of a white
{
    if (galerie_) return clips(); partir(); blanchir(page_nue); lec.c = J_LIRE; lec.repete = 0; pg.titre = NULL; vue.genre = V_LARGE; repos = 3; vu_aide = 1; lire_chanson(); eclaircir(.03f); DIRE("page room player\n");
    vivre(1); son_bruit(B_RETOUR); lec.etat = lec.signes = 0; musique_chambre(); blanchir(vie); return 1;   // the music of the room comes back at once, before the white
}
static int un_morceau(void)
{
    preparer_chansons(nom_page(), galerie_ ? "Watch a PV" : "Play a song", 0); DIRE("page room music\n");
    if (lister(0, 1, remplir_chansons, A_OK | A_RETOUR | A_QUITTER) != A_OK) { son_bruit(B_RETOUR); partir(); return 0; } son_bruit(B_OK); lec.n = 1; lec.k = 0; lec.l[0] = rayon_[pg.l->c]; for (int k = 0; k < 2; k++) { char c[8]; tenue_joueur(k, c); lec.m[0][k] = cle_de(c); } return jouer();
}

// --- the playlists of the Music Box and of the PV Gallery -------------------------------------------------------------
static Recueil eb; static int en_main;                    // eb: the one that is being changed; en_main: its line that will move, -1
static void echanger(u16 *l, u16 (*m)[2], int a, int b) { u16 t = l[a], v[2]; l[a] = l[b]; l[b] = t; memcpy(v, m[a], 4); memcpy(m[a], m[b], 4); memcpy(m[b], v, 4); }
static u32 somme_rec(void) { u32 h = 2166136261u; const u8 *p = (const u8 *)rec.r; for (u32 i = 0; i < sizeof rec - 8; i++) h = (h ^ p[i]) * 16777619u; return h; }
static Suivi rec_suivi; static int rec_muet;             // what has to be known to write it again, see garde.h; how many times nothing answered
static int recueils_entiers(const void *d, s32 n) { return n == sizeof rec && !memcmp(rec.magie, "PLA2", 4) && rec.somme == somme_rec(); }      // d: always rec
static u32 recueils_ordre(const void *d) { (void)d; return rec.ordre; }      // of several, the one that was written last
static const char *fichier_rec(void) { return galerie_ ? "playclip.bin" : "playlist.bin"; }
static void lire_recueils(void)
{
    int l = garde_lire(fichier_rec(), &rec, sizeof rec, recueils_entiers, recueils_ordre, &rec_suivi); rec_muet = garde_muette(l); if (l < 0) memset(&rec, 0, sizeof rec);
    n_rec = 0; while (n_rec < LISTES && rec.r[n_rec].n) n_rec++; DIRE("room playlists: %d (%d)\n", n_rec, l);
}
static int retrouver_recueils(void)                      // nothing answered when the page was opened. If it does now, what was made meanwhile comes after what was there. 1 = they can be written
{
    static Recueil neufs[LISTES]; const int n = n_rec; u16 duo[2]; memcpy(neufs, rec.r, sizeof neufs); memcpy(duo, rec.duo, sizeof duo); const int muet = rec_muet; lire_recueils();
    if (rec_muet) rec_muet += muet; int k = 0; while (k < n && n_rec < LISTES) rec.r[n_rec++] = neufs[k++]; if (duo[0] | duo[1]) memcpy(rec.duo, duo, sizeof duo); return k == n && rec_muet != 2;      // the third time, it is the file that cannot be read, and not the card: it goes aside
}
static const char *aucune(void) { return rec_muet ? "They cannot be read now." : "There is no playlist yet."; }
static void garder_recueils(void) { sauvegarde_attendre(); int r = -1; if (!rec_muet || retrouver_recueils()) { rec.ordre++; memcpy(rec.magie, "PLA2", 4); rec.somme = somme_rec(); r = garde_ecrire(fichier_rec(), &rec, sizeof rec, &rec_suivi); if (r >= 0) r = rec_muet = 0; } DIRE("room playlists written: %d\n", r); if (r) demander(page_nue, 0, "The playlists", "could not be saved.", ""); }
static void oter_recueil(int k) { n_rec--; memmove(&rec.r[k], &rec.r[k + 1], (n_rec - k) * sizeof *rec.r); memset(&rec.r[n_rec], 0, sizeof *rec.r); garder_recueils(); }
static void voir_recueil(const Recueil *r, int k)
{
    onglet = k; montre = r; for (int i = 0; i < r->n; i++) { int j = 0; while (j < n_chansons && chansons[j].numero != r->c[i]) j++; rayon_[i] = j; } rayons[k].n = r->n; pg.l = &rayons[k]; pg.tete = r->nom;
}
static void remplir_recueil(int k) { voir_recueil(&rec.r[k], k); pg.fleches = (k > 0) | (k < n_rec - 1) << 1; }
static void page_recueil(const char *sous, void (*barre)(void), int compte) { memset(rayons, 0, sizeof rayons); preparer(nom_page(), sous, 0, 6, 71.5f, galerie_ ? 278 : 464); pg.ligne = ligne_morceau; pg.barre = barre; if (compte) { pg.compte = 1; if (galerie_) pg.cote = cadre_modules; } arriver(); DIRE("page room: %s\n", sous); }
static void barre_recueil(void) { a_droite(A_AUTRE, "Edit"); a_droite(A_OK, "Choose"); a_droite(A_RETOUR, "Back"); if (manette.active == M_GAMECUBE) { a_droite(A_EDITER, "Repeat"); a_droite(A_PAUSE, "Shuffle"); } else { a_select("Repeat"); a_droite(start_(), "Shuffle"); } }   // the GameCube Controller has a real START
static void barre_ebauche(void) { a_droite(A_AVANT, "Rename"); a_droite(A_APRES, "Add"); a_droite(A_EDITER, "Reorder"); a_droite(A_AUTRE, "Remove"); if (galerie_) a_droite(A_OK, "Module"); a_droite(A_RETOUR, "Back"); }
static void ligne_ebauche(int i, f32 y, int choisie) { if (i == en_main) coin(&petits, 0, 90, 20, 8, 17, y - 7, 0xFFFFFFFF); ligne_morceau(i, y, choisie); }
static void page_nom(void) { page_nue(); rectangle(0, 20, 480, 232, 0x081020C0); sous_titre("Name of the playlist"); }
static int nommer(void) { char t[18]; strcpy(t, eb.nom); if (!taper(page_nom, t, 16)) return 0; if (t[0]) strcpy(eb.nom, t); return 1; }
static int ajouter(void)                                  // one more song, at the end: 1 = done
{
    preparer_chansons(nom_page(), "Edit a playlist", 0); DIRE("page room playlist songs\n"); int oui = lister(0, 1, remplir_chansons, A_OK | A_RETOUR | A_QUITTER) == A_OK; son_bruit(oui ? B_OK : B_RETOUR); partir();
    if (oui) { memset(eb.m[eb.n], 0, sizeof *eb.m); eb.c[eb.n++] = chansons[rayon_[pg.l->c]].numero; } return oui;
}
static int perdre(void) { return demander(page_nue, 1, "There is no song in it.", "As it is now, the playlist", "will be deleted. Is that all right?"); }
static int modifier(int k)                                // eb, for the place k: 0 = a new one was given up
{
    for (int c = 0, plus = !eb.n;;) {
        if (plus) { if (ajouter()) { c = eb.n - 1; if (k == n_rec) { rec.r[n_rec++] = eb; garder_recueils(); k = n_rec - 1; if (memcmp(&rec.r[k], &eb, sizeof eb)) return 1; } } else if (!eb.n) { if (perdre()) return 0; continue; } plus = 0; }
        en_main = -1; page_recueil("Edit a playlist", barre_ebauche, 1); pg.ligne = ligne_ebauche; rayons[0].c = c; voir_recueil(&eb, 0);
        while (!plus) {
            u32 m = lister(0, 0, NULL, A_RETOUR | A_QUITTER | A_AVANT | A_APRES | A_EDITER | A_AUTRE | (galerie_ ? A_OK : 0)); c = pg.l->c;
            if (m & (A_RETOUR | A_QUITTER)) {
                son_bruit(B_RETOUR); partir(); if (demander(page_nue, 1, "Save the playlist", "and stop editing it?", "")) { rec.r[k] = eb; garder_recueils(); return 1; }
                if (demander(page_nue, 1, "If you stop now,", "the changes will not be saved.", "Is that all right?")) return 1; arriver();
            } else if (m & A_APRES && eb.n == MORCEAUX) son_bruit(B_REFUS);
            else if (m & (A_AVANT | A_APRES)) { son_bruit(B_OK); partir(); if (m & A_APRES) plus = 1; else { nommer(); arriver(); } }
            else if (m & A_EDITER) { son_bruit(B_OK); if (en_main < 0) { en_main = c; continue; } echanger(eb.c, eb.m, c, en_main); en_main = -1; }
            else if (m & A_OK) {
                char w[2][8]; for (int i = 0; i < 2; i++) tenue_clip(rayon_[c], eb.m[c][i], i, w[i]); son_bruit(B_OK); partir(); if (changer_tenues(w)) for (int i = 0; i < 2; i++) eb.m[c][i] = cle_de(w[i]); break;
            } else {
                son_bruit(B_OK); en_main = -1; if (eb.n > 1) { eb.n--; memmove(eb.c + c, eb.c + c + 1, (eb.n - c) * sizeof *eb.c); memmove(eb.m + c, eb.m + c + 1, (eb.n - c) * sizeof *eb.m); if (c == eb.n) pg.l->c--; }
                else { partir(); if (perdre()) { oter_recueil(k); return 1; } arriver(); }
            }
            voir_recueil(&eb, 0);
        }
    }
}
static int recueils(int k)                                // to listen to them or to change them. 1: the screen is left white
{
    while (n_rec) {
        if (k >= n_rec) k = n_rec - 1; page_recueil("Edit or play a playlist", barre_recueil, 1); lec.signes = 1; remplir_recueil(k); u32 m;
        while ((m = lister(0, n_rec - 1, remplir_recueil, A_OK | A_RETOUR | A_QUITTER | A_AUTRE | A_SELECT | A_START)) & (A_SELECT | A_START)) { son_bruit(B_OK); if (m == A_SELECT) lec.boucle ^= 1; else lec.melange ^= 1; }
        if (m & A_OK) {
            son_bruit(B_OK); lec.n = pg.l->n; lec.k = pg.l->c; memcpy(lec.l, rayon_, sizeof lec.l); memcpy(lec.m, montre->m, sizeof lec.m);
            if (lec.melange) { echanger(lec.l, lec.m, 0, lec.k); lec.k = 0; for (int i = lec.n - 1; i > 1; i--) echanger(lec.l, lec.m, i, 1 + hasard(i)); } return jouer();   // the chosen one first
        }
        lec.signes = 0; son_bruit(m & A_AUTRE ? B_OK : B_RETOUR); partir(); if (!(m & A_AUTRE)) return 0; eb = rec.r[k = onglet]; modifier(k);
    }
    return 0;
}
static int creer(void)
{
    if (n_rec == LISTES) { demander(page_nue, 0, "There can be no more", "than three playlists.", ""); return 0; }
    int n = 1, k; memset(&eb, 0, sizeof eb); do { snprintf(eb.nom, sizeof eb.nom, "Playlist %d", n++); for (k = 0; k < n_rec && strcmp(rec.r[k].nom, eb.nom); k++); } while (k < n_rec);
    return nommer() && modifier(k) ? recueils(k) : 0;
}
static void supprimer(void)
{
    if (!n_rec) { demander(page_nue, 0, "", aucune(), ""); return; }
    page_recueil("Delete a playlist", NULL, 0); remplir_recueil(0);
    while (n_rec) {
        int oui = lister(0, n_rec - 1, remplir_recueil, A_OK | A_RETOUR | A_QUITTER) == A_OK; son_bruit(oui ? B_OK : B_RETOUR); partir(); if (!oui) return;
        if (demander(page_nue, 1, "Playlist", rec.r[onglet].nom, "Delete it?")) { oter_recueil(onglet); if (!n_rec) return; rayons[onglet].c = 0; remplir_recueil(onglet < n_rec ? onglet : n_rec - 1); } arriver();
    }
}
static void boite_a_musique(void)
{
    static const char *const noms[] = {"Play a song", "Edit or play a playlist", "Create a playlist", "Delete a playlist", "Back"}; static const f32 o[3] = {17, 12.51f, 13.3f}; lire_recueils(); lec.boucle = lec.melange = 0;
    for (int c = 0, neuf = 1, fois = 0;;) {
        if (neuf) { vue.genre = V_BOITE; memcpy(vue.o, o, sizeof o); vue.yaw = 225.72f; vue.haut = 22.02f; eclaircir(fois++ ? .03f : .33f); }
        if ((c = choix(NULL, noms, 5, c)) < 0) return; neuf = 0;
        if (!c) neuf = un_morceau(); else if (c == 1 && n_rec) neuf = recueils(0); else if (c == 2 || (c == 1 && demander(page_nue, 1, aucune(), "Make one?", ""))) neuf = creer(); else if (c == 3) supprimer();
    }
}
static void galerie(void)                                 // it begins behind a loading picture, and leaves its page as it is
{
    static const char *const noms[] = {"Watch a PV", "Change the modules", "Edit or play a playlist", "Create a playlist", "Delete a playlist", "Back"}; u32 *m = charger("modules.bin", NULL); if (!m) return; n_mods = m[0]; mods = (void *)(m + 1);
    galerie_ = 1; image(&chambre_img, "chambre.tex"); lire_recueils(); memset(&mannequin, 0, sizeof mannequin); lec.boucle = lec.melange = lec.signes = 0; eclaircir(0);
    for (int c = 0; (c = choix(NULL, noms, 6, c)) >= 0;) {
        int neuf = 0; if (!c) neuf = un_morceau(); else if (c == 1) { char w[2][8]; for (int k = 0; k < 2; k++) tenue_joueur(k, w[k]); if (changer_tenues(w)) { for (int k = 0; k < 2; k++) rec.duo[k] = cle_de(w[k]); garder_recueils(); } }
        else if (c == 2 && n_rec) neuf = recueils(0); else if (c == 3 || (c == 2 && demander(page_nue, 1, aucune(), "Make one?", ""))) neuf = creer(); else if (c == 4) supprimer();
        if (neuf) c = 0;
    }
    galerie_ = 0; GX_DrawDone(); free(mannequin.d); free(m); image_rendre(&chambre_img);
}

// --- the pages of the timers, over the activity ----------------------------------------------------------------------
static void page_minuterie(void)                          // its text is a window of the questions, lower on the screen
{
    static const char *const textes[4][4] = {{0}, {"Sleep timer", "When the time is up, the Wii", "saves the game and turns itself off.", ""}, {"Navigate timer", "When the time is up,", "an alarm rings.", ""}, {"Wake-up timer", "At that time, a song plays.", "Stay in the room", "and leave the Wii on."}};
    page_nue(); if (!mt.f.ferme) sous_titre(noms_minuteries[mt.genre]);
    if (mt.la) {
        static const f32 cx[4] = {215.5f, 226.5f, 247.5f, 258.5f}; int r = mt.genre == T_REVEIL, v = r ? mt.champ ? mt.m : mt.h : mt.m, c[4] = {mt.h / 10, mt.h % 10, mt.m / 10, mt.m % 10}, plus = r ? v < (mt.champ ? 59 : 23) : mt.h < 60, moins = r ? v > 0 : mt.h > 5; f32 x = !r ? 236.5f : mt.champ ? 253.4f : 221.5f;
        for (int k = 0; k < 4; k++) { if (k == 2) coin(&chambre_img, 0, 88, 106, 52, 185, 67, 0xFFFFFFFF); int va = k % 2 ? moins : plus; if (va == k / 2) poser(&chambre_img, 106, va ? 88 : 102, 19, 14, x, k % 2 ? 108 : 77, 19, k % 2 ? -14 : 14, 0xFFFFFFFF); }   // a grey arrow lies under the glass
        poser(&chambre_img, 120, 156, 12, 16, 237, 92, 12, 16, 0xFFFFFFFF);
        for (int i = 0; i < 4; i++) poser(&chambre_img, 12 * c[i], !r || i / 2 == mt.champ ? 140 : 156, 12, 16, cx[i], 92, 12, 16, 0xFFFFFFFF);
    }
    Mtx m; guMtxTrans(m, 0, 59, 0); GX_LoadPosMtxImm(m, GX_PNMTX0); f32 a = fenetre_cadre(&mt.f, 0, 4, NULL); guMtxIdentity(m); GX_LoadPosMtxImm(m, GX_PNMTX0);
    if (a > 0) for (int i = 0; i < 4; i++) ecrire(0, 240, 166 + 20 * i, 12, 1, 0xFFFFFF00 | (int)(255 * a), "%s", textes[mt.genre][i]);
}
static void fermer_minuterie(f32 s, int question)         // its window goes; for s seconds
{
    static const Aide a[] = {{A_OK, "Choose"}, {A_RETOUR, "Cancel"}}; u64 d = gettime(); fenetre_fermer(&mt.f); mt.la = 0; while (secondes(d) < s) { debut(0); page_minuterie(); aide(a, question ? 2 : 0); fin(); }
}
static int regler_minuterie(int g)                        // 1 = set; it begins behind a white, and ends so
{
    static const u8 durees[5] = {5, 10, 15, 30, 60}; static const Aide a[] = {{A_HAUT | A_BAS, "Change the time"}, {A_GAUCHE | A_DROITE, "Change"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}, a1[] = {{A_HAUT | A_BAS, "Change the time"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int k = 0;
    memset(&mt, 0, sizeof mt); mt.genre = g; mt.la = mt.f.ferme = 1; if (g == T_REVEIL) { mt.h = s_.suite.heure % 24; mt.m = s_.suite.minute % 60; } else mt.h = 5; preparer("DIVA Room", noms_minuteries[g], 1, 6, 71.5f, 464); eclaircir(.17f); DIRE("page %s\n", noms_minuteries[g]);
    for (;;) {
        debut(0); if (mt.f.ferme && plein <= 0) mt.f = (Fenetre){gettime(), 0, 1, 416, 1}; int la = fenetre_prete(&mt.f); u32 m = la ? manette.menu : 0; int v = m & A_HAUT ? 1 : m & A_BAS ? -1 : 0; if (la) mt.la = 1;
        if (g != T_REVEIL) { if (v && k + v >= 0 && k + v < 5) { k += v; mt.h = durees[k]; son_bruit(B_CURSEUR); } }
        else { if (m & (A_GAUCHE | A_DROITE)) { mt.champ ^= 1; son_bruit(B_CURSEUR); } int *q = mt.champ ? &mt.m : &mt.h; if (v && *q + v >= 0 && *q + v < (mt.champ ? 60 : 24)) { *q += v; son_bruit(B_CURSEUR); } }
        if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); fermer_minuterie(.48f, 1); if (quitter_page()) return mt.genre = 0; continue; }
        if (m & A_OK) {
            son_bruit(B_OK); if (g != T_REVEIL) { fermer_minuterie(.13f, 0); blanchir(page_minuterie); minuterie.genre = g; minuterie.minutes = mt.h; minuterie.fin = gettime() + secs_to_ticks((u64)mt.h * MINUTE); if (g == T_SOMMEIL) sauvegarde_ecrire(); DIRE("room timer %d: %d\n", g, mt.h); mt.genre = 0; return 1; }
            fermer_minuterie(.35f, 0); preparer_chansons("DIVA Room", noms_minuteries[g], 1); DIRE("page wake-up song\n");
            while ((m = lister(0, 1, remplir_chansons, A_OK | A_RETOUR | A_QUITTER)) != A_OK) { son_bruit(B_RETOUR); partir(); break; }
            if (m == A_OK) {
                son_bruit(B_OK); blanchir(page_liste); s_.suite.heure = mt.h; s_.suite.minute = mt.m; s_.suite.reserve[1] = chansons[rayon_[pg.l->c]].numero; s_.suite.reveil = 1; time_t t = time(NULL); struct tm *j = localtime(&t); reveille = j->tm_hour * 60 + j->tm_min; sauvegarde_ecrire(); DIRE("room wakes up at %02d:%02d with %d\n", mt.h, mt.m, s_.suite.reserve[1]); mt.genre = 0; return 1;
            }
            preparer("DIVA Room", noms_minuteries[g], 1, 6, 71.5f, 464); continue;
        }
        page_minuterie(); aide(g == T_REVEIL ? a : a1, g == T_REVEIL ? 4 : 3); fin();
    }
}
static void arreter_minuterie(void)                       // one of them runs: must it be stopped?
{
    char t[12], l[48]; int g = regle(t); snprintf(l, sizeof l, "The %c%s is set to %s.", noms_minuteries[g][0] + 32, noms_minuteries[g] + 1, t); if (!demander(page_vue, 1, l, "Stop it?", NULL)) return;
    minuterie.genre = 0; if (g == T_REVEIL) { s_.suite.reveil = 0; sauvegarde_ecrire(); } DIRE("room timer stopped\n");
}

// --- the page --------------------------------------------------------------------------------------------------------
static u8 *tables(void)
{
    u8 *f = charger("chambre.bin", NULL); if (!f || memcmp(f, "CHA2", 4)) { DIRE("room: no data\n"); free(f); return NULL; }
    e = (Entete *)f; styles = (Style *)(e + 1); boites = (Boite *)((u8 *)(styles + e->styles) + 16 * e->places); mouvements = (void *)(boites + e->objets); activites = (Activite *)(mouvements + e->mouvements); ordres = (Ordre *)(activites + e->activites); conditions = (Condition *)(ordres + e->ordres); return f;   // the places: no longer used
}
static void sortir(u8 *f)
{
    sons_liberer(); GX_DrawDone(); for (int i = 0; i < 2; i++) { perso_liberer(act[i].p); act[i].p = NULL; act[i].costume[0] = 0; } for (int i = 0; i < DANSES; i++) { free(danses[i].d); danses[i].d = NULL; }
    for (int i = 0; i < MEUBLES; i++) fermer(&meubles[i]); for (int i = 0; i < POSES; i++) fermer(&objets[i]); for (int i = 0; i < TENUS; i++) fermer(&tenus[i]); for (int i = 0; i < GRILLES; i++) fermer(&grilles[i]); fermer(&bulles); image_rendre(&chambre_img); free(f); e = NULL;
}
static u8 *entrer(void)                                   // the tables, the room as it was left and the one who lives there; NULL if something is missing
{
    char c[8]; u8 *f = tables(); if (!f) return NULL; mettre_theme(); ranger(); for (int k = 0; k < POSES; k++) mettre_objet(k); for (int k = 0; k < GRILLES; k++) ouvrir(&grilles[k], "gr_%d.dcw", k, 0); ouvrir(&bulles, "bulles.dcw", 0, 0); image(&chambre_img, "chambre.tex");
    tenue_de(ici(), c); if (habiller(0, c) || habiller(0, PREMIERS[ici()])) return f; sortir(f); return NULL;
}
static void page_seule(void) { page_vue(); aide(NULL, 0); }   // the words of the bar go away
static int menu(void)                                     // over the activity, which waits: a line, or -1
{
    static const char *const noms[] = {"Layout", "Present", "Music Box", "PV Gallery", "Visual Library", "Sleep timer", "Navigate timer", "Wake-up timer"}; static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}};
    Liste l = {N_ELEMENTS(noms), 0, 0}; preparer(NULL, NULL, 0, 7, 55.5f, 206); pg.tete = "Room menu"; pg.l = &l; pg.ligne = ligne_menu; lignes_ = noms; pg.a = a; pg.na = 3; arriver(); DIRE("room menu\n");
    for (;;) {
        debut(0); u32 m = appuis(); liste_bouger(&l, 7); if (m & A_OK) { son_bruit(B_OK); partir(); durer(page_vue, .17f); return l.c; } if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); partir(); return -1; }
        page_liste(); fin();
    }
}
static void bonus(void)                                   // seen in extend: 0.1 s after the white, the clock shows for an instant and fades, 0.3 s before the window; the bar too when it was there already (after the PV Gallery)
{
    if (!bonus_du()) return; int la = vu_aide > 0; while (voile > 0) { debut(0); vie(); if (la) reperes(0, 1, 1); fin(); }
    for (u64 d = gettime(); secondes(d) < .43f;) { debut(0); vie(); f32 t = secondes(d) - .1f, a = t < 0 ? la : 1 - t / .117f; if (a > 0 && la) reperes(0, 1, a); else if (a > 0 && cam.libre) { opacite(a); date_heure(); opacite(1); } fin(); }
    vu_aide = 0; if (la) repos = 3 - .2f; demander(page_vue, 0, "DIVA Room bonus!", "You got 1000 points.", NULL);
    s_.suite.reserve[0] = s_.parties % 255 + 1; points_ajouter(1000); sauvegarde_ecrire(); DIRE("room bonus, %u points\n", (unsigned)s_.boutique.points);
}
static u8 *ailleurs(u8 *f, void (*page_)(void))           // a page of the menus, seen from the room, which leaves it the memory
{
    int a = activite, k = act[1].p ? atoi(act[1].costume) : -1; u64 d = gettime(); sortir(f); while (secondes(d) < .05f) { VIDEO_WaitVSync(); musique_remplir(); } musique_arreter(); son_musique(NULL); while (secondes(d) < .09f) VIDEO_WaitVSync();   // silence in the full white, then the picture
    illustration(); attente_tenir(1.6f); page_sortie = "Return to the DIVA Room?"; page_(); page_sortie = NULL; illustration(); musique_baisser(.45f); attente_tenir(.5f); musique_arreter(); son_musique(NULL); sauvegarde_ecrire();   // the music of the library goes down over the picture
    if (!(f = entrer())) return NULL;
    ici_encore(); convive = k; lancer(a); attente_tenir(2.8f); son_sortie("m_room.adx", 570); eclaircir(0); repos = 3; vu_aide = 1; DIRE("page room\n"); return f;   // the bar and the clock are there at once, under the white (seen in extend)
}
void chambre(void)
{
    enum { L_MEUBLER, L_CADEAU, L_MUSIQUE, L_CLIPS, L_IMAGES, L_MINUTERIES }; static const char *const questions[] = {"Change the layout?", "Give a present?", "Use the Music Box?", "Use the PV Gallery?", "Use the Visual Library?", "Use the Sleep timer?", "Use the Navigate timer?", "Use the Wake-up timer?"};
    son_musique(NULL); hasard_ = gettime(); u8 *f = entrer(); if (!f) { menu_perdu("The DIVA Room cannot be read."); return; }
#ifdef REVEIL                                             // for the tests: it rings at the next minute
    { time_t h = time(NULL) + 60; struct tm *j = localtime(&h); s_.suite.reveil = 1; s_.suite.heure = j->tm_hour; s_.suite.minute = j->tm_min; s_.suite.reserve[1] = chansons[0].numero; }
#endif
    minuterie.genre = coups = 0; reveille = -1; sonne = 0; activite = -1; ici_encore();
#ifdef HUMEURS                                            // for the tests: the mood of each character
    { static const u8 h[] = {HUMEURS}; memcpy(s_.suite.libre, h, sizeof h); }
#endif
#ifdef TIRAGES                                            // for the tests: many draws at once, and what came with a guest
    { static u16 vus[160]; static s8 q[160]; int g = 0; for (int i = 0; i < TIRAGES; i++) { int r = au_hasard(0); if (convive >= 0) { g++; vus[r]++; q[r] = convive; } } DIRE("draws %d, with a guest %d\n", TIRAGES, g); for (int i = 0; i < 160; i++) if (vus[i]) DIRE("draw %d: %d times, guest %d\n", i, vus[i], q[i]); }
#endif
    lancer(au_hasard(0)); repos = 0; son_sortie("m_room.adx", 570); voile = voile_v = plein = 0; if (!attente_la()) eclaircir(0); avant = gettime(); DIRE("page room\n");
    while (f) {
        if (vivre(0) == A_RETOUR) { durer(page_seule, .4f); if (regle(NULL)) arreter_minuterie(); else if (demander(page_vue, 1, "Return to Home?", NULL, NULL)) break; vu_aide = 0; repos = 3 - .2f; continue; }
        durer(page_seule, .4f); int l; while ((l = menu()) >= L_CLIPS && regle(NULL)) arreter_minuterie();   // the PV Gallery and the library too ask to stop it (both games)
        vu_aide = 0; if (l < 0) { repos = 3 - .33f; continue; } if (!demander(page_vue, 1, questions[l], NULL, NULL)) { repos = 3 - .2f; continue; }
        apres_oui(vie); blanchir(vie); int b = 0;
        if (l == L_MEUBLER || l == L_CADEAU) {
            image(&articles_img, "boutique.tex"); if (l == L_MEUBLER) amenagement(); else offrir(); image_rendre(&articles_img); sauvegarde_ecrire(); ici_encore();
            if (l == L_CADEAU) { poursuivre(); repos = 0; eclaircir(.33f); } else { illustration(); convive = act[1].p ? atoi(act[1].costume) : -1; lancer(activite); attente_tenir(2.8f);   // the same activity from its beginning (extend, 3 times; 2nd takes another one)
                repos = 0; voile = voile_v = plein = 0; avant = gettime(); DIRE("page room\n"); }
        } else if (l == L_MUSIQUE) { boite_a_musique(); for (u64 d = gettime(); secondes(d) < .03f;) { VIDEO_WaitVSync(); musique_remplir(); } musique_arreter(); ici_encore(); repos = 0; son_sortie("m_room.adx", 70); eclaircir(.04f); b = 1; }   // the music of the room begins again
        else if (l < L_MINUTERIES) { f = ailleurs(f, l == L_CLIPS ? galerie : page_images); b = f != NULL && l == L_CLIPS; }   // the library does not count (seen in extend)
        else { b = regler_minuterie(l - L_MINUTERIES + 1); ici_encore(); repos = 0; eclaircir(.2f); }
        if (b) bonus();
    }
    if (f) { apres_oui(vie); blanchir(vie); durer(page_vue, .1f); musique_arreter(); illustration(); sauvegarde_ecrire(); sortir(f); attente_tenir(1); } son_musique(NULL); voile = voile_v = 0; DIRE("room left\n");
}

// --- from the menus --------------------------------------------------------------------------------------------------
static u8 *case_de(int q, int k) { return k < 6 ? &s_.suite.salles[q].meubles[1 + k] : k < 8 ? &s_.suite.salles[q].hote[k - 6] : &s_.suite.salles[q].reserve; }   // the cells of a room that is kept, when pleine = 2; meubles[0]: its theme
void chambre_aller(int q)                                 // each room is kept as it was left
{
    int v = s_.suite.salle ? s_.suite.salle - 1 : s_.chambre.qui[0][0] ? (s_.chambre.qui[0][0] - 1) % PERSOS : 0; if (v >= PERSOS) v = 0; u8 *c = s_.chambre.reserve;
    if (s_.suite.salle || v == q || s_.chambre.qui[0][0]) {
        memcpy(s_.suite.salles[v].objets, s_.chambre.objets, POSES); s_.suite.salles[v].pleine = c[POSES] == 2 ? 2 : 1; s_.suite.salles[v].meubles[0] = s_.chambre.meubles[0];
        if (c[POSES] == 2) for (int k = 0; k < POSES; k++) *case_de(v, k) = c[k];
    }
    if (v != q) {
        int p = s_.suite.salles[q].pleine; memset(s_.chambre.meubles, p ? s_.suite.salles[q].meubles[0] : q, MEUBLES); if (p) memcpy(s_.chambre.objets, s_.suite.salles[q].objets, POSES); else memset(s_.chambre.objets, 0, POSES);
        for (int k = 0; k < POSES; k++) c[k] = p == 2 ? *case_de(q, k) : 0; c[POSES] = p == 1 ? 0 : 2;
    }
    s_.suite.salle = q + 1; DIRE("room of %d\n", q);
}
#define MONTREE(i) (160 + (i))                             // suite.scenes: a bit for each activity, then one for each scene with a guest whose name the page of the records has shown
#define SCENE(i) (s_.suite.scenes[(i) >> 5] >> ((i) & 31) & 1)
int chambre_scenes(Vecu **v)
{
    static Vecu *l; static u8 a[94]; static int n;
    if (!l) {
        u8 *f = tables(); if (!f) return 0; n = e->conditions < N_ELEMENTS(a) ? e->conditions : N_ELEMENTS(a); l = calloc(n, sizeof *l);
        for (int i = 0; l && i < n; i++) {
            const Condition *c = &conditions[i]; a[i] = c->activite; snprintf(l[i].nom, sizeof l[i].nom, "%s", activites[a[i]].nom); int q = c->qui[1]; if (q < PERSOS) { const char *g = strchr(noms_persos[q], ' '); snprintf(l[i].nom, sizeof l[i].nom, "%s with %s", activites[a[i]].nom, q == 8 ? "Sakine" : g ? g + 1 : noms_persos[q]); }
            for (int k = 0; k < 2; k++) { static const char *const h[3] = {"BAD", "GOOD", "HAPPY"}; const char *w = c->qui[k] < PERSOS ? noms_persos[c->qui[k]] : k ? "The guest" : "The main character"; if (c->nombres) snprintf(l[i].dit[k], sizeof l[i].dit[k], "%s: %d to %d", w, c->h[k][0], c->h[k][1]); else snprintf(l[i].dit[k], sizeof l[i].dit[k], "%s is %s", w, h[c->h[k][0] % 3]); }
        }
        free(f); e = NULL; if (!l) return 0;
    }
#ifdef VUES                                               // for the tests: one out of so many was seen
    for (int i = 0; i < n; i += VUES) s_.suite.scenes[a[i] >> 5] |= 1u << (a[i] & 31);
#endif
    for (int i = 0; i < n; i++) { l[i].vu = SCENE(a[i]); l[i].neuf = l[i].vu && !SCENE(MONTREE(i)); } *v = l; return n;
}
void chambre_scenes_montrees(void) { Vecu *l; int n = chambre_scenes(&l); for (int i = 0; i < n; i++) if (l[i].vu) s_.suite.scenes[MONTREE(i) >> 5] |= 1u << (MONTREE(i) & 31); }

// --- for the tests ---------------------------------------------------------------------------------------------------
#if ROBOT == 5 || ROBOT == 6
static void marquer(u32 c) { for (int b = 0; b < 16; b++) rectangle(b * 12, 262, 12, 10, c >> (15 - b) & 1 ? 0xFFFFFFFF : 0x000000FF); }   // a number in black and white squares
static void habiller_salle(int s) { GX_DrawDone(); for (int k = 0; k < MEUBLES; k++) ouvrir(&meubles[k], "s%02d_%d.dcw", s, k); }
#endif
#if ROBOT == 5                                            // pictures of the activities, each in another style
#ifndef LISTE
#define LISTE 0
#endif
void chambre_tour(int depuis, int par, int prises)
{
    hasard_ = 7; u8 *f = entrer(); if (!f) { SYS_Report("TOUR room fails\n"); return; }
    static const int choisies[] = {LISTE, -1}; for (int z = par ? depuis : 0; par ? z < (int)e->activites : choisies[z] >= 0; z += par ? par : 1) { u32 a = par ? z : choisies[z];
        const Activite *q = &activites[a]; int h = 0; while (!(q->hotes >> h & 1) || h == q->invite) h++; habiller(0, PREMIERS[h]); habiller_salle(a % e->styles);
        GX_DrawDone(); memset(s_.chambre.objets, 0, POSES); for (int k = 0; k < POSES; k++) { int o = (a * 7 + k * 31) % e->objets, p = place_libre(o, 0); if (p >= 0) { s_.chambre.objets[k] = o + 1; s_.chambre.reserve[k] = p; } mettre_objet(k); }
        u64 t0 = gettime(); lancer(a); u32 ms = ticks_to_millisecs(gettime() - t0), pire = 0, puce = 0; struct mallinfo m = mallinfo();
        for (int k = 0; k < prises; k++) {
            f32 but = q->duree * (k + .5f) / prises; while (temps < but) { avancer(.2f); for (int i = 0; i < 2; i++) if (act[i].p) { perso_placer(act[i].p, act[i].place, act[i].angle); perso_poser(act[i].p, temps - act[i].date, temps); } }
            for (int j = 0; j < 2; j++) { u64 g = gettime(); voile = 0; dessiner(); u32 u = ticks_to_microsecs(gettime() - g); if (u > pire) pire = u; GX_DrawDone(); u = ticks_to_microsecs(gettime() - g); if (u > puce) puce = u; marquer(a << 8 | k << 1 | 1); montrer(); }
        }
        SYS_Report("TOUR %u %s: loaded in %u ms, processor %u us, with graphics %u us, heap %u KB\n", (unsigned)a, q->nom, (unsigned)ms, (unsigned)pire, (unsigned)puce, (unsigned)m.uordblks >> 10);
    }
    sortir(f); SYS_Report("TOUR done\n");
}
#endif
#if ROBOT == 6                                            // a picture of each object, then of each style, to name them
static void voir_de(const f32 *c, f32 r, f32 yaw, f32 haut)
{
    f32 a = yaw * RAD, p = haut * RAD, z[3] = {sinf(a) * cosf(p), sinf(p), cosf(a) * cosf(p)}, x[3] = {cosf(a), 0, -sinf(a)}, o[3] = {c[0] + z[0] * r, c[1] + z[1] * r, c[2] + z[2] * r};
    M44 m = {{x[0], 0, x[2], 0}, {z[1] * x[2], z[2] * x[0] - z[0] * x[2], -z[1] * x[0], 0}, {z[0], z[1], z[2], 0}, {o[0], o[1], o[2], 1}}; scene_regarder(m, 40, .05f, 300);
}
void chambre_catalogue(void)
{
    u8 *f = entrer(); for (int k = 0; f && k < (int)(e->objets + e->styles); k++) {
        GX_DrawDone(); int o = k < (int)e->objets; if (o) ouvrir(&objets[0], "o_%03d.dcw", k, 0); else habiller_salle(k - e->objets);
        for (int j = 0; j < 2; j++) {
            rectangle(0, 0, 480, 272, 0x506080FF);
            if (o) { const f32 *b = (f32 *)&boites[k]; f32 c[3], r = 0; for (int i = 0; i < 3; i++) { c[i] = (b[2 * i] + b[2 * i + 1]) / 2; r += (b[2 * i + 1] - b[2 * i]) * (b[2 * i + 1] - b[2 * i]); } voir_de(c, sqrtf(r) * 1.45f, 20, 12); scene_dessiner(objets[0].s, 0, 1, 0, 1); }
            else { f32 c[3] = {0, 2.5f, -3}; voir_de(c, 22, 20, 28); for (int i = 0; i < MEUBLES; i++) if (meubles[i].s) { f32 q[3] = {i == 3 ? 9 : i == 4 ? -4 : 0, 0, i == 4 ? 4 : 0}; poser_scene(meubles[i].s, 0, 1, q, 0, 0, 0); } }
            scene_transparents(1); a_plat(); marquer((k / 10) << 8 | (k % 10) << 1 | 1); montrer();
        }
    }
    if (f) sortir(f); SYS_Report("TOUR done\n");
}
#endif
