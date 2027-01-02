// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Start of the game, and the runs made without a player.
#include <stdlib.h>
#include <stdio.h>
#include <malloc.h>
#include "garde.h"
#include "temps.h"
#include <asndlib.h>
#include "jeu.h"
#include "menus.h"
#include "maison.h"
#include "accueil.h"
#include "scene.h"
#include "musique.h"
#include "sauvegarde.h"
#include "dualshock.h"
#if ROBOT
#ifndef PRISES
#define PRISES 8
#endif
#ifndef TOUR
#define TOUR
#endif
static const int voulues[] = {TOUR 0};
static int nombre_voulu(void) { return voulues[0] ? (int)(sizeof voulues / 4) - 1 : n_chansons; }
static int chanson_voulue(int i) { if (!voulues[0]) return i; for (int k = 0; k < n_chansons; k++) if ((int)chansons[k].numero == voulues[i]) return k; return 0; }
#endif
#if ROBOT == 3 || ROBOT == 7
#include "dlc.h"
#endif
#if ROBOT == 3 && defined FILM_LISTE                      // {song, second}, ...: PRISES pictures from each of these moments, FILM_PAS apart, with their number in black and white squares
static void tour(void)
{
    static const struct { int n; f32 t; } l[] = {FILM_LISTE}; int la = -1;
    for (int i = 0; i < (int)(sizeof l / sizeof *l); i++) {
        if (l[i].n != la && l[i].n >= 1000) { la = l[i].n; if (creation_preparer() || creation_lire(N_FICHIERS + DLC_PREMIER + la - 1000, cr, 0) || clip_charger()) { SYS_Report("TOUR %d fails\n", la); la = -1; continue; } pv_creation(1); }   // 1000 + k: the level k of the first game (dlc.h)
        else if (l[i].n != la && pv_charger(la = l[i].n, charger, NULL, NULL)) { SYS_Report("TOUR %d fails\n", la); la = -1; continue; }
        for (int k = 0; k < PRISES; k++) {
            f32 t = l[i].t + k * FILM_PAS; pv_debut(); pv_avancer(t);
            for (int j = 0; j < 2; j++) { pv_dessiner(t); a_plat(); u32 c = (i + 1) << 8 | k << 1 | 1; for (int b = 0; b < 16; b++) rectangle(b * 12, 262, 12, 10, c >> (15 - b) & 1 ? 0xFFFFFFFF : 0x000000FF); montrer(); }
        }
        SYS_Report("TOUR %d from %d ms\n", la, (int)(l[i].t * 1000));
    }
    SYS_Report("TOUR done\n");
}
#elif ROBOT == 3                                          // the same moments of each song, with their number written in black and white squares
static void tour(void)
{
    for (int i = 0; i < nombre_voulu(); i++) {
        int n = chansons[chanson_voulue(i)].numero, r; u64 a = gettime(); if ((r = pv_charger(n, charger, NULL, NULL))) { SYS_Report("TOUR %d fails %d\n", n, r); continue; }
        struct mallinfo m = mallinfo(); SYS_Report("TOUR %d loaded in %u ms, heap %u KB\n", n, (unsigned)ticks_to_millisecs(gettime() - a), (unsigned)m.uordblks >> 10); f32 fin_ = pv_fin(); u32 pire[4] = {0, 0, 0, 0};
        for (int k = 0; k < PRISES; k++) {
#ifdef COUCHE_ESSAI
            extern int couche_essai; f32 t = 3.87f + k / 2 * 4; if (t > fin_) break; couche_essai = k % 2;
#elif defined FILM_FIN                                          // five close moments each time, to find the one of a picture taken elsewhere
            f32 t = FILM_DE + k / 5 * FILM_PAS + k % 5 * FILM_FIN; if (t > fin_) break;
#elif defined FILM_PAS                                   // or a continuous passage, for the launch banner
            f32 t = FILM_DE + k * FILM_PAS;
#else
            f32 t = fin_ * (k + .5f) / PRISES;
#endif
            pv_debut(); pv_avancer(t);
            for (int j = 0; j < 2; j++) {
                u64 q = gettime(); pv_dessiner(t); u32 cpu = ticks_to_microsecs(gettime() - q); GX_DrawDone(); u32 puce = ticks_to_microsecs(gettime() - q); if (cpu > pire[0]) pire[0] = cpu; if (puce > pire[1]) pire[1] = puce; if (pv_micros[2] > pire[2]) pire[2] = pv_micros[2]; if (pv_micros[3] > pire[3]) pire[3] = pv_micros[3];
                a_plat(); u32 c = (n | (k & 128)) << 8 | (k & 127) << 1 | 1; for (int b = 0; b < 16; b++) rectangle(b * 12, 262, 12, 10, c >> (15 - b) & 1 ? 0xFFFFFFFF : 0x000000FF);
                montrer();
            }
        }
        SYS_Report("TOUR %d worst: processor %u us, with graphics %u us, %u pieces, %u vertices\n", n, (unsigned)pire[0], (unsigned)pire[1], (unsigned)pire[2], (unsigned)pire[3]);
    }
    SYS_Report("TOUR done\n");
}
#elif ROBOT == 2                                          // whole songs in real time, every note played by itself
static void tour(void)
{
    jeu.robot = 1;
    for (int i = 0; i < nombre_voulu(); i++) {
        jeu.chanson = chanson_voulue(i); jeu.niveau = 3; u64 a = gettime(); int r = partie_charger(); if (r) { SYS_Report("TOUR %d fails %d\n", (int)chansons[jeu.chanson].numero, r); continue; }
        u32 c = ticks_to_millisecs(gettime() - a); r = partie(); struct mallinfo m = mallinfo(); SYS_Report("TOUR %d played (%d): loaded in %u ms, late images %u, longest work %u us, heap %u KB\n", (int)chansons[jeu.chanson].numero, r, (unsigned)c, (unsigned)retards, (unsigned)travail_max, (unsigned)m.uordblks >> 10);
        resultats(); musique_fermer(); GX_DrawDone(); pv_liberer();
    }
    SYS_Report("TOUR done\n");
}
#elif ROBOT == 4                                          // every costume, standing, for the small pictures of the module pages
static void tour(void)
{
    u32 *m = charger("modules.bin", NULL); u8 *d = charger("accueil.dan", NULL); u16 *l = (u16 *)(m + 1);
    for (u32 i = PART; i < m[0]; i += 4) {
        char f[16]; snprintf(f, sizeof f, "%02u_%03u", l[2 * i], l[2 * i + 1]); Perso *p = perso_charger(f, charger); if (!p) { SYS_Report("TOUR %s fails\n", f); continue; }
        perso_danser(p, d, 0, 1); perso_visage_debut(p); f32 z[3] = {0, 0, 0}; perso_placer(p, z, 0);
        for (int k = 0; k < 2; k++) { rectangle(0, 0, 480, 272, 0x101622FF); saluer(p, 1.0f + k * .02f, 0); u32 c = i << 8 | 1; for (int b = 0; b < 16; b++) rectangle(b * 12, 262, 12, 10, c >> (15 - b) & 1 ? 0xFFFFFFFF : 0x000000FF); montrer(); }
        GX_DrawDone(); perso_liberer(p);
    }
    SYS_Report("TOUR done\n");
}
#elif ROBOT == 5                                          // the activities of the DIVA Room
void chambre_tour(int depuis, int pas, int prises);
static void tour(void) { chambre_tour(PART, PAS, PRISES); }
#elif ROBOT == 6
void chambre_catalogue(void);
static void tour(void) { chambre_catalogue(); }
#elif ROBOT == 7                                          // the levels of the first game (dlc.h), from their sheet to their results, every note played by itself
static void tour(void) { jeu.robot = 1; for (int k = TOUR_DE; k < n_dlc; k += TOUR_PAS) SYS_Report("TOUR level %d: %d\n", k, edition_niveau(k, 0)); SYS_Report("TOUR done\n"); }
#endif
int main(void)
{
    VIDEO_Init(); video(); manettes_debut(); ASND_Init(); ASND_Pause(0); boutons_console(); sauvegarde_lire(); dualshock_connue(maison_reprise[2]); dualshock_regler(s_.ds3.allumee == 1);
    int r = image(&fond, "fond.tex") | image(&police, "police.tex") | image(&petits, "petits.tex");
#if ROBOT
    attente(NULL);
#else
    if (!r) { if (maison_reprise[1]) attente(NULL); else logos_debut(1); }   // the start of extend; the disc is read behind it. After « Title Screen » of the HOME menu: straight to the title
#endif
    if (!r) r = menu_lire();
    if (!r) r = images_charger() | notes_charger() | fond_charger() | bruits_charger(charger);
    if (!r) r = menus_charger();
    maison_debut();
    if (r) {
        console_init(ecran[tampon], 32, 32, mode->fbWidth - 64, mode->xfbHeight - 64, mode->fbWidth * VI_DISPLAY_PIX_SZ);
        printf("\n\n  Cannot read the disc (%d). Please take a photo.\n", r); for (;;) { boutons_voir(); VIDEO_WaitVSync(); }
    }
#if ROBOT
    tour(); SYS_ResetSystem(SYS_POWEROFF, 0, 0);
#endif
    { u32 k = 0; u8 *e = charger("enseigne.bin", &k); sauvegarde_attendre(); garde_enseigne(e && k >= ENSEIGNE ? e : NULL); free(e); }      // what the Wii Menu shows of the save
    if (!maison_reprise[1]) { logos_fin(); page_sauvegarde(); }
    while (page_titre() >= 0) page_accueil();
    quitter_console(SYS_RETURNTOMENU);
    return 0;
}
