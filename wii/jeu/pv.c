// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The show of a song: script orders, camera, stage, characters, effects.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "temps.h"
#include "pv.h"
#include "scene.h"
#include "creation.h"
#include "jeu.h"
typedef struct { char magie[4]; u32 taille, n, ordres, cam[2], decor, effets; s32 qui[2]; f32 fin; u32 n_tenus, tenus, tailles; f32 musique; } Entete;    // tenus: what the characters may hold; tailles: 1 a dance for each size, 2 effects for each pair of sizes too, 4 the second one is the double of the first (50, 62, 81): nobody chooses him; musique: when the script starts the music
typedef struct { f32 t; s32 code, p[5]; } Ordre;
static Entete *f; static Ordre *ordres; static Scene *cam[2], *decor, *effets; static Perso *perso[2]; static u8 *danses[2], *a_deux; static int qui[2], carrure[2];
enum { TENUS = 8 }; static struct { int id; Scene *s; } tenus[TENUS];
static struct { u32 i; int type, plan; f32 date[2]; int lieu; f32 lieu_date; struct { int n; f32 date; u32 rang; } e[7]; u32 rang; struct { int visible, ombre; f32 place[3], angle, sol; int tient[2]; } p[2]; } etat;
static M44 vue_avant = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 4, 16, 1}}; static f32 fov = 54.43f, pres = .2f, loin = 500;
u32 pv_micros[4];
// The first costume of each: Miku, Rin, Len, Luka, Neru, Haku, Kaito, Meiko
static const char *PREMIERS[8] = {"00_000", "01_000", "02_000", "03_000", "06_002", "07_001", "04_000", "05_001"};
// Their size in a duet: the files of the games have three dances for each one (and three songs have effects for each pair); measured in the real 2nd, song 61, with each of the nine as the partner
static const char *const SUITES[3] = {"", "_S", "_L"};

