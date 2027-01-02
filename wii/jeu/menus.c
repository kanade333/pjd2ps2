// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Title, main menu and its pages.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "temps.h"
#include "generique.h"
#include "jeu.h"
#include "menus.h"
#include "maison.h"
#include "boutique.h"
#include "chambre.h"
#include "disque.h"
#include "dlc.h"
#include "film.h"
#include "musique.h"
#include "sauvegarde.h"
#include "dualshock.h"
#include "accueil.h"
#include "scene.h"
static Perso *hote; static u8 *danse_hote; static struct { u16 perso, numero; } *modules; static u32 n_modules; static f32 defil; static int choix, n_extend, deb_l, nb_l, l_dlc;   // the songs of extend come first; deb_l, nb_l: the ones of the list on the screen; l_dlc: its last lines are so many levels of the first game (dlc.h). defil: counted from the first line of the list
static const char *const noms_persos[PERSOS] = {"Hatsune Miku", "Kagamine Rin", "Kagamine Len", "Megurine Luka", "KAITO", "MEIKO", "Akita Neru", "Yowane Haku", "Sakine Meiko"}, *const noms_courts[PERSOS] = {"Miku", "Rin", "Len", "Luka", "KAITO", "MEIKO", "Neru", "Haku", "Sakine"};
static const char *const noms_niveaux[4] = {"EASY", "NORMAL", "HARD", "EXTREME"};
static const char *const PREMIERS[PERSOS] = {"00_000", "01_000", "02_000", "03_000", "04_000", "05_001", "06_002", "07_001", "08_000"};   // the usual module of each
static const u8 perso_de[8] = {0, 1, 2, 3, 6, 7, 4, 5};      // numbers of the shows -> ours
static void mon_perso(char *c, int k)                    // the two of the player: 0 the gold medal, who lives in the menus and dances every song, 1 the silver one, the partner of the duets
{
    int q = k ? s_.accueil.perso2 : s_.accueil.perso; if (!q || q > PERSOS) strcpy(c, PREMIERS[2 * k]); else snprintf(c, 8, "%02d_%03d", (q - 1) % PERSOS, k ? s_.accueil.module2 : s_.accueil.module);
}
void module_joueur(char *c) { mon_perso(c, 0); }
static char hote_c[8];
static void hote_charger(void)                           // the character of the player: Home, the title, the main menu
{
    char *const avant = hote_c, c[8]; mon_perso(c, 0); if (hote && !strcmp(c, avant)) return;
    GX_DrawDone(); perso_liberer(hote); if (!(hote = perso_charger(c, charger))) { DIRE("character %s fails\n", c); s_.accueil.perso = 0; strcpy(c, PREMIERS[0]); hote = perso_charger(c, charger); }
    strcpy(avant, c); perso_taille(hote, GRANDEURS[perso_carrure(atoi(c))]); perso_danser(hote, danse_hote, 0, 1);
}
Perso *hote_menus(void) { return hote; }
static f32 secondes(u64 d) { return ticks_to_microsecs(gettime() - d) * 1e-6f; }
static u32 battement(u64 d) { return 0xFFFFFF00 | (int)(76.5f + 178.5f * fabsf(1 - fmodf(secondes(d), 1.2f) / .6f)); }   // the light of a chosen button: full when it has just been chosen, three tenths of it 0.6 s later, and so on
// From one page to the next: see menus.h. In images since the press, or since the page is there, measured on films of the real games.
enum { V_RIEN, V_PARTI = 10, V_LA, V_DU_BLANC, V_RETOUR };   // 1 to 5: leaving, 1 + MENU_...
static struct { int genre, n, r, bruit, clair; } voyage;   // clair: the last question left the page its light
static u64 eclat;                                        // when the list of now came: the light of its chosen icon is full then, gone 0.6 s later, and so on
static f32 entre(int n, int a, int b) { return n <= a ? 0 : n >= b ? 1 : (f32)(n - a) / (b - a); }
static void voyager(void)
{
    static const u8 parts[5][5] = {{2, 12, 12, 20, 25}, {2, 12, 12, 20, 26 + BLANC}, {2, 11, 12, 20, 23}, {2, 11, 2, 11, 18}, {2, 12, 12, 20, 35}};   // the box goes, the list goes, the end; what takes time before the press is heard and after the picture is ready is already off
    int g = voyage.genre, n = voyage.n, appui = manette.menu != 0; if (!g) return; manette.menu = manette.b = 0; if (g == V_PARTI || attente_la()) return; voyage.n++;
    if (g < V_PARTI) {
        const u8 *q = parts[g - 1]; vu_boite = 1 - entre(n, q[0], q[1]); vu_liste = 1 - entre(n, q[2], q[3]); if (g == 1 + MENU_BLANC) blanc = entre(n, 26, q[4]); if (n >= q[4] + (g == 1 + MENU_BLANC)) voyage.genre = V_PARTI;
    } else {
        int a = g == V_RETOUR && voyage.clair ? 7 : 0; if (n == a && voyage.bruit) son_bruit(B_LISTE);
        if (g == V_DU_BLANC) { if (!n) sortir_du_blanc(0, BLANC); vu_liste = vu_sous = 1; vu_boite = entre(n, 30, 40); if (n >= 40) voyage.genre = V_RIEN; }
        else { if (appui) DIRE("press at %d of the arrival\n", n - a); if (appui && n >= a + 5 && n < a + 22) { n = a + 22; voyage.n = n + 1; }   // a press while the page waits: the rest comes at once (extend, five times); it does nothing else
            vu_liste = entre(n, a, a + 10); vu_sous = n >= 22; vu_boite = entre(n, a + 22, a + 32); if (n >= a + 32) voyage.genre = V_RIEN; }
    }
}
void menu_part(int r, int genre, int bruit_) { voyage.genre = 1 + genre; voyage.n = 0; voyage.r = r; son_bruit(bruit_); }
int menu_parti(void) { if (voyage.genre != V_PARTI) return -1; voyage.genre = V_RIEN; return voyage.r; }
void menu_arrive(int bruit_) { int b = blanc >= 1 || fondu_blanc > 0 || attente_la(); voyage.genre = b ? V_DU_BLANC : V_LA; voyage.n = 0; eclat = gettime(); aide_neuve(); voyage.bruit = bruit_; vu_liste = vu_sous = b; vu_boite = 0; }
void menu_retour(void) { voyage.genre = V_RETOUR; voyage.n = 0; eclat = gettime(); voyage.bruit = !voyage.clair; vu_liste = vu_boite = vu_sous = 0; }   // the shop and the records come back without a sound
void menu_image(void) { musique_remplir(); lire_manettes(); camera_pres(0, 0); voyager(); }
// The character on the pages where the PSP lets the stick move her: it stays on its feet and turns, the camera comes nearer or goes away. She stays as she was left, from one page to the next.
static struct { f32 a, z, va, vz; } tour_; static void regard(void);               // how she is turned (degrees) and how near she is (-1 to 1); va, vz: where the buttons of Home send both
static void tour_remettre(void) { tour_.a = tour_.z = tour_.va = tour_.vz = 0; }
static f32 dans_un(f32 v) { return v > 1 ? 1 : v < -1 ? -1 : v; }
static void debut_perso(int libre)                       // begins an image of a page with her; libre: the stick is for her. Speeds measured on the PSP: a turn in 6 seconds, from one end of the zoom to the other in 2
{
    static u64 avant; manettes_perso = libre; menu_image(); manettes_perso = 0; u64 t = gettime(); f32 dt = ticks_to_microsecs(t - avant) * 1e-6f; avant = t; if (dt > .05f) dt = 1 / 60.f;
    if (libre) {
        f32 a = manette.px * 60 * dt, z = manette.py * dt; tour_.a += a; tour_.va += a; tour_.z = dans_un(tour_.z + z); tour_.vz = dans_un(tour_.vz + z); if (manette.menu & A_REMETTRE) { tour_remettre(); DIRE("character back\n"); }
#ifdef JOURNAL
        static int n; if (a || z) { if (n++ % 15 == 0) DIRE("character turned %d zoom %d at %u\n", (int)(tour_.a * 10), (int)(tour_.z * 1000), (unsigned)ticks_to_millisecs(t)); } else if (n) { n = 0; DIRE("character stays %d zoom %d at %u\n", (int)(tour_.a * 10), (int)(tour_.z * 1000), (unsigned)ticks_to_millisecs(t)); }
#endif
    }
    regard();
}
void hote_debut(void) { debut_perso(1); }
void hote_remettre(void) { tour_remettre(); }
static int en_pied;                                      // the camera shows them from head to foot, whatever the player asked
static void regard(void) { camera_pres(en_pied ? -1 : tour_.z, 1); }
static void tour_suivre(void) { tour_.a += (tour_.va - tour_.a) * .12f; tour_.z += (tour_.vz - tour_.z) * .12f; regard(); }
int menu_bouger(int v, int n, u32 moins, u32 plus)      // from one end to the other with a new press only: held, it stops at the end
{
    int a = v; u32 m = manette.menu, neuf = manette.dir_b; if (m & plus) v = v < n - 1 ? v + 1 : neuf & plus ? 0 : v; if (m & moins) v = v ? v - 1 : neuf & moins ? n - 1 : v; if (v != a) son_bruit(B_CURSEUR); return v;
}
static int sauter(int v, int n)                          // three lines at once in every list, down to its end
{
    int a = v; if (manette.menu & A_DROITE) v = v + 3 < n ? v + 3 : n - 1; if (manette.menu & A_GAUCHE) v = v > 3 ? v - 3 : 0; if (v != a) son_bruit(B_CURSEUR); return v;
}
static int ligne_choisie(int v, int n) { return sauter(menu_bouger(v, n, A_HAUT, A_BAS), n); }
u32 menu_start(void) { return manette.active == M_WIIMOTE ? A_QUITTER : manette.active == M_NUNCHUK ? A_EDITER : A_PAUSE; }   // START in the list of the songs: on the Wii Remote the other buttons already do something there
u32 menu_boutons(int defaut)                           // pressed on a page where one button of the controller also has the role of the third one of the PSP, or of START: this comes before leaving
{
    u32 m = manette.menu; if (m & A_ECOUTER) m &= ~A_QUITTER; if (defaut && m & menu_start()) m = (m & ~(A_QUITTER | A_EDITER)) | A_PAUSE; else if (defaut) m &= ~A_PAUSE; return m;
}

