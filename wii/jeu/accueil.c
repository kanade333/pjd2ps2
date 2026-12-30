// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The living background of the menus and the title screen of extend.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ecran.h"
#include "scene.h"
#include "temps.h"
#include "disque.h"
#include "jeu.h"
#include "accueil.h"
static Scene *hom, *sol, *flammes, *mode_, *tit[2]; static u8 *f_tit[2]; static int variante = -1;
f32 temps_menus(void) { static u64 d; if (!d) d = gettime(); return ticks_to_microsecs(gettime() - d) * 1e-6f; }
Image titre_img;
int fond_charger(void) { if (image(&titre_img, "titre.tex")) return 1; u8 *f = charger("hom.dcw", NULL); hom = f ? scene_ouvrir(f) : NULL; static const char *const n[3] = {"hom1.dcw", "hom2.dcw", "mode.dcw"}; Scene **q[3] = {&sol, &flammes, &mode_}; for (int i = 0; i < 3; i++) if ((f = charger(n[i], NULL))) *q[i] = scene_ouvrir(f); return !hom; }
void (*derriere)(void); static f32 pres_; static int sol_la; void camera_pres(f32 z, int perso) { pres_ = z; sol_la = perso; }
void camera_menus(int k, f32 dx)                         // the cameras of the menu file: 0 the menus, 1 full length, 2 close. Between the three when the player moves it: how high it is, how far, how high it looks
{
    static const f32 c[3][3] = {{4.694f, 41.289f, 4.694f}, {3.973f, 56.299f, 3.973f}, {5.619f, 25.7f, 5.471f}}; f32 v[3]; for (int i = 0; i < 3; i++) v[i] = c[k][i] + (k ? 0 : (c[pres_ < 0 ? 1 : 2][i] - c[0][i]) * fabsf(pres_));
    f32 a = k ? 0 : (v[0] - v[2]) / v[1]; M44 m = {{1, 0, 0, 0}, {0, 1, -a, 0}, {0, a, 1, 0}, {-dx, v[0], v[1], 1}}; scene_regarder(m, 16.19f, 10, 1500);
}
static void loin(void)                                   // what comes next is in front of all this. Not at 1 exactly: a real Wii draws nothing there (seen on the results)
{
    a_plat(); GX_SetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE); GX_SetColorUpdate(GX_FALSE); Mtx m; guMtxIdentity(m); m[2][3] = -.999f; GX_LoadPosMtxImm(m, GX_PNMTX0); rectangle(0, 0, 480, 272, 0xFFFFFFFF); GX_SetColorUpdate(GX_TRUE); a_plat();
}
void effet_mode(f32 t) { camera_menus(0, 0); if (mode_) { scene_dessiner(mode_, 0, t < 1.45f ? t : 1.45f, 0, 1); scene_transparents(0); } a_plat(); if (!mode_ || t > 1.4f) rectangle(0, 0, 480, 272, 0xFFFFFFFF); }
static Scene *mue; static u8 *f_mue;
void effets_ouvrir(void) { if (!mue && (f_mue = charger("hom3.dcw", NULL))) mue = scene_ouvrir(f_mue); if (!mue) DIRE("hom3.dcw fails\n"); }
void effets_fermer(void) { GX_DrawDone(); if (mue) scene_fermer(mue); free(f_mue); mue = NULL; f_mue = NULL; }
void effet_module(int groupe, f32 t, const f32 *ou)
{
    const Groupe *g = mue ? scene_groupe(mue, groupe) : NULL; if (!g || t < 0 || t > fabsf(g->duree)) return; M44 m = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {ou ? ou[0] : 0, ou ? ou[1] : 0, ou ? ou[2] : 0, 1}}; scene_placer(m); scene_dessiner(mue, groupe, t, 0, 1); scene_placer(NULL);
}
int titre_ouvert(void) { return tit[0] != NULL; }
void fond_vivant(int plus)
{
    if (!hom) { rectangle(0, 0, 480, 21, 0x02061AFF); poser(&fond, 0, 0, 480, 272, 240, 136, 480, 272, 0xFFFFFFFF); return; }   // the banner of this picture is see-through
    rectangle(0, 0, 480, 272, 0x02030CFF); camera_menus(plus == 1, 0); scene_dessiner(hom, 0, temps_menus(), 0, 1); if (plus == 2 && flammes) scene_dessiner(flammes, 0, temps_menus(), 0, 1); if (sol && sol_la) scene_dessiner(sol, 0, temps_menus(), 0, 1); if (derriere) derriere(); scene_transparents(1); loin();
}
static Scene *fin; static u8 *f_fin;
void fin_fermer(void) { GX_DrawDone(); if (fin) scene_fermer(fin); free(f_fin); fin = NULL; f_fin = NULL; }
void fin_ouvrir(void) { if (fin) return; fin_fermer(); f_fin = charger("res.dcw", NULL); fin = f_fin ? scene_ouvrir(f_fin) : NULL; if (!fin) DIRE("res.dcw fails\n"); }
#ifndef GROUPE
#define GROUPE 0
#endif
void fin_dessiner(f32 t, int r, int quoi)                // quoi: 1 a duet, 2 the double of 81, 4 a creation. Lost: a wall and one light, or two for a duet; else the blue one, close
{
    static const f32 oeil[5][3] = {{0, 5.77f, 17.24f}, {.5f, 5.58f, 22.3f}, {.3f, 5.77f, 21.25f}, {0, 5.98f, 21.28f}, {0, 5.98f, 18.77f}}; int rate = r > 4, paire = quoi & 3, lumiere = 2 + (paire & 1);   // each rank has its own camera: measured on films of the PSP
    rectangle(0, 0, 480, 272, rate ? 0x000000FF : 0x0818A0FF);
    if (rate) {                                          // level while she stands, then from above when she is down: it goes up at a constant speed, as on films of extend. For two it is above from the start, and so for 81 (paire 2), alone under one light (filmed)
        f32 bas = paire ? t - .985f : (t - .73f) / 1.13f; bas = bas < 0 ? 0 : bas > 1 ? 1 : bas; f32 h = paire ? 22.4f + 1.2f * bas : 5.3f + 18.4f * bas, l = paire ? 41.2f - .35f * bas : 41.5f - .7f * bas, u = atan2f(paire ? 16.4f + 5.2f * bas : 21.66f * bas, l); if (quoi & 4) { h = 5.3f + 23.5f * bas; l = 41.6f; u = .574f * bas; } f32 c = cosf(u), z = sinf(u); M44 m = {{1, 0, 0, 0}, {0, c, -z, 0}, {0, z, c, 0}, {0, h, l, 1}}; scene_regarder(m, 16.19f, 10, 1500);
    } else camera_menus(1, 0);                           // the wall is the same for all ranks: seen from afar, and never at the same moment of its 16 seconds
    if (fin) { scene_dessiner(fin, rate ? lumiere : GROUPE, rate ? t : temps_menus(), 0, 1); scene_transparents(1); }
    if (!rate) { loin(); M44 m = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {oeil[r][0], oeil[r][1], oeil[r][2], 1}}; scene_regarder(m, 16.19f, 12, 1500); }   // from 12 she is in front of the wall by herself
}
void fin_dessiner2(int rate)                              // for a song of 2nd: one of its two walls, seen from afar for all ranks, and the character stands in it, under the same camera
{
    rectangle(0, 0, 480, 272, 0x0818A0FF); camera_menus(1, 0); if (fin) { scene_dessiner(fin, rate ? 1 : 0, temps_menus(), 0, 1); scene_transparents(1); }
}
void titre_fermer(void) { GX_DrawDone(); for (int i = 0; i < 2; i++) { if (tit[i]) scene_fermer(tit[i]); free(f_tit[i]); tit[i] = NULL; f_tit[i] = NULL; } }
int titre_ouvrir(void)                                   // the first one is always Miku on her piano (19 starts of extend out of 19); then one of the five, never twice the same in a row
{
    int premier = variante < 0, v = premier ? 0 : (variante + 1 + (int)((gettime() >> 9) % 4)) % 5; variante = v; titre_fermer();
#ifdef JOURNAL
    static int tour; v = variante = tour++ % 5;
#endif
    int qui = premier ? 1 : 1 + (int)((gettime() >> 13) % (v == 1 ? 4 : 2));   // the stage, then who dances there: one file or another
#ifdef JOURNAL
    qui = 1 + (tour - 1) / 5 % (v == 1 ? 4 : 2);
#endif
    for (int i = 0; i < 2; i++) { char n[12]; snprintf(n, sizeof n, "tit%d%d.dcw", i * qui, v); f_tit[i] = charger(n, NULL); tit[i] = f_tit[i] ? scene_ouvrir(f_tit[i]) : NULL; DIRE("title %s%s\n", n, tit[i] ? "" : " fails"); }
    return !tit[0];
}
void titre_dessiner(f32 t)                                // its scene is on its way for .18 s when its music starts (menus.c: measured at three titles of extend)
{
    rectangle(0, 0, 480, 272, 0xFFFFFFFF); M44 m; f32 fov, pres, loin_; if (!scene_camera(tit[0], 1, t, m, &fov, &pres, &loin_)) return; scene_regarder(m, fov, pres, loin_);
    for (int i = 0; i < 2; i++) if (tit[i]) scene_dessiner(tit[i], 0, t, 0, 1); scene_transparents(1); a_plat();
}