static int libre; void pv_creation(int oui) { libre = oui; }
Perso *pv_perso(int i) { return libre ? clip_perso(i) : perso[i]; }
int pv_qui(int i) { return libre ? clip_qui(i) : qui[i]; }
int pv_double(void) { return f && !libre && f->tailles >> 2 & 1; }
u8 *pv_danse(int i) { return libre ? clip_fin_danse() : danses[i]; }
f32 pv_fin(void) { return f ? f->fin : 0; }
f32 pv_musique(void) { return f && !libre ? f->musique : 0; }
void pv_liberer(void) { for (int i = 0; i < 2; i++) { perso_liberer(perso[i]); perso[i] = NULL; free(danses[i]); danses[i] = NULL; scene_fermer(cam[i]); cam[i] = NULL; } for (int i = 0; i < TENUS; i++) { scene_fermer(tenus[i].s); tenus[i].s = NULL; } scene_fermer(decor); scene_fermer(effets); decor = effets = NULL; free(a_deux); a_deux = NULL; free(f); f = NULL; }
int pv_charger(int n, void *(*lire)(const char *, u32 *), const char *ca, const char *cb)
{
    char nom[32]; const char *c[2]; int g[2] = {0, 0}, deux = 0; pv_liberer(); snprintf(nom, sizeof nom, "%02d.pv", n); if (!(f = lire(nom, NULL)) || memcmp(f, "PV01", 4)) return -1;
    u8 *b = (u8 *)f; ordres = (Ordre *)(b + f->ordres); for (int i = 0; i < 2; i++) cam[i] = f->cam[i] ? scene_ouvrir(b + f->cam[i]) : NULL;
    for (int i = 0; i < 2; i++) { c[i] = i ? cb : ca; if (i && f->tailles & 4) c[1] = c[0]; if (f->qui[i] < 0) continue; if (!c[i] || !*c[i]) c[i] = PREMIERS[f->qui[i]]; if (f->tailles & 1) g[i] = perso_carrure(atoi(c[i])); }
    if (f->tailles & 2) { snprintf(nom, sizeof nom, "%02d_%c%c.dcw", n, "MSL"[g[0]], "MSL"[g[1]]); a_deux = lire(nom, NULL); }
    decor = f->decor ? scene_ouvrir(b + f->decor) : NULL; effets = a_deux ? scene_ouvrir(a_deux) : f->effets ? scene_ouvrir(b + f->effets) : NULL;
    const u32 *w = (const u32 *)(b + f->tenus); for (u32 i = 0; i < f->n_tenus && i < TENUS; i++) { tenus[i].id = w[2 * i]; tenus[i].s = scene_ouvrir(b + w[2 * i + 1]); }
    for (int i = 0; i < n_chansons; i++) if ((int)chansons[i].numero == n) deux = chansons[i].jeu;
    for (int i = 0; i < 2; i++) if (f->qui[i] >= 0 || (i && f->tailles & 4)) {
        snprintf(nom, sizeof nom, "%02d%s%s.dan", n, i ? "_b" : "", SUITES[g[i]]); danses[i] = lire(nom, NULL); qui[i] = atoi(c[i]);
        if (deux && !strcmp(c[i], "00_000")) perso[i] = perso_charger("00_000_2", lire);      // the first Miku is not quite the same in the two games
        if (!perso[i]) perso[i] = perso_charger(c[i], lire);
        if (!perso[i] || !danses[i]) return -2;
        carrure[i] = g[i];
    }
    pv_debut(); return 0;
}
int pv_page(void) { int n = 0; for (int k = 1; k < 7; k++) if (etat.e[k].n > n) n = etat.e[k].n; return n; }
void pv_debut(void)
{
    if (libre) { clip_change(); return; }
    memset(&etat, 0, sizeof etat); etat.date[0] = -1; for (int i = 0; i < 7; i++) etat.e[i].n = -1;
    for (int i = 0; i < 2; i++) { etat.p[i].visible = etat.p[i].ombre = 1; etat.p[i].sol = .02f; if (perso[i]) { perso_taille(perso[i], GRANDEURS[carrure[i]]); perso_visage_debut(perso[i]); s32 z[5] = {0, chansons[jeu.chanson].jeu ? -2 : -1}; perso_ordre(perso[i], 100, z, 0); perso_danser(perso[i], danses[i], 0, 0); perso_placer(perso[i], etat.p[i].place, 0); } }
}
// The real games draw the clip a little late on the notes: 0.05 s on average (measured on 33 pictures of 2nd and Extend, with the notes as a clock). When they only show it, it goes with the sound (0.01 s, nine songs of PV Gallery filmed)
static f32 heure(f32 t) { t -= jeu.regarder ? .01f : .05f; return t < 0 ? 0 : t; }
void pv_avancer(f32 t)
{
    if (libre) return;
    t = heure(t);
    for (; f && etat.i < f->n && ordres[etat.i].t <= t; etat.i++) {
        const Ordre *o = &ordres[etat.i]; const s32 *p = o->p; int c = p[0] == 1;
        switch (o->code) {
        case 13: etat.type = p[0] == 1; etat.plan = p[1]; if (etat.type || etat.date[0] < 0) etat.date[etat.type] = o->t; break;
        case 14: if (etat.lieu != p[0]) { etat.lieu = p[0]; etat.lieu_date = o->t; } break;
        case 17: if (etat.lieu == p[0]) etat.lieu = 0; break;
        case 9: if ((u32)p[1] < 7) { etat.e[p[1]].n = p[0]; etat.e[p[1]].date = o->t - p[2] * .001f; etat.e[p[1]].rang = ++etat.rang; } break;     // p[2]: how far its clock already is, for an effect that goes on from where it stopped (84)
        case 47: etat.p[c].tient[p[1] == 1] = p[2] > 0 ? p[2] : 0; break;
        case 4: etat.p[c].visible = etat.p[c].ombre = p[1] == 1; break;   // who comes back has a shadow again
        case 5: etat.p[c].ombre = p[1] == 1; break;
        case 29: etat.p[c].sol = p[1] * .001f; break;
        case 2: if (!perso[c]) break; for (int i = 0; i < 3; i++) etat.p[c].place[i] = p[1 + i] * .001f; perso_placer(perso[c], etat.p[c].place, etat.p[c].angle); break;
        case 3: if (!perso[c]) break; etat.p[c].angle = p[1] * .001f; perso_placer(perso[c], etat.p[c].place, etat.p[c].angle); break;
        default: if (perso[c]) perso_ordre(perso[c], o->code, p, o->t);
        }
    }
}
#ifdef COUCHE_ESSAI                                      // test films: the other side for every effect
int couche_essai;
#endif
#ifdef OMBRE_ESSAI                                       // or two orders for the shadow and the lights: OMBRE_ESSAI / 10, OMBRE_ESSAI % 10
#define ORDRE (couche_essai ? OMBRE_ESSAI % 10 : OMBRE_ESSAI / 10)
#else
#define ORDRE 1
#endif
#if defined COUCHE_ESSAI && !defined OMBRE_ESSAI
#define COUCHE(g) (couche_essai ? (g)->couche != 1 : (g)->couche)
#else
#define COUCHE(g) (g)->couche
#endif
#define AGE(g, t) ((g)->duree < 0 && (t) > -(g)->duree - .001f ? -(g)->duree - .001f : (t))     // the title of a song plays once, the other effects start over
// The PSP draws thirty pictures a second: during the last thirtieth before a change, it still shows the last one. Between that one and the change there is nothing to draw:
// the camera, the stage or a dance would be back at their start, or halfway between two dances, for a picture or two
static int coupe(const Ordre *o) { return o->code == 13 || o->code == 14 || o->code == 17; }
static f32 tenir_image(f32 t, int code, int k, int qui)     // the time to draw; code: an order that counts too, when its parameter k is qui (4 goes with 7: who dances)
{
    for (u32 i = etat.i; i < f->n && ordres[i].t < t + 1 / 30.f; i++) { const Ordre *o = &ordres[i]; if (coupe(o) || ((o->code == code || (code == 7 && o->code == 4)) && (code == 7 ? o->p[0] == 1 : o->p[k]) == qui)) return o->t - 1 / 30.f; }
    return t;
}
static void ombres(void) { for (int i = 0; i < 2; i++) if (perso[i] && etat.p[i].visible && etat.p[i].ombre) perso_ombre(perso[i], etat.p[i].place[1] + etat.p[i].sol); }
void pv_dessiner(f32 t)
{
    if (libre) { clip_dessiner(t); return; }
    f32 th = heure(t); t = tenir_image(th, 0, 0, 0);
    M44 m; f32 a, b, c; u64 t0 = gettime(); scene_pieces = scene_sommets = 0;
    if (scene_camera(cam[etat.type], etat.plan, t - (etat.date[etat.type] < 0 ? 0 : etat.date[etat.type]), m, &a, &b, &c)) { memcpy(vue_avant, m, sizeof m); fov = a; pres = b > .05f ? b : .05f; loin = c > 10 ? c : 500; }
    if (f->qui[0] < 0) { M44 v = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 2.755f, 1}}; memcpy(vue_avant, v, sizeof v); fov = 54.43f; pres = .2f; loin = 500; }   // the lesson: its blackboard has the size of the screen
    scene_regarder(vue_avant, fov, pres, loin); ecran_profondeur(1);    // the nearest hundredth is kept for what is fixed to the screen: the lens goes through her face in 90 at 178.3 s, and the white veil covers it all the same
    if (etat.lieu) scene_dessiner(decor, etat.lieu - 1, t - etat.lieu_date, 0, 1);
    u64 t1 = gettime();
    for (int i = 0; i < 2; i++) if (perso[i] && etat.p[i].visible) { f32 u = tenir_image(th, 7, 0, i); perso_poser(perso[i], u, u); }
    for (int i = 0; i < 2; i++) if (perso[i] && etat.p[i].visible) perso_dessiner(perso[i]);
    static M44 mains[4]; for (int i = 0; i < 2; i++) for (int k = 0; k < 2; k++) if (perso[i] && etat.p[i].visible && etat.p[i].tient[k]) for (int j = 0; j < TENUS; j++) if (tenus[j].s && tenus[j].id == etat.p[i].tient[k]) {   // in the left hand, in the right one
        const f32 *o = perso_os(perso[i], k ? "R_hand" : "L_hand"); if (!o) break;
        f32 (*q)[4] = mains[2 * i + k]; memcpy(q, o, sizeof(M44)); for (int e = 0; e < 3; e++) q[e][3] = 0; q[3][3] = 1; scene_placer(q); scene_dessiner(tenus[j].s, 0, t, 0, 1); scene_placer(NULL); break;
    }
    u64 t2 = gettime(); const Groupe *g;
    // as the PSP does (seen on 250 moments of 50 songs): the see-through pieces of the stage with the large effects, then the shadows, then those of the small effects
    // and always in the order in which the script launched them: the last one goes over the others, whatever its place (checked on the photos of 36, 74, 82, 84 and 91)
    int grands = 0, ordre[6], n_effets = 0;
    for (int k = 1; effets && k < 7; k++) if (etat.e[k].n > 0) { int i = n_effets++; for (; i && etat.e[ordre[i - 1]].rang > etat.e[k].rang; i--) ordre[i] = ordre[i - 1]; ordre[i] = k; }
    for (int c = 2; c >= 0; c -= 2) {
        for (int i = 0, k; i < n_effets; i++) if (k = ordre[i], (g = scene_groupe(effets, etat.e[k].n - 1)) && (int)COUCHE(g) == c) scene_dessiner(effets, etat.e[k].n - 1, AGE(g, t - etat.e[k].date), 0, 1);
        if (c) grands = scene_en_attente();
    }
    if (ORDRE) { scene_transparents_premiers(1, grands); ombres(); scene_transparents(1); } else { scene_transparents(1); ombres(); }
    scene_regarder(vue_avant, 54.43f, .05f, 500);       // what is fixed to the screen has its own view, whatever the camera of the shot
    ecran_profondeur(.01f); int combien[7] = {0};                               // the solid parts of all of them, then the see-through ones, one effect after the other (the title of song 61 goes over the water)
    for (int i = 0, k; i < n_effets; i++) if (k = ordre[i], (g = scene_groupe(effets, etat.e[k].n - 1)) && COUCHE(g) == 1) { int n = scene_en_attente(); GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE); scene_dessiner(effets, etat.e[k].n - 1, AGE(g, t - etat.e[k].date), 1, 1); if (ORDRE == 2) scene_transparents(0); else combien[k] = scene_en_attente() - n; }
    for (int i = 0; i < n_effets; i++) if (combien[ordre[i]]) scene_transparents_premiers(2, combien[ordre[i]]);
    ecran_profondeur(1);                                // they are in front of the stage, but one of them may hide another (the blue cube of 63 goes over its title)
    u64 t3 = gettime(); pv_micros[0] = ticks_to_microsecs(t2 - t1); pv_micros[1] = ticks_to_microsecs(t1 - t0 + t3 - t2); pv_micros[2] = scene_pieces; pv_micros[3] = scene_sommets;
}