enum { H_ATTEND, H_ARRIVE, H_GESTE, H_BIEN, H_BIEN_GESTE, H_MAL, H_MAL_GESTE };   // parts of h0N.dan: she only waits, in one of three ways; H_ARRIVE: out of the ring of light. k0N.dan: into the other one
static int humeur(int q) { int h = q >= 0 && q < PERSOS ? s_.suite.libre[q] : 0; return h == 1 ? H_BIEN : h == 2 ? H_MAL : H_ATTEND; }   // kept in the records; the last song has nothing to do with it
static void vivre(Perso *p, u8 *vie, int part)            // one of these parts, from now. The face never changes in the menus, whatever the mood (seen for the three of them in extend)
{
    static const s32 e[2] = {0, 2}, m[3] = {0, 1, 0}; perso_danser(p, vie, part, part != H_ARRIVE); perso_ordre(p, 100, e, 0); perso_ordre(p, 20, m, 0);   // the right hand is open, the left one has its fingers together (seen for the nine of them)
}
static struct { u8 *vie; int qui, neuf; f32 debut; } home = {.qui = -1};
static void hote_vie(void)                               // the character of the player and its own way to wait
{
    char c[8], f[24]; hote_charger(); mon_perso(c, 0); int q = atoi(c); f32 z[3] = {0, 0, 0}; perso_placer(hote, z, 0); perso_visage_debut(hote); home.neuf = 1; if (q == home.qui && home.vie) return;
    GX_DrawDone(); perso_danser(hote, danse_hote, 0, 1); free(home.vie); home.qui = q; snprintf(f, sizeof f, "h%02d.dan", q); home.vie = charger(f, NULL); DIRE("home character %s%s\n", c, home.vie ? "" : " fails");
}
static void home_dessiner(void)
{
    f32 s = temps_menus(), z[3] = {0, 0, 0}; if (home.neuf) { home.neuf = 0; home.debut = s; if (home.vie) vivre(hote, home.vie, humeur(home.qui)); DIRE("home part %d\n", humeur(home.qui)); }
    tour_suivre(); perso_placer(hote, z, tour_.a); perso_poser(hote, s - home.debut, s); camera_menus(0, 0); perso_dessiner(hote); a_plat();
}
static struct { Perso *p[2]; u8 *vie[2]; char c[2][8]; int n, actif, cache; f32 u, debut[2], fin[2]; u32 voile[2]; } duo;   // Character Select: the one whose module is chosen in front, the other one behind on its side. cache: who is not there now; fin: when it goes back to its way of waiting
static void duo_mettre(int k, const char *c)
{
    if (duo.p[k] && !strcmp(duo.c[k], c)) return; GX_DrawDone(); perso_liberer(duo.p[k]); duo.p[k] = NULL; free(duo.vie[k]); duo.vie[k] = NULL; char f[16]; snprintf(f, sizeof f, "h%02d.dan", atoi(c)); duo.vie[k] = charger(f, NULL); Perso *p = perso_charger(c, charger); snprintf(duo.c[k], 8, "%s", c);
    if (p) { perso_taille(p, GRANDEURS[perso_carrure(atoi(c))]); perso_visage_debut(p); perso_danser(p, danse_hote, 0, 1); if (duo.vie[k]) vivre(p, duo.vie[k], humeur(atoi(c))); } duo.debut[k] = temps_menus(); duo.fin[k] = 0; duo.p[k] = p;
}
#define COTE 5.772f
static const f32 ANNEAU_G = .01f, ANNEAU_D = 3.64f;      // when the two rings of effect_mod begin, in seconds since the button
static int duo_change(void) { return duo.actif != duo.u; }   // the two are changing places
static void duo_un(int k)                                // in front, or in one of the two places behind (loc_main and loc_sub of the menu file)
{
    f32 s = temps_menus(), v = k ? 1 - duo.u : duo.u, z[3] = {(k ? COTE : -COTE) * v, -2.251f * v, -40 * v}; if (!duo.p[k] || duo.cache >> k & 1) return; if (duo.fin[k] && s > duo.fin[k]) { duo.fin[k] = 0; duo.debut[k] = s; vivre(duo.p[k], duo.vie[k], humeur(atoi(duo.c[k]))); }
    perso_placer(duo.p[k], z, tour_.a * (1 - v)); perso_poser(duo.p[k], s - duo.debut[k], s + k * 1.3f); perso_voile(duo.voile[k]); perso_dessiner(duo.p[k]); perso_voile(0);
}
static struct { int chanson, info, p, n, c, essai, pas, habit; f32 cote, vu, mue, place; char neuf[8]; u8 *saut; } conv;   // Module Convert, further down. mue: when a module began to change, place: when the two began to take the place of each other, 0 = no
static u8 conv_m[128];                                   // its lines: the first costume, then the others in the order of their shelf in the shop
static void colonne(int sous, f32 t)                      // the light where they change places: it comes, it stays, then it goes, later for the one behind, whose light is under the dark glass
{
    const f32 ou[3] = {duo.actif ? -COTE : COTE, -2.251f, -40}, z = sous ? 2.2f : 1.33f; if (t < .6f) effet_module(5, t - .1f, sous ? ou : NULL); else if (t < z) effet_module(6, fmodf(t - .6f, 1.33f), sous ? ou : NULL); else effet_module(7, t - z, sous ? ou : NULL);
}
static void duo_derriere(void) { if (duo.n < 2) return; duo_un(!duo.actif); if (duo_change()) duo_un(duo.actif); if (conv.place) colonne(1, temps_menus() - conv.place + .04f); }   // with the background: the glow of the ring comes over the one behind
static void duo_donner(void)                             // Home takes the one who is already loaded
{
    char c[8]; mon_perso(c, 0); for (int k = 0; k < 2; k++) if (duo.p[k] && !strcmp(duo.c[k], c) && strcmp(hote_c, c)) {
        GX_DrawDone(); perso_liberer(hote); hote = duo.p[k]; duo.p[k] = NULL; strcpy(hote_c, c); perso_danser(hote, danse_hote, 0, 1);
        if (duo.vie[k]) { free(home.vie); home.vie = duo.vie[k]; duo.vie[k] = NULL; home.qui = atoi(c); }
        return;
    }
}
static void duo_fermer(void) { GX_DrawDone(); for (int k = 0; k < 2; k++) { perso_liberer(duo.p[k]); free(duo.vie[k]); duo.p[k] = NULL; duo.vie[k] = NULL; } duo.n = 0; derriere = NULL; }
static void duo_dessiner(void)                           // they change places in seven images of the game
{
    tour_suivre(); camera_menus(0, 0); if (duo.n < 2 || !duo_change()) duo_un(duo.n < 2 ? 0 : duo.actif); a_plat(); f32 e = duo.actif - duo.u, p = 1 / 14.f; duo.u = fabsf(e) < p * 1.5f ? duo.actif : duo.u + (e > 0 ? p : -p);
}
static void vitre(f32 v) { opacite(v); poser(&home_img, 0, 0, 188, 206, 380, 148, 185, 203, 0xFFFFFFFF); opacite(1); }   // the dark glass under a picture and its lines: over the scenery and the one behind, never over the one in front
void (*page_dessous)(void);
static void page_derriere(int qui) { if (qui) regard(); page_avec(NULL, 0); if (qui) hote_attendre(); if (page_dessous) page_dessous(); aide_fond(); aide_encore(); }   // the same page once more, under a question
void hote_attendre(void) { page_hote = 1; if (duo.n) { duo_dessiner(); return; } if (!home.vie) hote_vie(); home_dessiner(); }   // in the middle of a page
static u8 *menu_;                                        // 7.6 MB: read before all the pictures, while the first memory of the console is empty; later it no longer fits there, and what is left of that memory is lost
int menu_lire(void) { return (menu_ = charger("menu.bin", NULL)) ? 0 : -1; }
static void qui_vite(int i, s32 *q);
int menus_charger(void)
{
    u8 *p = menu_; if (!p) return -1;
    n_chansons = *(u32 *)p; chansons = (Chanson *)(p + 32); n_extend = 0; while (n_extend < n_chansons && !chansons[n_extend].jeu) n_extend++; int n = n_chansons + ((int *)p)[1]; u8 *q = p + ((32 + n * sizeof(Chanson) + 31) & ~31u); titres = calloc(n, sizeof(Image)); vignettes = calloc(n, sizeof(Image));   // the lesson comes after the songs
    for (int i = 0; i < 2 * n; i++) {
        Image *m = i < n ? &titres[i] : &vignettes[i - n]; int l = i < n ? 480 : 128, h = i < n ? 88 : 64;
        m->l = l; m->h = h; GX_InitTexObj(&m->o, q, l, h, i < n ? GX_TF_IA8 : GX_TF_RGB565, GX_CLAMP, GX_CLAMP, GX_FALSE); GX_InitTexObjLOD(&m->o, GX_LINEAR, GX_LINEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1); q += l * h * 2;
    }
    dlc_lire(); u32 *m = charger("modules.bin", NULL); if (!m) return -2;
    n_modules = m[0]; modules = (void *)(m + 1); choix = s_.choix < n_chansons ? s_.choix : 0; defil = choix;
    if (!(danse_hote = charger("accueil.dan", NULL))) return -3;
    if (boutique_preparer()) return -4; hote_charger(); return hote ? 0 : -3;
}
void fenetre(const char *titre, f32 l, f32 bas)          // a title and its list, on the left
{
    static const u8 ba[3] = {74, 12, 100}, bb[3] = {30, 12, 30}, ha[3] = {40, 106, 40}, hb[3] = {10, 12, 10}; cadre(0, 0, ha, hb, 8, 24, l, 32, 0xFFFFFFFF); cadre(0, 32, ba, bb, 8, 54, l, bas - 54, 0xFFFFFFFF); ecrire(0, 8 + l / 2, 40, 13, 1, 0xFFFFFFFF, "%s", titre);
}
static struct { Image im; int la, n, vue, debut, seul, vite; u64 d; } logos;   // n: 0 the notice, then the three companies; seul: nothing is being read; vite: the button was pressed on the last one
static void logos_image(void)                            // measured on films of extend, in seconds. The button only works while a picture is whole
{
    static const struct { f32 avant, vient, reste, part; } q[4] = {{1.13f, .33f, 5.1f, .5f}, {.43f, .5f, 2.07f, .47f}, {.03f, .5f, 2.07f, .47f}, {.03f, .5f, 2.07f, .47f}};   // white, it comes, it stays, it goes
    static const char *const avis[7] = {"< Notice >", "Sharing a game over the Internet without the permission of", "its owners is against the law. Downloading one, knowing that", "it is shared without their permission, is against the law too,", "even for private use.", NULL, "Thank you for your understanding and your help."};
    lire_manettes(); int n = logos.n; f32 s = secondes(logos.d), t = s - q[n].avant, f = q[n].vient + q[n].reste, u = t < q[n].vient ? t / q[n].vient : t < f ? 1 : 1 - (t - f) / q[n].part, noir = 0; if (u < 0) u = 0;
    if (t >= q[n].vient && !logos.vue) { logos.vue = 1; DIRE("page logo %d\n", n); if (n == 1) son_jouer(0, s_.son_bruits * 18); }
    int passe = t >= q[n].vient && t < f && manette.menu & (A_OK | A_PAUSE);
    if (n == 3 && logos.debut && !logos.seul) { logos.vite |= passe; passe = 0; if (t > f - .1f) { logos.d += (u64)((t - f + .1f) * TB_TIMER_CLOCK * 1000); t = f - .1f; u = 1; } }   // the last one stays for as long as the game is being read: no black page after it
    if (n == 3 && logos.vite && logos.seul && t < f) passe = 1;
    if (n == 3 && logos.debut && (passe || t > f)) { noir = passe ? 1 : 1 - u; u = 1; } else if (passe) u = 0;
    rectangle(0, 0, 480, 272, 0xFFFFFFFF); u32 c = 255 * u; if (n) coin(&logos.im, 0, logos_[n - 1].y, logos_[n - 1].l, logos_[n - 1].h, logos_[n - 1].a, logos_[n - 1].b, 0xFFFFFF00 | c); else for (int i = 0; i < 7; i++) if (avis[i]) ecrire(0, i ? 50 : 240, 64 + 23.85f * i, 12, !i, c, "%s", avis[i]);
    if (!n && s < .5f) noir = 1 - s * 2; if (noir > 0) rectangle(0, 0, 480, 272, (int)(255 * noir)); montrer(); if (!passe && t < f + q[n].part) return;
    if (n) sons_liberer(); logos.vue = 0; logos.d = gettime() - millisecs_to_ticks(passe && !n ? 400 : 0); if (++logos.n < 4) return;
    logos.la = 0; pendant = NULL; image_rendre(&logos.im); if (!logos.seul) attente(NULL);
}
void logos_debut(int debut)
{
    char f[16]; u32 t; u64 d0 = gettime(); if (!debut) { blanc = 0; rectangle(0, 0, 480, 272, 0xFFFFFFFF); montrer(); } memset(&logos, 0, sizeof logos); if (image(&logos.im, "logos.tex")) return; snprintf(f, sizeof f, "rogo%02d.adx", 1 + (int)((u32)gettime() / 1000 % 9)); u8 *d = charger(f, &t); if (d) son_preparer(0, d, t);
    if (!debut) while (ticks_to_millisecs(gettime() - d0) < 360) VIDEO_WaitVSync(); logos.la = 1; logos.n = !debut; logos.debut = debut; logos.d = gettime(); pendant = logos_image;
}
void logos_fin(void) { logos.seul = 1; while (logos.la) logos_image(); }
void page_sauvegarde(void)
{
    static const Aide a[] = {{A_OK, "OK"}}; static const char *const l[4] = {"This game saves by itself, in the memory of the console:", "after a song, after a purchase, and when you leave a page.", "Please do not turn the console off while it does so:", "what you have just done would be lost."};
    const f32 T = panneau_temps(392, 125); u64 d = gettime(), z = 0; aide_neuve(); DIRE("page notice\n");
    for (f32 w = 0; w < 1;) {
        menu_image(); f32 p = z ? secondes(z) : 0, s = z ? T - p - .0167f : secondes(d); if (z) w = p < .4333f ? p * 2 : 1; else if (s >= T && manette.menu & (A_OK | A_PAUSE)) z = gettime();
        rectangle(0, 0, 480, 272, 255); f32 u = panneau_ouvre(44, 73, 392, 125, s); if (u > 0) for (int i = 0; i < 4; i++) ecrire(0, 60, 107 + 20 * i, 12, 0, 0xFFFFFF00 | (int)(255 * u), "%s", l[i]);
        if (z) aide_part(a, 1, p); else aide(a, 1); if (w > 0) rectangle(0, 0, 480, 272, 0xFFFFFF00 | (int)(255 * w)); montrer();
    }
}
static u64 titre_la;                                     // since when the title is there
static int titre_ligne = -1;                             // its small menu: -1 PRESS START BUTTON, 0 NEW GAME, 1 LOAD GAME
static void titre_image(void)
{
    f32 s = secondes(titre_la); titre_dessiner(s + .18f); poser(&logo, 0, 0, 272, 124, 344, 104, 272, 124, 0xFFFFFFFF); poser(&titre_img, 0, 18, 208, 14, 376, 263, 208, 14, 0xFFFFFFFF); if (titre_ligne < 0) rectangle(287, 254, 193, 1, 0x04266CFF);
    if (titre_ligne >= 0) for (int i = 0; i < 2; i++) { poser(&titre_img, i * 128, 48, 120, 16, 60, 221 + 19 * i, 120, 16, 0xFFFFFFFF); if (i == titre_ligne) poser(&titre_img, i * 128, 32, 120, 16, 60, 221 + 19 * i, 120, 16, 0xFFFFFFFF); }
    else if (!manette.branchees) ecrire(0, 292, 246, 11, 0, 0x06246CFF, "Turn on a controller");
    else { poser(&titre_img, 20, 1, 54, 14, 338, 246, 54, 14, 0xFFFFFFFF); touche(touche_de(manette.active, A_OK), 374, 246, 15); poser(&titre_img, 128, 1, 66, 14, 416, 246, 66, 14, 0xFFFFFFFF); }
    int z = manette.active == M_GAMECUBE; touche(touche_de(manette.active, A_QUITTER), 14 + z, 261, z ? 18 : 13); ecrire(0, 23 + 2 * z, 261, 9, 0, 0x06246CC0, "HOME Menu");
}
enum { SANS_TITRE = -1, MESSAGE = -2 };
static f32 titre_large(int i) { int k = DLC_RANG(i); return k < 0 ? chansons[i].x1 - chansons[i].x0 - 1 : dlc[k].titre.l ? dlc[k].titre.l - 1 : 48; }   // of a song or of a level
static void titre_ligne_(int i, f32 x, f32 y, f32 large, int cale, u32 c) { int k = DLC_RANG(i); if (k >= 0 && !dlc[k].titre.l) ecrire(0, x, y, 12, cale, c, "No Title"); else titre_chanson(i, x, y, large, cale, c); }
static int dit_non;                                      // the last question was answered No, and not left in another way
static int question_de(const char *const *l, int n, int titre, const char *claire)   // over the page, darker or not (see menu_question); 1 = yes. titre: the song whose title, a picture, is the first line, or SANS_TITRE; MESSAGE: nothing to answer, both buttons close it
{
    static const Aide a2[] = {{A_OK, "OK"}, {A_RETOUR, "Back"}}; int qui = page_hote, r = -1, lu = titre == MESSAGE; f32 w = titre < 0 ? 0 : titre_large(titre), y; for (int i = titre >= 0; i < n; i++) if (6 * strlen(l[i]) > w) w = 6 * strlen(l[i]);
    Fenetre f = {gettime(), 0, claire != NULL, 0, 1 + (lu && n == 3)}; voyage.clair = claire != NULL; if (lu) DIRE("page message %s\n", l[0]); else DIRE("page question\n");
    for (;;) {
        menu_image(); if (titre_ouvert() && !lu && manette_code(0)) { dit_non = 0; return 0; }
        if (fenetre_prete(&f) && manette.menu & (A_OK | A_RETOUR | A_QUITTER)) { r = lu || manette.menu & A_OK; dit_non = !r && manette.menu & A_RETOUR; son_bruit(r ? B_OK : B_RETOUR); fenetre_fermer(&f); }
        if (titre_ouvert()) titre_image(); else if (!claire) page_derriere(qui); else { page_avec(NULL, 0); if (claire[0]) sous_titre(claire); aide(a2, 2 - lu); } if (attente_la()) f.d = gettime();
        f32 a = fenetre_cadre(&f, w, n + !lu, &y); if (lu) y = 136 - 10 * (n - 1) - (n == 3);
        if (a > 0) { u32 c = 0xFFFFFF00 | (int)(255 * a); for (int i = 0; i < n; i++) if (i || titre < 0) ecrire(0, 240, y + 20 * i, 12, 1, c, "%s", l[i]); else titre_ligne_(titre, 240, y, 400, 1, c); if (!lu) oui_non(n + 1, a, "Yes", "No"); }
        if (a < 0 && r > 0 && page_dessous) rectangle(0, 0, 480, 272, 0x000000AA);   // the Visual Library is left: dark until the loading picture is there, as in extend
        montrer(); if (a < 0) return r;
    }
}
int menu_question(const char *l1, const char *l2, const char *claire) { const char *l[2] = {l1, l2}; return question_de(l, l2 ? 2 : 1, SANS_TITRE, claire); }
static void message(const char *l1, const char *l2, const char *l3, const char *claire) { const char *l[3] = {l1, l2, l3}; question_de(l, l3 ? 3 : l2 ? 2 : 1, MESSAGE, claire); }
void menu_message(const char *l1) { message(l1, NULL, NULL, NULL); }
static const char *perdu_; void menu_perdu(const char *l) { perdu_ = l; }   // what a page could not read: Home says it
static int part_ = -1; static void montrer_accompli(int pc);   // the ACHIEVEMENT of the list of the songs, which stays there too
static int lumiere;                                       // a loading picture comes after her light: the music stays a little longer behind it
static void partir(void)                                 // she turns into light, behind the title, the points and the help bar
{
    char f[24]; snprintf(f, sizeof f, "image_%03d.tex", image_au_hasard()); image_prevoir(f); lumiere = 1; son_bruit(B_DEPART);
    for (u64 d = gettime(); secondes(d) < 1.52f;) { image_avancer(); menu_image(); regard(); page_nue_ = 1; page_avec(NULL, 0); page_nue_ = 0; hote_attendre(); if (page_dessous) page_dessous(); effet_mode(secondes(d)); page_dessus(); if (part_ >= 0) montrer_accompli(part_); aide_fond(); aide_encore(); montrer(); }
}
static void page_vide(int n) { while (n-- > 0) { menu_image(); page_derriere(1); montrer(); } }   // the page of before, without its list: the real list of the songs takes a moment to come
static int doux_;
void menu_chargement(void)                             // an illustration of the game while the disc works; the music ends there
{
    static Image im; int la = lumiere && !image_prevue(&im); if (!la) { char f[24]; snprintf(f, sizeof f, "image_%03d.tex", image_au_hasard()); la = !image_relire(&im, f); }   // after her light it is already in memory
    attente(la ? &im : NULL); if (doux_) musique_baisser(.45f); else musique_couper(lumiere ? .24f : 0); lumiere = doux_ = 0;
}
void menu_chargement_doux(void) { doux_ = 1; menu_chargement(); }
void menu_depart(int garder) { partir(); if (!garder) tour_remettre(); menu_chargement(); attente_tenir(1); }
static void vers_blanc(int qui) { for (int n = IM(30), i = 1; i <= n; i++) { menu_image(); page_derriere(qui); blanc = (f32)i / n; montrer(); } }   // the page of now, without its list
static void titre_debut(int n, int monte)                 // n: white pictures before it, monte: how many its music takes to come up (measured on films of extend)
{
    u64 d = gettime(); titre_ouvrir(); son_musique(NULL); int r = musique_ouvrir("m_titre.adx", 0, 0); while (ticks_to_millisecs(gettime() - d) < n * 1000 / 60) VIDEO_WaitVSync();
    if (!r) musique_lancer(1, monte, V_MENUS); fondu = 0; blanc = 0; titre_la = gettime(); DIRE("page title\n");
}
static void titre_noir(void) { musique_baisser(.5f); for (int n = IM(28), i = 1; i <= n; i++) { menu_image(); titre_image(); rectangle(0, 0, 480, 272, 255 * i / n); montrer(); } }
int page_titre(void)                                     // after 15 seconds: a video, or a song that plays by itself, in turn. If nobody stops it, the logos come again
{
    static int tour; int relue = 0; titre_debut(70, 0); u64 calme = titre_la; titre_ligne = -1; boutique_compter("title");
    for (;;) {
        menu_image(); f32 s = secondes(titre_la), q = fminf(s - .5f, secondes(calme)) - 15; if (q > 0) { manette.menu = manette.b = 0; musique_baisser(.5f); }
        if (q > (tour || s_.sans_film ? -14 : -7) && q <= 0) { if (tour || s_.sans_film) demonstration_prevoir(); else film_prevoir(!film_vu); }   // what comes next is read little by little, while the title is there
        if (q > .5f) { maison_titre = 0; rectangle(0, 0, 480, 272, 255); montrer(); int n = 90, monte = 0, r; if ((tour ^= 1) && !s_.sans_film) { r = film_jouer(!film_vu); n = 64; monte = 24; } else r = demonstration(); if (!r) { logos_debut(0); logos_fin(); } titre_debut(r ? n : 73, r ? monte : 0); calme = titre_la; continue; }
        if (sauvegarde_abimee && s > .6f) {
            static const char *const l[7][2] = {{"The save file is damaged.", "A new one is made."}, {"The save file could not be read.", "Its copy has been loaded."}, {"A part of the save was damaged.", "The rest has been loaded."}, {"Your save has been found again.", NULL},
                {"The save file cannot be read now.", "Turn the console off, and on again."}, {"The save file is damaged.", "An older one has been loaded."}, {"The save file could not be read.", "An older one has been loaded."}};
            const char *const *q = l[sauvegarde_abimee - 1]; sauvegarde_abimee = 0; message(q[0], q[1], NULL, NULL); calme = gettime(); continue;
        }
        maison_titre = 1; if (manette.menu & A_QUITTER) { manette.maison = M_GAMECUBE + 1; calme = gettime(); }   // Z alone is enough here on the GameCube controller
        if (manette_code(1)) {                            // everything is open, and kept; the last A does not start the game
            if (!sauvegarde_la && sauvegarde_muette) { sauvegarde_lire(); relue |= sauvegarde_la; if (!sauvegarde_la && sauvegarde_muette) continue; }      // not for an empty save while the real one does not answer
            boutique_compter("before"); boutique_tout(); sauvegarde_la = 1; sauvegarde_ecrire(); boutique_compter("after"); son_bruit(B_PRIX); message("nice.", NULL, NULL, NULL); calme = gettime(); continue;
        }
        if (titre_ligne >= 0) {                           // it waits for ever; the console saves by itself, so a new game is asked twice
            u32 m = manette.menu; calme = gettime(); if (m & A_RETOUR) { titre_ligne = -1; DIRE("page title\n"); }
            else if (m & (A_OK | A_PAUSE)) {
                son_bruit(B_TITRE); int neuve = !titre_ligne; if (!sauvegarde_la && sauvegarde_muette) { sauvegarde_lire(); relue |= sauvegarde_la; if (sauvegarde_muette && (neuve || sauvegarde_autre)) sauvegarde_abimee = 0; if (sauvegarde_abimee) continue; }      // nothing answered at the start: it may by now
                if (!neuve && !sauvegarde_la && !sauvegarde_autre) { message("There is no saved game yet.", NULL, NULL, NULL); titre_ligne = 0; continue; }
                if (neuve && sauvegarde_la && !menu_question("Start a new game?", "The saved records, points and items will be lost.", NULL)) continue;
                if (neuve && sauvegarde_muette && !menu_question("Start a new game?", "The save that cannot be read now will be put aside.", NULL)) continue;
                int autre = 0; if (!neuve && sauvegarde_autre) {          // it was put aside, and it is whole
                    char q[2][64]; const u32 l = sauvegarde_autre_temps / 60, ici = sauvegarde_secondes() / 60; const char *const s = sauvegarde_autre > 1 ? "s" : "";
                    if (!sauvegarde_la) snprintf(q[0], 64, "The save file cannot be read now."), snprintf(q[1], 64, "Use an older one (%u song%s played)?", (unsigned)sauvegarde_autre, s);
                    else if (sauvegarde_autre > s_.parties) snprintf(q[0], 64, "Another save is still there (%u song%s played).", (unsigned)sauvegarde_autre, s), snprintf(q[1], 64, "Use it instead of this one (%u played)?", (unsigned)s_.parties);
                    else snprintf(q[0], 64, "Another save is still there (%u h %02u played).", (unsigned)l / 60, (unsigned)l % 60), snprintf(q[1], 64, "Use it instead of this one (%u h %02u)?", (unsigned)ici / 60, (unsigned)ici % 60);      // its records were erased once
                    if (!(autre = menu_question(q[0], q[1], NULL))) { if (!dit_non || !sauvegarde_la) continue; sauvegarde_refuser(); } else if (!sauvegarde_reprendre()) { message("It could not be done.", "Nothing has changed.", NULL, NULL); continue; }
                }
                maison_titre = 0; titre_noir(); film_oublier(); demonstration_oublier(); titre_fermer(); menu_chargement(); if (neuve) { const int la = sauvegarde_la; sauvegarde_neuve(); if (la) dlc_oublier(); choix = defil = 0; hote_charger(); } else if (autre || relue) { boutique_ouvrir(); dualshock_regler(s_.ds3.allumee == 1); choix = defil = s_.choix < n_chansons ? s_.choix : 0; hote_charger(); } return 0;
            }
            else if (manette.dir_b & 5) { titre_ligne ^= 1; son_bruit(B_CURSEUR); }
        }
        else if (s > .5f && manette.menu & (A_OK | A_PAUSE)) { son_bruit(B_TITRE); titre_ligne = sauvegarde_la || sauvegarde_muette; DIRE("page title menu %d\n", titre_ligne); }   // not before the title is out of the white
        titre_image(); if (s < .5f) rectangle(0, 0, 480, 272, 0xFFFFFF00 | (int)(255 * (1 - s * 2))); if (q > 0) rectangle(0, 0, 480, 272, (int)(510 * q)); montrer();
    }
}

// --- choice of a module -----------------------------------------------------------------------------------------
static void vignette_module(int i, f32 x, f32 y, f32 c, u32 t) { poser(&modules_img, i % 16 * 64, i / 16 * 64, 64, 64, x, y, c, c, t); }
static int module_de(const char *c) { if (!c[0]) return -1; int q = atoi(c), n = atoi(c + 3); for (u32 i = 0; i < n_modules; i++) if (modules[i].perso == q && modules[i].numero == n) return i; return -1; }
int modules_combien(void) { return n_modules; }
void module_code(int i, char *c) { snprintf(c, 8, "%02u_%03u", modules[i].perso, modules[i].numero); }
static int libre(int i) { return boutique_libre(G_MODULES, CLE_MODULE(modules[i].perso, modules[i].numero)); }
static void montrer_points(void) { points_titre(s_.boutique.points); }
static int acheter(const Article *a)                     // asks first; 1 = bought
{
    char q[64]; if (!a || !boutique_remplie(a) || s_.boutique.points < a->prix) { son_bruit(a && boutique_remplie(a) ? B_IMPOSSIBLE : B_REFUS); return 0; }
    snprintf(q, sizeof q, "%s for %d points?", a->nom, a->prix); son_bruit(B_OK); if (!menu_question(q, NULL, NULL) || !boutique_acheter(a)) return 0; son_bruit(B_ACHAT); return 1;
}
static void prix(const Article *a, f32 x, f32 y, u32 c)   // right edge on x; dashes while its songs are not cleared
{
    if (boutique_remplie(a)) petit_nombre(a->prix, 1, x, y, 0, c); else for (int i = 0; i < 5; i++) rectangle(x - 6 - i * 8, y - .5f, 5, 1.2f, c);
}
static const char *usuel_ = "Usual one for this song";
static int page_modules(char *resultat_)                  // with `resultat_`: a choice for a song ("" = the usual one); without: look at them. It comes out of white and ends behind a white
{
    static const Aide a1[] = {{15, "Move"}, {A_AVANT, ""}, {A_APRES, "Character"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}, a2[] = {{A_GAUCHE | A_DROITE, "Module"}, {A_HAUT | A_BAS, "Turn"}, {A_AVANT, ""}, {A_APRES, "Character"}, {A_REMETTRE, "Reset"}, {A_STICK, "Turn / Zoom"}, {A_RETOUR, "Back"}},
        a3[] = {{A_GAUCHE | A_DROITE, "Module"}, {A_HAUT | A_BAS, "Turn"}, {A_AVANT, ""}, {A_APRES, "Character"}, {A_AUTRE, ""}, {A_EDITER, "Reset, tilt: zoom"}, {A_RETOUR, "Back"}};
    int i = resultat_ ? module_de(resultat_) : 0, usuel = i < 0, r; if (usuel) i = 0; int vu = -1, attente = 0; Perso *p = NULL; u64 d = gettime(); f32 angle = 0, haut = 0; if (!resultat_) tour_remettre(); DIRE("page modules\n"); menu_arrive(1);
    for (;;) {
        if (resultat_) menu_image(); else { debut_perso(1); camera_pres(0, 0); if (manette.menu & A_REMETTRE) angle = 0; } u32 m = manette.menu; int q = modules[i].perso, a = 0, z, avant = i; while (modules[a].perso != q) a++; z = a; while (z < (int)n_modules && modules[z].perso == q) z++;
        if ((r = menu_parti()) >= 0) { GX_DrawDone(); perso_liberer(p); if (r && usuel) resultat_[0] = 0; else if (r) snprintf(resultat_, 8, "%02u_%03u", modules[i].perso, modules[i].numero); return r; }
        if (m & (A_AVANT | A_APRES)) { q = (q + (m & A_APRES ? 1 : PERSOS - 1)) % PERSOS; i = 0; while (modules[i].perso != q) i++; a = z = i; while (z < (int)n_modules && modules[z].perso == q) z++; usuel = 0; haut = 0; son_bruit(B_PAGE); }
        else if (resultat_) {
            int k = i - a; if (usuel) { if (m & (A_BAS | A_DROITE)) { usuel = 0; son_bruit(B_CURSEUR); } }
            else { if (m & A_DROITE && i < z - 1) i++; if (m & A_GAUCHE && k) i--; if (m & A_BAS) i = i + 7 < z ? i + 7 : z - 1; if (m & A_HAUT) { if (k < 7) usuel = 1; else i -= 7; } }
            if (i != avant || (usuel && m & A_HAUT)) son_bruit(B_CURSEUR);
        } else i = a + menu_bouger(i - a, z - a, A_GAUCHE, A_DROITE);
        if (m & (A_RETOUR | A_QUITTER)) menu_part(0, MENU_BLANC, B_RETOUR);
        else if (resultat_ && m & A_OK) { if (!usuel && !libre(i) && !acheter(boutique_article(G_MODULES, CLE_MODULE(modules[i].perso, modules[i].numero)))) continue; menu_part(1, MENU_BLANC, B_OK); }
        if (!resultat_) {
            char f[8]; attente = i == avant ? attente + 1 : 0; if (i != vu && attente > 6) { GX_DrawDone(); perso_liberer(p); snprintf(f, sizeof f, "%02u_%03u", modules[i].perso, modules[i].numero); if ((p = perso_charger(f, charger))) { perso_taille(p, GRANDEURS[perso_carrure(atoi(f))]); perso_danser(p, danse_hote, 0, 1); perso_visage_debut(p); } vu = i; if (!p) DIRE("module %s fails\n", f); }
            if (manette.dir_h & 5) angle += manette.dir_h & 1 ? 3 : -3; f32 o[3] = {0, 0, 0}; page("Modules"); if (p) { perso_placer(p, o, angle + tour_.a); f32 s = secondes(d), k = tour_.z, l = k > 0 ? 16 - 9 * k : 16 - 4 * k; perso_poser(p, s, s); perso_suivre(p, l * .225f, k > 0 ? 3.9f + 2 * k : 3.9f, l, s < .05f); perso_dessiner(p); a_plat(); }
            opacite(vu_liste); panneau(16, 40, 210, 110); ecrire(0, 121, 62, 15, 1, 0xFFFFFFFF, "%s", noms_persos[q]); ecrire(0, 121, 84, 12, 1, 0xC8E8FFFF, "Module %d / %d", i - a + 1, z - a);
            for (int k = -2; k <= 2; k++) { int j = i + k; if (j < a || j >= z) continue; vignette_module(j, 121 + k * 38, 118, k ? 30 : 38, k ? 0xFFFFFF90 : 0xFFFFFFFF); }
            opacite(1); if (manette.active == M_WIIMOTE) aide(a3, 7); else aide(a2, 7);
        } else {
            page("Choose a module"); opacite(vu_liste); ecrire(0, 240, 36, 14, 1, 0xFFFFFFFF, "%s", noms_persos[q]); if (usuel) curseur(150, 50, 180); ecrire(0, 240, 60, 12, 1, 0xFFFFFFFF, "%s", usuel_);
            int l = (i - a) / 7; f32 but = l > 1 ? l - 1 : 0; haut += (but - haut) * .3f; ecran_couper(74, 176);
            for (int j = a; j < z; j++) { f32 x = 60 + (j - a) % 7 * 60, y = 104 + ((j - a) / 7 - haut) * 58; if (y < 40 || y > 290) continue; if (j == i && !usuel) rectangle(x - 28, y - 28, 56, 56, 0x40E0FFFF); vignette_module(j, x, y, 52, libre(j) ? 0xFFFFFFFF : 0x505868FF); if (!libre(j)) prix(boutique_article(G_MODULES, CLE_MODULE(modules[j].perso, modules[j].numero)), x + 20, y + 18, 0xFFE070FF); }
            ecran_couper(0, 272); opacite(1); if (s_.boutique.verrou) montrer_points(); aide(a1, 5);
        }
        montrer();
    }
}

int choisir_module(char *c, const char *usuel) { usuel_ = usuel; int r = page_modules(c); usuel_ = "Usual one for this song"; sortir_du_blanc(0, BLANC); return r; }

// --- songs --------------------------------------------------------------------------------------------------------
enum { L_JEU, L_CLIPS, L_MUSIQUE };
static int accompli(int a, int n) { (void)a; return n ? 100 : 0; }   // the share of these songs that are open, whatever the ranks (extend: 4 of 36 = 11 at the start, then 58, 86, 97; with the lesson on Rhythm Game): here they all are
static void montrer_accompli(int pc) { coin(&petits, 114, 36, 50, 14, 394, 18, 0xFFFFFFFF); if (pc == 100) coin(&petits, 80, 36, 32, 14, 442, 18, 0xFFFFFFFF); else { petit_nombre(pc, 2, 462, 25, 0, 0xFFFFFFFF); coin(&petits, 186, 36, 10, 14, 466, 18, 0xFFFFFFFF); } }
// The lists of extend, dot for dot: the chosen line stands at 109, one line above it and three under it, 33 dots apart
static void ligne(f32 y, f32 a, int choisie, f32 l)      // what is under a name; l: its width
{
    u32 c = 0xFFFFFF00 | (int)(255 * a); l = l > 96 ? l * 12.5f / 12 : 100;
    if (!choisie) { poser(&cadres, 0, 232, 84, 16, 34 + .42f * l, y + 4, .84f * l, 16, c); coin(&cadres, 84, 232, 60, 16, 34 + .84f * l, y - 4, c); return; }
    coin(&cadres, 136, 160, 6, 38, 37, y - 20, c); poser(&cadres, 142, 160, 26, 38, 43 + l / 2, y - 1, l, 38, c); coin(&cadres, 168, 160, 8, 38, 43 + l, y - 20, c);
}
static u32 blanc_ligne(f32 t, int choisie) { return 0xFFFFFF00 | (int)((choisie ? 255 : 128) * t); }
static void nom_long(f32 y, f32 t, int choisie, const char *nom, f32 l) { ligne(y, t, choisie, l); ecrire(0, 46 - choisie, y - choisie, 12, 0, blanc_ligne(t, choisie), "%s", nom); }
static void nom_ligne(f32 y, f32 t, int choisie, const char *nom) { nom_long(y, t, choisie, nom, 6 * strlen(nom)); }
static int rang_ligne(int i, f32 vu, f32 *y, f32 *t)     // where the line i of a list is; 0 = not seen
{
    f32 q = i - vu; *y = 109 + q * 33; *t = q < -1 ? 1 + (q + 1) * 1.7f : q > 3 ? 1 - (q - 3) * 1.4f : 1; return *t > .05f;
}
static int premiere(f32 vu) { int i = (int)floorf(vu) - 2; return i < 0 ? 0 : i; }
#define LISTE(i, n, vu) for (int i = premiere(vu); i < (n) && i < (vu) + 5; i++)
static void icone_ligne(int choisie, int gx, int gy, int px, int py, f32 y, f32 t)   // the big blue one and its frame, or the small one
{
    if (choisie) { poser(&icones, gx, gy, 40, 40, 22, y, 40, 40, 0xFFFFFFFF); poser(&cadres, 176, 160, 40, 40, 22, y, 40, 40, 0xFFFFFFFF); poser(&cadres, 216, 160, 40, 40, 22, y, 40, 40, 0xFFFFFF00 | (int)(255 * fabsf(1 - fmodf(secondes(eclat), 1.2f) / .6f))); }
    else coin(&sombres, px, py, 24, 24, 10, y - 12, 0xFFFFFF00 | (int)(255 * t));
}
static void glisser(f32 *vu, int c) { *vu += (c - *vu) * .1633f; }   // 30 % of the way at each picture of the game, which shows 30 of them a second
static void bouts(int haut, int bas) { poser(&cadres, haut ? 197 : 214, 72, 13, 12, haut ? 21.5f : 22.5f, 57, 13, 12, 0xFFFFFFFF); poser(&cadres, bas ? 197 : 214, 72, 13, 12, bas ? 21.5f : 22.5f, 230, 13, -12, 0xFFFFFFFF); }   // small triangles: more above, more below
void liste_psp(const char *const *noms, int n, int c, f32 *vu, int gx, int gy, int px, int py)
{
    glisser(vu, c); opacite(vu_liste); LISTE(i, n, *vu) { f32 y, t; if (!rang_ligne(i, *vu, &y, &t)) continue; nom_ligne(y, t, i == c, noms[i]); icone_ligne(i == c, gx, gy, px, py, y, t); } bouts(c > 0, c < n - 1); opacite(1);
}
const char *page_sortie; static int niveau_choix;                                 // the song is chosen, now its level
static int ecoute, defaut;                               // a passage of the song plays instead of the music of the menus; the next play is for the characters of the song, once
static void qui_vite(int i, s32 *q) { q[0] = chansons[i].qui[0]; q[1] = chansons[i].qui[1]; }   // who sings
static int rang_vu(int i, int niveau)                    // the best rank of a song: 0 PERFECT to 4 CHEAP, 5 only failed, -1 never played
{
    int n = chansons[i].numero & 127; const Marque *m = &s_.marques[n][niveau]; return m->rang ? 4 - m->rang : !s_.suite.jouees[n][niveau] && !m->score ? -1 : m->pour_cent ? 4 : 5;
}
static int rang_aide(int i, int niveau) { int r = rang_vu(i, niveau); return r >= 0 && r < 5 && s_.suite.jouees[chansons[i].numero & 127][niveau] & AVEC_AIDE; }   // it was won with a help item
static void medaille(int i, int niveau, f32 x, f32 y) { int r = rang_vu(i, niveau); coin(&medailles, 66, 128 + 12 * (r < 0 || r > 3 ? 4 : (r ? 2 : 0) + rang_aide(i, niveau)), 14, 12, x, y - 6, 0xFFFFFFFF); }   // a crown for a PERFECT, a ring for a song that is cleared, in pink with a help item; else a dash
static void etoiles_(int e, f32 x, f32 y)                // nine places of text: stars, then dots
{
    u32 c = e > 9 ? 0xFF1C67FF : 0xFFFFFFFF; if (e > 9) e = 9; ecrire(0, x, y, 12, 0, c, "%.*s", e, "~~~~~~~~~"); ecrire(0, x + 12 * e, y, 12, 0, 0xFFFFFF80, "%.*s", 9 - e, "`````````");
}
static void objet_mis(int o)                             // under a song: its tag is a picture of the game, so is the name of COOL & FINE
{
    int c = o >= O_COOL_FINE, l = c ? 64 : 36; coin(&medailles, c ? 97 : 128, c ? 128 : 0, o == O_COOL_FINE ? 122 : l - 1, 12, 330, 233, 0xFFFFFFFF); if (o != O_COOL_FINE) for (int i = 0; i < 2; i++) ecrire(0, 330 + l + i * .5f, 239, 12, 0, 0xFFFFFFFF, "%s", noms_objets[o]);
}
static void objet_mis2(int o)                            // the same in the list of 2nd: above the picture, only its name
{
    coin(&medailles, 278, 84, 20, 12, 317, 41, 0xFFFFFFFF); if (!o) { coin(&medailles, 228, 0, 72, 8, 341, 41, 0xFFFFFFFF); return; } for (int i = 0; i < 2; i++) ecrire(0, 344 + i * .5f, 47, 9, 0, 0xFFFFFFFF, "%s", noms_objets[o]);   // small and thick, as there
}
#define LECON_LA (deb_l >= n_chansons)                   // the list of the lesson: a page of its own, with one song
static int chanson_l(int k) { return k < nb_l - l_dlc ? deb_l + k : DLC_CHANSON(k - nb_l + l_dlc); }   // what the line k of the list is: a song, or a level of the first game...
static int ligne_l(int i) { return DLC_RANG(i) < 0 ? i - deb_l : nb_l - l_dlc + DLC_RANG(i); }   // ... and back
static void boite_niveau(int k, f32 g)                   // beside a level of the first game: its name on the sheet of its editor, then what a song shows with one of its levels, without stars. g: how open the picture is
{
    const Dlc *q = &dlc[k]; const Marque m = dlc_marque(k); int r = m.rang ? 4 - m.rang : !m.score && !m.combo && !dlc_notees(k) ? -1 : m.pour_cent ? 4 : 5; const u32 b = 0xFFFFFFFF;
    coin(&home_img, 187, 0, 169, 109, 296, 41, b); poser(&dlc_fond, 0, 0, 128, 64, 376, 91, 128 * g, 64 * g, b); dlc_ecrit(&q->titre, 376, 91, 120, 1, b, g); if (r >= 0 && r < 4) coin(&home_img, 187, 206, 29, 8, 314, 60, b);
    if (r >= 0) coin(&medailles, 0, 128 + 15 * r, 68, 15, 342, 147, b); else coin(&medailles, 228, 0, 72, 8, 340, 151, b);
    ecrire(0, 375, 170, 12, 1, b, "High score %07u", (unsigned)m.score); ecrire(0, 375, 184, 12, 1, b, "BPM %03d", q->air.bpm / 10); ecrire(0, 375, 199, 12, 1, b, "Play Edit"); dlc_ecrit(&q->edition, 375, 217, 160, 1, 0xFFFFFFA0, 1);
}
static void dessiner_liste(int genre, int joue)
{
    static const char *const t[3] = {"Rhythm Game", "PV Gallery", "Music Box"};
    static Aide a0[] = {{15, "Move"}, {A_AVANT, "Help item"}, {A_APRES, "Character"}, {A_ECOUTER, "Listen"}, {A_AUTRE, "Watch"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}, {A_PAUSE, "Default"}}; static Aide a5[7]; a0[7].action = menu_start(); for (int i = 0; i < 7; i++) a5[i] = a0[i + (i > 3)]; static const Aide a1[] = {{15, "Song"}, {A_AVANT, ""}, {A_APRES, "10 songs"}, {A_AUTRE, "Module"}, {A_OK, "Watch"}, {A_RETOUR, "Back"}}, a2[] = {{15, "Song"}, {A_AVANT, ""}, {A_APRES, "10 songs"}, {A_OK, "Play"}, {A_RETOUR, "Back"}}, a3[] = {{15, "Song"}, {A_OK, "Stop"}, {A_RETOUR, "Back"}};
    page(t[genre]); vitre(vu_boite); montrer_points(); hote_attendre(); opacite(vu_liste);
    LISTE(k, nb_l, defil) {
        int i = chanson_l(k), moi = i == choix; f32 y, a; if (!rang_ligne(k, defil, &y, &a)) continue; ligne(y, a, moi, titre_large(i));
        icone_ligne(moi, 80, 80, LECON_LA ? 0 : deb_l ? 48 : 24, 48, y, a); titre_ligne_(i, 46 - moi, y - moi, 232, 0, blanc_ligne(a, moi));
    }
    bouts(ligne_l(choix) > 0, ligne_l(choix) < nb_l - 1); opacite(1); if (vu_liste > 0) { if (genre == L_JEU) sous_titre_jeu(LECON_LA ? "Tutorial" : deb_l ? "Extra" : "Free Play"); } if (vu_liste > 0 || voyage.genre == 1 + MENU_PAGE) montrer_accompli(LECON_LA ? 100 : accompli(deb_l, nb_l));
    static int vue = -1; static u64 d; if (vue != choix) { vue = choix; d = gettime(); } f32 g = .7f + 1.5f * secondes(d); if (g > 1) g = 1; opacite(vu_boite); if (DLC_RANG(choix) >= 0) { static const Aide a4[] = {{15, "Move"}, {A_ECOUTER, "Listen"}, {A_AUTRE, "Watch"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; boite_niveau(DLC_RANG(choix), g); opacite(1); aide(a4, 5); return; }
    Chanson *c = &chansons[choix];
    static int niveau_vu = -1; static u64 niveau_d; { const int q = niveau_choix ? choix * 4 + s_.niveau : -1; if (q != niveau_vu) { niveau_vu = q; niveau_d = gettime(); } }
    int gagne = 0; for (int i = 0; i < 4; i++) if (!niveau_choix || i == s_.niveau) { int r = rang_vu(choix, i); gagne |= r >= 0 && r < 4; } if (LECON_LA) gagne = s_.suite.reussites[LECON][0];
    const int deux = genre == L_JEU && c->jeu; if (deux) { coin(&home_img, 187, 0, 21, 11, 296, 41, 0xFFFFFFFF); coin(&home_img, 187, 11, 169, 98, 296, 52, 0xFFFFFFFF); if (defaut) coin(&home_img, 208, 0, 80, 11, 302, 233, 0xFFFFFFFF); } else coin(&home_img, 187, 0, 169, 109, 296, 41, 0xFFFFFFFF);   // the frame of 2nd says ITEM where the one of extend says DEFAULT CHARACTER, which 2nd does not have: it goes to the place of ITEM
    if (genre == L_JEU && defaut) coin(&medailles, 228, 84, 32, 12, deux ? 377 : 392, deux ? 232 : 40, 0xFFFFFFFF); poser(&vignettes[choix], 0, 0, 128, 64, 376, 91, 128 * g, 64 * g, 0xFFFFFFFF); if (gagne) coin(&home_img, 187, 206, 29, 8, 314, 60, 0xFFFFFFFF);   // the picture of a song opens in a fifth of a second
    if (genre == L_JEU && !niveau_choix) {
        ecrire(0, 375, LECON_LA ? 166 : 154, 12, 1, 0xFFFFFFFF, "BPM %03d", (int)(c->etoiles & 65535));
        for (int i = 0; i < (LECON_LA ? 1 : 4); i++) { int y = (LECON_LA ? 190 : 166) + 12 * i; ecrire(0, 333, y, 12, 2, 0xFFFFFFFF, "%s", noms_niveaux[i]); medaille(choix, i, 336, y); etoiles_(c->etoiles >> (28 - 4 * i) & 15, 351, y); }
    } else if (genre == L_JEU) {
        static const u8 vide[5] = {9, 1, 17, 3, 15}; int r = rang_vu(choix, s_.niveau), h = rang_aide(choix, s_.niveau); if (h) coin(&medailles, 228, 96, 34, 16, 394 - vide[r], 147, 0xFFFFFFFF); if (r >= 0) coin(&medailles, 0, 128 + 15 * r, 68, 15, h ? 327 : 342, 147, 0xFFFFFFFF); else coin(&medailles, 228, 0, 72, 8, 340, 151, 0xFFFFFFFF);
        if (LECON_LA) ecrire(0, 375, 170, 12, 1, 0xFFFFFFFF, "High score -------"); else ecrire(0, 375, 170, 12, 1, 0xFFFFFFFF, "High score %07u", (unsigned)s_.marques[c->numero & 127][s_.niveau].score); ecrire(0, 375, 184, 12, 1, 0xFFFFFFFF, "BPM %03d", (int)(c->etoiles & 65535)); etoiles_(c->etoiles >> (28 - 4 * s_.niveau) & 15, 321, 199);
        for (int i = 0; i < (LECON_LA ? 1 : 4); i++) { int x = LECON_LA ? 350 : 287 + 43 * i, o = 52 * i; if (i == s_.niveau) { coin(&home_img, 260, 214, 52, 21, x, 209, 0xFFFFFFFF); coin(&home_img, 260, 235, 52, 21, x, 209, battement(niveau_d)); coin(&home_img, o, 235, 52, 21, x, 209, 0xFFFFFFFF); } else coin(&home_img, o, 214, 52, 21, x, 209, 0xFFFFFFFF); }
    } else ecrire(0, 375, 160, 12, 1, 0xFFFFFFFF, "BPM %03d", (int)(c->etoiles & 65535));
    if (genre == L_JEU) {
        if (deux) objet_mis2(s_.objet); else { coin(&medailles, 278, 84, 20, 12, 304, 233, 0xFFFFFFFF); if (s_.objet) objet_mis(s_.objet); else coin(&medailles, 228, 0, 72, 8, 328, 233, 0xFFFFFFFF); }
        opacite(1); if (LECON_LA) aide(a5, 7); else aide(a0, 8);
    } else { f32 h = 88 - (int)c->auteurs; poser(&titres[choix], 100, c->auteurs, 280, h, 384, 156 + h * .28f, 157, h * .56f, 0xFFFFFFFF); opacite(1); if (genre == L_CLIPS) aide(a1, 6); else if (joue) aide(a3, 3); else aide(a2, 5); }
}
static void chiffres_rang(int v, f32 x, f32 y, f32 pas)  // on « clear rank »: the digits of the screen before a song in cells of 14 dots, as wide as their step; x: the middle of the last one
{
    char s[12]; for (int n = snprintf(s, sizeof s, "%d", v); n--; x -= pas) { int c = s[n] - 32; poser(&police, lettres[2][c].x, lettres[2][c].y, lettres[2][c].l, hauteurs[2], x, y + .5f, lettres[2][c].l * pas / 16, hauteurs[2] * 14 / 16.f, 0xFFFFFFFF); }
}
static int fiche(int plein)                              // the song before it starts: 0 = back. No music and no sound there; it comes out of white and ends all white. plein: 0 the first time; after a RETRY, how many images the white still stays
{
    Chanson *s = &chansons[jeu.chanson]; Marque *q = &s_.marques[s->numero & 127][jeu.niveau]; int rangs_ = 0, n = s->notes[jeu.niveau], premiere_ = 1, va = 0, k = 0, la = -plein, toutes = plein > 0; if (attente_la()) { attente_tenir(3.7f); attente_fondre(56, 8); } if (!s_.suite.bruit || s_.suite.bruit > 10) s_.suite.bruit = 1; bruit_chanson(1); DIRE("page song\n"); const int lecon = s->numero == LECON;   // va: a white is on its way, 1 to the other page, 2 back, 3 to the song; la: images since the page is there, the stars come one by one over their dots the first time (after a RETRY they are all there), then they glow
    for (;;) {
        lire_manettes(); musique_avancer(); u32 m = manette.menu; k += pas60; if (lecon) m &= ~A_AUTRE;
        if (!va) {
            int v = (m & A_DROITE ? 1 : 0) - (m & A_GAUCHE ? 1 : 0); k = 0; if (m & (rangs_ ? A_RETOUR | A_QUITTER : A_AUTRE)) va = 1; else if (rangs_) ; else if (m & (A_RETOUR | A_QUITTER)) va = 2; else if (m & A_OK) va = 3;
            else if (v) { s_.suite.bruit = (s_.suite.bruit - 1 + v + 10) % 10 + 1; bruit_chanson(1); if (s_.suite.bruit < 10) son_bruit(B_NOTE); DIRE("button sound %d\n", s_.suite.bruit); }
        }
        if (va == 1) { blanc = k < 30 ? entre(k, 1, 28) : 1 - entre(k, 31, 59); if (PASSE(k, 30)) { rangs_ ^= 1; la = 0; toutes = 1; } if (k >= 59) va = 0; } else if (va == 2) { blanc = entre(k, 1, 28); if (k > 28) return 0; } else if (va == 3) { blanc = entre(k, 0, 44); if (k > 50) return 1; }
        const u32 vert = 0x39DBBFFF, blanc = 0xFFFFFFFF; const int deux = s->jeu; Image *fond_ = rangs_ ? deux ? &fiche3_img : &fiche2_img : &fiche_img; poser(fond_, 0, 0, 480, 272, 240, 136, 480, 272, blanc);
        if (rangs_) {
            static const u8 pc[4] = {100, 97, 95, 85}, yl[4] = {115, 143, 170, 197}; touche_jeu(2, touche_de(manette.active, A_RETOUR), 384, 247, 0xCACACAFF);
            for (int i = 0; i < 4; i++) { if (!deux) chiffres_rang(pc[i], 235.3f, yl[i], 9); chiffres_rang(i ? (n * pc[i] + (deux ? 0 : 99)) / 100 : n, deux ? 336 : 345, yl[i] + deux, 14); }
        } else {
            poser(&titres[jeu.chanson], 0, 0, 480, 88, 240, 56, 480, 88, blanc); 
            if (lecon) ecrire(2, 240, 164, 16, 1, blanc, "Tutorial"); else {
            f32 l_ = ecrire(2, 75, 136, 12, 0, vert, "%s", noms_niveaux[jeu.niveau]); if (jeu.objet && jeu.objet < O2_AIDE) touche_jeu(3, jeu.objet < O_COOL_FINE ? P_HELP : P_CHALLENGE, 81 + l_, 129, blanc); int e = s->etoiles >> (28 - 4 * jeu.niveau) & 15; if (e > 9) e = 9; f32 lueur = fmodf((la - 8 * e - 8) / 60.f, 2); if (la < 8 * e + 8) lueur = 0; else if (lueur > 1) lueur = 2 - lueur; for (int i = 0; i < 9; i++) if (i < e && (toutes || la >= 14 + 8 * i)) { touche_jeu(3, P_ETOILE, 230 + 22 * i, 126, 0xFFFFFF00 | (u8)(255 * lueur)); touche_jeu(3, P_NETTE, 233 + 22 * i, 128, blanc); } else touche_jeu(3, P_POINT, 234 + 22 * i, 132, blanc);
            static const char *const l[3] = {"HIGH SCORE", "MAX COMBO", "CLEAR COUNT"}; static const u8 y[3] = {162, 189, 217}; const u32 v[3] = {q->score, q->combo, s_.suite.reussites[s->numero & 127][jeu.niveau]}; for (int i = 0; i < 3; i++) { ecrire(3, 75, y[i] + .6f, 13.7f, 0, blanc, "%s", l[i]); char w[12]; for (int k_ = snprintf(w, sizeof w, "%u", (unsigned)v[i]), x = 406; k_--; x -= 14) ecrire(2, x + .6f, y[i] + (i == 2 ? 3 : 1), 12, 1, vert, "%c", w[k_]); }   // the digits every 14 dots
            }
            touche_jeu(3, P_SON, 10, 253, blanc); touche_jeu(3, P_GAUCHE, 54, 250, blanc); touche_jeu(3, P_DROITE, 104, 250, blanc); if (s_.suite.bruit < 10) ecrire(2, 85, 256.8f, 12, 1, vert, "%d", s_.suite.bruit); else touche_jeu(3, P_OFF, 69, 248, blanc);
            if (!lecon) { touche_jeu(2, touche_de(manette.active, A_AUTRE), 189, 248, blanc); touche_jeu(3, P_RANG, 214, 253, blanc); } touche_jeu(2, touche_de(manette.active, A_OK), 300, 248, blanc); touche_jeu(3, P_START, 321, 249, blanc); touche_jeu(2, touche_de(manette.active, A_RETOUR), 384, 248, blanc); touche_jeu(3, P_RETURN, 406, 249, blanc);
        }
        montrer(); la += pas60; if (premiere_) { premiere_ = 0; sortir_du_blanc(plein, 60); }
    }
}
static int musique_chanson(void)                         // for a RETRY: it is still in memory, or the page of the song reads it again
{
    if (musique_entiere()) return 0; char g[16]; snprintf(g, sizeof g, "%02d.adx", (int)chansons[jeu.chanson].numero); son_musique(NULL); return musique_ouvrir(g, 0, 0);
}
static void jouer(f32 tenir)                             // from a loading picture to another one; tenir: how long that one stays
{
    static const Aide a[] = {{A_RETOUR, "Back"}}; DIRE("song %d with %s, %s\n", (int)chansons[jeu.chanson].numero, jeu.costume[0], jeu.costume[1]); int r = partie_charger();
    if (r) { DIRE("loading fails %d\n", r); while (lire_manettes(), !(manette.menu & (A_RETOUR | A_OK))) { page("Error"); ecrire(0, 240, 120, 13, 1, 0xFFFFFFFF, "This song cannot be read from the disc (%d).", r); aide(a, 1); montrer(); } }
    else for (int blanc_ = 0; jeu.regarder || (r == 2 && chansons[jeu.chanson].jeu) || fiche(blanc_);) { int joue; if (musique_finir()) break; if ((joue = (r = partie()) == 1) && !jeu.regarder) r = resultats(); if (r != 2 || musique_chanson()) break; blanc_ = !joue ? 1 : bilan_rate ? 21 : 15; if (joue && chansons[jeu.chanson].jeu) for (int k = 0; k < 118; k += pas60) { lire_manettes(); musique_avancer(); blanc = 1; montrer(); } }   // 2nd has no page of the song after a RETRY. The white: .34 s after a cleared song, .43 s after a lost one (extend), 2.15 s from the results of 2nd
    u64 d = gettime(); bruit_chanson(0); musique_fermer(); son_musique(NULL); GX_DrawDone(); pv_liberer(); fin_fermer(); sauvegarde_ecrire(); if (!chansons[jeu.chanson].jeu) while (secondes(d) < .25f) VIDEO_WaitVSync(); menu_chargement(); attente_fondre(BLANC, 30); if (generique_du) { generique(0); generique_du = 0; menu_chargement(); attente_fondre(BLANC, 30); } attente_tenir(tenir);
}
static void icone_aide(int o, int choisie, f32 y, f32 t)
{
    if (o >= O2_AIDE) { static const u8 p[6][4] = {{0, 160, 168, 48}, {0, 200, 0, 120}, {40, 200, 24, 120}, {40, 160, 192, 48}, {80, 200, 48, 120}, {80, 160, 216, 48}}; const u8 *q = p[o - O2_AIDE]; icone_ligne(choisie, q[0], q[1], q[2], q[3], y, t); return; }   // the three that only 2nd has stand under the others
    int x = o ? (o - 1) * 40 : 200; if (choisie) icone_ligne(1, x, 160, 0, 0, y, 1); else if (o < 4) coin(&sombres, o ? 168 + (o - 1) * 24 : 216, o ? 48 : 72, 24, 24, 10, y - 12, 0xFFFFFF00 | (int)(255 * t)); else coin(&sombres, 168 + (o - 4) * 24, 72, 24, 24, 10, y - 12, 0xFFFFFF00 | (int)(255 * t));
}
static void page_objets(void)                            // the items of the next song: one is put on or taken off, the page stays
{
    static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int c = 0; f32 vu = 0; const int deux = chansons[choix].jeu != 0, de = OBJETS_DE(deux), n = OBJETS_N(deux); DIRE("page items\n"); menu_arrive(1);   // each song has the ones of its game
    for (;;) {
        debut_perso(1); u32 m = manette.menu; c = ligne_choisie(c, n); glisser(&vu, c); if (m & (A_RETOUR | A_QUITTER)) menu_part(0, MENU_PAGE, B_RETOUR); else if (m & A_OK) objet_mettre(c + de); if (menu_parti() >= 0) return;
        page("Rhythm Game"); montrer_points(); hote_attendre(); opacite(vu_liste);
        LISTE(i, n, vu) { f32 y, u; if (!rang_ligne(i, vu, &y, &u)) continue; char w[32]; const int o = i + de; w[0] = ' '; snprintf(w + !deux, sizeof w - !deux, objet_ligne(o), noms_objets[o]); nom_long(y, u, i == c, w, s_.boutique.verrou ? deux ? 163 : 174 : 6 * strlen(w)); icone_aide(o, i == c, y, u); if (s_.boutique.verrou) objet_compte((deux ? 208 : 219) + (i == c ? 0 : .7f), y - (i == c), blanc_ligne(u, i == c), boutique_nombre(G_AIDES, o)); if (s_.objet == o) coin(&petits, 0, 90, 20, 8, 45, y - 15, 0xFFFFFF00 | (int)(255 * u)); }
        bouts(c > 0, c < n - 1); opacite(1); texte_aide(textes_objets[c + de]); aide(a, 3); montrer();
    }
}
static void objet_du_jeu(void) { if (s_.objet >= N_OBJETS || (s_.objet && (s_.objet >= O2_AIDE) != (chansons[choix].jeu != 0))) s_.objet = 0; }   // an item does not go from the list of a game to the other one
static int question_chanson(const char *niveau) { const char *const l[3] = {"", niveau ? niveau : "Watch its clip?", "Play this song?"}; return question_de(l, niveau ? 3 : 2, choix, NULL); }   // no level: the clip
static void lancer_chanson(int regarder)                 // the two of the player dance, or once the characters of the song. Ends on a loading picture, with the music of the songs
{
    objet_du_jeu(); if (!boutique_libre(G_AIDES, s_.objet)) s_.objet = 0; jeu.chanson = choix; jeu.niveau = regarder ? 0 : s_.niveau; jeu.objet = regarder ? 0 : s_.objet; jeu.regarder = regarder;
    s32 q[2]; qui_vite(choix, q); for (int k = 0; k < 2; k++) if (defaut || q[k] < 0 || chansons[choix].numero == LECON) jeu.costume[k][0] = 0; else mon_perso(jeu.costume[k], k);
    part_ = LECON_LA ? 100 : accompli(deb_l, nb_l); partir(); part_ = -1; tour_remettre(); menu_chargement(); son_attendre(); ecoute = 0; jouer(chansons[choix].jeu ? 2.45f : 3.4f); jeu.regarder = 0;   // the loading picture of 2nd stays a second less
    if (!regarder) defaut = 0; hote_vie(); son_musique("m_menu.adx");
}
static int lancer_niveau(int k, int regarder)            // the same for a level of the first game; its outfit is its own. 0 = it cannot be read
{
    part_ = 100; partir(); part_ = -1; tour_remettre(); menu_chargement(); son_attendre(); ecoute = 0; DIRE("level %d of the first game, %s\n", k, regarder ? "watched" : "played"); int r = edition_niveau(k, regarder); attente_tenir(1); hote_vie(); son_musique(NULL); son_musique("m_menu.adx"); return !r;
}
static void page_persos(int i);
static void ecouter(int oui)                             // the passage of the song under the cursor, again and again; or the music of the menus, from its start
{
    if (!oui) { if (ecoute) { ecoute = 0; son_musique(NULL); son_musique("m_menu.adx"); } return; }
    if (DLC_RANG(choix) >= 0) { const Dlc *q = &dlc[DLC_RANG(choix)]; musique_extrait(q->air.fichier, q->de, q->a, V_CHANSON); ecoute = 1; DIRE("listen %s from %d\n", q->air.fichier, (int)q->de); return; }
    const Chanson *c = &chansons[choix]; char f[16]; snprintf(f, sizeof f, "%02u.adx", (unsigned)c->numero); musique_extrait(f, (c->libre >> 16) * .1f, (c->libre & 65535) * .1f, V_CHANSON); ecoute = 1; DIRE("listen %u from %u\n", (unsigned)c->numero, (unsigned)c->libre >> 16);
}
static void liste(int genre)
{
    enum { R_SORTIE, R_JOUER, R_CLIP, R_OBJETS, R_PERSOS, R_DEFAUT, R_MODULE }; int joue = -1, jeu_ = genre == L_JEU, r; u64 d = 0; niveau_choix = ecoute = defaut = 0; if (genre == L_MUSIQUE) { son_musique(NULL); musique_baisser(.3f); } DIRE("page list %d\n", genre); if (jeu_) objet_du_jeu(); if (jeu_ && !attente_la()) page_vide(17); menu_arrive(1);
    for (;;) {
        debut_perso(!niveau_choix); u32 m = menu_boutons(jeu_); int v = choix, r_;
        if (niveau_choix) {
            if (m & (A_RETOUR | A_QUITTER)) { niveau_choix = 0; son_bruit(B_RETOUR); } else if (m & A_OK) menu_part(R_JOUER, MENU_QUESTION, B_OK); else if (m & (A_GAUCHE | A_DROITE) && !LECON_LA) { s_.niveau = (s_.niveau + (m & A_DROITE ? 1 : 3)) % 4; son_bruit(B_CURSEUR); }
        } else {
            choix = chanson_l(ligne_choisie(ligne_l(choix), nb_l)); const int niv = DLC_RANG(choix) >= 0; if (niv && m & (A_AVANT | A_APRES | A_PAUSE)) { m &= ~(A_AVANT | A_APRES | A_PAUSE); son_bruit(B_REFUS); }   // a level has neither items nor other characters
            if (!jeu_ && m & (A_AVANT | A_APRES)) { choix += m & A_APRES ? 10 : -10; if (choix < deb_l) choix = deb_l; if (choix >= deb_l + nb_l) choix = deb_l + nb_l - 1; if (choix != v) son_bruit(B_CURSEUR); }
            if (choix != v || m & (A_RETOUR | A_QUITTER | A_AVANT)) { if (ecoute && choix == v) musique_passage(.31f, 1, 1.37f); ecouter(0); }   // it goes on behind the levels, the questions and START; and for a third of a second when the list is left
            if (m & (A_RETOUR | A_QUITTER)) menu_part(R_SORTIE, jeu_ ? MENU_PAGE : page_sortie ? MENU_QUESTION : MENU_BLANC, B_RETOUR);
            else if (niv) { if (m & (A_OK | A_AUTRE)) menu_part(m & A_OK ? R_JOUER : R_CLIP, MENU_QUESTION, B_OK); else if (m & A_ECOUTER) { son_bruit(B_OK); ecouter(1); } }
            else if (jeu_) {
                if (m & A_OK) { son_bruit(B_OK); niveau_choix = 1; } else if (m & A_AVANT) menu_part(R_OBJETS, MENU_PAGE, B_OK); else if (m & A_APRES) menu_part(R_PERSOS, MENU_BLANC, B_OK); else if (m & A_AUTRE && !LECON_LA) { if (!s_.boutique.verrou || boutique_reussie(chansons[choix].numero, 0)) menu_part(R_CLIP, MENU_QUESTION, B_OK); else son_bruit(B_REFUS); }   // the clip of a song never cleared stays closed, where things are won one after the other
                else if (m & A_ECOUTER) { son_bruit(B_OK); ecouter(1); } else if (m & A_PAUSE) { if ((defaut ^= 1)) menu_part(R_DEFAUT, MENU_QUESTION, B_OK); else son_bruit(B_OK); DIRE("list default %d\n", defaut); }
            } else if (genre == L_CLIPS) { if (m & A_AUTRE) menu_part(R_MODULE, MENU_BLANC, B_OK); else if (m & A_OK) menu_part(R_CLIP, MENU_BLANC, B_OK); }
            else if (m & A_OK) { char f[16]; snprintf(f, sizeof f, "%02u.adx", (unsigned)chansons[choix].numero); if (joue == choix) { musique_fermer(); joue = -1; } else if (!musique_ouvrir(f, 0, 0)) { musique_lancer(0, 0, V_CHANSON); joue = choix; d = gettime(); } }
        }
        if (joue >= 0 && secondes(d) > musique_duree() + .5f) { musique_fermer(); joue = -1; }
        glisser(&defil, ligne_l(choix));
        if ((r = menu_parti()) >= 0) {
            if (r == R_SORTIE) { if (!jeu_ && page_sortie) { if (!menu_question(page_sortie, NULL, NULL)) { menu_retour(); continue; } vers_blanc(1); } defaut = 0; if (genre == L_MUSIQUE) musique_fermer(); if (DLC_RANG(choix) >= 0) choix = 0; s_.choix = choix; sauvegarde_ecrire(); return; }
            if (r == R_JOUER || (r == R_CLIP && jeu_)) { r_ = DLC_RANG(choix); if (!question_chanson(r == R_JOUER ? r_ < 0 ? noms_niveaux[s_.niveau] : "Play Edit" : NULL)) { niveau_choix = 0; menu_retour(); DIRE("page list %d\n", genre); continue; } niveau_choix = 0; if (r_ < 0) lancer_chanson(r == R_CLIP); else if (!lancer_niveau(r_, r == R_CLIP)) { menu_arrive(1); menu_message("This level cannot be read."); } }
            else if (r == R_CLIP) { menu_chargement(); jeu.chanson = choix; jeu.regarder = 1; jeu.objet = jeu.niveau = 0; jouer(1.4f); jeu.regarder = 0; hote_vie(); son_musique(page_sortie ? "m_room.adx" : "m_home.adx"); }
            else if (r == R_OBJETS) { page_objets(); page_vide(17); } else if (r == R_PERSOS) { ecoute = 0; page_persos(choix); } else if (r == R_MODULE) page_modules(jeu.costume[0]); else { message("The default character is set.", "It goes back by itself", "after the next play.", NULL); menu_retour(); continue; }
            DIRE("page list %d\n", genre); menu_arrive(1); continue;
        }
        dessiner_liste(genre, joue == choix);
        if (genre == L_MUSIQUE && joue >= 0) { f32 t = secondes(d), z = musique_duree(); int a = t, b = z; opacite(vu_boite); ecrire(0, 376, 196, 11, 1, 0xFFFFFFFF, "%s", joue == choix ? "Playing" : "Another song is playing"); rectangle(296, 210, 160, 3, 0x303848FF); rectangle(296, 210, 160 * (t < z ? t / z : 1), 3, 0x40E0FFFF); ecrire(0, 376, 224, 11, 1, 0xC8E8FFFF, "%d:%02d / %d:%02d", a / 60, a % 60, b / 60, b % 60); opacite(1); }
        montrer();
    }
}
void page_clips(void) { deb_l = l_dlc = 0; nb_l = n_chansons; defil = choix; jeu.costume[0][0] = jeu.costume[1][0] = 0; liste(L_CLIPS); }
void page_musique(void) { deb_l = l_dlc = 0; nb_l = n_chansons; defil = choix; liste(L_MUSIQUE); }

static void page_jeu(void)                               // Rhythm Game: the lesson, the songs of extend, the ones that 2nd brings. Its music goes on in the list and in its pages
{
    static const char *const noms[3] = {"Tutorial", "Free Play", "Extra"}; static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int c = 1, r; f32 vu = c; son_musique("m_menu.adx"); DIRE("page rhythm game\n"); menu_arrive(1);
    for (;;) {
        debut_perso(1); u32 m = manette.menu; c = ligne_choisie(c, 3); glisser(&vu, c); if (m & (A_RETOUR | A_QUITTER)) menu_part(3, MENU_PAGE, B_RETOUR); else if (m & A_OK) menu_part(c, MENU_PAGE, B_OK);
        if ((r = menu_parti()) >= 0) {
            if (r == 3) return;
            if (r) { deb_l = r > 1 ? n_extend : 0; l_dlc = r > 1 ? 0 : n_dlc; nb_l = r > 1 ? n_chansons - n_extend : n_extend + l_dlc; choix = deb_l; defil = 0; liste(L_JEU); l_dlc = 0; menu_arrive(1); }   // the levels of the first game are the last ones of Free Play
            else {
                int g = choix, h = s_.niveau; s_.niveau = 0; deb_l = n_chansons; nb_l = 1; l_dlc = 0; choix = deb_l; defil = 0; liste(L_JEU); s_.niveau = h; s_.choix = choix = g; menu_arrive(1);
            }
            DIRE("page rhythm game\n"); continue;
        }
        page("Rhythm Game"); montrer_points(); montrer_accompli(accompli(0, n_chansons)); hote_attendre(); opacite(vu_liste);
        LISTE(i, 3, vu) { f32 y, t; if (!rang_ligne(i, vu, &y, &t)) continue; nom_ligne(y, t, i == c, noms[i]); icone_ligne(i == c, 80, 80, 24 * i, 48, y, t); } bouts(c > 0, c < 2); opacite(1); aide(a, 3); montrer();
    }
}

// --- the other pages -----------------------------------------------------------------------------------------------
static void page_salles(void)                            // which room to go to; each one keeps its furniture
{
    static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; char q[40]; mon_perso(q, 0); int c = atoi(q), r; f32 vu = c; static const char *const p[PERSOS] = {"Miku", "Rin", "Len", "Luka", "KAITO", "MEIKO", "Neru", "Haku", "Sakine"}; DIRE("page rooms\n"); menu_arrive(1);
#ifdef VERROU                                             // for the tests: two items, one of them on the first place
    s_.boutique.verrou = 1; for (int i = 0, k = 0; i < n_articles && k < 2; i++) if (articles[i].genre == G_OBJETS && articles[i].cle) { s_.boutique.objets[articles[i].cle] = 1; if (!k++) s_.chambre.objets[0] = articles[i].cle + 1; }
#endif
    for (;;) {
        debut_perso(1); u32 m = manette.menu; c = ligne_choisie(c, PERSOS); glisser(&vu, c); int la = boutique_libre(G_STYLES, c); if (m & (A_RETOUR | A_QUITTER)) menu_part(PERSOS, MENU_PAGE, B_RETOUR); else if (m & A_OK && !la) son_bruit(B_REFUS); else if (m & A_OK) menu_part(c, MENU_QUESTION, B_OK);
        if ((r = menu_parti()) >= 0) {
            if (r == PERSOS) return; snprintf(q, sizeof q, "Go to %s's room?", p[r]); if (menu_question(q, NULL, NULL)) { menu_depart(0); chambre_aller(r); chambre(); return; }
            menu_retour(); DIRE("page rooms\n"); continue;
        }
        page("DIVA Room"); montrer_points(); hote_attendre(); opacite(vu_liste);
        static const u8 portes[PERSOS] = {0, 24, 48, 72, 120, 96, 168, 144, 192};   // a door of the colour of each one
        LISTE(i, PERSOS, vu) { f32 y, t; if (!rang_ligne(i, vu, &y, &t)) continue; int o = boutique_libre(G_STYLES, i); char w[32]; snprintf(w, sizeof w, "%s's Room", p[i]); nom_ligne(y, t, i == c, o ? w : FERME); if (o) icone_ligne(i == c, 120, 80, portes[i], 96, y, t); else icone_ligne(i == c, 40, 80, 216, 24, y, t); }
        bouts(c > 0, c < PERSOS - 1); opacite(1); char w[64]; snprintf(w, sizeof w, "See what %s is\ndoing at home.", p[c]); texte_aide(la ? w : ""); aide(a, 3); montrer();
    }
}
// --- Play Record, page by page as in extend -------------------------------------------------------------------------------------------
static Vecu *vecus_; static int n_vecus;                  // the scenes of the room with a guest
static int genre_marques;
static void ligne_marques(int i, f32 y, int choisie)
{
    static const char *const l[5] = {"Overall record", "Song records", "Extra song records", "Characters", "DIVA Room scenes"}; u32 c = choisie ? 0xFFFFFFFF : 0xFFFFFF80;
    if (!genre_marques) ecrire(0, 31, y, 12, 0, c, "%s", l[i]); else if (genre_marques < 3) titre_chanson((genre_marques == 2 ? n_extend : 0) + i, 31, y, 222, 0, c); else { ecrire(0, 31, y, 12, 0, c, "%s", vecus_[i].vu ? vecus_[i].nom : FERME); if (vecus_[i].neuf) coin(&petits, 0, 82, 20, 8, 17, y - 7, c); }
}
static void sous_marques(const char *t) { static const char *la; int v = vu_sous; if (vu_liste > 0 || !la) la = t; vu_sous = 1; sous_titre(la); vu_sous = v; }   // here the old one stays while nothing else is there, and the new one comes with its page
static int liste_marques(int genre, const char *titre, int n, int c)   // the framed list on the left, the line c at its top; -1 = back, after a question for the first one
{
    static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}, a1[] = {{15, "Move"}, {A_RETOUR, "Back"}}; Liste l = {n, c, c}; int r; DIRE("page records %d\n", genre); menu_arrive(0); if (voyage.genre != V_DU_BLANC) aide_meme();
    for (;;) {
        menu_image(); u32 m = manette.menu; liste_bouger(&l, 7);
        if (m & (A_RETOUR | A_QUITTER)) menu_part(n, MENU_CLAIR, B_RETOUR); else if (m & A_OK && genre < 3) menu_part(l.c, MENU_CLAIR, B_OK);
        if ((r = menu_parti()) >= 0) { if (r < n) return r; static const char *const q[3] = {"Leave the play record", "and go back to Home?", ""}; if (genre || question_de(q, 3, SANS_TITRE, titre)) return -1; l.c = l.h = 0; menu_retour(); continue; }
        genre_marques = genre; page_avec("Play Record", 1); sous_marques(titre); opacite(vu_liste); liste_dessiner(&l, 46.5f, genre && genre < 3 ? 278 : 206, 7, NULL, 0, ligne_marques);
        int vus = 0; if (genre == 3 && vu_liste >= 1) for (int i = 0; i < n; i++) vus |= vecus_[i].vu; if (vus) rectangle(259, 79, 201, 63, 0x0000008C);   // once the list is there, and as soon as one of them was seen
        if (vus && vecus_[l.c].vu) for (int k = 0; k < 2; k++) ecrire(0, 271, 90 + 20 * k, 12, 0, 0xFFFFFFFF, "%s", vecus_[l.c].dit[k]);   // the moods it wants
        opacite(1); if (genre == 3) aide(a1, 2); else aide(a, 3); montrer();
    }
}
static struct { u64 d; int etat; } fiche_;               // the frame of one of its pages: 0 it opens, 1 it is there, 2 it closes
static void fiche_ouvrir(void) { fiche_.d = gettime(); fiche_.etat = 0; voyage.genre = V_RIEN; }
static u32 fiche_boutons(void)                           // of an image of the page: none while the frame moves, and the one that closes it
{
    menu_image(); if (fiche_.etat != 1) return 0; if (manette.menu & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); fiche_.etat = 2; fiche_.d = gettime(); return 0; } return manette.menu;
}
static int fiche_marques(const char *titre, const Aide *a, int n)   // the frame; 1 = what it holds is to be drawn now, all at once, -1 = it is closed
{
    f32 s = secondes(fiche_.d); const f32 ouvert = panneau_temps(410, 180); if (fiche_.etat == 2 && s > ouvert + .13f) return -1; if (!fiche_.etat && s > .58f) fiche_.etat = 1; vu_liste = 1;
    page_avec("Play Record", 1); sous_marques(titre); panneau_ouvre(35, 55, 410, 180, fiche_.etat == 1 ? 1 : fiche_.etat ? ouvert - s : s); aide(a, n); return fiche_.etat == 1;
}
static void ligne_total(int i, const char *l, const char *f, ...) { char b[24]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); f32 y = 87 + 14 * i; ecrire(0, 101, y, 12, 0, 0xFFFFFFFF, "%s", l); ecrire(0, 370, y, 12, 2, 0xFFFFFFFF, "%s", b); }
static int pour_cent(int a, int b) { return b ? a * 100 / b : 0; }
static int part_modules(int p);
static void marques_tout(void)
{
    static const Aide a[] = {{A_RETOUR, "Back"}}; int g = 0, r = 0, f = 0, o = 0, no = 0, pn[4] = {0}; DIRE("page records overall\n"); fiche_ouvrir();
    for (int i = 0; i <= PERSOS; i++) g += s_.suite.cadeaux[i]; for (int i = 0; i < n_chansons; i++) for (int k = 0; k < 4; k++) { int q = s_.boutique.tout ? 4 : s_.marques[chansons[i].numero & 127][k].rang; r += q > 0; pn[k] += q == 4; f += q == 4; }
    for (int i = 0; i < n_articles; i++) if (articles[i].genre == G_OBJETS) o += boutique_libre(G_OBJETS, articles[i].cle), no++;   // neither the rooms nor their themes
    for (;;) {
        fiche_boutons(); int la = fiche_marques("Overall record", a, 1); if (la < 0) return;
        if (la) {                                        // the lines of the real one, without the titles that are won there
            u32 s = sauvegarde_secondes(); ligne_total(0, "Play time", "%03u:%02u:%02u", (unsigned)s / 3600, (unsigned)s / 60 % 60, (unsigned)s % 60); ligne_total(1, "Total DIVA points", "%08u", (unsigned)points_gagnes()); ligne_total(2, "Presents given", "%04d", g);
            ligne_total(3, "Rhythm games cleared", "%03d{", pour_cent(r, 4 * n_chansons)); ligne_total(4, "Room items", "%03d{", pour_cent(o, no)); ligne_total(5, "Modules", "%03d{", part_modules(-1)); ligne_total(6, "Visual Library", "%03d{", images_ouvertes()); ligne_total(7, "PERFECT", "%03d{", pour_cent(f, 4 * n_chansons));
            static const u16 x[4] = {101, 179, 269, 347}; for (int k = 0; k < 4; k++) ecrire(0, x[k], 201, 12, 0, 0xFFFFFFFF, "%s}%03d{", noms_niveaux[k], pour_cent(pn[k], n_chansons));
        }
        montrer();
    }
}
static Image fiches_img, noms16_img;                     // the faces, the panel and the three moods of the page of the characters, and the arrow of the two pages below; the names of the songs in 16 dots
static void titre_16(int i, f32 x, f32 y)                // in its middle
{
    for (u32 k = 0; noms16_img.l && k < N_ELEMENTS(noms16); k++) if (noms16[k].n == chansons[i].numero) { coin(&noms16_img, noms16[k].x, noms16[k].y, noms16[k].l, 16, floorf(x - noms16[k].l / 2.f + .5f), y - 8, 0xFFFFFFFF); return; }
    titre_de(i, x, y, 396, 1, 0xFFFFFFFF, 4 / 3.f);
}
static int marques_chanson(int g, int c)                 // one song, its four levels; the next ones on both sides
{
    static const Aide a[] = {{A_GAUCHE | A_DROITE, "/"}, {A_AVANT, ""}, {A_APRES, "Move"}, {A_RETOUR, "Back"}}; const char *titre = g ? "Extra song records" : "Song records"; int d = g ? n_extend : 0, n = g ? n_chansons - n_extend : n_extend; static const char *const t[4] = {"High score", "Max combo", "Clear", "Plays"}; static const u16 ou[4] = {165, 252, 327, 400}; DIRE("page records song\n"); fiche_ouvrir();
    for (;;) {
        u32 m = fiche_boutons(); if (fiche_.etat == 1) c = menu_bouger(c, n, A_GAUCHE, A_DROITE); if (m & (A_AVANT | A_APRES)) { c = (c + (m & A_APRES ? 1 : n - 1)) % n; son_bruit(B_CURSEUR); } int la = fiche_marques(titre, a, 4); if (la < 0) return c; if (!la) { montrer(); continue; }
        Chanson *s = &chansons[d + c]; titre_16(d + c, 240, 78);
        for (int k = 0; k < 4; k++) ecrire(0, ou[k], 106, 12, 1, 0xFFFFFFFF, "%s", t[k]);
        for (int k = 0; k < 4; k++) { f32 y = 128 + k * 25; int w = s->numero & 127; Marque *q = &s_.marques[w][k]; int r = rang_vu(d + c, k); ecrire(4, 56, y, 16, 0, 0xFFFFFFFF, "%s", noms_niveaux[k]); ecrire(4, 164, y, 16, 1, 0xFFFFFFFF, "%07u", (unsigned)q->score); ecrire(4, 256, y, 16, 1, 0xFFFFFFFF, "%04u", q->combo);
            coin(&fiches_img, 200, 100 + 16 * (r < 0 || r > 3 ? 2 : (r ? 3 : 0) + rang_aide(d + c, k)), 42, 16, 307, 119 + 25 * k + (k & 1), 0xFFFFFFFF); ecrire(4, 400, y, 16, 1, 0xFFFFFFFF, "%04d", s_.suite.jouees[w][k] & ~AVEC_AIDE); }
        poser(&fiches_img, 194, 64, 20, 32, 12, 140, -20, 32, 0xFFFFFFFF); poser(&fiches_img, 194, 64, 20, 32, 468, 140, 20, 32, 0xFFFFFFFF); montrer();
    }
}
static void marques_persos(void)                         // six characters, then three; the page changes behind a fade, and only the arrows stay
{
    static const Aide a[] = {{A_GAUCHE | A_DROITE, "/"}, {A_AVANT, ""}, {A_APRES, "Move"}, {A_RETOUR, "Back"}}; int p = 0, pas = 0; DIRE("page records characters\n"); menu_arrive(0);
    for (;;) {
        menu_image(); u32 m = manette.menu; if (!pas && m & (A_GAUCHE | A_DROITE | A_AVANT | A_APRES)) { pas = 1; son_bruit(B_CURSEUR); } if (pas && ++pas == 16) p ^= 1; if (pas > 28) pas = 0;
        if (!pas && m & (A_RETOUR | A_QUITTER)) menu_part(0, MENU_CLAIR, B_RETOUR); if (menu_parti() >= 0) return; page_avec("Play Record", 1); sous_marques("Characters"); opacite(vu_liste); if (pas) opacite(pas < 16 ? 1 - entre(pas, 1, 11) : entre(pas, 18, 28));
        for (int i = p * 6; i < p * 6 + 6 && i < PERSOS; i++) {
            f32 x = 23 + i % 6 / 3 * 221, y = 46 + i % 3 * 69; const u32 b = 0xFFFFFFFF; static const u8 mot[3] = {20, 0, 40}; int h = s_.suite.libre[i]; coin(&fiches_img, 0, 192, 214, 64, x, y, b); coin(&fiches_img, i % 3 * 64, i / 3 * 64, 64, 64, x, y, b);
            ecrire(1, x + 78, y + 16, 12, 0, 0xDEFAFCFF, "%s", noms_courts[i]); coin(&fiches_img, 194, mot[h < 3 ? h : 0], 50, 20, x + 156, y + 6, b);
            ecrire(0, x + 79, y + 35, 12, 0, b, "Presents"); ecrire(0, x + 195, y + 35, 12, 2, b, "%03d", s_.suite.cadeaux[i]); ecrire(0, x + 79, y + 49, 12, 0, b, "Songs"); ecrire(0, x + 195, y + 49, 12, 2, b, "%03d", s_.boutique.jouees[i]);
        }
        opacite(1); if (!voyage.genre || (voyage.genre == V_LA && voyage.n > 14)) { poser(&fiches_img, 194, 64, 20, 32, 12, 140, -20, 32, 0xFFFFFFFF); poser(&fiches_img, 194, 64, 20, 32, 468, 140, 20, 32, 0xFFFFFFFF); } aide(a, 4); montrer();   // the arrows come after the page and leave before it
    }
}
static void page_marques(void)                           // ends on a loading picture
{
    int c = 0, g[3] = {0}; n_vecus = chambre_scenes(&vecus_); image(&fiches_img, "fiches.tex"); image(&noms16_img, "noms16.tex"); attente_tenir(.8f); son_sortie("m_etat.adx", 80);
    while ((c = liste_marques(0, "Menu", 5, c)) >= 0) {
        if (!c) marques_tout(); else if (c == 3) marques_persos(); else if (c == 4) { if (n_vecus) { liste_marques(3, "DIVA Room scenes", n_vecus, 0); chambre_scenes_montrees(); chambre_scenes(&vecus_); } }
        else for (int i; (i = liste_marques(c, c == 1 ? "Song records" : "Extra song records", c == 1 ? n_extend : n_chansons - n_extend, g[c])) >= 0;) g[c] = marques_chanson(c == 2, i);
    }
    menu_chargement(); sauvegarde_ecrire(); image_rendre(&fiches_img); image_rendre(&noms16_img);
}
static void page_apprendre(void)                          // the rules, with the buttons of the controller in use
{
    static const char *const t[5] = {"Notes", "Arrows", "Long notes", "Gauge and rank", "During a song"}; static const Aide a[] = {{A_GAUCHE | A_DROITE, "Page"}, {A_RETOUR, "Back"}}; int p = 0; u64 d = gettime(); DIRE("page help\n"); menu_arrive(1);
    for (;;) {
        menu_image(); p = menu_bouger(p, 5, A_GAUCHE, A_DROITE); if (manette.menu & (A_RETOUR | A_QUITTER)) menu_part(0, MENU_BLANC, B_RETOUR); if (menu_parti() >= 0) return; f32 s = secondes(d), u = fmodf(s, 2) / 1.6f; int m = manette.active, remote = m < M_CLASSIQUE, k = (int)(s / 2) % 4;
        page("How to Play"); opacite(vu_liste); panneau(20, 28, 440, 218); ecrire(0, 240, 46, 16, 1, 0xFFFFFFFF, "%d. %s", p + 1, t[p]); if (u > 1) u = 1; f32 x = 240 + 130 * (1 - u), y = 108;
        if (p < 3) {
            int type = p == 1 ? 4 + k : p == 2 && s_.formes != 2 ? 8 + k : k; dessiner_note(type, 1, 240, y, 40); if (p == 2 && s_.formes == 2) { arc(240, y, 26, fmodf(s, 2) / 2, 5, 0xFFD040FF); arc(x, y, 19, 1, 3, 0xFFD040FF); } else dessiner_aiguille(240, y, u); dessiner_note(type, 0, x, y, 38); if (u >= 1) poser(&sprites, 0, 114, 58, 18, 240, y - 36, 58, 18, 0xFFFFFFFF);
        }
        if (p == 0) {
            ecrire(0, 240, 154, 12, 1, 0xFFFFFFFF, "Press the button when the note reaches its target."); for (int i = 0; i < 4; i++) { f32 q = 132 + i * 72; dessiner_note(i, 0, q - 14, 182, 28); ecrire(0, q + 4, 182, 12, 1, 0xFFFFFFFF, "="); touche(touche_note(m, i), q + 22, 182, 24); }
            ecrire(0, 240, 212, 11, 1, 0xC8E8FFFF, m == M_WIIMOTE ? "Hold the Wii Remote sideways, the pad on the left." : m == M_NUNCHUK ? "The Control Pad or the stick of the Nunchuk." : "The four buttons, or the Control Pad or left stick."); ecrire(0, 240, 228, 10, 1, 0xFFFFFFA0, "The buttons can be changed in Options, Buttons.");
        } else if (p == 1) {
            ecrire(0, 240, 154, 12, 1, 0xFFFFFFFF, "Press the direction and its button at the same time."); int b = touche_fleche(m, k, 0), c = touche_fleche(m, k, 1); touche(T_HAUT + k, 200, 184, 28); ecrire(0, 222, 184, 16, 1, 0xFFFFFFFF, "+"); touche(b, 246, 184, 28); if (c >= 0) { ecrire(0, 272, 184, 12, 1, 0xFFFFFFFF, "or"); touche(c, 298, 184, 28); }
            ecrire(0, 240, 216, 11, 1, 0xC8E8FFFF, remote ? "Either button works, with any direction." : "Each direction goes with the button of the same side.");
        } else if (p == 2) { ecrire(0, 240, 158, 12, 1, 0xFFFFFFFF, s_.formes == 2 ? "A note with a yellow ring: press the button and keep it held." : "A grey sign with a ribbon: press the button and keep it held."); ecrire(0, 240, 178, 12, 1, 0xFFFFFFFF, s_.formes == 2 ? "The ring goes round: let go when its second note arrives." : "Let go when the end of the ribbon arrives."); touche(touche_note(m, k), 240, 208, 28); }
        else if (p == 3) {
            for (int i = 0; i < 5; i++) { poser(&sprites, i * 58, 114, 58, 18, 90, 76 + i * 20, 58, 18, 0xFFFFFFFF); static const char *const q[5] = {"right on time: the combo goes on", "nearly on time: the combo goes on", "early or late: the combo stops", "very early or late: the gauge goes down", "missed: the gauge goes down a lot"}; ecrire(0, 130, 76 + i * 20, 11, 0, 0xFFFFFFFF, "%s", q[i]); }
            ecrire(0, 240, 184, 11, 1, 0xFFFFFFFF, "The song stops when the gauge at the bottom left is empty."); ecrire(0, 240, 202, 11, 1, 0xFFFFFFFF, "The rank comes from the share of COOL and FINE."); ecrire(0, 240, 220, 11, 1, 0xFF80C0FF, "Chance Time: notes in a row are worth more.");
        } else {
            static const struct { u32 a; const char *t; } q[4] = {{A_PAUSE, "Pause: retry, timing, leave the song"}, {A_OK, "Menus: choose"}, {A_RETOUR, "Menus: go back"}, {A_QUITTER, NULL}}; for (int i = 0; i < 4; i++) { touche(touche_de(m, q[i].a), 90, 80 + i * 28, 24); const int zs = !q[i].t && m == M_GAMECUBE; if (zs) { ecrire(0, 109, 80 + i * 28, 12, 1, 0xFFFFFFFF, "+"); touche(T_GC_START, 128, 80 + i * 28, 24); } ecrire(0, zs ? 146 : 116, 80 + i * 28, 12, 0, 0xFFFFFFFF, "%s", q[i].t ? q[i].t : "HOME Menu, at any moment"); }
            ecrire(0, 240, 204, 11, 1, 0xFFFFFFFF, "Notes always early or always late?"); ecrire(0, 240, 220, 11, 1, 0xFFFFFFFF, "Change the timing in the pause menu or in Options.");
        }
        opacite(1); aide(a, 2); ecrire(0, 14, 262, 10, 0, 0xC8E8FFFF, "%s", noms_manettes[m]); montrer();
    }
}
static void changer_touches(int m)                        // the buttons of the notes, one by one; second column: another button for the same note
{
    static const char *const l[N_CHOIX] = {"Triangle note", "Circle note", "Cross note", "Square note", "Double notes", "Double notes, other"}; static const Aide a[] = {{A_HAUT | A_BAS, "Move"}, {A_AUTRE, "Default buttons"}, {A_OK, "Change"}, {A_RETOUR, "Back"}}; int q[N_CHOIX], n = 0, c = 0, col = 0, attend = 0; const char *mot = ""; u64 d = 0; for (int i = 0; i < N_CHOIX; i++) if (manette_choix(m, i)) q[n++] = i;
    int deux = m >= M_CLASSIQUE; DIRE("page buttons %d\n", m); menu_arrive(1);
    for (;;) {
        menu_image(); u32 k = manette.menu; if (menu_parti() >= 0) return;
        if (attend) {
            if (manette.b && manette.active == m) {
                int r = col ? manette_seconde(m, q[c], manette.b) : manette_changer(m, q[c], manette.b); DIRE("button %d column %d changed %d\n", q[c], col, r); son_bruit(r && r < 3 ? B_OK : B_RETOUR); attend = 0;
                mot = !r ? "This button cannot be used here." : r == 1 ? "Changed." : r == 3 ? "This button already plays a note." : col ? "This second button was taken away." : "This button was already used: the two were swapped.";
            } else if (secondes(d) > 6 || manette.active != m) { attend = 0; mot = "Nothing changed."; }
        } else {
            int v = c; c = menu_bouger(c, n, A_HAUT, A_BAS); if (deux && k & (A_GAUCHE | A_DROITE)) { col = !!(k & A_DROITE); son_bruit(B_CURSEUR); mot = ""; } if (c != v) mot = "";
            if (k & A_OK) { if (manette.active == m) { attend = 1; d = gettime(); mot = ""; } else mot = "Do it with that controller."; son_bruit(B_OK); }
            if (k & A_AUTRE) { manettes_defaut(m); mot = "Default buttons are back."; son_bruit(B_OK); } if (k & (A_RETOUR | A_QUITTER)) menu_part(0, MENU_BLANC, B_RETOUR);
        }
        page("Buttons"); opacite(vu_liste); panneau(70, 34, 340, 206); ecrire(0, 240, 52, 14, 1, 0xFFFFFFFF, "%s", noms_manettes[m]); if (deux) { ecrire(0, 283, 70, 8.5f, 1, 0xC8E8FFC0, "Button"); ecrire(0, 361, 70, 8.5f, 1, 0xC8E8FFC0, "Second button"); }
        for (int i = 0; i < n; i++) {
            f32 y = 92 + i * 27, x = deux ? 283 : 336; int t = q[i] < 4 ? touche_seconde(m, q[i]) : -1; if (i == c) curseur(deux ? col ? 322 : 244 : 100, y - 11, deux ? 78 : 280); if (q[i] < 4) dessiner_note(q[i], 0, 96, y, 24); ecrire(0, q[i] < 4 ? 116 : 104, y, 13, 0, 0xFFFFFFFF, "%s", l[q[i]]);
            if (attend && i == c) ecrire(0, col ? 361 : x, y, 9.5f, 1, 0xFFD040FF, "Press a button"); if (!attend || i != c || col) touche(q[i] < 4 ? touche_note(m, q[i]) : touche_fleche(m, 0, q[i] - 4), x, y, 22);
            if (deux && !(attend && i == c && col)) { if (t >= 0) touche(t, 361, y, 22); else ecrire(0, 361, y, 13, 1, 0xFFFFFF60, "-"); }
        }
        ecrire(0, 240, 212, 11, 1, 0xFFD040FF, "%s", mot); if (!mot[0] && !attend) ecrire(0, 240, 212, 9.5f, 1, 0xC8E8FFC0, deux ? "The Control Pad and the left stick play the notes too." : m == M_NUNCHUK ? "The notes are played with the Control Pad or the stick." : "The notes are played with the Control Pad."); opacite(1); if (attend) aide_fond(); else aide(a, 4); montrer();
    }
}
static void page_taille(void)                             // the part of the screen in use
{
    static const Aide a[] = {{A_GAUCHE | A_DROITE, "Width"}, {A_HAUT | A_BAS, "Height"}, {A_AUTRE, "Full size"}, {A_OK, "OK"}, {A_RETOUR, "Back"}}; const u8 l0 = s_.accueil.moins_large, h0 = s_.accueil.moins_haut; DIRE("page size\n"); menu_arrive(1);   // Back: as it was
    for (;;) {
        menu_image(); u32 m = manette.menu; u8 *l = &s_.accueil.moins_large, *h = &s_.accueil.moins_haut; int v = *l * 100 + *h; if (m & (A_RETOUR | A_QUITTER)) { *l = l0; *h = h0; ecran_taille(); v = l0 * 100 + h0; }
        if (m & (A_RETOUR | A_QUITTER | A_OK)) menu_part(0, MENU_BLANC, m & A_OK ? B_OK : B_RETOUR); if (menu_parti() >= 0) return;
        if (m & A_GAUCHE && *l < 30) ++*l; if (m & A_DROITE && *l) --*l; if (m & A_BAS && *h < 30) ++*h; if (m & A_HAUT && *h) --*h; if (m & A_AUTRE) *l = *h = 0;
        if (v != *l * 100 + *h) { son_bruit(B_CURSEUR); ecran_taille(); }
        page("Picture size"); opacite(vu_liste); f32 e = 2; rectangle(0, 0, 480, e, 0x40E0FFFF); rectangle(0, 272 - e, 480, e, 0x40E0FFFF); rectangle(0, 0, e, 272, 0x40E0FFFF); rectangle(480 - e, 0, e, 272, 0x40E0FFFF);
        panneau(90, 60, 300, 140); ecrire(0, 240, 84, 13, 1, 0xFFFFFFFF, "The blue frame must be whole on your TV."); ecrire(0, 240, 102, 11, 1, 0xC8E8FFFF, "If a side is cut off, make the picture smaller."); arc(154, 152, 24, 1, 2, 0xFFFFFFFF); ecrire(0, 154, 152, 8, 1, 0xFFFFFFFF, "a circle");
        ecrire(0, 210, 140, 14, 0, 0xFFFFFFFF, "Width"); ecrire(0, 350, 140, 14, 2, 0x60E0FFFF, "%d %%", 100 - *l); ecrire(0, 210, 164, 14, 0, 0xFFFFFFFF, "Height"); ecrire(0, 350, 164, 14, 2, 0x60E0FFFF, "%d %%", 100 - *h); opacite(1); aide(a, 5); montrer();
    }
}
static int ds3_dehors(int m) { return m == M_DUALSHOCK && !(manette.branchees >> M_DUALSHOCK & 1); }   // the DualShock 3 is not there: OK turns it on or off
static void reglages_manettes(int c)                      // first tab: list on the left, the controller and its buttons on the right
{
    static const char *const cable[] = {"off: OK turns it on", "not with this IOS", "on: plug in its USB cable", "on: it is starting", "connected"};
    panneau(8, 50, 172, 196); for (int i = -1; i < N_MANETTES; i++) { f32 y = 70 + (i + 1) * 29; int la = i < 0 || manette.branchees >> i & 1; if (i == c - 1) curseur_haut(16, y - 12, 156, 22); if (s_.voulue == i) rectangle(24, y - 3, 6, 6, 0x40E0FFFF); ecrire(0, 36, y - 4, 11, 0, la || i == c - 1 ? 0xFFFFFFFF : 0xFFFFFF80, "%s", i < 0 ? "Automatic" : noms_manettes[i]); ecrire(0, 36, y + 5, 7.5f, 0, i == c - 1 ? 0xFFFFFFFF : i == manette.active ? 0x60FFB0FF : 0xC8E8FFA0, "%s", i < 0 ? "the last one touched" : i == manette.active ? "in use" : ds3_dehors(i) ? cable[dualshock_etat()] : la ? "connected" : "not connected"); }
    int m = c ? c - 1 : manette.active; panneau(186, 50, 286, 196); poser(&manettes_img, m % 2 * 256, m / 2 * 128, 256, 128, 329, 112, 150, 75, 0xFFFFFFFF); ecrire(0, 329, 65, 10, 1, 0xFFFFFFFF, "%s", noms_manettes[m]);
    f32 x = 200, y = 164; for (int k = 0; k < 4; k++) { touche(T_TRIANGLE + k, x + k * 33, y, 10); ecrire(0, x + 9 + k * 33, y, 9, 1, 0xFFFFFFFF, "="); touche(touche_note(m, k), x + 19 + k * 33, y, 17); }
    ecrire(0, 340, y, 9, 0, 0xFFFFFFFF, "Arrows:"); touche(T_CROIX, 386, y, 17); ecrire(0, 398, y, 10, 1, 0xFFFFFFFF, "+"); if (m < M_CLASSIQUE) { touche(touche_fleche(m, 0, 0), 410, y, 17); ecrire(0, 424, y, 8, 1, 0xFFFFFFFF, "or"); touche(touche_fleche(m, 0, 1), 438, y, 17); } else ecrire(0, 406, y, 9, 0, 0xFFFFFFFF, "its button");
    static const struct { u32 a; const char *t; } q[7] = {{A_OK, "Choose"}, {A_RETOUR, "Back"}, {A_AUTRE, "Other"}, {A_AVANT, "Previous"}, {A_APRES, "Next"}, {A_PAUSE, "Pause"}, {A_QUITTER, "HOME Menu"}}; for (int i = 0; i < 7; i++) { f32 u = 204 + i % 4 * 66, v = 184 + i / 4 * 18; touche(touche_de(m, q[i].a), u, v, 17); if (i == 6 && m == M_GAMECUBE) { ecrire(0, u + 13, v, 9, 1, 0xFFFFFFFF, "+"); u += 26; touche(T_GC_START, u, v, 17); } ecrire(0, u + 11, v, 9, 0, 0xFFFFFFFF, "%s", q[i].t); }
    static const char *const t[N_MANETTES][2] = {{"Held sideways. Menus: Control Pad. Hold A + B and tilt it:", "the character turns or comes nearer."}, {"Held upright. The stick works like the Control Pad, or", "turns the character on the pages that show her."},
        {"The left stick works like the Control Pad.", "The right stick turns the character of the menus."}, {"The left stick works like the Control Pad.", "The C Stick turns the character of the menus."},
        {"With its USB cable. The left stick works like the Control", "Pad, the right one turns the character of the menus."}}, *const sans[2] = {"This IOS cannot read USB pads. In USB Loader GX, settings", "of this game: choose the custom IOS 249, 250 or 251."};
    const int non = m == M_DUALSHOCK && dualshock_etat() == DS3_SANS; for (int i = 0; i < 2; i++) ecrire(0, 329, 215 + i * 9, 8.5f, 1, non ? 0xFFD040FF : 0xC8E8FFFF, "%s", non ? sans[i] : t[m][i]);
}
static void page_manettes(void)
{
    static const Aide a0[] = {{A_HAUT | A_BAS, "Move"}, {A_AUTRE, "Buttons"}, {A_OK, "Use it"}, {A_RETOUR, "Back"}}, a1[] = {{A_HAUT | A_BAS, "Move"}, {A_AUTRE, "Buttons"}, {A_OK, "Turn on"}, {A_RETOUR, "Back"}}, a2[] = {{A_HAUT | A_BAS, "Move"}, {A_AUTRE, "Buttons"}, {A_OK, "Turn off"}, {A_RETOUR, "Back"}}; int c = 0, essai = 0, r; DIRE("page settings\n"); menu_arrive(1);
    for (;;) {
        menu_image(); u32 m = manette.menu; c = menu_bouger(c, N_MANETTES + 1, A_HAUT, A_BAS); if (m & (A_RETOUR | A_QUITTER)) menu_part(0, MENU_BLANC, B_RETOUR); else if (m & A_AUTRE) menu_part(1, MENU_BLANC, B_OK);
        if ((r = menu_parti()) >= 0) { if (!r) return; changer_touches(c ? c - 1 : manette.active); DIRE("page settings\n"); menu_arrive(1); continue; }
        if (m & A_OK && ds3_dehors(c - 1)) { s_.ds3.allumee = !s_.ds3.allumee; dualshock_regler(s_.ds3.allumee); essai = 0; son_bruit(B_OK); DIRE("DualShock 3 %s\n", s_.ds3.allumee ? "on" : "off"); }
        else if (m & A_OK) { if (c && !(manette.branchees >> (c - 1) & 1)) { essai = 120; son_bruit(B_REFUS); } else { essai = 0; s_.voulue = c - 1; son_bruit(B_OK); DIRE("controller wanted %d\n", s_.voulue); } }
        page("Options"); sous_titre("Controllers"); opacite(vu_liste); reglages_manettes(c); if (essai) { essai--; ecrire(0, 94, 239, 8.5f, 1, 0xFFD040FF, "This one is not connected."); }
        if (sauvegarde_erreur) ecrire(0, 14, 244, 9, 0, 0xFFD040FF, "Saving does not work here (%d).", sauvegarde_erreur);
        opacite(1); aide(!ds3_dehors(c - 1) ? a0 : s_.ds3.allumee ? a2 : a1, 4); montrer();
    }
}
enum { R_MUSIQUE, R_MENUS, R_BRUITS, R_CALAGE, R_FORMES, R_FILM, R_VERROU, R_IMAGE, R_TOUCHES, R_MANETTES, R_EFFACER, N_R };
static void page_reglages(void)                          // the options, as a list with the character
{
#define A_OUVRIR(c) ((c) >= R_IMAGE)
    static const struct { const char *nom, *texte; u8 g, p; } l[N_R] = {{"PV BGM", "Volume of the songs\nand of the clips.", 0, 0}, {"SYSTEM BGM", "Volume of the music\nof the menus.", 0, 0}, {"SE", "Volume of the buttons\nand of the voices.", 0, 0}, {"Timing", "Judged late although\non time: go down.\nEarly: go up.", 80, 48}, {"Note signs", "The signs of the\ngame, or the buttons\nof your controller.", 120, 72}, {"Opening video", "One of the openings\nwhen the title screen\nis left alone.", 120, 72}, {"Shop items", "All open, or to unlock\nwith cleared songs\nand points.", 160, 96}, {"Picture size", "If a side of the\npicture is cut off\nby your TV.", 120, 72}, {"Buttons", "Choose the button\nof each note.", 80, 48}, {"Controllers", "Choose the controller\nand see its buttons.", 80, 48}, {"Erase the records", "Scores and ranks of\nall the songs.", 160, 96}};
    static const Aide a[] = {{A_HAUT | A_BAS, "Move"}, {A_GAUCHE | A_DROITE, "Change"}, {A_RETOUR, "Back"}}, a1[] = {{A_HAUT | A_BAS, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int c = 0, r; f32 vu = 0; DIRE("page options\n"); menu_arrive(1);
    for (;;) {
        const s16 val[R_IMAGE] = {s_.son_musique, SON_MENUS, s_.son_bruits, s_.calage, s_.formes == 2, !s_.sans_film, s_.boutique.verrou}; static const s16 bas[R_IMAGE] = {0, 0, 0, -200}, haut[R_IMAGE] = {10, 10, 10, 200, 1, 1, 1};   // where each one stands, and its two ends
        debut_perso(1); u32 m = manette.menu; int v = m & A_DROITE ? 1 : m & A_GAUCHE ? -1 : 0; c = menu_bouger(c, N_R, A_HAUT, A_BAS); glisser(&vu, c); if (m & (A_RETOUR | A_QUITTER)) menu_part(N_R, MENU_OPTIONS, B_RETOUR); else if (m & A_OK && A_OUVRIR(c)) menu_part(c, c == R_EFFACER ? MENU_QUESTION : MENU_BLANC, B_OK);   // as in the real one, OK does nothing on a line with a value
        if ((r = menu_parti()) >= 0) {
            if (r == N_R) { sauvegarde_ecrire(); return; }
            if (r == R_EFFACER) { if (menu_question("Erase all the records?", NULL, NULL)) { memset(s_.marques, 0, sizeof s_.marques); memset(s_.chambre.generique, 0, sizeof s_.chambre.generique); s_.parties = s_.notes = s_.boutique.tout = 0; memset(s_.suite.reussites, 0, sizeof s_.suite.reussites); memset(s_.suite.jouees, 0, sizeof s_.suite.jouees); dlc_oublier(); } menu_retour(); }
            else { if (r == R_MANETTES) page_manettes(); else if (r == R_TOUCHES) changer_touches(manette.active); else page_taille(); hote_vie(); menu_arrive(1); }
            DIRE("page options\n"); continue;
        }
        if (v && !A_OUVRIR(c) && (v > 0 ? val[c] < haut[c] : val[c] > bas[c])) {                         // at the end of a setting nothing happens, and nothing is heard
            int avant = c == R_MUSIQUE ? s_.son_musique : c == R_MENUS ? SON_MENUS : c == R_BRUITS ? s_.son_bruits : s_.calage, n = avant + (c == R_CALAGE ? 5 * v : v), z = c == R_CALAGE ? 200 : 10; n = n > z ? z : n < (z > 10 ? -z : 0) ? z > 10 ? -z : 0 : n;
            if (c == R_MUSIQUE) { s_.libre = SON_MENUS + 1; s_.son_musique = n; } else if (c == R_MENUS) s_.libre = n + 1; else if (c == R_BRUITS) s_.son_bruits = n; else if (c == R_CALAGE) s_.calage = n; else if (c == R_FORMES) s_.formes = s_.formes == 2 ? 0 : 2; else if (c == R_FILM) s_.sans_film ^= 1; else s_.boutique.verrou ^= 1;
            if (c == R_MENUS) musique_volume(V_MENUS); if (c > R_CALAGE || n != avant) son_bruit(B_CURSEUR);
        }
        page("Options"); montrer_points(); hote_attendre(); opacite(vu_liste);
        LISTE(i, N_R, vu) {
            f32 y, t; if (!rang_ligne(i, vu, &y, &t)) continue; u32 k = blanc_ligne(t, i == c); ligne(y, t, i == c, A_OUVRIR(i) ? 6 * strlen(l[i].nom) : 132); if (i == c) y--; ecrire(0, 46 - (i == c), y, 12, 0, k, "%s", l[i].nom); icone_ligne(i == c, l[i].g, 120, l[i].p, 72, y + (i == c), t); if (A_OUVRIR(i)) continue;
            char w[24]; if (i <= R_BRUITS) snprintf(w, sizeof w, "%d", i == R_BRUITS ? s_.son_bruits : i == R_MENUS ? SON_MENUS : s_.son_musique); else if (i == R_CALAGE) snprintf(w, sizeof w, "%+d ms", s_.calage); else strcpy(w, i == R_FORMES ? s_.formes == 2 ? "Buttons" : "Game" : i == R_FILM ? s_.sans_film ? "Off" : "On" : s_.boutique.verrou ? "Unlock" : "Open");
            f32 g = ecrire(0, 178, y, 12, 2, k, "%s", w); k = 0xFFFFFF00 | (int)(255 * t); poser(&cadres, val[i] < haut[i] ? 136 : 148, 212, 12, 13, 189, y, 12, 13, k); poser(&cadres, val[i] > bas[i] ? 136 : 148, 212, 12, 13, g > 18 ? 173 - g : 155, y, -12, 13, k);   // a grey arrow at the end of the setting
        }
        bouts(c > 0, c < N_R - 1); opacite(1); texte_aide(l[c].texte); if (c == R_FORMES) { opacite(vu_boite); for (int i = 0; i < 4; i++) dessiner_note(i, 0, 330 + i * 28, 166, 22); opacite(1); }
        if (sauvegarde_erreur) ecrire(0, 300, 236, 9, 0, 0xFFD040FF, "Saving does not work here (%d).", sauvegarde_erreur); aide(A_OUVRIR(c) ? a1 : a, 3); montrer();
    }
}
// --- Character Select: who lives in the menus, then the module -------------------------------------------------------------------------
static int part_modules(int p)                           // how many of the costumes are theirs, per cent; p: of one character, or -1
{
    int n = 0, t = 0; for (u32 i = 0; i < n_modules; i++) if (p < 0 || modules[i].perso == p) { t++; n += libre(i); } return t ? n * 100 / t : 0;
}
static void cote_persos(int module)                      // on the right: the singers of the song or the picture of a module, then the medal of the one in front; the third button hides all this
{
    s32 q[2]; conv.cote += conv.info ? conv.cote < 1 ? 1 / 12.f : 0 : conv.cote > 0 ? -1 / 12.f : 0; opacite(vu_boite * dans_un(conv.cote));
    if (conv.chanson >= 0) { qui_vite(conv.chanson, q); coin(&medailles, 340, 0, 172, 128, 293, 64, 0xFFFFFFFF); for (int k = 0; k < 2; k++) if (q[k] >= 0) { int p = perso_de[q[k] & 7]; coin(&medailles, 230 + 24 * (p & 3), 12 + 24 * (p >> 2), 24, 24, 316, 97 + 33 * k, 0xFFFFFFFF); ecrire(0, 352, 109 + 33 * k, 12, 0, 0xFFFFFFFF, "%s", noms_persos[p]); } }
    else if (module >= 0) { coin(&home_img, 369, 0, 105, 109, 329, 41, 0xFFFFFFFF); if (libre(module)) vignette_module(module, 376, 91, 64, 0xFFFFFFFF); else coin(&medailles, 32, 64, 64, 64, 344, 59, 0xFFFFFFFF); }
    if (duo.n > 1) { int start = touche_de(manette.active, A_PAUSE) == T_GC_START; coin(&medailles, duo.actif ? 164 : 100, 72, 64, 56, 412, 196, 0xFFFFFFFF); coin(&medailles, start ? 228 : 128, start ? 118 : 40, 28, 10, 395, 241, 0xFFFFFFFF); }
    opacite(1);
}
static void boutons_persos(u32 m)                        // the buttons of both pages
{
    if (m & A_ECOUTER) { conv.info ^= 1; son_bruit(B_OK); } if (m & A_PAUSE && duo.n > 1) { duo.actif ^= 1; tour_remettre(); son_bruit(B_OK); DIRE("character %d in front\n", duo.actif); }
}
static void titre_persos(const char *t) { if (vu_liste <= 0) return; if (conv.chanson < 0) { sous_titre_jeu(t); return; } const Chanson *c = &chansons[conv.chanson]; bande_titre(c->x1 - c->x0 - 1, 25); if (vu_sous) titre_chanson(conv.chanson, 36, 29, 300, 0, 0xFFFFFFFF); }
static void musique_persos(void) { son_musique(NULL); son_musique(conv.chanson < 0 ? "m_home.adx" : "m_menu.adx"); }   // from its start
static void garder(int k)
{
    int q = atoi(duo.c[k]) + 1, n = atoi(duo.c[k] + 3); if (k) { s_.accueil.perso2 = q; s_.accueil.module2 = n; } else { s_.accueil.perso = q; s_.accueil.module = n; } if (q <= PERSOS) s_.chambre.reserve[9 + q] = n + 1;   // kept for their visits in the DIVA Room
    char w[8]; mon_perso(w, 1); if (duo.n < 2 && !strcmp(w, duo.c[0])) { s_.accueil.perso2 = strcmp(w, PREMIERS[2]) ? 3 : 1; s_.accueil.module2 = 0; }   // the other one is never the same: Len comes, or Miku for him, as in extend
}
static int porte_par(int i, int k) { char w[8]; snprintf(w, sizeof w, "%02d_%03d", modules[i].perso, modules[i].numero); return k < duo.n && !strcmp(w, duo.c[k]); }   // this one of the two wears it
static int porte(int i)                                  // one of the two wears it
{
    char w[8]; snprintf(w, sizeof w, "%02d_%03d", modules[i].perso, modules[i].numero); if (conv.place && conv.pas < 3) return 0;
    for (int k = 0; k < duo.n; k++) if (!strcmp(w, conv.mue && k == duo.actif ? conv.neuf : duo.c[k])) return 1; return 0;
}
static int neuf_module(int i)                            // theirs, and its line was never chosen here: the sign NEW. The nine first costumes have no place in the shop: a mark for each character, in the save
{
    if (!s_.boutique.verrou || s_.boutique.tout) return 0; const Article *a = boutique_article(G_MODULES, CLE_MODULE(modules[i].perso, modules[i].numero)); return a ? boutique_frais(a) : !s_.suite.libre[9 + modules[i].perso];
}
static void module_vu(int i) { if (i < 0 || !neuf_module(i)) return; const Article *a = boutique_article(G_MODULES, CLE_MODULE(modules[i].perso, modules[i].numero)); if (a) boutique_regarder(a); else s_.suite.libre[9 + modules[i].perso] = 128; }
static void convert_image(void)                          // a whole image of the page, drawn also while a costume is read
{
    static const Aide a1[] = {{15, "Move"}, {A_ECOUTER, "Information"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}, a2[] = {{15, "Move"}, {A_ECOUTER, "Information"}, {A_AUTRE, "Swap"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int k = duo.actif, i = conv_m[conv.c]; f32 s = temps_menus(), e = conv.place ? s - conv.place + .04f : 0, u = conv.mue ? s - conv.mue : 0;
    en_pied = e > .1f; duo.cache = u > 2.7f && conv.pas < 5 ? 1 << k : 0; duo.voile[0] = duo.voile[1] = 0;
    if (e > 0) {                                         // the one in front turns white in the column and the other one comes out of it; so does the one behind, under the dark glass
        f32 b = e < 1.3f ? (e - .35f) / .25f : (1.9f - e) / .65f, g = e < 1.3f ? (e - .2f) / .4f : (2.85f - e) / .65f; duo.voile[k] = 0xFFFFFF00 | (int)(255 * entre(1000 * b, 0, 1000)); duo.voile[!k] = 0xFFFFFF00 | (int)(255 * entre(1000 * g, 0, 1000)); if (e > .65f && e < 1.33f) duo.cache |= 1 << k; if (e > .65f && e < 2.2f) duo.cache |= 1 << !k;
    }
    f32 h = conv.habit ? u : 0; int la_ = h >= 1.233f && duo.p[k];   // another costume of the same character: all white, away in the cloud, white again, then herself
    if (h > 0) { u = 0; en_pied = 1; duo.cache = h > .55f && !la_ ? 1 << k : 0; duo.voile[k] = 0xFFFFFF00 | (int)(255 * entre(1000 * (la_ ? (1.8f - h) / .65f : (h - .25f) / .25f), 0, 1000)); }
    page_avec("Module Convert", 2); if (conv.chanson < 0) vitre(vu_boite * dans_un(conv.cote)); titre_persos(noms_persos[conv.p]); montrer_points(); if (vu_liste > 0) montrer_accompli(part_modules(conv.p)); hote_attendre();
    if (e > 0 || u > 0 || h > 0) { camera_menus(0, 0); if (e > 0) colonne(0, e); if (h > 0) effet_module(la_ ? 2 : h < .5f ? 0 : 1, la_ ? h - 1.233f : h < .5f ? h : fmodf(h - .5f, 1.333f), NULL); if (u > 0) { effet_module(4, u - ANNEAU_G, NULL); effet_module(3, u - ANNEAU_D, NULL); } scene_transparents(1); a_plat(); }
    opacite(vu_liste);
    LISTE(j, conv.n, conv.vu) {
        f32 y, t; if (!rang_ligne(j, conv.vu, &y, &t)) continue; const Article *art = boutique_article(G_MODULES, CLE_MODULE(conv.p, modules[conv_m[j]].numero)); int la = libre(conv_m[j]); nom_ligne(y, t, j == conv.c, !la ? FERME : art && art->nom[0] ? art->nom : j ? "Module" : originaux[conv.p]);
        if (j == conv.c) icone_ligne(1, la ? 0 : 40, 80, 0, 0, y, 1); else coin(&sombres, la ? 24 * (conv.p > 3 && conv.p < 8 ? conv.p ^ 1 : conv.p) : 216, 24, 24, 24, 10, y - 12, 0xFFFFFF00 | (int)(255 * t)); if (porte(conv_m[j])) coin(&petits, 0, 90, 20, 8, 46, y - 15, blanc_ligne(t, j == conv.c)); else if (la && neuf_module(conv_m[j])) coin(&petits, 0, 82, 20, 8, 46, y - 15, blanc_ligne(t, j == conv.c));
    }
    bouts(conv.c > 0, conv.c < conv.n - 1); opacite(1); cote_persos(i);
    static u64 set_d; if (!conv.essai) set_d = gettime();
    if (conv.essai) { const int y = conv.chanson < 0 ? 146 : 176; opacite(vu_boite); coin(&home_img, 260, 214, 52, 21, 351, y, 0xFFFFFFFF); coin(&home_img, 260, 235, 52, 21, 351, y, battement(set_d)); coin(&home_img, 208, 235, 52, 21, 351, y, 0xFFFFFFFF); opacite(1); }   // under the picture of the module, or under the names
    if (duo.n > 1) aide(a2, 5); else aide(a1, 4); montrer();
}
static void muer(void)                                   // the old one greets and jumps into a ring of light on the left, the new one jumps out of another one on the right. Times measured on a film of the PSP, in seconds since the button
{
    static const f32 q[6] = {0, 1.69f, 2.7f, 3.61f, 3.69f, 5.5f}; int k = duo.actif; f32 t = temps_menus(); if (t - conv.mue < q[conv.pas]) return;
    switch (conv.pas++) {
    case 0: if (conv.saut) { perso_danser(duo.p[k], conv.saut, 0, 0); duo.debut[k] = t; } break;
    case 1: son_bruit(B_ANNEAU); break;                  // B_ANNEAU2 is the same sound after 1.7 seconds of silence: together they were heard four times
    case 2: pendant = convert_image; duo_mettre(k, conv.neuf); pendant = NULL; if ((t = temps_menus() - conv.mue - q[3]) > 0) conv.mue += t; break;   // a slow disc: the scene stays empty
    case 3: son_bruit(B_ANNEAU); musique_persos(); break;
    case 4: if (duo.vie[k] && duo.p[k]) { vivre(duo.p[k], duo.vie[k], H_ARRIVE); duo.debut[k] = t; duo.fin[k] = t + 2.3f; } break;
    case 5: GX_DrawDone(); free(conv.saut); conv.saut = NULL; conv.mue = 0; garder(k); DIRE("module %s\n", duo.c[k]);
    }
}
static void rhabiller(void)                              // another costume of the same character: a cloud of light where she stands, and the new one comes out of it. Times measured on a film of 2nd, in seconds since the button
{
    static const f32 q[3] = {.6f, 1.233f, 1.95f}; int k = duo.actif; f32 t = temps_menus(); if (t - conv.mue < q[conv.pas]) return;
    switch (conv.pas++) {
    case 0: pendant = convert_image; duo_mettre(k, conv.neuf); pendant = NULL; if ((t = temps_menus() - conv.mue - q[1]) > 0) conv.mue += t; break;   // a slow disc: the cloud stays
    case 1: son_bruit(B_TENUE); musique_persos(); break;
    case 2: GX_DrawDone(); conv.mue = 0; conv.habit = en_pied = 0; garder(k); DIRE("module %s\n", duo.c[k]);
    }
}
static void echanger(void)                               // the two take the place of each other: the medals go with the places, nobody has to be read again
{
    static const f32 q[6] = {.06f, .15f, 1, 1.33f, 2.2f, 2.94f}; f32 t = temps_menus() - conv.place; if (t < q[conv.pas]) return;
    switch (conv.pas++) {
    case 0: son_bruit(B_ECHANGE); break;
    case 1: musique_baisser(1); break;
    case 2: { Perso *p = duo.p[0]; u8 *v = duo.vie[0]; f32 d = duo.debut[0], f = duo.fin[0]; char c[8]; strcpy(c, duo.c[0]); duo.p[0] = duo.p[1]; duo.vie[0] = duo.vie[1]; duo.debut[0] = duo.debut[1]; duo.fin[0] = duo.fin[1]; strcpy(duo.c[0], duo.c[1]); duo.p[1] = p; duo.vie[1] = v; duo.debut[1] = d; duo.fin[1] = f; strcpy(duo.c[1], c); garder(0); garder(1); DIRE("swapped: %s, %s\n", duo.c[0], duo.c[1]); } break;
    case 3: son_bruit(B_COLONNE); break;
    case 4: son_bruit(B_COLONNE); musique_persos(); break;
    case 5: conv.place = 0; en_pied = 0;
    }
}
static int neuf_perso(int p) { for (u32 i = 0; i < n_modules; i++) if (modules[i].perso == p && neuf_module(i)) return 1; return 0; }
static void convert_lignes(int p)
{
    conv.p = p; conv.n = 0; for (u32 i = 0; i < n_modules; i++) if (modules[i].perso == p && !boutique_article(G_MODULES, CLE_MODULE(p, modules[i].numero))) conv_m[conv.n++] = i;
    for (int k = 0; k < n_articles; k++) if (articles[k].genre == G_MODULES && articles[k].cle >> 7 == p) for (u32 i = 0; i < n_modules && conv.n < N_ELEMENTS(conv_m); i++) if (modules[i].perso == p && modules[i].numero == (articles[k].cle & 127)) conv_m[conv.n++] = i;
}
static void page_convert(int p)                          // the modules of one character, for the one in front
{
    int j = module_de(duo.c[duo.actif]); convert_lignes(p); conv.c = 0; for (int k = 0; k < conv.n; k++) if (conv_m[k] == j) conv.c = k; conv.vu = conv.c; conv.essai = 0; conv.info = 1; conv.cote = 1; DIRE("page convert %d\n", p); menu_arrive(1);
    for (;;) {
        int libre_ = !conv.mue && !conv.place; debut_perso(libre_); if (!libre_) manette.menu = manette.b = 0; u32 m = menu_boutons(0);
        if (conv.essai) {                                // the small blue SET waits
            if (m & A_OK) { char f[16]; snprintf(f, sizeof f, "k%02d.dan", atoi(duo.c[duo.actif])); snprintf(conv.neuf, sizeof conv.neuf, "%02d_%03d", p, modules[conv_m[conv.c]].numero); son_bruit(B_OK); conv.essai = conv.pas = 0; if (!porte_par(conv_m[conv.c], duo.actif)) { conv.mue = temps_menus(); musique_baisser(1); if ((conv.habit = atoi(duo.c[duo.actif]) == p)) son_bruit(B_HABIT); else { pendant = convert_image; conv.saut = charger(f, NULL); pendant = NULL; } } }
            else if (m & (A_RETOUR | A_QUITTER)) { conv.essai = 0; son_bruit(B_RETOUR); }
        } else {
            conv.c = ligne_choisie(conv.c, conv.n); int i = conv_m[conv.c]; if (m & (A_RETOUR | A_QUITTER)) menu_part(0, MENU_PAGE, B_RETOUR);
            else if (m & A_OK) { if (!libre(i) || porte_par(i, !duo.actif)) son_bruit(B_REFUS); else { module_vu(i); conv.essai = conv.info = 1; conv.cote = 1; son_bruit(B_OK); } }   // refused: closed, or the other one wears it
            else if (m & A_AUTRE && duo.n > 1) { son_bruit(B_OK); conv.place = temps_menus(); conv.pas = 0; conv.info = 1; conv.cote = 1; } else boutons_persos(m);
        }
        glisser(&conv.vu, conv.c); if (menu_parti() >= 0) return; if (conv.mue) { if (conv.habit) rhabiller(); else muer(); } if (conv.place) echanger(); convert_image();
    }
}
static void page_persos(int i)                           // the two characters of the player, from Home (-1) or for the song i: they are the same. It comes out of white and ends behind a white
{
    static const Aide a[] = {{15, "Move"}, {A_ECOUTER, "Information"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; char w[8]; s32 q[2] = {0, 0}; if (i >= 0) qui_vite(i, q); musique_baisser(1); conv.chanson = i; conv.info = 1; conv.cote = 1; conv.mue = conv.place = 0; if (i < 0) DIRE("page home\n"); else DIRE("page song modules\n");
    duo.n = 1 + (q[1] >= 0); duo.actif = duo.cache = 0; duo.u = 0; for (int k = 0; k < duo.n; k++) { mon_perso(w, k); duo_mettre(k, w); module_vu(module_de(w)); } derriere = duo_derriere; effets_ouvrir(); musique_persos(); int c = atoi(duo.c[0]), r; f32 vu = c; menu_arrive(1);
    for (;;) {
        debut_perso(1); u32 m = menu_boutons(0); c = ligne_choisie(c, PERSOS); glisser(&vu, c); if (m & (A_RETOUR | A_QUITTER)) menu_part(0, MENU_BLANC, B_RETOUR); else if (m & A_OK) menu_part(1, MENU_PAGE, B_OK); else boutons_persos(m);
        if ((r = menu_parti()) >= 0) { if (!r) break; page_convert(c); conv.info = 1; conv.cote = 1; DIRE("page characters\n"); menu_arrive(1); continue; }
        page_avec("Character Select", 2); if (i >= 0) titre_persos(NULL); montrer_points(); if (vu_liste > 0) montrer_accompli(part_modules(-1)); hote_attendre(); opacite(vu_liste);
        LISTE(j, PERSOS, vu) { f32 y, t; if (!rang_ligne(j, vu, &y, &t)) continue; nom_ligne(y, t, j == c, noms_persos[j]); icone_ligne(j == c, 0, 80, 24 * (j > 3 && j < 8 ? j ^ 1 : j), 24, y, t); if (neuf_perso(j)) coin(&petits, 0, 82, 20, 8, 46, y - 15, 0xFFFFFF00 | (int)(255 * t)); }
        bouts(c > 0, c < PERSOS - 1); opacite(1); cote_persos(-1); aide(a, 4); montrer();
    }
    u64 d = gettime(); effets_fermer(); duo_donner(); duo_fermer(); sauvegarde_ecrire(); hote_vie(); while (secondes(d) < .13f) { VIDEO_WaitVSync(); musique_remplir(); }   // ten images of white, whether the character has changed or not (extend)
}
// --- shop, as in extend: a group, its shelves one after the other, the thing and its condition on the right ------------------------------
static void image_article(const Article *a, Image *im, f32 x, f32 y, f32 k)
{
    int la = boutique_montree(a); if (la && a->genre == G_MODULES) { char f[8]; snprintf(f, sizeof f, "%02d_%03d", a->cle >> 7, a->cle & 127); int i = module_de(f); if (i >= 0) vignette_module(i, x, y, 64 * k, 0xFFFFFFFF); }
    else { int i = !la ? 206 : a->genre == G_AIDES ? a->cle >= O2_AIDE ? 209 : a->cle < O_COOL_FINE ? 207 : 208 : a->cle; if (la && a->genre == G_STYLES) for (int j = 0; j < n_articles; j++) i += articles[j].genre == G_OBJETS; poser(im, i % 16 * 64, i / 16 * 64, 64, 64, x, y, 64 * k, 64 * k, 0xFFFFFFFF); }
}
static void au_milieu(f32 y, const char *f, ...) { char b[64]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); ecrire(0, 366, y, 12, 1, 0xFFFFFFFF, "%s", b); }   // a line of the box on the right
static void titre_condition(int i, f32 y)                // the name of a song in the box; what follows it goes on a line of its own, as there: where these four are cut, in dots
{
    static const struct { u8 n, a, de; } q[4] = {{70, 48, 54}, {78, 30, 36}, {82, 126, 126}, {96, 96, 102}}; Chanson *s = &chansons[i]; int k = 0; while (k < 4 && q[k].n != s->numero) k++; if (k == 4) { titre_chanson(i, 366, y, 164, 1, 0xFFFFFFFF); return; }
    const u16 a = s->x0, b = s->x1; s->x1 = a + q[k].a + 1; titre_chanson(i, 366, y, 164, 1, 0xFFFFFFFF); s->x0 = a + q[k].de; s->x1 = b; titre_chanson(i, 366, y + 18, 164, 1, 0xFFFFFFFF); s->x0 = a;
}
void condition(const Article *a)
{
    int q = a->chansons[0], n = 0; const char *l = noms_niveaux[a->niveau & 3];
    if (a->genre == G_AIDES) { char b[32]; int k = 0; for (const char *t = textes_objets[a->cle]; *t; k++) { n = strcspn(t, "\n"); snprintf(b, sizeof b, "%.*s", n, t); au_milieu(156 + 18 * k, "%s", b); t += n + (t[n] != 0); } return; }
    switch (a->condition) {
    case C_RIEN: au_milieu(156, "Starting room item"); break;
    case C_REPRISE: au_milieu(156, "Bonus for carrying"); au_milieu(174, "over the 2nd data"); break;
    case C_CERTAINES: au_milieu(156, "Certain songs"); au_milieu(192, "Clear on %s", l); break;
    case C_CHANSONS:
        while (n < 4 && a->chansons[n]) n++; au_milieu(n > 3 ? 197 : 192, n > 1 ? "Clear all of these on %s" : "Clear on %s", l);   // the songs first, then the level, as there
        for (int k = 0; k < n; k++) { int i = 0; while (i < n_chansons && (int)chansons[i].numero != a->chansons[k]) i++; f32 y = n > 1 ? 150 + k * 12 : 156; if (i < n_chansons && n < 2) titre_condition(i, y); else if (i < n_chansons) titre_chanson(i, 366, y, 164, 1, 0xFFFFFFFF); else au_milieu(y, "Song %d", a->chansons[k]); }
        break;
    case C_TOUTES: au_milieu(156, "All the songs of extend"); au_milieu(192, "Clear on %s", l); break;
    case C_JOUEE: au_milieu(156, "Play 20 times with"); au_milieu(192, "%s%s", noms_persos[q], q == 1 ? " or Len" : ""); break;
    default: au_milieu(156, "PERFECT any song on EXTREME"); au_milieu(174, "or play 100 times with Miku");
    }
}
enum { N_GROUPES = 4 }; static const struct { const char *nom; u8 a, b; } groupes_[N_GROUPES] = {{"Modules", 0, 8}, {"Rooms", 9, 10}, {"Room items", 11, 13}, {"Help items", 14, 15}}; static const Article *rayon_la;   // what the list of the shop shows: a shelf, or NULL for its groups
static void ligne_boutique(int i, f32 y, int choisie)
{
    u32 c = choisie ? 0xFFFFFFFF : 0xFFFFFF80; const Article *a = rayon_la + i; if (!rayon_la) { ecrire(0, 31, y, 12, 0, c, "%s", groupes_[i].nom); return; }
    if (!boutique_montree(a)) { ecrire(0, 31, y, 12, 0, c, FERME); return; }
    ecrire(0, a->nom[0] == '[' ? 36.5f : 31, y, 12, 0, c, "%s", a->nom); ecrire(0, 217, y, 12, 2, c, "%d", a->prix); if (s_.boutique.verrou && boutique_nouveau(a)) coin(&petits, 0, 82, 20, 8, 17, y - 7, c);
}
static void page_boutique(void)                          // ends on a loading picture
{
    enum { LIG = 7 }; static const char *const r_[7] = {"DIVA Rooms", "Room themes", "Room items (Floor)", "Room items (Shelf)", "Room items (Wall)", "Help items", "Help items (2nd)"}, *const m_[PERSOS] = {"Modules (Miku)", "Modules (Rin)", "Modules (Len)", "Modules (Luka)", "Modules (KAITO)", "Modules (MEIKO)", "Modules (Neru)", "Modules (Haku)", "Modules (Sakine)"};
    static const Aide a0[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}, a1[] = {{15, "Move"}, {A_AVANT, ""}, {A_APRES, "Switch"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}};
    Image im = {.l = 0}; int g = -1, vers = -1, pas = 0, c0 = 0, rayon = 0, i = 0, h = 0, debut = 0, n = 0, demande = 0; u8 ou[16][2]; const char *rouge = NULL; u64 d = 0, neuf = 0;   // pas: images since it goes from the groups to a shelf or back; ou: the line of each shelf, and the first one that is seen
    if (image(&im, "boutique.tex")) { DIRE("shop: no data\n"); menu_perdu("The shop cannot be read."); return; } attente_tenir(2.6f); son_sortie("m_shop.adx", 0); DIRE("page shop\n");
#define RAYON(k) do { rayon = k; debut = 0; while (articles[debut].rayon != rayon) debut++; n = 0; while (debut + n < n_articles && articles[debut + n].rayon == rayon) n++; i = ou[rayon][0]; h = ou[rayon][1]; neuf = gettime(); DIRE("shop: shelf %d, %d things\n", rayon, n); } while (0)
    if (s_.boutique.verrou && boutique_annoncer() > 0) { page_avec("Shop", 1); montrer_points(); message("New things", "are on sale.", "", ""); } menu_arrive(0);
    for (;;) {
        menu_image(); if (pas) manette.menu = manette.b = 0; u32 m = manette.menu; const Article *a = g < 0 ? NULL : &articles[debut + i];
        if (menu_parti() >= 0) { if (menu_question("Leave the shop and go back to Home?", NULL, "")) break; c0 = 0; menu_retour(); continue; }
        if (pas) {                                       // the list goes, the other one comes, then what is on its right
            pas += pas60; vu_liste = pas < 14 ? 1 - entre(pas, 1, 11) : entre(pas, 19, 27); vu_boite = pas >= 37; if (PASSE(pas, 14) && (g = vers) >= 0) { memset(ou, 0, sizeof ou); RAYON(groupes_[g].a); a = &articles[debut + i]; } if (pas >= 37) { pas = 0; neuf = gettime(); }
        } else if (demande) { if (m & A_OK) { demande = 0; if (boutique_acheter(a)) son_bruit(B_ACHAT); } else if (m & (A_RETOUR | A_QUITTER)) { demande = 0; son_bruit(B_RETOUR); } }
        else if (g < 0) {
            int v = c0; c0 = menu_bouger(c0, N_GROUPES, A_HAUT, A_BAS); if (m & A_DROITE) c0 = N_GROUPES - 1; if (m & A_GAUCHE) c0 = 0; if (c0 != v && m & (A_DROITE | A_GAUCHE)) son_bruit(B_CURSEUR);
            if (m & (A_RETOUR | A_QUITTER)) menu_part(0, MENU_CLAIR, B_RETOUR); else if (m & A_OK) { son_bruit(B_OK); vers = c0; pas = 1; }
        } else {
            int avant = i, v = (m & A_APRES && rayon < groupes_[g].b) - (m & A_AVANT && rayon > groupes_[g].a); i = menu_bouger(i, n, A_HAUT, A_BAS); if (m & A_DROITE) { i += LIG; h += LIG; } if (m & A_GAUCHE) { i -= LIG; h -= LIG; } i = i < 0 ? 0 : i >= n ? n - 1 : i;
            if (i != avant) { if (m & (A_DROITE | A_GAUCHE)) son_bruit(B_CURSEUR); rouge = NULL; neuf = gettime(); a = &articles[debut + i]; } if (i < h) h = i; if (i >= h + LIG) h = i - LIG + 1; if (h > n - LIG) h = n - LIG; if (h < 0) h = 0;
            if (v) { ou[rayon][0] = i; ou[rayon][1] = h; RAYON(rayon + v); son_bruit(B_PAGE); rouge = NULL; continue; }
            if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); vers = -1; pas = 1; rouge = NULL; }
            else if (m & A_OK) { rouge = NULL; if (boutique_montree(a) && s_.boutique.verrou && !boutique_connu(a->genre, a->cle)) boutique_regarder(a); if (!boutique_montree(a)) bruit(B_REFUS, 2 * V_BRUITS); else if (!s_.boutique.verrou || boutique_nombre(a->genre, a->cle) >= boutique_max(a)) rouge = "You cannot have more."; else if (s_.boutique.points < a->prix) rouge = "Not enough DIVA points."; else { demande = 1; son_bruit(B_OK); DIRE("shop: buy %s?\n", a->nom); } if (rouge) { d = gettime(); son_bruit(B_IMPOSSIBLE); } }
        }
        page_avec("Shop", 1); montrer_points(); opacite(vu_liste); rayon_la = g < 0 ? NULL : &articles[debut]; Liste q = {g < 0 ? N_GROUPES : n, g < 0 ? c0 : i, g < 0 ? 0 : h};
        opacite(vu_boite);                               // the box first: its picture goes a little over the bar of the list, that stays bright on it
        if (a && vu_boite > 0) {
            coin(&vitrine, 186, 0, 258, 236, 233, 23, 0xFFFFFFFF); coin(&vitrine, 0, 0, 186, 218, 274, 17, 0xFFFFFFFF); f32 k = .6f + 2 * secondes(neuf); image_article(a, &im, 366, 79, k < 1 ? k : 1); if (rouge && secondes(d) > 1) rouge = NULL; ombre_texte = 0;
            if (rouge) ecrire(0, 366, *rouge == 'Y' ? 174 : 180.5f, 12, 1, 0xF01860FF, "%s", rouge); else if (demande) { au_milieu(156, "Buy"); au_milieu(174, "%s?", a->nom); touche(touche_de(manette.active, A_OK), 318, 197, 16); ecrire(0, 330, 197, 12, 0, 0xFFFFFFFF, "Yes"); touche(touche_de(manette.active, A_RETOUR), 382, 197, 16); ecrire(0, 394, 197, 12, 0, 0xFFFFFFFF, "No"); }
            else if (!boutique_montree(a)) { for (int k = 0; k < 3; k++) au_milieu(156 + 18 * k, FERME); au_milieu(214, "Owned - / -"); }
            else { condition(a); int z = boutique_max(a), q = s_.boutique.verrou ? boutique_nombre(a->genre, a->cle) : z; ecrire(0, 366, 214, 12, 1, q >= z ? 0xF01860FF : 0xFFFFFFFF, "Owned %d / %d", q, z); } ombre_texte = 1;
        }
        opacite(vu_liste); if (g < 0) liste_dessiner(&q, 61.5f, 206, 6, "Categories", 0, ligne_boutique); else liste_dessiner(&q, 52.5f, 254, LIG, rayon < PERSOS ? m_[rayon] : r_[rayon - 9], (rayon > groupes_[g].a) | (rayon < groupes_[g].b) << 1, ligne_boutique);
        opacite(1); if (g < 0 || groupes_[g].a == groupes_[g].b) aide(a0, 3); else aide(a1, 5); montrer();
    }
#undef RAYON
    menu_chargement(); sauvegarde_ecrire(); image_rendre(&im);
}
// --- the main menu, as the Home of extend: the list goes past the chosen line ---------------------------------------------------------
static void page_extras(void)                            // what the real Home does not have: the galleries of the room without going there, the modules, the help
{
    enum { CLIPS, MODULES, MUSIQUE, IMAGES, APPRENDRE, N_E };
    static const struct { const char *nom, *texte; u8 x, y, sx, sy; } l[N_E] = {{"PV Gallery", "Watch the shows\nwithout the notes.", 120, 120, 72, 72}, {"Modules", "Look at all the\ncostumes.", 0, 80, 0, 24}, {"Music Box", "Listen to the songs.", 0, 120, 0, 72},
        {"Visual Library", "The pictures and the\nmovies of both games.", 160, 120, 96, 72}, {"How to Play", "The rules, with your\ncontroller.", 40, 40, 168, 0}}; static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int c = 0, r; f32 vu = 0; DIRE("page extras\n"); menu_arrive(1);
    for (;;) {
        debut_perso(1); u32 m = manette.menu; c = ligne_choisie(c, N_E); glisser(&vu, c); if (m & (A_RETOUR | A_QUITTER)) menu_part(N_E, MENU_PAGE, B_RETOUR); else if (m & A_OK) menu_part(c, MENU_BLANC, B_OK);
        if ((r = menu_parti()) >= 0) {
            if (r == N_E) return; if (r == CLIPS) page_clips(); else if (r == MODULES) page_modules(NULL); else if (r == MUSIQUE) page_musique(); else if (r == IMAGES) page_images(); else page_apprendre();
            tour_remettre(); hote_vie(); attente_tenir(1.6f); son_musique("m_home.adx"); menu_arrive(1); DIRE("page extras\n"); continue;
        }
        page("Extras"); montrer_points(); hote_attendre(); opacite(vu_liste);
        LISTE(i, N_E, vu) { f32 y, t; if (!rang_ligne(i, vu, &y, &t)) continue; nom_ligne(y, t, i == c, l[i].nom); icone_ligne(i == c, l[i].x, l[i].y, l[i].sx, l[i].sy, y, t); } bouts(c > 0, c < N_E - 1); opacite(1); texte_aide(l[c].texte); aide(a, 3); montrer();
    }
}
int page_accueil(void)                                   // -1: back to the title, all white
{
    enum { JEU, PERSO, SALLE, BOUTIQUE, MARQUES, EDITION, EXTRAS, REGLAGES, SAUVER, SORTIR, N_PAGES };
    static const struct { const char *nom, *texte; u8 x, y, sx, sy, va; } e[N_PAGES] = {{"Rhythm Game", "Play the songs of\n2nd and extend.", 0, 0, 0, 0, MENU_PAGE}, {"Character Select", "Change the look of\nyour characters.", 40, 0, 24, 0, MENU_BLANC}, {"DIVA Room", "Visit a room, its\nfurniture and its\nactivities.", 80, 0, 48, 0, MENU_PAGE}, {"Shop", "Modules, rooms and\nitems for the points\nyou earn.", 80, 40, 192, 0, MENU_QUESTION}, {"Play Record", "Your scores and\nyour ranks.", 0, 40, 144, 0, MENU_QUESTION}, {"Edit", "Create, play and\nwatch your own\nrhythm games.", 120, 0, 72, 0, MENU_PAGE},
        {"Extras", "PV Gallery, Modules,\nMusic Box, Visual\nLibrary and help.", 160, 120, 96, 72, MENU_PAGE}, {"Options", "Controllers, timing\nand sound.", 200, 0, 120, 0, MENU_PAGE}, {"Save", "Keep your scores and\nyour settings now.", 160, 0, 96, 0, MENU_QUESTION}, {"Title Screen", "Back to the title.", 120, 40, 216, 0, MENU_QUESTION}};
    static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_REMETTRE, "Reset"}, {A_STICK, "Turn / Zoom"}}, a1[] = {{15, "Move"}, {A_OK, "Choose"}, {A_AUTRE, ""}, {A_EDITER, "Reset"}, {A_AUTRE, ""}, {A_EDITER, "Hold, tilt: turn / zoom"}}; int c = 0, r, non = 0; static int dit; f32 vu = 0; tour_remettre(); for (int i = 0; i < PERSOS; i++) neuf_perso(i);   // dit: a save that fails by itself is said once, here
    for (;;) {                                           // from the title, from one of its pages, or after a no
        if (non) menu_retour(); else { hote_vie(); attente_tenir(2.6f); son_musique("m_home.adx"); menu_arrive(1); } non = 0; DIRE("page menu\n");
        while ((r = menu_parti()) < 0) {
            debut_perso(1); u32 m = manette.menu; c = ligne_choisie(c, N_PAGES); glisser(&vu, c); if (m & A_QUITTER) manette.maison = M_GAMECUBE + 1; else if (m & A_OK) menu_part(c, e[c].va, B_OK); else if (perdu_ && !voyage.genre) menu_part(N_PAGES + 1, MENU_QUESTION, B_REFUS); else if (!sauvegarde_erreur) dit = 0; else if (!dit && !voyage.genre) { dit = 1; menu_part(N_PAGES, MENU_QUESTION, B_REFUS); }
            page("Home"); montrer_points(); hote_attendre(); opacite(vu_liste);
            LISTE(i, N_PAGES, vu) { f32 y, t; if (!rang_ligne(i, vu, &y, &t)) continue; nom_ligne(y, t, i == c, e[i].nom); icone_ligne(i == c, e[i].x, e[i].y, e[i].sx, e[i].sy, y, t); }
            bouts(c > 0, c < N_PAGES - 1); opacite(1); texte_aide(e[c].texte); if (manette.active == M_WIIMOTE) aide(a1, 6); else aide(a, 4); montrer();
        }
        if (r == N_PAGES + 1) { message(perdu_, NULL, NULL, NULL); perdu_ = NULL; non = 1; continue; }
        if (r == N_PAGES) { char w[40]; snprintf(w, sizeof w, "Error %d", sauvegarde_erreur); message("The game cannot be saved.", w, NULL, NULL); non = 1; continue; }
        if (e[r].va == MENU_QUESTION) {
            static const char *const q[N_PAGES] = {[BOUTIQUE] = "Go to the shop?", [MARQUES] = "Go to the play record?", [SAUVER] = "Save the game?"}, *const adieu[3] = {"Go back to the title screen?", "What has not been saved", "will be lost."}; if (!(r == SORTIR ? question_de(adieu, 3, SANS_TITRE, NULL) : menu_question(q[r], NULL, NULL))) { non = 1; continue; }
            if (r == SAUVER) { sauvegarde_ecrire(); sauvegarde_attendre(); DIRE("save %d\n", sauvegarde_erreur); if (sauvegarde_erreur) { dit = 1; char w[40]; snprintf(w, sizeof w, "Error %d", sauvegarde_erreur); message("The game cannot be saved.", w, NULL, NULL); } else message("The game is saved.", NULL, NULL, NULL); non = 1; continue; }
            if (r == SORTIR) { vers_blanc(1); musique_couper(.12f); for (int i = IM(29); i > 0; i--) { VIDEO_WaitVSync(); musique_remplir(); } return -1; }   // white for a second and a half, with the reading of the title
            partir(); tour_remettre(); menu_chargement();   // how long the picture stays is up to the page
        }
        switch (r) {
        case JEU: page_jeu(); break; case PERSO: page_persos(-1); break; case SALLE: page_salles(); break; case BOUTIQUE: page_boutique(); break; case MARQUES: page_marques(); break; case EDITION: menu_arrive(1); edition(); break; case EXTRAS: page_extras(); break; case REGLAGES: page_reglages(); break;
        }
    }
}
