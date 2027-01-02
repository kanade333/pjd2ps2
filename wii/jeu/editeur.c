// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The level editor of extend, page by page: the start, the steps of a new creation, the timeline, one page for each of its lines, System; then Edit Play and Edit Viewing.
#include <malloc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "temps.h"
#include "boutique.h"
#include "chambre.h"
#include "creation.h"
#include "disque.h"
#include "dlc.h"
#include "menus.h"
#include "musique.h"
#include "scene.h"
enum { SONS = 44, ECART = 300 };                                                                 // sounds of the buttons on the disc; how far from the middle two characters stand
static Image ed[6]; static int cur, pas = 6, lecture, ecoute, fin_l, qui, fichier = -1, a_sauver; static f32 t_lu; static const char *dit; static u64 dit_d;
static void (*fond_)(void);                                                         // the page that is on the screen, without its help bar: what a question or a window comes over
static const u32 VIF = 0xFFFFFFFF, PALE = 0xFFFFFF80, GRIS = 0x454C55FF;
#define N(t) N_ELEMENTS(t)
static f32 secondes(u64 d) { return ticks_to_microsecs(gettime() - d) * 1e-6f; }
// As in the game, the list of a blue page goes in .17 s, the title changes at .3 s and the next list comes from .37 to .5 s; it goes too before a question. Over the show, the panel and the strip are only hidden under a question
static int part_, bleu_, de_bleu_, aide_n; static f32 vu_p, retard_; static u64 parti_d, arrive_d; static Aide aide_a[12];   // part_: it is going, or gone; vu_p: how much of it is left; retard_: from arrive_d, when the title changes
static f32 la_liste(void) { if (part_) return vu_p; f32 s = (secondes(arrive_d) - retard_ - .07f) / .13f; return s < 0 ? 0 : s > 1 ? 1 : s; }
static void image_(void)
{
    musique_remplir(); lire_manettes(); if (part_) { f32 s = secondes(parti_d); part_ = 0; arrive_d = gettime(); retard_ = de_bleu_ && s < .3f ? .3f - s : 0; } if (bleu_ && la_liste() < 1) manette.menu = manette.dir_b = 0;
}
static void aide_ici(const Aide *a, int n) { if (n > 12) n = 12; if (a != aide_a) memcpy(aide_a, a, n * sizeof *a); aide_n = n; aide(a, n); }   // the bar of the page, kept for its end
#define aide(a, n) aide_ici(a, n)
static void partir(void)
{
    if (part_) return; part_ = 1; vu_p = 0; parti_d = gettime(); de_bleu_ = bleu_; if (!bleu_) return;
    for (f32 s; (s = secondes(parti_d)) < .17f;) { vu_p = 1 - s / .17f; musique_remplir(); lire_manettes(); fond_(); aide(aide_a, aide_n); montrer(); } vu_p = 0;
}
static int borner(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int bouger(int v, int n, u32 moins, u32 plus) { int a = v; if (n < 1) return 0; if (manette.menu & plus) v = (v + 1) % n; if (manette.menu & moins) v = (v + n - 1) % n; if (v != a) son_bruit(B_CURSEUR); return v; }
static void dire(const char *t) { dit = t; dit_d = gettime(); DIRE("editor says: %s\n", t); }
static void refuser(const char *t) { son_bruit(B_REFUS); dire(t); }
static void arriver(void) { if (blanc > 0 && !attente_la()) sortir_du_blanc(0, BLANC); }   // the page of before ended all white
static void noms_voiles(void);
static void message(const char *l1, const char *l2) { partir(); demander_clair = bleu_; demander_dessus = noms_voiles; demander(fond_, 0, l1, l2, NULL); demander_clair = 0; demander_dessus = NULL; }
static int question(const char *l1, const char *l2, const char *l3) { partir(); demander_dessus = noms_voiles; int r = demander(fond_, 1, l1, l2, l3); demander_dessus = NULL; return r; }
static void changer(void) { a_sauver = 1; }
static int ouvert_; int editeur_a_sauver(void) { return ouvert_ && a_sauver; }   // for the HOME menu: something would be lost

// --- the frame of its pages -----------------------------------------------------------------------------------------
static void fond_page(void) { poser(&ed[2], 0, 237, 480, 272, 240, 136, 480, 272, VIF); }
static char av[4][96]; static int av_n, av_la;                          // the names on the screen, and whether this image has them
static void noms_voiles(void)                                         // under a question its shade darkens the page, but all the names of the title keep the same light grey (extend)
{
    f32 x = -3; for (int i = 0; av_la && i < av_n; i++) { int ici = i == av_n - 1; ecrire(0, x + (ici ? 26 : 10), 9, 12, 0, 0x868686FF, "%s", av[i]); x += 6 * strlen(av[i]) + (ici ? 35 : 14); } av_la = 0;
}
static void entete(const char *info, const char *a, const char *b, const char *c)   // the way to this page, its own name last; info: what the chosen line is for
{
    const char *l[3] = {a, b, c}; int n = c ? 3 : b ? 2 : 1; f32 x = -3; av_la = 1;
    if (!part_ && secondes(arrive_d) < retard_) { n = av_n; for (int i = 0; i < 3; i++) l[i] = av[i]; info = av[3]; dit = NULL; } else { av_n = n; for (int i = 0; i < n; i++) snprintf(av[i], sizeof *av, "%s", l[i]); snprintf(av[3], sizeof *av, "%s", info ? info : ""); }   // still the title of the page of before
    for (int i = 0; i < n; i++) {
        int ici = i == n - 1; f32 L = 6 * strlen(l[i]) + (ici ? 39 : 18); coin(&ed[0], 0, 156, 8, 18, x, 0, VIF); poser(&ed[0], 8, 156, 30, 18, x + L / 2 - 2, 9, L - 20, 18, VIF); coin(&ed[0], 38, 156, 12, 18, x + L - 12, 0, VIF);
        if (ici) coin(&ed[0], 52, 157, 14, 14, x + 8, 1, VIF); ecrire(0, x + (ici ? 26 : 10), 9, 12, 0, ici ? VIF : PALE, "%s", l[i]); x += L - 4;
    }
    if (dit && secondes(dit_d) < 3) info = dit; else dit = NULL; if (info && !info[0]) return;   // "": no line of help on this page
    rectangle(0, 20, 480, 17, 0x28303BAA); coin(&ed[0], 0, 138, 76, 17, 0, 20, VIF); if (info) ecrire(0, 90, 28, 12, 0, dit ? 0xFFE070FF : VIF, "%s", info);
}
static int ecart_cout(int v) { return v < 0 ? v - 1 : v; }            // for "cout", below: what a change takes, or gives back
static void reste(const char *quoi, int n, int cout)                                  // cout: what the thing at hand takes, -1 = nothing at hand, less: it gives back -1 - cout
{
    char b[16] = ""; if (cout > 0) snprintf(b, sizeof b, "(-%d)", cout); else if (!cout) strcpy(b, "(0)"); else if (cout < -1) snprintf(b, sizeof b, "(%d)", -1 - cout); coin(&ed[0], 0, 174, 140, 18, 341, 1, VIF); ecrire(0, 350, 9, 12, 0, n < 0 ? 0xFF6060FF : VIF, "%s: %d%s", quoi, n, b);
}
static int bouton_essai(void) { return manette.active == M_GAMECUBE ? A_QUITTER : manette.active == M_WIIMOTE ? 0 : A_ESSAI; }   // SELECT and START of the PSP. The Wii Remote alone finds the first one in System
static int bouton_systeme(void) { return manette.active >= M_CLASSIQUE ? A_PAUSE : A_QUITTER; }
static void barre(const Aide *a, int n, int essai, const char *start)   // start: what the START of the PSP does here
{
    static Aide b[12]; memcpy(b, a, n * sizeof *a); if (essai && bouton_essai()) b[n++] = (Aide){bouton_essai(), "Test play"}; if (start) b[n++] = (Aide){bouton_systeme(), start}; aide(b, n);
}

// --- the pages with a list on the blue background -------------------------------------------------------------------
typedef struct {
    const char *a, *b, *c, *info, *tete; const char *const *infos, *const *noms; Liste *l; void (*ligne)(int i, f32 y, int choisie), (*dessous)(void); int etape, large, memoire, cout, fleches, moins;   // moins: what is only shown takes some of it; infos: one for each line; etape: 1 to 7, the signs on the right; memoire: with what is left of it
} Page;
static Page pg;
static void ligne_texte(f32 y, int choisie, const char *t) { ecrire(0, 31, y, 12, 0, choisie ? VIF : PALE, "%s", t); }
static void ligne_nom(int i, f32 y, int choisie) { ligne_texte(y, choisie, pg.noms[i]); }
static int rangs_page(void) { return pg.tete ? 6 : 7; }
static void page_liste(void)
{
    bleu_ = 1; fond_page(); if (pg.dessous) pg.dessous(); entete(pg.infos && pg.l->n ? pg.infos[pg.l->c] : pg.info, pg.a, pg.b, pg.c); if (pg.memoire) reste("Memory", CAPACITE - creation_chargement() - pg.moins, pg.cout);
    if (pg.etape) { coin(&ed[2], 302, 231, 99, 5, 373, 43, VIF); for (int i = 0; i < 7; i++) if (i == pg.etape - 1) poser(&ed[2], 458, 169, 11, 11, 385.5f + 12 * i, 45.5f, 11, 11, VIF); else poser(&ed[2], 459, 181, 9, 9, 385.5f + 12 * i, 45.5f, 9, 9, VIF); }
    if (la_liste() > 0) { opacite(la_liste()); liste_dessiner(pg.l, pg.tete ? 71.5f : 46.5f, pg.large ? pg.large : 206, rangs_page(), pg.tete, pg.fleches, pg.ligne ? pg.ligne : ligne_nom); opacite(1); }
}
static void ouvrir_page(Page p) { pg = p; fond_ = page_liste; }
static void (*sous_)(void);                                           // what the next page of choices shows on its right
static int choisir(const char *a, const char *b, const char *const *infos, const char *const *l, int n, int *c)   // 1 = the line *c, 0 = back
{
    static const Aide q[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; static Liste z; z = (Liste){n, *c, 0}; arriver(); DIRE("page choice %s\n", b ? b : a);
    for (;;) {
        ouvrir_page((Page){.a = a, .b = b, .infos = infos, .noms = l, .l = &z, .dessous = sous_}); image_(); liste_bouger(&z, 7); *c = z.c;
        if (manette.menu & A_OK) { son_bruit(B_OK); partir(); return 1; } if (manette.menu & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); partir(); return 0; }
        page_liste(); aide(q, 3); montrer();
    }
}
static const char *cl_a, *cl_b; static void page_clavier(void) { fond_page(); entete("The number on the right says how many letters there can be.", cl_a, cl_b, NULL); }
static int clavier(char *t, int maxi, const char *a, const char *b) { cl_a = a; cl_b = b; return taper(page_clavier, t, maxi); }   // 1 = changed

// --- listening --------------------------------------------------------------------------------------------------------
static void stop(void) { if (lecture || ecoute) { lecture = ecoute = 0; musique_arreter(); } }
static int partir_d_ici(void) { f32 t = creation_date(cur); if (t > musique_duree() - .5f) { son_bruit(B_REFUS); return 0; } horloge_aller(t); t_lu = t < 0 ? 0 : t; DIRE("listen from tic %d\n", cur); return 1; }
static void ecouter(void) { if (ecoute) stop(); else if (partir_d_ici()) ecoute = 1; }   // the music alone: neither the cursor, nor the time, nor the show go on, and the targets are silent. It plays on when the cursor moves and after the end, until the same button or another page (extend)
static void apercevoir(void) { if (partir_d_ici()) { fin_l = cur < cr->fin ? cr->fin : 65535; lecture = 1; } }   // an element with the show, which goes on with the music
static void suivre(void)
{
    if (ecoute && horloge() > musique_duree()) stop(); if (!lecture) return; f32 t = horloge(); if (t < t_lu) t = t_lu; int c = creation_tic(t);
    t_lu = t; if (c >= fin_l || t > musique_duree()) stop(); else if (c >= 0) cur = c / pas * pas;
}
static u64 bat_d;                                                     // when the metronome has last beaten, 0 = it is off. It has its own time: with or without the music, from one bar to the other, until the same button or the end of the page (extend)
static void battre(f32 bpm) { f32 p = 60 / bpm, s = bat_d ? secondes(bat_d) : 0; if (s < p) return; bat_d = s < 2 * p ? bat_d + microsecs_to_ticks((u64)(p * 1e6f)) : gettime(); son_bruit(B_TIC); }
static int cadre_; static f32 ds_loin = 30.6f;                       // what the page looks at: 0 as in the creation, 1 the character at hand, 2 the face, 3 the stage, 4 from above, 5 the character at hand from above, so far away
static int bande_la;                                                 // a strip was on the last image: the lyrics go over it
static f32 aller_ = -1; static int fixe_; static struct { Element e; const s16 *v; int neuf, vitesse; } di;    // aller_: the show moves by itself on some pages: since when, -1 = it stays at the cursor; fixe_: it stays there. di: the element at hand; v: what each line is in it; neuf: it was not there before
static f32 arret_duree(void)                                         // since the last image of a show that is stopped: its characters, its effects and its stage go on by themselves (extend); < 0: it follows the music, or the page
{
    static u64 d; u64 n = gettime(); f32 s = ticks_to_microsecs(n - d) * 1e-6f; d = n; return lecture || (aller_ >= 0 && !fixe_) ? -1 : s > .1f ? .1f : s;
}
static void vue(void)
{
    f32 t = lecture ? t_lu : aller_ >= 0 ? creation_date(di.e.t) + aller_ : creation_date(cur) + .0005f, q[4]; clip_libre = cadre_ > 0; if (cadre_ == 3) { if (!clip_vue_decor(t, clip_camera)) memcpy(clip_camera, (f32[6]){0, 4.4f, 0, 30, 1.3f, 26}, 24); } else if (cadre_ == 4) { clip_place(qui, creation_tic(t), q); memcpy(clip_camera, (f32[6]){q[0], 0, q[2], 0, 89, 21}, 24); }
    else if (cadre_ == 5) { clip_place(qui, creation_tic(t), q); memcpy(clip_camera, (f32[6]){q[0], 0, q[2], 0, 90, ds_loin}, 24); }
    else if (cadre_) { clip_place(qui, creation_tic(t), q); f32 a = q[3] * .017453293f, l = cadre_ == 2; memcpy(clip_camera, (f32[6]){q[0] - l * cosf(a), q[1] + 6, q[2] + l * sinf(a), q[3], 0, l ? 5 : 15}, 24); }   // in front of the character, whichever way it is turned (extend: at 45 degrees too)
    bleu_ = 0; clip_arret = arret_duree(); clip_dessiner(t); clip_arret = -1; a_plat(); clip_haut = bande_la; bande_la = 0; clip_paroles(t);
}
static void aller_a(int c) { if (lecture) stop(); if (c != cur) son_bruit(B_CURSEUR); cur = c; }
static int des;                                                       // the first bar of the page at hand: 1 on those of the targets, there is none in the first one
static void deplacer(int v) { aller_a(borner(cur / pas * pas + v * pas, mesure_debut(des), mesure_debut(MESURES) - pas)); }
static int mesure_vers(int v) { int m = mesure_de(cur), n = borner(m + v, des, MESURES - 1), c = mesure_debut(n) + cur - mesure_debut(m); return c < mesure_debut(n + 1) ? c : mesure_debut(n); }
static void mesure(int v) { aller_a(mesure_vers(v)); }                // as many bars further, on the same beat
static void avancer(u32 m, int de) { if (m & A_GAUCHE && cur / pas * pas - pas >= de) deplacer(-1); if (m & A_DROITE) deplacer(1); if (m & A_AVANT && mesure_vers(-1) >= de) mesure(-1); if (m & A_APRES) mesure(1); }   // the cursor; it does not go before the tic de
static int place_reste(void) { return PLACEMENT - creation_cout(); }
static int toute(void) { return mesure_debut(MESURES); }              // where the last bar ends: what is after the end can be filled too, it is only not played (extend)

static Element presse[256]; static int n_presse, presse_ligne, presse_t;   // what has been copied. presse_ligne: of a whole bar, 1 to 4; 0: one element; presse_t: where it was

// --- the panel of a page, the strip of one bar ----------------------------------------------------------------------
static int monter(Liste *q, int vues) { u32 g = manette.menu; manette.menu &= ~(A_GAUCHE | A_DROITE); int r = liste_bouger(q, vues); manette.menu = g; return r; }   // left and right are for the time there
static void volet(f32 x, f32 y, f32 l, int vues, const Liste *q)      // its lines: their middles from y + 23.5, 20 apart
{
    if (part_) return;
    const s16 a[3] = {0, 100, 160}, b[3] = {100, 60, 26}; const f32 w[3] = {100, l - 126, 26}; f32 h = 20 * vues - 16, t = q->n > vues ? h * vues / q->n : h, d = q->n > vues ? (h - t) * q->h / (q->n - vues) : 0; int apres = q->h + vues < q->n;
    for (int j = 0; j <= vues; j++) { int s = !j ? 0 : j < vues ? 34 : 94, p = !j ? 34 : j < vues ? 20 : 7; f32 Y = y + (j ? 14 + 20 * j : 0) + p / 2.f, X = x; for (int i = 0; i < 3; X += w[i++]) poser(&ed[0], a[i], s, b[i], p, X + w[i] / 2, Y, w[i], p, VIF); }
    poser(&ed[0], 186, 0, 10, 70, x + l - 9.5f, y + 10.5f + 10 * vues, 10, 20 * vues - 10, VIF); rectangle(x + l - 11.5f, y + 18.5f + d, 4, t, 0x30C2FFFF);
    poser(&ed[0], q->h ? 198 : 210, 2, 8, 8, x + l - 9.5f, y + 8.5f, 8, 8, VIF); poser(&ed[0], apres ? 198 : 210, 2, 8, 8, x + l - 9.5f, y + 12.5f + 20 * vues, 8, -8, VIF); if (q->n) curseur(x + 2.5f, y + 13.5f + 20 * (q->c - q->h), l - 24);
}
static f32 ch_large = 186;                                           // 212 for the lists of the ready-made things
static u32 gris_;                                                    // the lines of a list that cannot be used, one bit each
static u32 encre(int sans, int choisie) { return sans ? choisie ? 0x000000FF : 0x00000080 : choisie ? VIF : PALE; }   // of a line; black when it cannot be used (extend)
static void volet_noms(const char *const *l, const Liste *q)          // the usual one: four names
{
    volet(7.5f, 54.5f, ch_large, 4, q); for (int i = q->h; i < q->n && i < q->h + 4 && !part_; i++) ecrire(0, 28, 78 + 20 * (i - q->h), 12, 0, encre(gris_ >> i & 1, i == q->c), "%s", l[i]);
}
static const char *heure(f32 s) { static char b[16]; if (s < 0) s = 0; int m = s * 1000 + .05f; snprintf(b, sizeof b, "%d'%02d\"%03d", m / 60000, m / 1000 % 60, m % 1000); return b; }
static f32 maintenant(void) { return (lecture ? t_lu : creation_date(cur)) - creation_date(0); }
static int marque(int a, int b) { for (u32 i = 0; i < cr->combien && cr->e[i].t < b; i++) if (cr->e[i].t >= a && cr->e[i].piste == E_MARQUE) return cr->e[i].v[0]; return 0; }   // the first one from the tic a to b
static const u32 marques_[7] = {0x454C55FF, 0xFF1D4AFF, 0x1D7BFFFF, 0xFFD81DFF, 0xFF6519FF, 0xFF2FC7FF, 0x00C52AFF};   // none, red, blue, yellow, orange, pink, green (extend)
static void signe(u32 a, f32 x, f32 y, int la)                          // L or R, or what does the same
{
    if (manette.active >= M_CLASSIQUE) coin(&ed[0], a == A_AVANT ? 196 : 208, la ? 28 : 38, 11, 9, x, y, VIF); else touche_teinte(touche_de(manette.active, a), x + 5.5f, y + 4.5f, 13, la ? VIF : 0xFFFFFF60);
}
static void case_(int genre, f32 x, f32 y, f32 l, int petite)            // 0 an element, 1 it goes on, 2 nothing can be there, 3 the chosen square, 4 and 5 what has been copied: an element, a target. x, y: the lines on its left and above it
{
    static const s16 s[6][2][4] = {{{120, 102, 27, 21}, {120, 124, 27, 11}}, {{228, 102, 27, 21}, {174, 124, 27, 11}}, {{201, 102, 27, 21}, {201, 124, 27, 11}}, {{186, 78, 29, 23}, {215, 88, 29, 13}}, {{147, 102, 27, 21}, {147, 124, 27, 11}}, {{174, 102, 27, 21}, {147, 124, 27, 11}}};
    const s16 *q = s[genre][petite]; int o = genre == 3; poser(&ed[0], q[0], q[1], q[2], q[3], x + l / 2, y + q[3] / 2.f - o, l + 2 * o, q[3], VIF);
}
static void petite_note(int t, f32 x, f32 y)
{
    static const u8 col[4] = {3, 0, 1, 2}, rang[3] = {0, 2, 1}; if (s_.formes == 2) dessiner_note(t, 1, x, y, 24); else poser(&ed[1], 339.7f + 26.9f * col[t & 3], .5f + 22 * rang[t >> 2], 20, 20, x, y, 20, 20, VIF);
}
static void etiquette(f32 y, u32 bord, u32 c, const char *t)           // on the left of the strip: thick letters in a line of this colour
{
    ombre_texte = 0;
    for (int k = 0; k < 9; k++) if (k != 4) ecrire(0, 129 + k % 3, y - 1 + k / 3, 12, 2, bord, "%s", t); ecrire(0, 130.3f, y, 12, 2, c, "%s", t); ecrire(0, 129.7f, y, 12, 2, c, "%s", t); ombre_texte = 1;
}
static void bande(int piste, const char *nom, int curseur_, int boites)   // the elements of a track in this bar, half a beat a square. curseur_: 0 if the bar is chosen as a whole; boites: with its number and the time; -1: nor the colours of the markers
{
    int m = mesure_de(cur), d = mesure_debut(m), b = mesure_temps(m), n = b * TIC / pas, duo = DE_PERSO(piste), perso = duo; f32 l = 26 * pas / 6.f; if (part_) return; bande_la = 1; coin(&ed[3], 0, 0, 480, 62, 0, 194, VIF);
    if (boites > 0) { coin(&ed[0], 76, 138, 84, 17, 152, 200, marques_[marque(d, d + b * TIC)]); ecrire(0, 194, 208, 12, 1, VIF, "Bar %d", m + 1); coin(&ed[0], 76, 138, 84, 17, 258, 200, GRIS); ecrire(0, 304, 208, 12, 1, VIF, "%s", heure(maintenant())); signe(A_AVANT, 137, 204, m > des); signe(A_APRES, 240, 204, m < MESURES - 1); }
    for (int i = 0; i < 2 * b; i++) { coin(&ed[0], 68, 156, 25, 10, 136 + 26 * i, 221, marques_[boites < 0 ? 0 : marque(d + 6 * i, d + 6 * i + 6)]); if (piste == E_MARQUE && cur / 6 == d / 6 + i) coin(&ed[0], 68, 156, 25, 10, 136 + 26 * i, 221, 0xFFFFFF47); }
    coin(&ed[0], 244, 48, 52 * b, 10, 135, 221, VIF); coin(&ed[0], 244, duo ? 58 : 80, 52 * b + 1, 21, 135, 231, VIF); if (pas < 6) for (int i = 0; i < 2 * b; i++) rectangle(148 + 26 * i, 232, 1, 19, 0x444444FF);
    for (int r = 0; r <= duo; r++) {
        int p = perso ? PISTE(r, GENRE(piste)) : piste == E_MARQUE ? E_TEMPO : piste; f32 y = 231 + 10 * r;
        for (int i = 0; i < n; i++) {
            int t = d + i * pas, k = piste == E_TEMPO || piste == E_MARQUE || (r && !cr->module[1][0]) ? -1 : element_dernier(p, t + pas - 1), ici = k >= 0 && cr->e[k].t >= t, dans = k >= 0 && !ici && cr->e[k].t + cr->e[k].duree + (p == E_NOTE && cr->e[k].duree) > t, bleu = ici && n_presse && !presse_ligne && presse[0].piste == p && presse_t == cr->e[k].t; f32 x = 135 + l * i;
            if (p == E_NOTE && !m) case_(2, x, y, l + 1, duo); else if (bleu) case_(p == E_NOTE ? 5 : 4, x, y, l + 1, duo); else if (dans || (ici && (p != E_NOTE || cr->e[k].duree))) case_(dans || p == E_NOTE, x, y, l + 1, duo); else if (duo && r != qui) case_(2, x, y, l + 1, 1);
            if (ici && p == E_NOTE) petite_note(cr->e[k].v[0], x + l / 2 + .5f, 241.5f); if (curseur_ && (!duo || r == qui) && t == cur / pas * pas) case_(3, x, y, l + 1, duo);
        }
    }
    if (!perso) etiquette(242, 0x0066C4FF, VIF, nom); else { etiquette(237, 0x997D01FF, 0xFFF0B0FF, "Module A"); if (cr->module[1][0]) etiquette(247, 0x7A7D7FFF, VIF, "Module B"); }
}
static u64 pose_d;                                                    // since when something is being put
static void en_cours(int de, int premier)                             // what is being put, from there to the cursor, in the bars after its own too: it goes from green to white and back, in .733 s (measured in extend). premier: its first square, 0 a sign, 1 none
{
    int d = mesure_debut(mesure_de(cur)), c = cur / pas * pas; f32 l = 26 * pas / 6.f; opacite(fabsf(1 - fmodf(secondes(pose_d), .7333f) / .36667f)); for (int t = de < d ? d : de; t <= c; t += pas) case_(t == de ? premier : 1, 135 + l * ((t - d) / pas), 231, l + 1, 0); opacite(1);
    case_(3, 135 + l * ((c - d) / pas), 231, l + 1, 0);
}
static void badge(void)                                             // who is at hand, and the button that goes to the other one
{
    if (!cr->module[1][0] || part_) return; poser(&ed[3], 82, qui ? 168 : 108, 39, 39, 435, 218, 39, 39, VIF); ecrire(0, 427, 246, 12, 0, qui ? 0xE8ECF4FF : 0xFFE89AFF, "Change");
    if (manette.active == M_GAMECUBE) poser(&ed[3], 79, 226, 28, 9, 409, 245.5f, 28, 9, VIF); else touche_teinte(touche_de(manette.active, bouton_systeme()), 414, 245.5f, 13, VIF);
}
static int changer_qui(u32 m) { if (!cr->module[1][0] || !(m & bouton_systeme())) return 0; qui ^= 1; son_bruit(B_CURSEUR); DIRE("character %d\n", qui); return 1; }

// --- one element: its values, with the show behind ------------------------------------------------------------------
enum { V_NOMBRE, V_CENTIEME, V_DIXIEME, V_LISTE, V_DUREE, V_RES };                  // V_RES + kind: one of the things of this creation
enum { TOUJOURS, DEBUT, FIN };                                                       // DEBUT: only there when it moves; FIN: seen at the end of the move
typedef struct { const char *nom; s8 i; s16 min, max, pas; u8 genre, quand; const char *const *noms; } Champ;
static int suivant(const Champ *c, int v, int sens)
{
    if (c->genre < V_RES) { v += sens * c->pas; if (c->genre == V_LISTE) return v < c->min ? c->max : v > c->max ? c->min : v; return borner(v, c->min, c->max); }
    int g = c->genre - V_RES, n = cr->n[g], k = 0, deb = c->min; while (k < n && cr->liste[g][k] != v) k++; if (v < 0) k = v - deb; else k = k < n ? k - deb : 0; int tot = n - deb; k = ((k + sens) % tot + tot) % tot; k += deb; return k < 0 ? k : cr->liste[g][k];
}
static void valeur(char *b, const Champ *c, const Element *e)
{
    int v = c->i < 0 ? e->duree : e->v[c->i];
    if (c->genre == V_DUREE) snprintf(b, 32, v ? "%.2f beats" : "None", v / (f32)TIC); else if (c->genre == V_CENTIEME) snprintf(b, 32, "%.2f", v * .01f); else if (c->genre == V_DIXIEME) snprintf(b, 32, "%.1f", v * .1f); else if (c->genre == V_LISTE) snprintf(b, 32, "%s", c->noms[v - c->min]);
    else if (c->genre >= V_RES) snprintf(b, 32, "%s", v == -1 ? (c->genre == V_RES + G_DECOR ? "Black" : c->genre == V_RES + G_DANSE ? "Idling" : "None") : v == -2 ? "White" : catalogue_nom(c->genre - V_RES, v)); else snprintf(b, 32, "%d", v);
}
static int tenu_;                                                                    // how long a direction has been held
static int vitesse(void) { if (manette.dir_h & 10) tenu_++; else tenu_ = 0; return tenu_ > 150 ? 20 : tenu_ > 70 ? 5 : 1; }
static struct { const char *a, *b, *nom; const Champ *c; Element e; int piste, dure, fixe, vis[24], encore; Liste l; } va;   // fixe: its values cannot be changed; encore: opened again on another bar, on the same line
static int ici_(int piste) { int c = cur / pas * pas, i = element_dernier(piste, c + pas - 1); return i >= 0 && cr->e[i].t >= c ? i : -1; }   // the element in the square of the cursor
static void borne(f32 x, int t, const char *suite) { int m = mesure_de(t), d = t - mesure_debut(m); ecrire(0, x, 181, 12, 0, VIF, "Bar %d, %d.%d%s", m + 1, d / TIC + 1, d % TIC * 10 / TIC, suite); }
static void duree_(int de, int a, int plus) { if (part_) return; rectangle(0, 171, 320, 20, 0x00000070); borne(17, de, "  -"); borne(125, a, ""); ecrire(0, 227, 181, 12, 0, VIF, "(%.1f beats)", (a - de + plus) / (f32)TIC); }   // from there to there; plus: with the last square
static void page_valeurs(void)
{
    const Champ *q = va.l.c < va.l.n - 1 ? &va.c[va.vis[va.l.c]] : NULL; int deb = q && q->quand == DEBUT, fin = q && q->quand == FIN && va.e.duree, vues = va.l.n < 4 ? 4 : va.l.n > 6 ? 6 : va.l.n; char b[32];
    if (fin) { int g = cur; cur = va.e.t + va.e.duree; vue(); cur = g; } else vue();
    if (va.piste == E_TEMPO) { battre(va.e.v[0] * .1f);                                       // as the other lists, with the bar
        static const char *const infos[] = {"Changes the tempo of the music.", "Changes the beats of a bar.", "Keeps these settings."}; entete(infos[va.l.c], "Edit", va.a, va.b); reste("Room", place_reste(), -1); if (part_) return; volet(7.5f, 54.5f, 186, 4, &va.l);
        for (int i = 0; i < va.l.n; i++) { u32 c = encre(va.fixe && i < va.l.n - 1, i == va.l.c); int v = va.e.v[i]; ecrire(0, 28, 78 + 20 * i, 12, 0, c, "%s", i < va.l.n - 1 ? i ? "Beats" : "BPM" : "Confirm"); if (i < va.l.n - 1) ecrire(0, 95, 78 + 20 * i, 12, 0, c, i ? "%d/4" : v % 10 ? "%d.%d" : "%d", i ? v : v / 10, v % 10); } bande(va.piste, va.nom, 0, 1); return;
    }
    entete(!q ? "Puts these values here." : deb ? "How it is when the move begins." : fin ? "How it is when the move ends." : "Hold left or right to go faster.", "Edit", va.a, va.b); reste("Room", place_reste(), -1); if (part_) return; volet(7.5f, 54.5f, 206, vues, &va.l);
    for (int i = va.l.h; i < va.l.n && i < va.l.h + vues; i++) { f32 y = 78 + 20 * (i - va.l.h); u32 c = encre(va.fixe && i < va.l.n - 1, i == va.l.c); if (i == va.l.n - 1) { ecrire(0, 28, y, 12, 0, c, "Confirm"); continue; } valeur(b, &va.c[va.vis[i]], &va.e); ecrire(0, 28, y, 12, 0, c, "%s", va.c[va.vis[i]].nom); ecrire(0, 184, y, 12, 2, c, "%s", b); }
    if (va.dure && vues == 4) duree_(va.e.t, va.e.t + va.e.duree, 0);
}
static int editer(int piste, const char *a, const char *b, const char *nom, const Champ *c, int n, const s16 *defaut, int duree0)     // 1 = done, 2 or 3 = to be opened again on the bar before, or after
{
    static const Aide h[] = {{A_HAUT | A_BAS, "Item"}, {A_GAUCHE | A_DROITE, "Change"}, {A_EDITER, "Listen"}, {A_OK, "Confirm"}, {A_RETOUR, "Back"}}, ht[] = {{A_HAUT | A_BAS, "Item"}, {A_GAUCHE | A_DROITE, "Change"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_AUTRE, "Metronome"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; if (!va.encore) stop(); creation_photo();
    int ici = ici_(piste), av = element_dernier(piste, cur), depart = cur, touche_ = 0, ligne = va.encore ? va.l.c : 0; Element *e = &va.e; memset(&va, 0, sizeof va); va.l.c = ligne; va.a = a; va.b = b; va.nom = nom; va.c = c; va.piste = piste; va.fixe = piste == E_TEMPO && cr->musique >= DU_JEU; for (int i = 0; i < n; i++) va.dure |= c[i].genre == V_DUREE; if (ici >= 0) cur = cr->e[ici].t; e->t = cur; e->piste = piste;
    if (ici >= 0) *e = cr->e[ici]; else { memcpy(e->v, defaut, sizeof e->v); e->duree = duree0; if (av >= 0 && piste != E_PAROLES) { memcpy(e->v, cr->e[av].v, sizeof e->v); if (piste == E_CAMERA) memcpy(e->v, e->v + 6, 12); if ((piste - E_PLACE) % 9 == 0 && piste >= E_PLACE) memcpy(e->v, e->v + 4, 8); } if (e->t + e->duree > toute()) e->duree = toute() - e->t; }
    if (!element_poser(e)) { creation_annuler(); cur = depart; refuser("No room left for another element."); return 0; } DIRE("page element %d at %d\n", piste, cur);
    for (;;) {
        va.l.n = 0; for (int i = 0; i < n; i++) if (c[i].quand != DEBUT || e->duree) va.vis[va.l.n++] = i; va.l.n++; fond_ = page_valeurs;
        image_(); suivre(); u32 m = manette.menu; monter(&va.l, va.l.n < 4 ? 4 : va.l.n > 6 ? 6 : va.l.n); const Champ *q = va.l.c < va.l.n - 1 ? &c[va.vis[va.l.c]] : NULL; int f = vitesse();
        if (q && !va.fixe && m & (A_GAUCHE | A_DROITE)) {              // on what cannot be changed they are silent, only OK refuses (extend)
            int s = m & A_DROITE ? 1 : -1; if (q->genre < V_LISTE || q->genre == V_DUREE) s *= f; touche_ = 1;
            if (q->i < 0) { int z = borner(e->duree + s * pas, q->min, q->max); if (e->t + z > toute()) z = toute() - e->t; if (!e->duree && z && piste == E_CAMERA) memcpy(e->v, e->v + 6, 12); e->duree = z; }
            else { e->v[q->i] = suivant(q, e->v[q->i], s); if (!e->duree && q->quand == FIN) e->v[q->i - (piste == E_CAMERA ? 6 : 4)] = e->v[q->i]; }
            element_poser(e); son_bruit(B_CURSEUR);
        }
        if (m & A_EDITER) ecouter(); if (m & A_AUTRE && piste == E_TEMPO && (bat_d = bat_d ? 0 : gettime())) son_bruit(B_TIC);
        if (piste == E_TEMPO && m & (A_AVANT | A_APRES)) { if (touche_) son_bruit(B_REFUS); else { creation_annuler(); cur = depart; va.encore = 1; return m & A_APRES ? 3 : 2; } }
        if (m & A_OK && q && piste == E_TEMPO) { m &= ~A_OK; if (va.fixe) son_bruit(B_REFUS); else { va.l.c++; son_bruit(B_CURSEUR); } }
        if (m & (A_OK | A_RETOUR | A_QUITTER)) {
            stop(); int oui = (m & A_OK) != 0; son_bruit(oui ? B_OK : B_RETOUR); if (!oui && !va.fixe && (touche_ || ici < 0)) oui = question("Apply the changes?", NULL, NULL);
            if (oui && place_reste() < 0) { oui = 0; refuser("The creation is full: remove something first."); } if (oui) changer(); else creation_annuler(); bat_d = 0; cur = depart; return oui;
        }
        page_valeurs(); if (piste == E_TEMPO) aide(ht, 8); else aide(h, 5); montrer();
    }
}

// --- targets ----------------------------------------------------------------------------------------------------------
static int note_mettre(int t, int type, int duree)                 // 0 = no: only the sound, as in the game
{
    int i = element_ici(E_NOTE, t); if (t < mesure_debut(1) || t + duree >= toute()) { son_bruit(B_REFUS); return 0; }
    if (i >= 0 && cr->e[i].v[0] == type && !duree) { element_oter(i); return 1; }
    if (!note_libre(t, duree, i)) { son_bruit(B_REFUS); return 0; } if (i < 0 && place_reste() < 8) { refuser("The creation is full: remove something first."); return 0; }
    Element e = {.t = t, .piste = E_NOTE, .duree = duree}; if (i >= 0) e = cr->e[i]; e.duree = duree; e.v[0] = type; return element_poser(&e) != NULL;
}
static int touche_posee(void) { int f = -1; for (int k = 0; k < 4; k++) if (manette.face_b >> k & 1) f = k; return f; }
static struct { Liste l; int signe, bout, type; } sa = {{5, 0, 0}, 1, -1, 0};      // signe: with a Wii Remote, the one that OK puts; bout: where a held target begins, -1 = not yet
static void page_saisie(void)
{
    static const char *const noms[5] = {"Single", "Arrow", "Held", "Cancel", "Confirm"}, *const infos[5] = {"Puts targets. The same button again takes one away.", "Puts targets that are played with an arrow.", "Press where the button goes down, then where it is let go.", "Gives up what was done on this page.", "Keeps the targets of this page."};
    vue(); entete(sa.bout >= 0 ? "Go to where the button is let go, and press again." : infos[sa.l.c], "Edit", "Target", "Target entry"); reste("Room", place_reste() - (sa.bout >= 0 ? element_cout(E_NOTE) : 0), ici_(E_NOTE) >= 0 ? 0 : element_cout(E_NOTE)); volet_noms(noms, &sa.l);
    if (manette.active < M_CLASSIQUE && sa.l.c < 3) { rectangle(212, 62, 148, 40, 0x00000070); for (int i = 0; i < 4; i++) { if (i == sa.signe) rectangle(215 + 36 * i, 65, 34, 34, 0x2098E0C0); dessiner_note(i + 4 * sa.l.c, 1, 232 + 36 * i, 82, 30); } }
    if (sa.bout >= 0) duree_(sa.bout, cur / pas * pas, pas); bande(E_NOTE, "Target", 1, 1); if (sa.bout >= 0) { int d = mesure_debut(mesure_de(cur)); en_cours(sa.bout, 1); if (sa.bout >= d) petite_note(sa.type, 135 + 26 * (sa.bout - d + pas / 2.f) / 6.f + .5f, 241.5f); }
}
static void saisie(void)
{
    static const Aide g[] = {{A_HAUT | A_BAS, "Item"}, {A_GAUCHE | A_DROITE, "Beat"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_OK, "Put"}, {A_PAUSE, "Confirm"}, {0, "Listen"}}, w[] = {{A_HAUT | A_BAS, "Button"}, {A_GAUCHE | A_DROITE, "Beat"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_AUTRE, "Item"}, {A_OK, "Put"}, {A_RETOUR, "Confirm"}};
    int fait = 0; stop(); sa.l.c = sa.l.h = 0; sa.bout = -1; creation_photo(); DIRE("page targets\n");
    for (;;) {
        image_(); suivre(); fond_ = page_saisie; u32 m = manette.menu; int gros = manette.active >= M_CLASSIQUE, l = sa.l.c, f = -1, fin = 0, tenu = sa.bout >= 0;   // tenu: until its button is let go, nothing else can be done
        if (gros) { if (!tenu) monter(&sa.l, 4); if (l < 3) f = touche_posee(); else if (m & A_OK) fin = l == 3 ? 2 : 1; if (!tenu && m & (A_PAUSE | (EN_CLASSIQUE(manette.active) ? A_QUITTER : 0))) fin = 1; if (m & bouton_essai()) ecouter(); }
        else { if (l < 3) { if (!tenu) sa.signe = bouger(sa.signe, 4, A_HAUT, A_BAS); if (m & A_OK) f = tenu ? sa.type - 8 : sa.signe; } else { monter(&sa.l, 4); if (m & A_OK) fin = l == 3 ? 2 : 1; } if (!tenu && m & A_AUTRE) { sa.l.c = (l + 1) % 5; sa.l.h = sa.l.c > 3; son_bruit(B_CURSEUR); } if (m & A_EDITER) ecouter(); if (!tenu && m & (A_RETOUR | A_QUITTER)) fin = 1; }
        int z = 65535; if (tenu) for (u32 i = 0; i < cr->combien; i++) if (cr->e[i].piste == E_NOTE && cr->e[i].t > sa.bout && cr->e[i].t < z) z = cr->e[i].t;
        avancer(m, tenu ? sa.bout + pas : 0); if (cur >= z) cur = (z - 1) / pas * pas;   // a held target stops before the next one, with R too (extend)
        if (fin) { son_bruit(B_OK); stop(); sa.bout = -1; if (fin == 2 || !fait) creation_annuler(); else changer(); return; }
        if (f >= 0) {
            stop(); int c = cur / pas * pas, i = ici_(E_NOTE);
            if (l < 2) fait |= note_mettre(i >= 0 ? cr->e[i].t : c, f + 4 * l, 0);
            else if (tenu) { if (8 + f == sa.type) { fait |= note_mettre(sa.bout, sa.type, c - sa.bout); cur = sa.bout; sa.bout = -1; } }   // then back to where it begins
            else if (i >= 0 && cr->e[i].v[0] == 8 + f) { element_oter(i); fait = 1; } else if (c >= mesure_debut(1) && note_libre(c, pas, i) && c + pas < toute()) { sa.bout = c; sa.type = 8 + f; pose_d = gettime(); cur = c + pas; }   // without room for it nothing is heard (extend)
        }
        page_saisie(); static Aide a[7]; memcpy(a, g, sizeof a); a[6].action = bouton_essai(); if (gros) aide(a, 7); else aide(w, 8); montrer();
    }
}
static int notes_de(int m, int *l) { int n = 0, a = mesure_debut(m), b = mesure_debut(m + 1); for (u32 i = 0; i < cr->combien && n < 32; i++) if (cr->e[i].piste == E_NOTE && cr->e[i].t >= a && cr->e[i].t < b) l[n++] = i; return n; }
static void trajet(const Element *e, f32 im)                       // the arrows from where it comes; dark when the note would start inside the screen, 300 points away (extend, to the degree)
{
    f32 x, y, g; note_place(e, &x, &y, &g); f32 a = g * .017453293f, dx = sinf(a), dy = -cosf(a), u = x + 300 * dx, v = y + 300 * dy;
    poser_tourne(&ed[2], 0, 169 + 14 * ((int)(im / 4) % 5), 302, 12, x + 151 * dx, y + 151 * dy, 302, 12, atan2f(-dy, -dx), u >= 0 && u < 480 && v >= 0 && v < 272 ? 0x333333FF : VIF);
}
// The ready-made places of extend, for each half beat of a bar: x, y, then from where the note comes, in degrees (measured on its pages). The two targets of Simple targets are at the first and the fourth of them
static const s16 prets_[8][8][3] = {
    {{324, 48, 170}, {300, 48, 170}, {276, 48, 170}, {252, 48, 170}, {228, 48, 170}, {204, 48, 170}, {180, 48, 170}, {156, 48, 170}},
    {{300, 36, 260}, {300, 60, 265}, {300, 84, 270}, {300, 108, 270}, {300, 132, 270}, {300, 156, 270}, {300, 180, 275}, {300, 204, 280}},
    {{252, 48, 190}, {276, 48, 190}, {300, 48, 190}, {324, 48, 190}, {348, 48, 190}, {372, 48, 190}, {396, 48, 190}, {420, 48, 190}},
    {{252, 48, 270}, {252, 72, 270}, {252, 96, 280}, {252, 120, 280}, {240, 140, 290}, {228, 160, 295}, {216, 180, 300}, {204, 200, 305}},
    {{252, 36, 220}, {272, 48, 220}, {292, 60, 225}, {312, 72, 225}, {332, 84, 230}, {352, 96, 230}, {372, 108, 240}, {392, 120, 240}},
    {{300, 96, 230}, {320, 108, 230}, {340, 120, 240}, {360, 132, 240}, {340, 72, 225}, {320, 60, 225}, {300, 48, 215}, {280, 36, 215}},
    {{252, 60, 190}, {276, 60, 190}, {300, 60, 195}, {324, 60, 195}, {344, 72, 200}, {364, 84, 200}, {384, 96, 210}, {404, 108, 220}},
    {{336, 84, 190}, {360, 84, 190}, {384, 84, 195}, {408, 84, 195}, {372, 48, 200}, {348, 48, 200}, {324, 48, 210}, {300, 48, 220}}};
static struct { int k, miroir, renverse; } si;                       // the one at hand; turned over from left to right, from top to bottom
static void placer(int k, int d, s16 *v)                             // a target, d tics after the start of its bar
{
    const s16 *p = prets_[k][d / 6 & 7], *q = d % 6 && d < 42 ? p + 3 : p; int a = (p[2] + q[2]) / 2; v[1] = (p[0] + q[0]) / 2; v[2] = (p[1] + q[1]) / 2;   // half-way with the grid 1/16
    if (si.miroir) { v[1] = 480 - v[1]; a = 360 - a; } if (si.renverse) { v[2] = 240 - v[2]; a = 180 - a; } v[3] = ((a + 540) % 360 - 180) * 10;
}
static int serie(int g)                                             // the ready-made targets g, 1 to 10, in place of those of the bar: what it takes
{
    static const u8 s[8] = {1, 2, 3, 0, 5, 6, 7, 4}; int m = mesure_de(cur), a = mesure_debut(m), n = 2 * mesure_temps(m), c = creation_cout(); effacer(E_NOTE, a, a + 6 * n);
    for (int i = 0; i < n; i++) { Element e = {.t = a + 6 * i, .piste = E_NOTE, .v = {g < 9 ? s[g - 1] : s[(i & 3) + (g == 10 ? 4 : 0)]}}; if (note_libre(e.t, 0, -1)) element_poser(&e); } return creation_cout() - c;
}
static struct { const char *a, *b, *c, *info, *nom; const char *const *l; Liste q; int piste, cout, grille, k, etape, fin, fleche; f32 im; int prix; } vo;   // a page with a small panel over the strip of a track. cout: 2 = prix, what is shown takes; grille: with the targets on the screen; k: the one at hand; etape: 1 it moves, 2 it turns, 3 they are all placed at once; fin: by one dot; fleche: from where it comes is seen, -1 = nor its cursor
static void crochets(int k)                                         // which ready-made one, right of the strip
{
    if (k) ecrire(0, 406, 244, 12, 1, VIF, "[Preset %d]", k); else ecrire(0, 406, 244, 12, 1, VIF, "[Custom]"); for (int i = -1; i < 2; i += 2) poser_tourne(&ed[0], 270, 102, 10, 9, 406 + 45 * i, 244, 10, 9, 1.5708f * i, VIF);
}
static void page_volet(void)
{
    vue();
    if (vo.grille) {
        poser(&ed[2], 0, 0, 433, 169, 240.5f, 120.5f, 433, 169, VIF); int l[32], n = notes_de(mesure_de(cur), l); f32 x, y, g;
        for (int i = 0; i < n; i++) { const Element *q = &cr->e[l[i]]; note_place(q, &x, &y, &g); dessiner_note(q->v[0], 1, x, y, 32); dessiner_aiguille(x, y, 0); }   // the next one over the one before, the cursor over them all
        for (int i = 0; i < n; i++) if (l[i] == vo.k) { const Element *q = &cr->e[vo.k]; note_place(q, &x, &y, &g); if (vo.etape == 2 || (!vo.etape && vo.fleche)) trajet(q, vo.im); if (vo.fleche >= 0) poser(&ed[2], vo.etape ? 364 : 302, 169, 62, 62, x, y, 62, 62, 0xFFFFFF00 | (int)(150 + 105 * cosf(vo.im * .1f))); }
    }
    entete(vo.info, vo.a, vo.b, vo.c); if (vo.cout > 1) reste("Room", place_reste() + vo.prix, ecart_cout(vo.prix)); else reste("Room", place_reste(), vo.cout ? ici_(vo.piste) >= 0 ? 0 : element_cout(vo.piste) : -1);
    if (!vo.etape) volet_noms(vo.l, &vo.q); bande(vo.piste, vo.nom, vo.piste == E_NOTE ? vo.grille && vo.etape < 3 : vo.piste != E_TEMPO, !vo.grille); if (!vo.grille) return; if (vo.etape == 3) crochets(si.k);
    coin(&ed[0], 76, 138, 84, 17, 23, 216, marques_[marque(mesure_debut(mesure_de(cur)), mesure_debut(mesure_de(cur) + 1))]); ecrire(0, 65, 224, 12, 1, VIF, "Bar %d", mesure_de(cur) + 1); coin(&ed[0], 76, 138, 84, 17, 367, 216, GRIS);
    ecrire(0, 409, 224, 12, 1, VIF, "%s", heure(maintenant()));
}
static void series(void)                                            // the bar has at once the targets of the line at hand; OK keeps them, so does going to another bar (extend)
{
    static const char *const l[] = {"None", "Preset 1", "Preset 2", "Preset 3", "Preset 4", "Preset 5", "Preset 6", "Preset 7", "Preset 8", "Preset 9", "Preset 10"};
    static const Aide a[] = {{A_HAUT | A_BAS, "Item"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; Liste q = {N(l), 0, 0}; int prix = 0; stop(); creation_photo(); DIRE("page presets\n");   // the cursor stays on its beat (extend)
    for (;;) {
        image_(); suivre(); fond_ = page_volet; u32 m = manette.menu; int c = q.c, v = m & A_AVANT ? -1 : m & A_APRES ? 1 : 0, fin = m & A_OK ? 1 : m & (A_RETOUR | A_QUITTER) ? 2 : 0; monter(&q, 4); if (fin) stop();
        if (q.c != c) { creation_annuler(); creation_photo(); prix = q.c ? serie(q.c) : 0; } if (v && mesure_vers(v) == cur) v = 0;
        if (fin == 2) { creation_annuler(); son_bruit(B_RETOUR); return; } if ((fin || v) && place_reste() < 0) { fin = v = 0; refuser("The creation is full: remove something first."); }
        if (fin || v) { if (q.c) changer(); else creation_annuler(); if (fin) { son_bruit(B_OK); return; } mesure(v); creation_photo(); prix = q.c ? serie(q.c) : 0; }
        if (m & A_EDITER) ecouter(); vo = (__typeof__(vo)){"Edit", "Target", "Presets", "Fills this bar with targets, in place of its own.", "Target", l, q, E_NOTE, 2, 0, -1, .prix = prix}; page_volet(); aide(a, 6); montrer();
    }
}
static void places(void)                                            // the same for where they are: from left to right, as Simple targets; each bar begins with its own places
{
    static const Aide a[] = {{A_GAUCHE | A_DROITE, "Preset"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Left and right"}, {A_AUTRE, "Up and down"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; stop(); memset(&si, 0, sizeof si); cur = mesure_debut(mesure_de(cur)); creation_photo(); DIRE("page places\n");
    for (;;) {
        image_(); fond_ = page_volet; u32 m = manette.menu; int k = si.k, v = m & A_AVANT ? -1 : m & A_APRES ? 1 : 0, fin = m & A_OK ? 1 : m & (A_RETOUR | A_QUITTER) ? 2 : 0; si.k = bouger(k, 9, A_GAUCHE, A_DROITE); if (si.k != k) si.miroir = si.renverse = 0;
        if (si.k && m & (A_EDITER | A_AUTRE)) { if (m & A_EDITER) si.miroir ^= 1; else si.renverse ^= 1; son_bruit(B_CURSEUR); k = -1; } if (si.k != k) { creation_annuler(); creation_photo(); int l[32], n = notes_de(mesure_de(cur), l); for (int i = 0; si.k && i < n; i++) placer(si.k - 1, cr->e[l[i]].t - cur, cr->e[l[i]].v); }
        if (v && mesure_vers(v) == cur) v = 0; if (fin || v) { if (si.k && fin < 2) changer(); else creation_annuler(); if (fin) { son_bruit(fin == 1 ? B_OK : B_RETOUR); return; } memset(&si, 0, sizeof si); mesure(v); creation_photo(); }
        vo = (__typeof__(vo)){.a = "Edit", .b = "Target", .c = "Placement", .info = "", .nom = "Target", .piste = E_NOTE, .grille = 1, .k = -1, .etape = 3, .fleche = -1}; page_volet(); aide(a, 7); montrer();
    }
}
static int cran(int v, int p, int sens, int a, int b) { v = p == 1 ? v + sens : sens > 0 ? (v / p + 1) * p : sens < 0 ? (v - 1) / p * p : v; return v < a ? b : v > b ? a : v; }   // to the next line of the grid, or by one dot; round from one end to the other
static void placement(void)                                         // measured in extend: from 24 to 456 and from 36 to 204; a turn is one degree, and the stick points at where the note comes from
{
    static const char *const noms[] = {"Position, direction", "Direction", "Presets"};
    static const Aide a[] = {{A_HAUT | A_BAS, "Item"}, {A_GAUCHE | A_DROITE, "Beat"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}, b[] = {{15, "Move"}, {A_EDITER, "+"}, {15, "By dots"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}, c[] = {{A_STICK, ""}, {A_GAUCHE | A_DROITE, "Direction"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; Liste q = {3, 0, 0}; int etape = 0, g0 = 0; f32 im = 0; stop(); DIRE("page placement\n");
    for (;;) {
        manettes_perso = etape == 2; image_(); manettes_perso = 0; suivre(); fond_ = page_volet; vo = (__typeof__(vo)){"Edit", "Target", "Placement", "", "Target", noms, q, E_NOTE, 0, 1, ici_(E_NOTE), etape, manette_tenue(A_EDITER), q.c == 1, im++}; u32 m = manette.menu; Element *e = vo.k >= 0 ? &cr->e[vo.k] : NULL;
        if (!etape) {
            monter(&q, 4); if (m & A_GAUCHE) deplacer(-1); if (m & A_DROITE) deplacer(1); if (m & A_AVANT) mesure(-1); if (m & A_APRES) mesure(1); if (m & A_EDITER) ecouter(); if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); stop(); return; }
            if (m & A_OK) { stop(); if (q.c == 2) { son_bruit(B_OK); places(); continue; } if (!e) { son_bruit(B_REFUS); continue; } creation_photo(); if (!e->v[1]) { f32 x, y, g; note_place(e, &x, &y, &g); e->v[1] = x; e->v[2] = y; e->v[3] = (g > 180 ? g - 360 : g) * 10; } g0 = e->v[3]; etape = 1 + q.c; son_bruit(B_OK); }
        } else if (m & (A_RETOUR | A_QUITTER)) { if (etape == 2 && !q.c) { e->v[3] = g0; etape = 1; } else { creation_annuler(); etape = 0; } son_bruit(B_RETOUR); }   // one step back
        else if (etape == 1) { int p = vo.fin ? 1 : 12; e->v[1] = cran(e->v[1], p, (m & A_DROITE) / A_DROITE - (m & A_GAUCHE) / A_GAUCHE, 24, 456); e->v[2] = cran(e->v[2], p, (m & A_BAS) / A_BAS - (m & A_HAUT) / A_HAUT, 36, 204); if (m & A_OK) { etape = 2; son_bruit(B_OK); } }
        else { int g = e->v[3] + (m & A_DROITE ? 10 : 0) - (m & A_GAUCHE ? 10 : 0); if (hypotf(manette.px, manette.py) > .85f) g = lroundf(atan2f(manette.px, manette.py) * 57.29578f) * 10; e->v[3] = ((g + 1800) % 3600 + 3600) % 3600 - 1800; if (m & A_OK) { etape = 0; changer(); son_bruit(B_OK); } }
        const int sans = manette.active == M_WIIMOTE; page_volet(); if (vo.etape == 1) aide(b, 5); else if (vo.etape) aide(c + sans, 4 - sans); else aide(a, 7); montrer();   // the Wii Remote alone has no stick
    }
}
static int petit_choix(const char *b, const char *c, const char *const *infos, const char *const *l, int n, int *k, int piste, const char *nom)   // one of these lines, over a page of the timeline; 0 = back
{
    static const Aide a[] = {{A_HAUT | A_BAS, "Item"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; Liste q = {n, *k, 0}; stop(); DIRE("page small choice %s\n", c);
    for (;;) {
        image_(); suivre(); fond_ = page_volet; monter(&q, 4); *k = q.c; vo = (__typeof__(vo)){"Edit", b, c, infos[q.c], nom, l, q, piste, piste >= E_CAMERA, 0, -1}; u32 m = manette.menu; if (m & A_AVANT) mesure(-1); if (m & A_APRES) mesure(1); if (m & A_EDITER) ecouter();
        if (m & (A_OK | A_RETOUR | A_QUITTER)) { int r = (m & A_OK) != 0; son_bruit(r ? B_OK : B_RETOUR); stop(); return r; } page_volet(); aide(a, 6); montrer();
    }
}
// Live entry: the targets, or the markers, are put while the music plays; the half beats go by under a pink line (measured in extend: 48 dots apart, nine of them, the first one two beats before the bar where the entry begins)
static struct { int notes, de, bout, type, nu, vu[4]; } dr;          // notes: targets, else markers; de: the first tic that can be filled; bout: where the held target at hand begins, -1 = none; nu: 1 the strip has gone, 2 a question is over it; the words of the title and of the room are gone in both; vu: the last half beat that each button has marked
static void grande(int t, f32 x)                                    // a target on this strip
{
    static const u8 col[12] = {3, 0, 1, 2, 5, 4, 5, 4, 3, 0, 1, 2}; if (s_.formes == 2) dessiner_note(t, 1, x, 160, 36); else poser(&ed[1], 48 * col[t], t > 7 || t == 4 || t == 7 ? 49 : 1, 48, 46, x, 160, 48, 46, VIF);
}
static void page_direct(void)
{
    vue(); entete(dr.notes ? "Put targets in time with the music." : "Put markers in time with the music.", dr.nu ? "    " : "Edit", dr.nu ? "      " : dr.notes ? "Target" : "Rhythm", dr.nu ? "          " : "Live entry"); if (dr.nu && dr.notes) coin(&ed[0], 0, 174, 140, 18, 341, 1, VIF); if (dr.nu == 1) return; int tenu = dr.bout >= 0; f32 t = creation_tic(t_lu - s_.calage * .001f), h = creation_tic(t_lu); int n = floorf(t / 6 + .5f), a = 6 * (n - 4), b = 6 * (n + 4), c = h < 0 ? 0 : h, m = mesure_de(c), d = c - mesure_debut(m);
#define X(c) (244 + 8 * ((c) - t))
    if (dr.notes && !dr.nu) reste("Room", place_reste() - 8 * tenu, tenu ? 0 : 8); poser(&ed[1], 2, 168, 456, 66, 242, 158, 460, 66, VIF); for (int i = a; i <= b; i += 6) if (i >= 0 && i >= dr.de - 2 * TIC) { if (i % TIC) coin(&ed[1], 462, 5, 4, 40, X(i) - 2, 140, VIF); else coin(&ed[1], 452, 0, 4, 50, X(i) - 2, 135, VIF); }
    for (u32 i = 0; i < cr->combien && cr->e[i].t < b + 6; i++) {
        const Element *e = &cr->e[i]; if (e->piste != (dr.notes ? E_NOTE : E_MARQUE) || e->t < dr.de) continue; if (!dr.notes) { if (e->t >= a) poser(&ed[1], 291, 14, 42, 20, X(e->t), 160, 42, 20, marques_[e->v[0]]); continue; }
        for (int j = e->t + 6; j <= e->t + e->duree; j += 6) if (j >= a && j <= b) poser(&ed[1], 291, 14, 42, 20, X(j), 160, 42, 20, VIF); if (e->t >= a) grande(e->v[0], X(e->t));
    }
    if (tenu) { for (int j = dr.bout + 6; j <= 6 * n; j += 6) if (j >= a) poser(&ed[1], 291, 14, 42, 20, X(j), 160, 42, 20, VIF); if (dr.bout >= a) grande(8 + dr.type, X(dr.bout)); }
#undef X
    poser(&ed[1], 444, 0, 8, 70, 244, 158, 8, 70, VIF); poser(&ed[1], 0, 96, 460, 70, 242, 158, 464, 70, VIF); rectangle(396, 209, 84, 34.7f, 0x00000080); ecrire(0, 398.5f, 218.5f, 12, 0, VIF, "Bar %d, %d.%d", m + 1, d / TIC + 1, d % TIC / 6 * 5); ecrire(0, 398.5f, 234.5f, 12, 0, VIF, "%s", heure(t_lu - creation_date(0)));
}
static void page_direct_b(void) { page_direct(); aide(aide_a, aide_n); }
static void lacher(int q, int g) { Element e = {.t = dr.bout, .piste = E_NOTE, .duree = q - dr.bout < g ? g : q - dr.bout, .v = {8 + dr.type}}; while (e.t + e.duree >= cr->fin) e.duree -= g; element_poser(&e); dr.bout = -1; }   // the end of a held target
static void direct(int notes)                                       // 0 the markers. Nothing is read from the disc once the music plays
{
    static const char *const noms[] = {"From the start", "From this bar"}, *const infos[2][2] = {{"Puts markers while the music plays, from the bar 2 on.", "Puts markers while the music plays, from this bar on."}, {"Puts targets while the music plays, from the bar 2 on.", "Puts targets while the music plays, from this bar on."}};
    static const Aide g0[] = {{A_AUTRE, ""}, {A_OK, ""}, {A_EDITER, ""}, {A_RETOUR, "Marker"}, {A_PAUSE, "Finish"}}, g1[] = {{15, "Arrow"}, {A_AUTRE, ""}, {A_OK, ""}, {A_EDITER, ""}, {A_RETOUR, "Target"}, {A_AVANT, "+"}, {A_AUTRE, ""}, {A_OK, ""}, {A_EDITER, ""}, {A_RETOUR, "Held"}, {A_PAUSE, "Finish"}}, w0[] = {{15, "Marker"}, {A_PAUSE, "Finish"}}; static Aide w1[] = {{15, "Target"}, {0, "+"}, {15, "Arrow"}, {A_AVANT, "+"}, {15, "Held"}, {A_PAUSE, "Finish"}};
    static const u8 col[4] = {6, 1, 2, 5}; const char *b = notes ? "Target" : "Rhythm"; int k = 0, oui, g = notes ? pas : 6; des = 1; while ((oui = petit_choix(b, "Live entry", infos[notes], noms, 2, &k, notes ? E_NOTE : E_TEMPO, b)) && !question(notes ? "The targets from there on will be erased." : "The markers from there on will be erased.", "A wrong BPM puts them out of time.", "Is that all right?")) ; des = notes; if (!oui) return;
    int d0 = mesure_debut(mesure_de(cur)); memset(&dr, 0, sizeof dr); dr.notes = notes; dr.de = k ? d0 : mesure_debut(1); dr.bout = -1; creation_photo(); effacer(notes ? E_NOTE : E_MARQUE, dr.de, 65535); changer(); fond_ = page_direct; DIRE("page live entry %d from %d\n", notes, dr.de);
    illustration(); attente_tenir(.16f); montrer(); f32 t0 = creation_date(mesure_debut(mesure_de(dr.de) - 1)); horloge_aller(t0); t_lu = t0 < 0 ? 0 : t0; lecture = 1;   // one bar before, behind the white
    for (;;) {
        image_(); f32 h = horloge(); if (h > t_lu) t_lu = h; int gros = manette.active >= M_CLASSIQUE, q = floorf(creation_tic(t_lu - s_.calage * .001f) / g + .5f) * g, fini = creation_tic(t_lu) >= cr->fin || t_lu > musique_duree() - .05f, tenir = manette_tenue(A_AVANT); u32 n = gros ? manette.face_b : manette.dir_b, tenus = gros ? manette.face_h : manette.dir_h, fl = gros ? manette.dir_b : 0;
        if (!gros && manette.h & (touches_choisies[manette.active][C_FLECHE] | touches_choisies[manette.active][C_AUTRE_FLECHE])) { fl = n; n = 0; }
        if (!notes) for (int i = 0; i < 4; i++) { if (n >> i & 1) dr.vu[i] = -1; if (!((n | tenus) >> i & 1) || q == dr.vu[i] || q < dr.de || q >= cr->fin) continue; Element e = {.t = dr.vu[i] = q, .piste = E_MARQUE, .v = {col[i]}}; element_poser(&e); }   // kept down, a button marks each half beat; the markers make no sound (extend)
        else if (dr.bout >= 0) { if (fini || !(tenus >> dr.type & 1)) lacher(q, g); }
        else for (int i = 0; i < 4; i++) if ((n | fl) >> i & 1) {
            int long_ = tenir && n >> i & 1, j = element_ici(E_NOTE, q); son_bruit(B_NOTE); if (q < dr.de || q + (long_ ? g : 0) >= cr->fin || !note_libre(q, long_ ? g : 0, j) || (j < 0 && place_reste() < 8)) continue; if (j >= 0) element_oter(j);
            if (long_) { dr.bout = q; dr.type = i; break; } Element e = {.t = q, .piste = E_NOTE, .v = {i + (n >> i & 1 ? 0 : 4)}}; element_poser(&e);
        }
        if (fini || manette.menu & (A_PAUSE | A_QUITTER)) { musique_arreter(); dr.nu = 2; if (fini || question("Only what has been put until now will be kept.", "Is that all right?", NULL)) { if (dr.bout >= 0) lacher(q, g); break; } dr.nu = 0; horloge_aller(t_lu); continue; }
        w1[1].action = manette.active == M_WIIMOTE ? A_OK : A_RETOUR; page_direct(); if (gros) aide(notes ? g1 : g0, notes ? 11 : 5); else aide(notes ? w1 : w0, notes ? 6 : 2); montrer();
    }
    dr.nu = 1; blanchir(page_direct_b); lecture = 0; cur = d0; arriver();
}
static int ch_de;                                                    // where the Chance Time at hand begins, -1 = to be chosen
static void page_chance(void)
{
    int k = element_dernier(E_CHANCE, 65534), c = cur / pas * pas; vue(); entete(ch_de < 0 ? "Where does the Chance Time begin?" : "Where does it end?", "Edit", "Target", "Chance Time"); reste("Room", place_reste(), -1);
    if (ch_de >= 0) duree_(ch_de, c, pas); else if (k >= 0) duree_(cr->e[k].t, cr->e[k].t + cr->e[k].duree - pas, pas); else duree_(c, c, 0); bande(E_CHANCE, "Chance Time", 1, 1); if (ch_de >= 0) en_cours(ch_de, 0);
}
static void chance(void)
{
    static const Aide a[] = {{A_GAUCHE | A_DROITE, "Beat"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int depart = cur; stop(); ch_de = -1; DIRE("page chance time\n");
    for (;;) {
        image_(); suivre(); fond_ = page_chance; u32 m = manette.menu; avancer(m, ch_de < 0 ? 0 : ch_de); if (m & A_EDITER) ecouter();
        if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); stop(); if (ch_de >= 0) creation_annuler(); cur = depart; return; }   // the one before comes back
        if (m & A_OK) {
            stop(); int c = cur / pas * pas; if (ch_de < 0) { creation_photo(); effacer(E_CHANCE, 0, 65535); ch_de = c; pose_d = gettime(); }
            else { Element e = {.t = ch_de, .piste = E_CHANCE, .duree = c + pas - ch_de}; if (element_poser(&e)) changer(); else creation_annuler(); return; }
        }
        page_chance(); aide(a, 6); montrer();
    }
}

// --- the tables of the other elements ---------------------------------------------------------------------------------
static const char *const visages_[22] = {"Sad", "Smile", "(><)", "Surprised", "Wink", "Angry", "Big smile", "Troubled", "Dazzled", "Haughty", "Bold", "Prim", "Gentle smile", "Side glance", "Eyes closed", "Sharp", "Blank", "Longing", "Wistful", "Normal", "Cheerful", "Motivated"};   // of the game, by their numbers
static const s16 o_visages[22] = {19, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 16, 17, 18, 20, 21, 14}, o_bouches[9] = {8, 0, 1, 2, 5, 3, 4, 6, 7}, o_clins[3] = {0, 1, 2}, o_oui[2] = {1, 0};   // and its order
static const char *const bouches_[9] = {"A", "I", "U, O", "Laugh", "Angry", "E", "Grin", "Kiss", "Normal"}, *const clins_[3] = {"Blinks", "Does not blink", "Closed"}, *const oui_[2] = {"Hide", "Show"}, *const temps_[3] = {"2/4", "3/4", "4/4"}, *const couleurs_[8] = {"White", "Blue", "Pink", "Yellow", "Green", "Orange", "Purple", "Red"};
static const Champ c_danse[] = {{"Motion", 0, -1, 0, 1, V_RES + G_DANSE}, {"Speed (%)", 1, 0, 300, 1, V_NOMBRE}, {"Starts at (s)", 2, 0, 2200, 5, V_CENTIEME}, {"Blend (1/12 beat)", 3, 0, 48, 3, V_NOMBRE}}, c_objet[] = {{"Item", 0, -1, 0, 1, V_RES + G_OBJET}}, c_visage[] = {{"Expression", 0, 0, 21, 1, V_LISTE, 0, visages_}}, c_joues[] = {{"Blush", 0, 0, 1, 1, V_LISTE, 0, oui_}}, c_bouche[] = {{"Mouth", 0, 0, 8, 1, V_LISTE, 0, bouches_}}, c_clin[] = {{"Blinks", 0, 0, 2, 1, V_LISTE, 0, clins_}}, c_voir[] = {{"Character shown", 0, 0, 1, 1, V_LISTE, 0, oui_}}, c_ombre[] = {{"Shadow", 0, 0, 1, 1, V_LISTE, 0, oui_}};
static const Champ c_decor[] = {{"Stage", 0, -2, 0, 1, V_RES + G_DECOR}}, c_effet[] = {{"Effect", 0, -1, 0, 1, V_RES + G_EFFET}}, c_tempo[] = {{"BPM", 0, 300, 3000, 1, V_DIXIEME}, {"Beats in a bar", 1, 2, 4, 1, V_LISTE, 0, temps_}};
static void menu_essai(void);
static void tempo_change(int m)                                      // after it: the bars are elsewhere in the music, the end cannot come after it; the cursor goes to the bar m
{
    creation_regler(); int f = creation_tic(musique_duree() - .5f), z = toute(); if (f > z) f = z; if (f > 0 && cr->fin > f) cr->fin = f; cr->fin = creation_debut(cr->fin); cur = mesure_debut(borner(m, 0, MESURES - 1));
}
static void page_marqueurs(void) { vue(); entete("OK changes the colour of this beat: a sign for yourself.", "Edit", "Rhythm", "Markers"); reste("Room", place_reste(), -1); bande(E_MARQUE, "Rhythm", 0, 1); }
static void marqueur(int t) { int i = element_ici(E_MARQUE, t); Element e = {.t = t, .piste = E_MARQUE, .v = {1}}; if (i >= 0 && (e.v[0] = cr->e[i].v[0] + 1) > 6) element_oter(i); else element_poser(&e); }   // the next colour, none after the last one
static void marqueurs(void)
{
    static const Aide a[] = {{A_GAUCHE | A_DROITE, "Beat"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_OK, "Colour"}, {A_RETOUR, "Back"}}; int g = pas, n = 0; stop(); pas = 6; creation_photo(); DIRE("page markers\n");
    for (;;) {
        image_(); suivre(); fond_ = page_marqueurs; u32 m = manette.menu; if (m & A_GAUCHE) deplacer(-1); if (m & A_DROITE) deplacer(1); if (m & A_AVANT) mesure(-1); if (m & A_APRES) mesure(1); if (m & A_EDITER) ecouter(); if (m & A_OK) { stop(); marqueur(cur / 6 * 6); son_bruit(B_OK); n++; }
        if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); stop(); pas = g; if (n) changer(); else creation_annuler(); return; } page_marqueurs(); aide(a, 6); montrer();
    }
}
// --- a small list whose line at hand is seen at once; no strip there ---------------------------------------------------
static struct { const char *a, *b, *c, *info; const char *const *l; Liste q; int cout, reste; void (*plus)(void); } ch; static int ch_montre = -1;   // the values at the right: always, or hidden and shown with a button
static void page_choix(void) { vue(); entete(ch.info, ch.a, ch.b, ch.c); reste("Room", ch.reste, ch.cout); volet_noms(ch.l, &ch.q); if (ch.plus && !part_ && ch_montre) ch.plus(); }
static void di_speed(void);
static int choix_vu(const char *a, const char *b, const char *c, const char *info, const char *const *l, int n, int k, void (*voir)(int k, u32 m), void (*plus)(void))   // -> the line, -1 = back. voir: puts what the line k is for; plus: what comes over the page
{
    static const Aide h[] = {{A_HAUT | A_BAS, "Item"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}, h2[] = {{A_HAUT | A_BAS, "Item"}, {A_GAUCHE | A_DROITE, "Speed"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; ch.a = a; ch.b = b; ch.c = c; ch.info = info; ch.l = l; ch.plus = plus; if (k < 0 || k >= n) k = 0; ch.q = (Liste){n, k, borner(k, 0, n > 4 ? n - 4 : 0)}; if (voir) voir(k, 0); DIRE("page list %s\n", c);
    for (;;) {
        image_(); fond_ = page_choix; u32 m = manette.menu; monter(&ch.q, 4); if (voir) voir(ch.q.c, m & (A_GAUCHE | A_DROITE)); if (m & (A_OK | A_RETOUR | A_QUITTER)) { son_bruit(m & A_OK ? B_OK : B_RETOUR); return m & A_OK ? ch.q.c : -1; }
        static const Aide h3[] = {{A_HAUT | A_BAS, "Item"}, {A_AUTRE, "Values"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; if (ch_montre >= 0 && m & A_AUTRE) { ch_montre ^= 1; son_bruit(B_CURSEUR); } page_choix(); aide(plus == di_speed ? h2 : ch_montre >= 0 ? h3 : h, plus == di_speed || ch_montre >= 0 ? 4 : 3); montrer();
    }
}
static int di_ouvrir(int piste, const s16 *defaut)                   // -> where the cursor was
{
    int ici = ici_(piste), av = element_dernier(piste, cur), depart = cur; stop(); creation_photo(); memset(&di, 0, sizeof di); di.neuf = ici < 0; if (ici >= 0) { di.e = cr->e[ici]; cur = di.e.t; } else { di.e.t = cur; di.e.piste = piste; memcpy(di.e.v, av >= 0 ? cr->e[av].v : defaut, sizeof di.e.v); }
    ch.cout = di.neuf ? element_cout(piste) : 0; ch.reste = place_reste(); return depart;
}
static int di_fermer(int oui, int depart) { stop(); if (oui && place_reste() < 0) { oui = 0; refuser("The creation is full: remove something first."); } if (oui) changer(); else creation_annuler(); cur = depart; return oui; }
static void di_voir(int k, u32 m)
{
    int v = di.v[k], g = GENRE(di.e.piste), f = vitesse(); if (di.e.v[0] == v && !m && element_ici(di.e.piste, di.e.t) >= 0) return; if (di.e.v[0] != v) { di.e.v[0] = v; if (g == E_OBJET) di.e.v[1] = v & 1; }   // the files go in pairs: left hand, right hand
    if (g == E_EFFET && m) { di.e.v[1] = borner(di.e.v[1] + (m & A_DROITE ? f : -f), 10, 300); son_bruit(B_CURSEUR); } element_poser(&di.e);
}
static void di_speed(void)                                          // of an effect: left and right
{
    poser(&ed[0], 228, 28, 16, 18, 336, 63, 16, 18, VIF); poser(&ed[0], 244, 28, 112, 18, 402, 63, 116, 18, VIF); poser(&ed[0], 356, 28, 16, 18, 468, 63, 16, 18, VIF); ecrire(0, 340, 63, 12, 0, VIF, "SPEED"); ecrire(0, 430, 63, 12, 1, VIF, "%d%%", di.e.v[1]);
    for (int i = -1; i < 2; i += 2) { poser_tourne(&ed[0], 198, 2, 8, 8, 429 + 31.5f * i, 63, 8, 8, 1.5708f * i, VIF); for (int k = 0; k < 4; k++) { f32 l = k ? 3.7f - .5f * k : 1.7f, x = 430 + 15.7f * i; if (i > 0) x -= l; if (!k) rectangle(x, 57, l, 12, VIF); else { rectangle(x, 56 + k, l, 1, VIF); rectangle(x, 70 - k, l, 1, VIF); } } }   // its arrows, and the thick brackets of the game
}
static void directe(int piste, const char *a, const char *b, const char *info, const char *const *l, const s16 *v, int n, const s16 *defaut)
{
    clip_debout = cadre_ == 2 ? 1 + qui : 0;                          // while the face is at hand the character stands still, whatever its motion (extend)
    int depart = di_ouvrir(piste, defaut), k = 0; di.v = v; for (int i = 0; i < n; i++) if (v[i] == di.e.v[0]) k = i; di_fermer(choix_vu("Edit", a, b, info, l, n, k, di_voir, piste == E_EFFET ? di_speed : NULL) >= 0, depart); clip_debout = 0;
}
static void directe_res(int g, int piste, const char *a, const char *b, const char *info, const s16 *defaut)   // the things of this creation. Of the stages, one is always there
{
    static const char *l[33]; static s16 v[33]; int n = 0; if (g != G_DECOR || !cr->n[g]) { l[0] = "None"; v[n++] = -1; } for (int i = 0; i < cr->n[g]; i++) { v[n] = cr->liste[g][i]; l[n++] = catalogue_nom(g, cr->liste[g][i]); } directe(piste, a, b, info, l, v, n, defaut);
}
// --- an element that is set line by line, over the show: where a character goes, its motion, its gaze, the lyrics -----
static struct { const char *a, *b, *c; const char *const *noms, *const *infos; int n, duree, temps, depart; u32 sans; Liste q; } lg;   // duree: with the line that says from when to when; temps: the page of this time; depart: where a motion begins, 1 + its %; sans: the lines that cannot be used
static struct { int mode, cache, fin, force, pos, croix; f32 v[6]; } cl;    // the camera set by hand. mode: 0 the point that it looks at goes along, 1 it turns around it, 2 (Wii Remote alone, which has no stick) nearer, and how fast; cache: without the values; force: how fast, %; pos: the point of its acceleration; croix: the page shows what it looks at
static void croix(void)                                              // what the camera looks at: a cross in the show, .72 wide and .05 thick (measured on extend 3 and 15 away)
{
    f32 k = 480 / (1.0283f * clip_camera[5]), l = .36f * k, e = .05f * k; if (e < 2) e = 2; a_plat(); rectangle(240 - l, 136 - e / 2, 2 * l, e, 0xC41E62E0); rectangle(240 - e / 2, 136 - l, e, 2 * l, 0xC41E62E0);
}
static void page_lignes(void)
{
    const Liste *q = &lg.q; int d = di.e.duree, t = di.e.t; vue(); if (cl.croix && !part_) croix();
    if (lg.temps) { static const char *const noms[4] = {"Move time", "Time shown"}; entete(GENRE(di.e.piste) == E_PAROLES ? "Left and right: until when is it shown?" : "Left and right: until when does it move?", lg.b, lg.c, noms[GENRE(di.e.piste) == E_PAROLES]); reste("Room", place_reste(), 0); duree_(t, cur, lg.temps == 2 ? pas : 0); bande(di.e.piste, di.e.piste == E_CAMERA ? "Camera" : "Lyrics", 0, 1); int m0 = mesure_debut(mesure_de(cur)); f32 y = DE_PERSO(di.e.piste) ? 231 + 10 * qui : 231; for (int k = t < m0 ? m0 : t; k <= cur && !part_; k += pas) case_(k == cur ? 3 : k > t, 135 + 26 * (k - m0) / 6.f, y, 26 * pas / 6.f + 1, DE_PERSO(di.e.piste)); return; }
    if (lg.depart) {                                                 // the bar of a motion: its beginning
        f32 x = 126 + 2.72f * (lg.depart - 1); entete("Left and right: where the motion begins.", "Character", "Motion", "Start"); reste("Room", ch.reste, ch.cout); if (part_) return; coin(&ed[3], 0, 0, 480, 62, 0, 194, VIF); coin(&ed[3], 0, 92, 322, 14, 80, 218, VIF); rectangle(82.5f, 220.5f, 38, 9.5f, 0x484848FF); ecrire(0, 102, 225, 11, 1, VIF, "Start");
        rectangle(125, 222, x - 125, 6.5f, 0x4A9CE0FF); rectangle(x - 1, 222, 2, 6.5f, VIF); coin(&ed[0], 341, 102, 25, 14, x - 12.5f, 209, VIF); for (int i = -1; i < 2; i += 2) poser_tourne(&ed[0], 270, 102, 10, 9, x + 19.7f * i, 213, 10, 9, 1.5708f * i, i < 0 && lg.depart < 2 ? 0x808080FF : VIF); ecrire(0, 108, 238, 12, 1, VIF, "%d%%", lg.depart - 1); return;
    }
    entete(lg.infos[q->c], lg.a, lg.b, lg.c); reste("Room", ch.reste, ch.cout); if (part_) return; volet(7.5f, 54.5f, 186, 4, q);
    for (int i = q->h; i < lg.n && i < q->h + 4; i++) ecrire(0, 28, 78 + 20 * (i - q->h), 12, 0, encre(lg.sans >> i & 1, i == q->c), "%s", lg.noms[i]); if (lg.duree) duree_(t, d ? t + d - pas : t, d ? pas : 0);
}
static int lg_temps(void)                                            // until when? 0 = given up
{
    static const Aide h[] = {{A_GAUCHE | A_DROITE, "Beat"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int t = di.e.t, r; cur = di.e.duree ? t + di.e.duree - pas : t; lg.temps = di.e.duree ? 2 : 1; DIRE("page time of the element\n");   // 2: with the square of the cursor
    for (;;) {
        image_(); suivre(); fond_ = page_lignes; u32 m = manette.menu; if (m & (A_GAUCHE | A_DROITE | A_AVANT | A_APRES)) { stop(); lg.temps = 2; avancer(m, t); if (cur < t) cur = t; } if (m & A_EDITER) ecouter();
        if (m & (A_OK | A_RETOUR | A_QUITTER)) { r = (m & A_OK) != 0; son_bruit(r ? B_OK : B_RETOUR); stop(); if (r && cur >= t) { di.e.duree = lg.temps == 2 ? cur / pas * pas - t + pas : 0; element_poser(&di.e); } cur = t; lg.temps = 0; return r; } page_lignes(); aide(h, 6); montrer();
    }
}
static int autre_perso_, lg_change;                                  // the page is to be opened again, for the other character; something has been chosen on this one
static int lg_ligne(int noires)                                      // one image; -> the line that is chosen, -1 = none, -2 = the page is left. noires: the lines that listen
{
    image_(); suivre(); if (lecture && cur > di.e.t + di.e.duree + 2 * TIC) { stop(); cur = di.e.t; } fond_ = page_lignes; u32 m = manette.menu; int perso_ = DE_PERSO(di.e.piste) && cr->module[1][0]; if (monter(&lg.q, 4) && lecture) { stop(); cur = di.e.t; }
    static const Aide h[] = {{A_HAUT | A_BAS, "Item"}, {A_EDITER, "Preview"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; Aide b[5]; int n = 0; for (int i = 0; i < 4; i++) if (i != 1 || noires) b[n++] = h[i]; if (perso_) b[n++] = (Aide){bouton_systeme(), "Change character"};
    if (perso_ && m & bouton_systeme()) { autre_perso_ = 1; m = A_RETOUR; } if (noires && (m & A_EDITER || (m & A_OK && noires >> lg.q.c & 1))) { if (lecture) { stop(); cur = di.e.t; } else apercevoir(); m = 0; }
    if (m & (A_OK | A_RETOUR | A_QUITTER) && lecture) { stop(); cur = di.e.t; } if (m & (A_RETOUR | A_QUITTER)) { son_bruit(autre_perso_ ? B_CURSEUR : B_RETOUR); return -2; }
    if (m & A_OK) { if (lg.sans >> lg.q.c & 1) { son_bruit(B_REFUS); return -1; } son_bruit(B_OK); return lg.q.c; } page_lignes(); aide(b, n); montrer(); return -1;
}
static int lg_ouvrir(int piste, const char *b, const char *c, const s16 *defaut, const char *const *noms, const char *const *infos, int n, int duree)   // -> where the cursor was
{
    int depart = di_ouvrir(piste, defaut); memset(&lg, 0, sizeof lg); lg.a = "Edit"; lg.b = b; lg.c = c; lg.noms = noms; lg.infos = infos; lg.n = n; lg.duree = duree; lg.q = (Liste){n, 0, 0}; autre_perso_ = lg_change = 0; aller_ = -1; DIRE("page lines %s\n", c); return depart;
}
static void lg_fermer(int oui, int depart) { if (!oui && (!autre_perso_ || lg_change)) oui = question("Apply the changes?", NULL, NULL); di_fermer(oui, depart);   // even if nothing has changed (extend)
    aller_ = -1; if (autre_perso_) qui ^= 1; }
static void lire_place(f32 *q) { clip_place(qui, creation_tic(lecture ? t_lu : aller_ >= 0 ? creation_date(di.e.t) + aller_ : creation_date(cur) + .0005f), q); }
static void boussole(const f32 *v, int fin)                          // seen from above: where the two are, the camera, and where the one at hand is. fin: -1 the camera is at hand, -2 its start, -3 its end
{
    static const char *const noms[4] = {"Side", "Depth", "Height", "Angle"}; const f32 l[4] = {v[0], v[2], v[1], v[3]}; f32 q[4]; rectangle(345, 49, 135, 163, 0x00000070); coin(&ed[3], 251, 106, 130, 92, 347, 52, VIF); if (fin < 0) poser_tourne(&ed[3], 255, 198, 9, 8, 410 + v[0], 96.7f + v[2], 9, 8, -clip_camera[3] * .017453293f, VIF); else coin(&ed[3], 255, 198, 9, 8, 405.5f, 107, VIF);
    for (int c = 1; c >= 0; c--) if (cr->module[c][0]) { if (c == qui && fin >= 0) memcpy(q, v, sizeof q); else clip_place(c, creation_tic(creation_date(cur) + .0005f), q); f32 x = 410 + q[0], y = 96.7f + q[2]; coin(&ed[3], c ? 270 : 264, 198, 6, 8, x - 3, y - 11.5f, VIF); poser_tourne(&ed[3], c ? 284 : 276, 198, 8, 7, x, y, 8, 7, -q[3] * .017453293f, VIF); }
    for (int i = 0; i < 4; i++) { ecrire(0, 367.7f, 150 + 13 * i, 12, 0, VIF, "%s", noms[i]); ecrire(0, 405, 150 + 13 * i, 12, 0, VIF, "[%.3f]", l[i]); }
    if (fin < 0) coin(&ed[3], 251, 198, 4, 4, 408 + clip_camera[0], 94.7f + clip_camera[2], VIF); if (fin < 1 && fin > -2) return; const char *t = fin == 2 || fin == -3 ? "Setting the end" : "Setting the start"; f32 b = .65f + .35f * cosf(ticks_to_millisecs(gettime()) % 1571 * .004f); u32 a = (int)(255 * b); for (int k = 0; k < 9; k++) if (k != 4) ecrire(0, 410 + k % 3, 222 + k / 3, 12, 1, 0x0066C400 | a, "%s", t); ecrire(0, 411, 223, 12, 1, 0xA8F4FF00 | a, "%s", t);
}
// where a character is: a ready-made place or move, or by hand, seen from above
static const struct { const char *nom; s8 x, z, X, Z; s16 g, G; } places_[] = {{"Middle", 0, 0, 0, 0, 0, 0}, {"Back", 0, -10, 0, -10, 0, 0}, {"Front", 0, 10, 0, 10, 0, 0}, {"Right", 10, 0, 10, 0, 0, 0}, {"Left", -10, 0, -10, 0, 0, 0}, {"Front right", 10, 10, 10, 10, 45, 45}, {"Front left", -10, 10, -10, 10, -45, -45}, {"Back right", 10, -10, 10, -10, -45, -45}, {"Back left", -10, -10, -10, -10, 45, 45},
    {"Back > front", 0, -10, 0, 10, 0, 0}, {"Front > back", 0, 10, 0, -10, 180, 180}, {"Right > left", 10, 0, -10, 0, -90, -90}, {"Left > right", -10, 0, 10, 0, 90, 90}, {"Front right > back left", 10, 10, -10, -10, -135, -135}, {"Back left > front right", -10, -10, 10, 10, 45, 45}, {"Front left > back right", -10, 10, 10, -10, 135, 135}, {"Back right > front left", 10, -10, -10, 10, -45, -45}, {"Turns around", 0, 0, 0, 0, 0, -180}, {"Face to face (right)", 3, 0, 3, 0, 0, -90}, {"Face to face (left)", -3, 0, -3, 0, 0, 90}};
enum { PLACES = 9 };                                                 // the first ones, that do not move
static void place_valeurs(int k, s16 *v) { const __typeof__(*places_) *p = &places_[k]; memcpy(v, (s16[8]){p->x * 100, 0, p->z * 100, p->g * 10, p->X * 100, 0, p->Z * 100, p->G * 10}, 16); }
static int place_ligne(const Element *e) { for (int i = 0; i < (int)N(places_); i++) { s16 v[8]; place_valeurs(i, v); if (!memcmp(v, e->v, sizeof v) && (i >= PLACES) == (e->duree > 0)) return i; } return -1; }
static const char *nom_place(const Element *e) { int i = e->libre ? -1 : place_ligne(e); return i < 0 ? "Custom" : places_[i].nom; }      // libre: put there by hand, or by a new creation, even if it is one of the ready-made places
static int pl_de; static u64 pl_date;
static void place_voir(int k, u32 m)
{
    static int vu; s16 v[8]; place_valeurs(pl_de + k, v); if (vu != pl_de + k || memcmp(v, di.e.v, sizeof v)) { vu = pl_de + k; memcpy(di.e.v, v, sizeof v); di.e.libre = 0; di.e.duree = pl_de ? 4 * TIC : 0; if (di.e.t + di.e.duree > cr->fin) di.e.duree = cr->fin - di.e.t; element_poser(&di.e); pl_date = gettime(); }
    aller_ = pl_de ? secondes(pl_date) : -1;   // the move, once
}
static void place_plus(void) { f32 q[4]; lire_place(q); boussole(q, 0); }
static struct { int tour, cache, fin; f32 v[4]; } ds;                // by hand. tour: it turns, or it goes; cache: without the values
static void anneaux(void)                                            // on the ground, under the two
{
    f32 q[4], k = 480 / (1.0283f * clip_camera[5]); a_plat(); for (int c = 0; c < 2; c++) if (cr->module[c][0]) { clip_place(c, creation_tic(creation_date(cur) + .0005f), q); poser(&ed[2], 433, 0, 64, 64, 240 + (q[0] - clip_camera[0]) * k, 136 + (q[2] - clip_camera[2]) * k, 4.62f * k, 4.62f * k, 0xFFC0F0FF); }
}
static void page_haut(void)
{
    static const char *const noms[2] = {"Move", "Turn"}; int g = cur; if (ds.fin && di.e.duree) cur = di.e.t + di.e.duree; vue(); entete(ds.fin ? "Puts the character where the move ends." : "Puts the character where the move begins.", "Character", "Position", ds.fin ? "End" : "Start"); reste("Room", ch.reste, ch.cout); if (part_) { cur = g; return; }
    for (int i = 0; i < 2; i++) { coin(&ed[0], 228, 0, 86, 28, 8 + 90 * i, 54, VIF); if (i == ds.tour) coin(&ed[0], 314, 0, 86, 28, 8 + 90 * i, 54, VIF); ecrire(0, 50 + 90.5f * i, 68, 12, 1, VIF, "%s", noms[i]); } if (!ds.cache) boussole(ds.v, 1 + ds.fin); cur = g;
}
static int dessus(int fin)                                           // 1 = the start, or the end, is set there
{
    int o = 4 * fin, avant = cadre_, r = -1; s16 ici[8]; memcpy(ici, di.e.v, sizeof ici); u64 d = gettime(); ds.fin = fin; ds.tour = ds.cache = 0; for (int i = 0; i < 4; i++) ds.v[i] = ici[o + i] * (i == 3 ? .1f : .01f); cadre_ = 5; clip_sol = anneaux; DIRE("page from above %d\n", fin);
    while (r < 0) {
        manettes_perso = 1; image_(); manettes_perso = 0; fond_ = page_haut; u32 m = manette.menu, h = manette.dir_h, z = bouton_essai(); f32 dt = secondes(d); d = gettime(); if (dt > .05f) dt = .05f; if (z && m & z) m = A_REMETTRE; int bouge = 0;
        f32 x = manette.px + ((h & A_DROITE) != 0) - ((h & A_GAUCHE) != 0), y = manette.py + ((h & A_HAUT) != 0) - ((h & A_BAS) != 0);   // 12 steps in a second, or half a turn
        if (ds.tour && x) { ds.v[3] += 180 * dt * x; if (ds.v[3] > 180) ds.v[3] -= 360; if (ds.v[3] < -180) ds.v[3] += 360; bouge = 1; } if (!ds.tour && (x || y)) { ds.v[0] = ds.v[0] + 12 * dt * x; ds.v[2] = ds.v[2] - 12 * dt * y; for (int i = 0; i < 3; i += 2) ds.v[i] = ds.v[i] < -30 ? -30 : ds.v[i] > 30 ? 30 : ds.v[i]; bouge = 1; }
        if (m & A_REMETTRE) { for (int i = 0; i < 4; i++) ds.v[i] = i || !cr->module[1][0] ? 0 : qui ? ECART * .01f : -ECART * .01f; bouge = 1; son_bruit(B_OK); } if (m & A_AVANT) { ds_loin = ds_loin > 40 ? 20 : ds_loin > 25 ? 46 : 30.6f; son_bruit(B_CURSEUR); } if (m & A_APRES) { ds.tour ^= 1; son_bruit(B_CURSEUR); } if (m & A_AUTRE) { ds.cache ^= 1; son_bruit(B_CURSEUR); }
        if (bouge) { for (int i = 0; i < 4; i++) { s16 n = roundf(ds.v[i] * (i == 3 ? 10 : 100)); di.e.v[o + i] = n; if (!o && !di.e.duree) di.e.v[4 + i] = n; } element_poser(&di.e); }   // without a move it is the end that is seen
        if (m & A_OK) { son_bruit(B_OK); r = 1; di.e.libre = 1; element_poser(&di.e); } else if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); r = 0; memcpy(di.e.v, ici, sizeof ici); element_poser(&di.e); }
        page_haut(); Aide b[9] = {{ds.tour ? A_GAUCHE | A_DROITE : 15, ds.tour ? "Turn" : "Move"}, {A_AVANT, "Zoom"}, {A_APRES, "Switch"}, {A_AUTRE, "Values"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}, {z, "Reset"}}; aide(b, 6 + (z != 0)); montrer();
    }
    cadre_ = avant; clip_sol = NULL; if (r && !o && !di.e.duree && memcmp(ici, ici + 4, 8)) { memcpy(di.e.v + 4, ici + 4, 8); element_poser(&di.e); } return r;
}
static void place_page(void)
{
    static const char *const noms[] = {"Presets", "By hand", "Start position", "End position", "Move time", "Preview", "Confirm"}, *const infos[] = {"Chooses a ready-made place or move.", "Sets the place by hand, seen from above.", "Sets where the move begins.", "Sets where the move ends.", "Sets how long the move lasts, in beats.", "Shows the move, with the music.", "Keeps this place."}, *const deux[] = {"Fixed presets", "Moving presets"}; static const char *l[N(places_)]; for (int i = 0; i < (int)N(l); i++) l[i] = places_[i].nom;
    s16 z[14] = {0}; z[4] = cr->module[1][0] ? qui ? ECART : -ECART : 0; int depart = lg_ouvrir(PISTE(qui, E_PLACE), "Character", "Position", z, noms, infos, 7, 1), fin = 0; if (di.neuf) { memcpy(di.e.v, di.e.v + 4, 8); element_poser(&di.e); }   // it begins where the last one ended
    while (!fin) {
        int k = lg_ligne(1 << 5); if (k == -1) continue; Element g = di.e; int mis = 0; if (k == -2 || k == 6) { fin = 1; lg_fermer(k == 6, depart); continue; }
        if (!k) { int j = 0; while (!mis && (j = choix_vu("Character", "Position", "Presets", "Chooses a place or a move.", deux, 2, j, NULL, NULL)) >= 0) { pl_de = j ? PLACES : 0; ch_large = 212; if (choix_vu("Position", "Presets", deux[j], j ? "Chooses a ready-made move." : "Chooses a ready-made place.", l + pl_de, j ? N(places_) - PLACES : PLACES, place_ligne(&g) - pl_de, place_voir, place_plus) >= 0) mis = 1; else { di.e = g; element_poser(&di.e); } aller_ = -1; ch_large = 186; } }
        if (k == 1) for (int e = 0; e >= 0 && !mis;) { if (e == 0) { if (dessus(0)) { memcpy(di.e.v + 4, di.e.v, 8); element_poser(&di.e); e = 1; } else e = -1; } else if (e == 1) e = dessus(1) ? 2 : 0; else { cadre_ = 5; clip_sol = anneaux; if (lg_temps()) mis = 1; else e = 1; cadre_ = 1; clip_sol = NULL; } }
        if (k == 2 || k == 3) mis = dessus(k - 2); if (k == 4) mis = lg_temps(); if (mis) lg_change = 1; else { di.e = g; element_poser(&di.e); } DIRE("place %d %d %d > %d %d %d in %d\n", di.e.v[0], di.e.v[2], di.e.v[3], di.e.v[4], di.e.v[6], di.e.v[7], di.e.duree);
    }
}
// its motion: which one and its speed, where it begins, whether it mixes with the one before
static int element_suivant(int p, int t) { for (u32 i = 0; i < cr->combien; i++) if (cr->e[i].piste == p && cr->e[i].t > t) return i; return -1; }
static void danse_aller(int k, u32 m) { int i = element_suivant(di.e.piste, di.e.t); f32 L = creation_date(i < 0 ? cr->fin : cr->e[i].t) - creation_date(di.e.t); aller_ = L > .1f ? fmodf(secondes(pl_date), L) : -1; }   // it dances on the page, until the next motion
static void danse_voir(int k, u32 m) { int v = di.v[k], f = vitesse(); if (di.e.v[0] != v) { di.e.v[0] = v; di.e.v[2] = di.e.v[4] = di.e.v[5] = 0; pl_date = gettime(); element_poser(&di.e); } if (m) { di.e.v[1] = borner(di.e.v[1] + (m & A_DROITE ? f : -f), 0, 300); son_bruit(B_CURSEUR); element_poser(&di.e); } danse_aller(k, m); }
static int danse_depart(void)                                        // 1 = done
{
    static const Aide h[] = {{A_GAUCHE | A_DROITE, "Start"}, {A_EDITER, "Preview"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; f32 L = clip_danse_duree(di.e.v[0]); int avant = di.e.v[2], r = -1; aller_ = -1; lg.depart = 1 + borner(di.e.v[2] / L + .5f, 0, 100); DIRE("page start of the motion: %.2f s\n", L);
    while (r < 0) {
        image_(); suivre(); if (lecture && cur > di.e.t + 8 * TIC) { stop(); cur = di.e.t; } fond_ = page_lignes; u32 m = manette.menu; int f = vitesse(); if (m & (A_GAUCHE | A_DROITE)) { if (lecture) { stop(); cur = di.e.t; } int n = borner(lg.depart - 1 + (m & A_DROITE ? f : -f), 0, 100); if (n != lg.depart - 1) son_bruit(B_CURSEUR); lg.depart = n + 1; di.e.v[2] = L * n + .5f; element_poser(&di.e); }
        if (m & A_EDITER) { if (lecture) { stop(); cur = di.e.t; } else apercevoir(); } if (m & (A_OK | A_RETOUR | A_QUITTER)) { if (lecture) { stop(); cur = di.e.t; } r = (m & A_OK) != 0; son_bruit(r ? B_OK : B_RETOUR); if (!r) { di.e.v[2] = avant; element_poser(&di.e); } break; } page_lignes(); aide(h, 4); montrer();
    }
    lg.depart = 0; return r;
}
static void danse_page(void)
{
    static const char *const noms[] = {"Motion", "Start", "Blend", "Confirm"}, *const infos[] = {"Chooses the motion and its speed.", "Sets where the motion begins.", "Sets how a motion follows the one before.", "Keeps this motion."}, *const oui[] = {"On", "Off"}; static const char *l[33]; static s16 v[33];
    s16 z[14] = {-1, 100}; int depart = lg_ouvrir(PISTE(qui, E_DANSE), "Character", "Motion", z, noms, infos, 4, 0), n = 1; l[0] = "Idling"; v[0] = -1; for (int i = 0; i < cr->n[G_DANSE]; i++) { v[n] = cr->liste[G_DANSE][i]; l[n] = catalogue_nom(G_DANSE, v[n]); n++; } di.v = v; if (di.neuf) { di.e.v[3] = 0; element_poser(&di.e); } pl_date = gettime();   // a new one does not mix (extend)
    for (;;) {
        danse_aller(0, 0);
        int k = lg_ligne(0), j = 0, mis = 0; if (k == -1) continue; Element g = di.e; if (k == -2 || k == 3) { lg_fermer(k == 3, depart); return; }
        if (!k) { for (int i = 0; i < n; i++) if (v[i] == di.e.v[0]) j = i; ch_large = 212; mis = choix_vu("Character", "Motion", "Choice", "Chooses a motion. Left and right: its speed.", l, n, j, danse_voir, di_speed) >= 0; ch_large = 186; }
        if (k == 1) mis = danse_depart(); if (k == 2) { j = choix_vu("Character", "Motion", "Blend", "On: it comes little by little.", oui, 2, !di.e.v[3], danse_aller, NULL); if (j >= 0) { di.e.v[3] = j ? 0 : 6; mis = 1; } }
        if (!mis) di.e = g; else lg_change = 1; element_poser(&di.e); DIRE("motion %d speed %d from %d blend %d\n", di.e.v[0], di.e.v[1], di.e.v[2], di.e.v[3]);
    }
}
// the ready-made cameras, those of the game: ten that do not move, eleven that move for three bars; each one for the middle, then for A, then for B
static const struct { const char *nom; s16 a[6]; } vues_f[] = {{"Near, front", {-17, 612, 34, 0, 0, 312}}, {"Near, left side", {-17, 612, 34, -662, 0, 430}}, {"Near, right side", {-17, 612, 34, 663, 0, 430}}, {"Near, above left", {-17, 608, 34, -315, 202, 470}}, {"Near, above right", {-17, 608, 34, 315, 202, 470}}, {"Mid, front", {-17, 612, 0, 0, 0, 814}}, {"Mid, below left", {-10, 621, 0, -254, -120, 1051}}, {"Mid, below right", {-10, 620, 0, 245, -120, 1044}}, {"Mid, below back left", {0, 607, 0, -1333, -80, 977}}, {"Mid, below back right", {0, 605, 0, 1328, -80, 963}}};
static const struct { const char *nom; s16 a[6], b[6]; } vues_m[] = {{"Near, front > right side", {-17, 616, 0, 0, 0, 636}, {-17, 616, 0, 905, 0, 636}}, {"Near, front > left side", {-17, 616, 0, 0, 0, 636}, {-17, 616, 0, -893, 0, 636}}, {"Near, left > right", {-650, 612, 46, 0, 0, 300}, {650, 612, 46, 0, 0, 300}}, {"Near, right > left", {650, 612, 46, 0, 0, 300}, {-650, 612, 46, 0, 0, 300}}, {"Mid, feet > face", {-23, 600, 545, 0, 346, 300}, {-23, 600, 545, 0, -10, 300}}, {"Mid, high left > low right", {44, 601, -27, -434, 180, 1002}, {44, 601, -27, 364, -120, 1002}}, {"Mid, high right > low left", {-11, 600, -28, 259, 107, 998}, {-11, 600, -28, -301, -120, 998}}, {"Far, left sky > right sky", {-43, 600, 1148, 322, -119, 465}, {-43, 600, 1148, -322, -120, 465}}, {"Far, right sky > left sky", {-43, 600, 1148, -322, -120, 465}, {-43, 600, 1148, 322, -119, 465}}, {"Below, front left > right", {-19, 611, 31, -454, -102, 546}, {-19, 611, 31, 512, -102, 546}}, {"Below, front right > left", {-19, 611, 31, 512, -102, 546}, {-19, 611, 31, -454, -102, 546}}};
enum { N_F = N(vues_f), VUES_F = 3 * N_F, N_M = N(vues_m), VUES = VUES_F + 3 * N_M }; static int vue_de;
static const char *vue_nom(int k) { static char b[VUES][32]; int f = k < VUES_F, i = f ? k : k - VUES_F, n = f ? N_F : N_M; snprintf(b[k], sizeof b[k], "%s%s", i < n ? "" : i < 2 * n ? "[A] " : "[B] ", f ? vues_f[i % n].nom : vues_m[i % n].nom); return b[k]; }
static void vue_valeurs(int k, s16 *v) { memset(v, 0, 28); int f = k < VUES_F, i = f ? k : k - VUES_F, n = f ? N_F : N_M; memcpy(v, f ? vues_f[i % n].a : vues_m[i % n].a, 12); memcpy(v + 6, f ? vues_f[i % n].a : vues_m[i % n].b, 12); for (int j = 0; j < 12; j += 6) v[j] += i < n ? 0 : i < 2 * n ? -ECART : ECART; v[12] = 50; }
static const char *nom_vue(const Element *e) { for (int i = 0; i < VUES; i++) { s16 v[14]; vue_valeurs(i, v); if (!memcmp(v, e->v, 24) && (i >= VUES_F) == (e->duree > 0)) return vue_nom(i); } return "Custom"; }
static void vue_voir(int k, u32 m) { static int vu; s16 v[14]; vue_valeurs(vue_de + k, v); if (vu != vue_de + k || memcmp(v, di.e.v, sizeof v)) { vu = vue_de + k; memcpy(di.e.v, v, sizeof v); di.e.duree = vue_de ? 12 * TIC : 0; if (di.e.t + di.e.duree > cr->fin) di.e.duree = cr->fin - di.e.t; element_poser(&di.e); pl_date = gettime(); } aller_ = vue_de ? secondes(pl_date) : -1; }
static int vue_ligne(const Element *e) { for (int i = vue_de; i < (vue_de ? VUES : VUES_F); i++) { s16 v[14]; vue_valeurs(i, v); if (!memcmp(v, e->v, 24)) return i - vue_de; } return 0; }   // the list opens on the one that is there
static void vue_ici(int fin) { f32 a = clip_camera[3] * .017453293f, p = clip_camera[4] * .017453293f, d = clip_camera[5]; boussole((f32[4]){clip_camera[0] + sinf(a) * cosf(p) * d, clip_camera[1] + sinf(p) * d, clip_camera[2] + cosf(a) * cosf(p) * d, clip_camera[4]}, fin); }
static void vue_plus(void) { vue_ici(-1); }
static void page_libre(void)
{
    static const char *const noms[3] = {"Move", "Turn", "Zoom"}; int g = cur; if (cl.fin && di.e.duree) cur = di.e.t + di.e.duree; vue(); if (!part_) croix(); entete(cl.fin ? "Puts the camera where its move ends." : "Puts the camera where its move begins.", "Stage", "Camera", cl.fin ? "End" : "Start"); reste("Room", ch.reste, ch.cout); if (part_) { cur = g; return; }
    for (int i = 0; i < (manette.active == M_WIIMOTE ? 3 : 2); i++) { coin(&ed[0], 228, 0, 86, 28, 8 + 90 * i, 54, VIF); if (i == cl.mode) coin(&ed[0], 314, 0, 86, 28, 8 + 90 * i, 54, VIF); ecrire(0, 50 + 90.5f * i, 68, 12, 1, VIF, "%s", noms[i]); }
    if (!cl.cache) { vue_ici(-2 - cl.fin); ecrire(0, 367.7f, 202, 12, 0, VIF, "Speed"); ecrire(0, 405, 202, 12, 0, VIF, "[%d %%]", cl.force); for (int i = -1; i < 2; i += 2) poser_tourne(&ed[0], (i < 0 ? cl.force > 10 : cl.force < 150) ? 198 : 210, 2, 8, 8, 411.5f + 55.5f * i, 201.5f, 8, 8, 1.5708f * i, VIF); } cur = g;
}
static f32 serrer(f32 v, f32 d, f32 a, f32 b) { if (d < a) a = d; if (d > b) b = d; return v < a ? a : v > b ? b : v; }   // between a and b; d: where it was, for a camera of before that was farther
static int a_la_main(int fin)                                        // 1 = the start, or the end, is set there. Its speeds and its limits are those of extend, measured on its values
{
    int o = 6 * fin, r = -1; s16 ici[14]; memcpy(ici, di.e.v, sizeof ici); u64 d = gettime(); cl = (__typeof__(cl)){.fin = fin, .force = 100}; for (int i = 0; i < 6; i++) cl.v[i] = ici[o + i] * (i == 3 || i == 4 ? .1f : .01f); DIRE("page free camera %d\n", fin);
    while (r < 0) {
        manettes_perso = 1; image_(); manettes_perso = 0; fond_ = page_libre; u32 m = manette.menu, h = manette.dir_h, z = bouton_essai(), s = bouton_systeme(); f32 dt = secondes(d); d = gettime(); if (dt > .05f) dt = .05f; int seule = manette.active == M_WIIMOTE, bouge = 0; if (z && m & z) m = A_REMETTRE; if (!seule && cl.mode > 1) cl.mode = 0;
        f32 x = manette.px, y = manette.py, u = ((h & A_HAUT) != 0) - ((h & A_BAS) != 0), p = cl.force * .01f * dt, *v = cl.v, a = v[3] * .017453293f, b = v[4] * .017453293f, w[3] = {v[0], v[1], v[2]}; int loin = manette_tenue(A_AVANT);
        if (seule && cl.mode < 2) { x += ((h & A_DROITE) != 0) - ((h & A_GAUCHE) != 0); if (!loin) { y += u; u = 0; } }   // it has no stick: its cross does it
        else if (m & (A_GAUCHE | A_DROITE)) { int n = borner(cl.force + (m & A_DROITE ? 10 : -10), 10, 150); if (n != cl.force) son_bruit(B_CURSEUR); cl.force = n; }
        if (cl.mode == 1 && (x || y)) { v[3] += 57 * p * x; if (fabsf(v[3]) > 700) v[3] -= v[3] > 0 ? 360 : -360; v[4] = serrer(v[4] + 57 * p * y, v[4], -12, 89); bouge = 1; }
        if (cl.mode != 1 && (x || y)) { x *= 7.5f * p; y *= 7.5f * p; w[0] += x * cosf(a) - y * sinf(b) * sinf(a); w[1] += y * cosf(b); w[2] -= x * sinf(a) + y * sinf(b) * cosf(a); bouge = 1; }
        if (u && loin) { u *= 7.5f * p; w[0] -= u * cosf(b) * sinf(a); w[1] -= u * sinf(b); w[2] -= u * cosf(b) * cosf(a); bouge = 1; } else if (u) { v[5] = serrer(v[5] - 7.5f * p * u, v[5], 3, 30); bouge = 1; }   // along the way that it looks, or nearer
        for (int i = 0; i < 3; i++) v[i] = serrer(w[i], v[i], i == 1 ? 6 : -12, i == 1 ? 18 : 12);
        if (m & (A_REMETTRE | s)) { s16 q[14]; camera_base(q); if (!(m & A_REMETTRE)) { int i = element_dernier(E_CAMERA, di.e.t - 1); if (fin) memcpy(q, di.e.v, 12); else if (i >= 0) memcpy(q, cr->e[i].v + 6, 12); } for (int i = 0; i < 6; i++) v[i] = q[i] * (i == 3 || i == 4 ? .1f : .01f); bouge = 1; son_bruit(B_OK); }   // SELECT of the PSP: as without any camera; START: as it is when this one begins
        if (m & A_APRES) { cl.mode = (cl.mode + 1) % (seule ? 3 : 2); son_bruit(B_CURSEUR); } if (m & A_AUTRE) { cl.cache ^= 1; son_bruit(B_CURSEUR); }
        if (bouge) { for (int i = 0; i < 6; i++) { s16 n = roundf(v[i] * (i == 3 || i == 4 ? 10 : 100)); di.e.v[o + i] = n; if (!o && !di.e.duree) di.e.v[6 + i] = n; } element_poser(&di.e); }   // without a move it is the end that is seen
        if (m & A_OK) { son_bruit(B_OK); r = 1; } else if (m & A_RETOUR || (m & A_QUITTER && s != A_QUITTER && m != A_REMETTRE)) { son_bruit(B_RETOUR); r = 0; memcpy(di.e.v, ici, sizeof ici); element_poser(&di.e); }
        page_libre(); Aide q[12]; int n = 0; if (!seule) { q[n++] = (Aide){A_STICK, cl.mode ? "Turn" : "Move"}; q[n++] = (Aide){A_AVANT, ""}; q[n++] = (Aide){A_HAUT | A_BAS, "Centre"}; } else if (cl.mode < 2) q[n++] = (Aide){15, cl.mode ? "Turn" : "Move"}; if (!seule || cl.mode > 1) { q[n++] = (Aide){A_HAUT | A_BAS, "Zoom"}; q[n++] = (Aide){A_GAUCHE | A_DROITE, "Speed"}; } if (seule) { q[n++] = (Aide){A_AVANT, ""}; q[n++] = (Aide){A_HAUT | A_BAS, "Centre"}; }
        q[n++] = (Aide){A_APRES, "Switch"}; q[n++] = (Aide){A_AUTRE, "Values"}; q[n++] = (Aide){A_OK, "Choose"}; q[n++] = (Aide){A_RETOUR, "Back"}; if (z) q[n++] = (Aide){z, "Base"}; q[n++] = (Aide){s, "As before"}; aide(q, n); montrer();
    }
    if (r && !o && !di.e.duree && memcmp(ici, ici + 6, 12)) { memcpy(di.e.v + 6, ici + 6, 12); element_poser(&di.e); } return r;
}
static void page_elan(void)                                          // its move, from the start to the end: how fast it goes at one point
{
    vue(); entete("Left and right: a point of the move. Up and down: how fast.", "Stage", "Camera", "Acceleration"); reste("Room", ch.reste, ch.cout); if (part_) return; rectangle(0, 55, 165, 24.75f, 0x00000070); ecrire(0, 20.5f, 68, 12, 0, VIF, "Acceleration [%4d%%]", cl.force); coin(&ed[0], 0, 192, 391, 54, 42, 196, VIF);
    f32 p = cl.pos / 59.f, X = 90 + 5 * cl.pos, Y = 223 - .18f * (cl.force - 100); for (int i = 0; i < 60; i++) { f32 u = i / 59.f, c = i <= cl.pos ? cl.pos ? -cosf(M_PI * u / p) : 1 : cosf(M_PI * (u - p) / (1 - p)); rectangle(89 + 5 * i, 222 - .18f * (cl.force - 100) * c, 2, 2, VIF); }
    coin(&ed[0], 256, 102, 8, 16, X - 4, Y - 14, VIF); for (int i = -1; i < 2; i += 2) { if (i < 0 ? cl.pos > 0 : cl.pos < 59) poser_tourne(&ed[0], 270, 102, 10, 9, X + 11 * i, Y - 8, 10, 9, 1.5708f * i, VIF); poser_tourne(&ed[0], (i < 0 ? cl.force < 200 : cl.force > 0) ? 270 : 282, 102, 10, 9, 398, 223 + 18.5f * i, 10, 9, i < 0 ? 0 : 3.1416f, VIF); }
}
static int elan_page(void)                                           // 1 = done
{
    static const Aide h[] = {{A_HAUT | A_BAS, "Speed"}, {A_GAUCHE | A_DROITE, "Point"}, {A_EDITER, "Default"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int r = -1, n = 0, o = di.e.v[12], f = di.e.v[13]; f32 L = creation_date(di.e.t + di.e.duree) - creation_date(di.e.t); cl.pos = o >= 1000 ? o - 1000 : f ? o * 59 / 100 : 0; cl.force = 100 + f; fixe_ = 1; DIRE("page acceleration\n");
    while (r < 0) {
        aller_ = L * cl.pos / 59; image_(); fond_ = page_elan; u32 m = manette.menu; int a = cl.pos, b = cl.force; n = manette.dir_h & (A_HAUT | A_BAS) ? n + 1 : 0; if (m & (A_GAUCHE | A_DROITE)) cl.pos = borner(a + (m & A_DROITE ? 1 : -1), 0, 59); if (m & (A_HAUT | A_BAS)) cl.force = borner(b + (m & A_HAUT ? 1 : -1) * (n > 70 ? 5 : 1), 0, 200); if (m & A_EDITER) { cl.pos = 0; cl.force = 100; son_bruit(B_OK); }
        if (a != cl.pos || b != cl.force) { if (!(m & A_EDITER)) son_bruit(B_CURSEUR); di.e.v[12] = 1000 + cl.pos; di.e.v[13] = cl.force - 100; element_poser(&di.e); }
        if (m & A_OK) { son_bruit(B_OK); r = 1; } else if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); r = 0; } page_elan(); aide(h, 5); montrer();
    }
    fixe_ = 0; aller_ = -1; return r;
}
static void camera_page(void)
{
    static const char *const noms[] = {"Presets", "By hand", "Start position", "End position", "Move time", "Acceleration", "Preview", "Confirm"}, *const infos[] = {"Chooses a ready-made camera or move.", "Sets the camera by hand, in the show.", "Sets where the move begins.", "Sets where the move ends.", "Sets how long the move lasts, in beats.", "Sets where the move is faster or slower.", "Shows the move, with the music.", "Keeps this camera."}, *const deux[] = {"Fixed presets", "Moving presets"}; static const char *l[VUES]; for (int i = 0; i < VUES; i++) l[i] = vue_nom(i);
    s16 z[14]; camera_base(z); int depart = lg_ouvrir(E_CAMERA, "Stage", "Camera", z, noms, infos, 8, 1), fin = 0; if (di.neuf || di.e.libre) { if (di.neuf) memcpy(di.e.v, di.e.v + 6, 12); di.e.libre = 0; di.e.v[12] = 50; di.e.v[13] = 0; element_poser(&di.e); }   // it begins where the last one ended; one of the first game takes the moves of extend
    while (!fin) {
        int k = lg_ligne(1 << 6); if (k == -1) continue; Element g = di.e; int mis = 0; if (k == -2 || k == 7) { fin = 1; lg_fermer(k == 7, depart); continue; }
        if (!k) { int j = 0; while (!mis && (j = choix_vu("Stage", "Camera", "Presets", "A camera that stays there, or that moves.", deux, 2, j, NULL, NULL)) >= 0) { vue_de = j ? VUES_F : 0; ch_large = 212; ch_montre = 1; if (choix_vu("Camera", "Presets", deux[j], j ? "Chooses a ready-made move." : "Chooses a ready-made camera.", l + vue_de, j ? VUES - VUES_F : VUES_F, vue_ligne(&g), vue_voir, vue_plus) >= 0) mis = 1; else { di.e = g; element_poser(&di.e); } aller_ = -1; ch_large = 186; ch_montre = -1; } }
        if (k == 1) for (int e = 0; e >= 0 && !mis;) { if (e == 0) { if (a_la_main(0)) { memcpy(di.e.v + 6, di.e.v, 12); element_poser(&di.e); e = 1; } else e = -1; } else if (e == 1) e = a_la_main(1) ? 2 : 0; else { cl.croix = 1; if (lg_temps()) { mis = 1; ch.reste = place_reste(); ch.cout = 0; } else e = 1; cl.croix = 0; } }
        if (k == 2 || k == 3) mis = a_la_main(k - 2); if (k == 4) mis = lg_temps(); if (k == 5) mis = elan_page(); if (mis) lg_change = 1; else { di.e = g; element_poser(&di.e); } DIRE("camera from %d %d %d > %d %d %d in %d, %d at %d\n", di.e.v[0], di.e.v[3], di.e.v[5], di.e.v[6], di.e.v[9], di.e.v[11], di.e.duree, di.e.v[13], di.e.v[12]);
    }
}
// the lyrics: the words, their colour, until when they are shown
static const s16 o_couleurs[8] = {0, 3, 7, 4, 1, 2, 5, 6};
static void paroles_page(void)
{
    static const char *const noms[] = {"Words", "Colour", "Time shown", "Confirm"}, *const infos[] = {"Writes the lyrics.", "Chooses the colour of the lyrics.", "Sets how long they are shown, in beats.", "Keeps these lyrics."}; static const char *l[8]; for (int i = 0; i < 8; i++) l[i] = couleurs_[o_couleurs[i]];
    s16 z[14] = {0}; int neuf = ici_(E_PAROLES) < 0, depart = lg_ouvrir(E_PAROLES, "Stage", "Lyrics", z, noms, infos, 4, 1); if (neuf) { memset(di.e.v, 0, sizeof di.e.v); di.e.duree = pas; if (di.e.t + di.e.duree > cr->fin) di.e.duree = cr->fin - di.e.t; element_poser(&di.e); } di.v = o_couleurs;
    for (;;) {
        int k = lg_ligne(0); if (k == -1) continue; Element g = di.e; int j = 0, mis = 0;
        if (k == -2 || k == 3) { if (k == 3 && !di.e.v[1]) { creation_annuler(); cur = depart; if (!neuf) { creation_photo(); int i = ici_(E_PAROLES); if (i >= 0) element_oter(i); changer(); } return; } lg_fermer(k == 3, depart); int i = element_ici(E_PAROLES, di.e.t); if (i >= 0 && !cr->e[i].v[1]) element_oter(i); return; }   // no word: no lyrics
        if (!k) { char t[28] = ""; memcpy(t, &di.e.v[1], 26); if (clavier(t, 26, "Stage", "Lyrics")) { memset(&di.e.v[1], 0, 26); memcpy(&di.e.v[1], t, strlen(t)); mis = 1; } } if (k == 1) { for (int i = 0; i < 8; i++) if (o_couleurs[i] == di.e.v[0]) j = i; clip_exemple = "Sample of the lyrics"; mis = choix_vu("Stage", "Lyrics", "Colour", "Chooses the colour of the lyrics.", l, 8, j, di_voir, NULL) >= 0; clip_exemple = NULL; } if (k == 2) mis = lg_temps();
        if (!mis) di.e = g; element_poser(&di.e); DIRE("lyrics colour %d for %d\n", di.e.v[0], di.e.duree);
    }
}
// where a character looks: a ready-made look, or one that moves for some beats
static const struct { const char *nom; s8 de, a; } regards_p[] = {{"Normal", -1, 8}, {"At the camera", -1, 9}, {"Up", -1, 0}, {"Down", -1, 1}, {"Left", -1, 3}, {"Right", -1, 2}, {"Up right", -1, 4}, {"Down right", -1, 6}, {"Up left", -1, 5}, {"Down left", -1, 7},
    {"Up > down", 0, 1}, {"Down > up", 1, 0}, {"Left > right", 3, 2}, {"Right > left", 2, 3}, {"Up left > down right", 5, 6}, {"Up right > down left", 4, 7}, {"Down right > up left", 6, 5}, {"Down left > up right", 7, 4}, {"Middle > up", 8, 0}, {"Middle > down", 8, 1}, {"Middle > left", 8, 3}, {"Middle > right", 8, 2}, {"Middle > up right", 8, 4}, {"Middle > down right", 8, 6}, {"Middle > up left", 8, 5}, {"Middle > down left", 8, 7},
    {"Up > middle", 0, 8}, {"Down > middle", 1, 8}, {"Left > middle", 3, 8}, {"Right > middle", 2, 8}, {"Up right > middle", 4, 8}, {"Down right > middle", 6, 8}, {"Up left > middle", 5, 8}, {"Down left > middle", 7, 8}};
enum { FIXES = 10 };                                                 // the first ones, that do not move
static int nom_regard(const Element *e) { for (int i = 0; i < (int)N(regards_p); i++) if (regards_p[i].a == e->v[0] && regards_p[i].de == (e->duree ? e->v[2] - 1 : -1)) return i; return 0; }
static int re_de;                                                    // the first line of the list that is open
static void re_voir(int k, u32 m) { di.e.v[0] = regards_p[re_de + k].a; di.e.v[2] = regards_p[re_de + k].de + 1; di.e.duree = 0; element_poser(&di.e); if (di.e.v[2]) { di.e.duree = 4 * TIC; if (di.e.t + di.e.duree > cr->fin) di.e.duree = cr->fin - di.e.t; } }
static void regard_page(void)
{
    static const char *const noms[] = {"Gaze presets", "Move time", "Preview", "Confirm"}, *const infos[] = {"Chooses where the character looks.", "Sets how long the look moves, in beats.", "Shows the look, with the music.", "Keeps this look."}, *const deux[] = {"Fixed presets", "Moving presets"}; static const char *l[N(regards_p)]; for (int i = 0; i < (int)N(l); i++) l[i] = regards_p[i].nom;
    const s16 z[14] = {8, 100}; int depart = lg_ouvrir(PISTE(qui, E_REGARD), "Character", "Gaze", z, noms, infos, 4, 1); if (di.neuf) { if (di.e.v[2]) di.e.v[2] = 0; element_poser(&di.e); }
    for (;;) {
        lg.sans = di.e.duree ? 0 : 2; clip_debout = 1 + qui; int k = lg_ligne(1 << 2); if (k == -1) continue; if (k == -2 || k == 3) { lg_fermer(k == 3, depart); clip_debout = 0; return; }
        if (k == 1) { int d = di.e.duree; lg_temps(); if (d != di.e.duree) lg_change = 1; }
        else { Element g = di.e; int f = nom_regard(&g) >= FIXES, j, mis = 0; while (!mis && (f = choix_vu("Character", "Gaze", "Gaze presets", "The eyes stay there, or move.", deux, 2, f, NULL, NULL)) >= 0) { re_de = f ? FIXES : 0; j = nom_regard(&di.e) - re_de; int n = f ? N(regards_p) - FIXES : FIXES; if (j < 0 || j >= n) j = 0; if (choix_vu("Gaze", "Gaze presets", deux[f], "Chooses where the character looks.", l + re_de, n, j, re_voir, NULL) >= 0) mis = 1; else { di.e = g; element_poser(&di.e); } }
            if (mis) { element_poser(&di.e); lg_change = 1; } DIRE("page gaze %d %d %d\n", di.e.v[0], di.e.v[2], di.e.duree); }
    }
}
static struct { int coups; f32 bpm; } frappe;
static void ligne_bpm(int i, f32 y, int choisie)
{
    static const char *const l[] = {"BPM", "Beats in a bar", "Tap the beat", "First bar at (ms)", "Confirm"}; const Element *e = &cr->e[0]; char b[24] = ""; ligne_texte(y, choisie, l[i]); if (i == 0) snprintf(b, sizeof b, "%.1f", e->v[0] * .1f); if (i == 1) snprintf(b, sizeof b, "%d/4", e->v[1]); if (i == 2) { if (frappe.coups > 1) snprintf(b, sizeof b, "%d: %.1f", frappe.coups, frappe.bpm); else strcpy(b, "Press here"); } if (i == 3) snprintf(b, sizeof b, "%d", cr->decalage); ecrire(0, 262, y, 12, 2, choisie ? VIF : PALE, "%s", b);
}
static void page_bpm(void)                                           // for a music that comes without its tempo
{
    static const char *const infos[] = {"The clicks must follow the music.", "How many beats there are in a bar.", "Press in time, nine times or more: the BPM is measured.", "Until the clicks fall on the first beat of the bar.", "Goes back to the timeline."};
    static const Aide a[] = {{A_HAUT | A_BAS, "Move"}, {A_GAUCHE | A_DROITE, "Change"}, {A_EDITER, "Listen"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; static Liste l; l = (Liste){5, 0, 0}; int son = 0, change = 0; u64 d = 0, d0 = 0; f32 der = 0; frappe.coups = 0; creation_photo(); DIRE("page bpm\n");
    for (;;) {
        ouvrir_page((Page){.a = "Edit", .b = "Rhythm", .c = "Tempo by ear", .infos = infos, .l = &l, .ligne = ligne_bpm, .large = 290}); image_(); monter(&l, 7); u32 m = manette.menu; Element e = cr->e[0]; int f = vitesse();
        if (m & (A_GAUCHE | A_DROITE)) { int s = m & A_DROITE ? f : -f; if (l.c == 0) e.v[0] = borner(e.v[0] + s, 300, 3000); if (l.c == 1) e.v[1] = borner(e.v[1] + (s > 0 ? 1 : -1), 2, 4); if (l.c == 3) cr->decalage = borner(cr->decalage + s, -9999, 9999); element_poser(&e); creation_regler(); if (l.c < 2 || l.c == 3) { change = 1; son_bruit(B_CURSEUR); } }
        if (son) { f32 t = horloge(), q = creation_tic(t); if (floorf(q / TIC) != floorf(der / TIC) && t > 0) son_bruit(B_TIC); der = q; if (t > musique_duree() - 1) { musique_arreter(); son = 0; } }
        if (m & A_EDITER) { if (son) { musique_arreter(); son = 0; } else { horloge_aller(0); son = 1; der = creation_tic(0) - .5f; } }
        if (m & A_OK && l.c == 2) { if (!son) { horloge_aller(0); son = 1; der = creation_tic(0); frappe.coups = 0; } if (!frappe.coups || secondes(d) > 2) { d0 = gettime(); frappe.coups = 1; } else { frappe.coups++; frappe.bpm = 60 * (frappe.coups - 1) / secondes(d0); } d = gettime(); if (frappe.coups > 8) { e.v[0] = borner(frappe.bpm * 10 + .5f, 300, 3000); element_poser(&e); change = 1; } }
        if (m & (A_RETOUR | A_QUITTER) || (m & A_OK && l.c == 4)) { int oui = (m & A_OK) != 0; son_bruit(oui ? B_OK : B_RETOUR); musique_arreter(); if (!oui && change) oui = question("Apply the changes?", NULL, NULL); if (oui && change) changer(); else creation_annuler(); return; }
        page_liste(); aide(a, 5); montrer();
    }
}
static void ouvrir(int r, int c)                                     // line r of the timeline, line c of its page
{
    s16 z[14] = {0};
    if (r == 0) {
        int m = mesure_de(cur); if (c == 0) for (int r_ = 3; r_ > 1;) { cur = mesure_debut(m); z[0] = mesure_bpm(m) * 10 + .5f; z[1] = mesure_temps(m); r_ = editer(E_TEMPO, "Rhythm", "Settings", "Rhythm", c_tempo, 2, z, 0); if (r_ > 1) { int n = borner(m + 2 * r_ - 5, 0, MESURES - 1); if (n != m) son_bruit(B_CURSEUR); m = n; } else tempo_change(m); }
        if (c == 1) marqueurs(); if (c == 2) direct(0); if (c == 3) { page_bpm(); tempo_change(m); } return;
    }
    if (r == 1) { if (c == 0) saisie(); if (c == 1) placement(); if (c == 2) direct(1); if (c == 3) series(); if (c == 4) chance(); return; }
    cur = cur / pas * pas;
    if (r == 2) {
        int p = PISTE(qui, 0); const char *q = "Character";
        if (c == 0) do place_page(); while (autre_perso_); if (c == 1) do danse_page(); while (autre_perso_);
        if (c == 2) { z[0] = -1; directe_res(G_OBJET, p + E_OBJET, q, "Item", "Chooses the item of the character.", z); }
        static const char *l[22]; if (c == 3) { z[0] = 19; for (int i = 0; i < 22; i++) l[i] = visages_[o_visages[i]]; directe(p + E_VISAGE, q, "Expression", "Chooses the expression of the character.", l, o_visages, 22, z); } if (c == 5) { z[0] = 8; for (int i = 0; i < 9; i++) l[i] = bouches_[o_bouches[i]]; directe(p + E_BOUCHE, q, "Mouth", "Chooses the shape of the mouth.", l, o_bouches, 9, z); }
        static const char *const o[2] = {"Show", "Hide"}; if (c == 4) directe(PISTE(qui, E_JOUES), q, "Blush", "Shows or hides the blush.", o, o_oui, 2, z); if (c == 6) do regard_page(); while (autre_perso_); if (c == 7) directe(p + E_CLIGNE, q, "Blinking", "How do the eyes blink? Some expressions cannot.", clins_, o_clins, 3, z); z[0] = 1;
        if (c == 8) directe(p + E_VISIBLE, q, "Display", "Shows or hides the character.", o, o_oui, 2, z); if (c == 9) { cadre_ = 4; directe(p + E_OMBRE, q, "Shadow", "Shows or hides the shadow.", o, o_oui, 2, z); cadre_ = 1; }
    } else {
        if (c == 0) camera_page();
        if (c == 1) { z[0] = cr->n[G_DECOR] ? cr->liste[G_DECOR][0] : -1; cadre_ = 3; directe_res(G_DECOR, E_DECOR, "Stage", "Stage", "Chooses the stage.", z); cadre_ = 0; }
        if (c == 2) { z[0] = -1; z[1] = 100; directe_res(G_EFFET, E_EFFET, "Stage", "Effect", "Chooses the effect. Left and right: its speed.", z); }
        if (c == 3) paroles_page();
    }
}
static const char *const m_rythme[] = {"Settings", "Markers", "Live entry", "Tempo by ear"}, *const m_cible[] = {"Target entry", "Placement", "Live entry", "Presets", "Chance Time"}, *const m_perso[] = {"Position", "Motion", "Item", "Expression", "Blush", "Mouth", "Gaze", "Blinking", "Display", "Shadow"}, *const m_scene[] = {"Camera", "Stage", "Effect", "Lyrics"};
static const char *const i_rythme[] = {"Changes the BPM and the beats of a bar.", "Gives a colour to a beat: a sign for yourself.", "Puts markers while the music plays.", "Finds the BPM of a music and where its first bar is."}, *const i_cible[] = {"Puts targets on the beats.", "Sets where the targets are, and where they come from.", "Puts targets while the music plays.", "Fills a bar with ready-made targets.", "Sets the Chance Time."},
    *const i_perso[] = {"Sets where the character is.", "Sets a motion and its speed.", "Puts an item in a hand.", "Sets the expression.", "Shows or hides the blush.", "Sets the shape of the mouth.", "Sets where the character looks.", "Sets how the eyes blink.", "Shows or hides the character.", "Shows or hides the shadow."}, *const i_scene[] = {"Sets the camera.", "Sets the stage.", "Sets an effect.", "Writes the lyrics."};
static const struct { const char *nom, *info; const char *const *l, *const *infos; int n; } lignes_[4] = {{"Rhythm", "BPM, beats of a bar and markers.", m_rythme, i_rythme, 4}, {"Target", "The targets: which ones, when, and where on the screen.", m_cible, i_cible, 5}, {"Character", "What the characters do.", m_perso, i_perso, 10}, {"Stage", "Camera, stage, effects and lyrics.", m_scene, i_scene, 4}};
static int piste_de(int r, int c) { static const u8 s[4] = {E_CAMERA, E_DECOR, E_EFFET, E_PAROLES}, v[10] = {E_PLACE, E_DANSE, E_OBJET, E_VISAGE, E_JOUES, E_BOUCHE, E_REGARD, E_CLIGNE, E_VISIBLE, E_OMBRE}; return r == 0 ? E_TEMPO : r == 1 ? (c == 4 ? E_CHANCE : E_NOTE) : r == 2 ? PISTE(qui, v[c]) : s[c]; }

// --- copy, paste, delete: a line of a bar on the timeline, or what is on a beat in the page of a line -------------------
static int dans_ligne(int r, int p) { return r == 1 ? p == E_NOTE || p == E_CHANCE : r == 2 ? DE_PERSO(p) : r == 3 ? p >= E_CAMERA && p <= E_PAROLES : p == (r ? E_MARQUE : E_TEMPO); }
static int copiable(int r, int p) { int q = GENRE(p); return dans_ligne(r, p) && q != E_CAMERA && q != E_PAROLES && q != E_PLACE && q != E_REGARD; }   // with its bar
static int emporte(int r, const Element *e) { return copiable(r, e->piste) && !(e->piste == E_NOTE && e->duree); }   // nor the held targets
static void copier(int r, int piste)                                 // piste: -1 for the whole line of the bar
{
    if (!r && cr->musique >= DU_JEU) { son_bruit(B_REFUS); return; }   // the tempo of the songs of the game stays
    int a = mesure_debut(mesure_de(cur)), b = mesure_debut(mesure_de(cur) + 1); if (piste >= 0) { int i = ici_(piste); if (i < 0) { son_bruit(B_REFUS); return; } presse[0] = cr->e[i]; presse_t = presse[0].t; n_presse = 1; presse_ligne = 0; }
    else { int n = 0; for (u32 i = 0; i < cr->combien && n < 256; i++) { const Element *e = &cr->e[i]; if (e->t >= a && e->t < b && emporte(r, e)) n++; } if (!n) { son_bruit(B_REFUS); return; } n_presse = 0; for (u32 i = 0; n_presse < n; i++) { const Element *e = &cr->e[i]; if (e->t >= a && e->t < b && emporte(r, e)) { presse[n_presse] = *e; presse[n_presse++].t -= a; } } presse_ligne = r + 1; presse_t = a; }
    son_bruit(B_OK);
}
static struct { int r, deb, cache, edite; } te;                       // deb: the first bar that is seen; cache: without the timeline; edite: copies and deletes, 2 while it asks: the page keeps its light, without its numbers (extend)
static void supprimer(int r, int piste)
{
    int m = mesure_de(cur), a = mesure_debut(m), b = mesure_debut(m + 1), n = piste >= 0 && ici_(piste) >= 0; if (piste < 0) for (u32 i = 0; i < cr->combien; i++) n += cr->e[i].t >= a && cr->e[i].t < b && cr->e[i].t + r > 0 && dans_ligne(r, cr->e[i].piste); if (!n) { son_bruit(B_REFUS); return; }
    son_bruit(B_OK); if (piste < 0) { te.edite = 2; demander_clair = 1; int oui = question("What is in this bar will be deleted.", "Is that all right?", ""); te.edite = 1; demander_clair = 0; if (!oui) return; } creation_photo(); if (piste >= 0) element_oter(ici_(piste)); else for (int i = cr->combien; i--;) if (cr->e[i].t >= a && cr->e[i].t < b && dans_ligne(r, cr->e[i].piste)) element_oter(i);
    if (!r) tempo_change(m); changer();
}
static void coller(int r, int piste)
{
    int m = mesure_de(cur), a = mesure_debut(m), b = mesure_debut(m + 1), refus = 0; if (!n_presse) return;                              // no text there in the game, and no noise
    if (piste >= 0 ? presse_ligne || (presse[0].piste != piste && (!DE_PERSO(presse[0].piste) || GENRE(presse[0].piste) != GENRE(piste))) : presse_ligne != r + 1) { son_bruit(B_REFUS); return; } if (r == 1 && !m) { son_bruit(B_REFUS); return; }
    creation_photo(); if (piste < 0) for (int i = cr->combien; i--;) if (cr->e[i].t >= a && cr->e[i].t < b && copiable(r, cr->e[i].piste)) element_oter(i); if (piste < 0 && r == 1) for (int i = 0; i < n_presse; i++) if (presse[i].piste == E_CHANCE) effacer(E_CHANCE, 0, 65535);
    for (int i = 0; i < n_presse; i++) { Element e = presse[i]; if (piste >= 0) { e.piste = piste; e.t = cur / pas * pas; int k = ici_(piste); if (k >= 0) element_oter(k); if (piste == E_CHANCE) effacer(E_CHANCE, 0, 65535); } else e.t += a; if ((piste < 0 && e.t >= b) || e.t + e.duree > toute() || (e.piste == E_NOTE && !note_libre(e.t, e.duree, -1)) || !element_poser(&e)) refus++; }
    if (place_reste() < 0 || refus == n_presse) { creation_annuler(); son_bruit(B_REFUS); return; } if (!r) tempo_change(m); changer(); son_bruit(B_OK);
}

// --- the page of a line -------------------------------------------------------------------------------------------------
static struct { int r, edite; Liste l[4]; } li;                       // edite: copies and deletes
static void page_ligne(void)
{
    int r = li.r, c = li.l[r].c, p = piste_de(r, c), i = ici_(p); vue(); if (li.edite) rectangle(0, 20, 480, 236, 0x00000080);
    entete(lignes_[r].infos[c], li.edite ? "Edit mode" : "Edit", li.edite ? NULL : lignes_[r].nom, NULL); reste("Room", place_reste(), !r || (r == 1 && !li.edite) ? -1 : i >= 0 ? 0 : element_cout(p)); gris_ = !r && !mesure_de(cur) ? 4 : 0; volet_noms(lignes_[r].l, &li.l[r]); gris_ = 0; bande(p, !r ? "Rhythm" : r == 1 ? (c == 4 ? "Chance Time" : "Target") : lignes_[r].l[c], r != 0, 1); if (r == 2 && !li.edite) badge();
    static const struct { u8 r, c; const Champ *f; } dits[] = {{2, 0, NULL}, {2, 1, c_danse}, {2, 2, c_objet}, {2, 3, c_visage}, {2, 4, c_joues}, {2, 5, c_bouche}, {2, 6, NULL}, {3, 0, NULL}, {2, 7, c_clin}, {2, 8, c_voir}, {2, 9, c_ombre}, {3, 1, c_decor}, {3, 2, c_effet}};
    if (i >= 0) for (int k = 0; k < (int)N(dits); k++) if (dits[k].r == r && dits[k].c == c) { char b[32]; if (dits[k].f) valeur(b, dits[k].f, &cr->e[i]); else strcpy(b, c ? regards_p[nom_regard(&cr->e[i])].nom : r == 2 ? nom_place(&cr->e[i]) : nom_vue(&cr->e[i])); poser(&ed[0], 228, 28, 16, 18, 306, 64, 16, 18, VIF); poser(&ed[0], 244, 28, 112, 18, 387, 64, 146, 18, VIF); poser(&ed[0], 356, 28, 16, 18, 468, 64, 16, 18, VIF); ecrire(0, 307, 64, 12, 0, VIF, "%s", b); }
}
static void page_piste(int r)
{
    static const Aide a[] = {{A_HAUT | A_BAS, "Item"}, {A_GAUCHE | A_DROITE, "Beat"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_AUTRE, "Edit"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}, a0[] = {{A_HAUT | A_BAS, "Item"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}, e[] = {{A_HAUT | A_BAS, "Item"}, {A_GAUCHE | A_DROITE, "Beat"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Copy"}, {A_AUTRE, "Delete"}, {A_OK, "Paste"}, {A_RETOUR, "Back"}};
    li.r = r; li.edite = 0; li.l[r].n = lignes_[r].n - (!r && airs[cr->musique].fichier[0] != 'u');   // the tempo by ear is for the musics that come without it
    li.l[r].c = li.l[r].h = 0; des = r == 1; DIRE("page track %d\n", r);
    for (;;) {
        image_(); suivre(); fond_ = page_ligne; li.r = r; monter(&li.l[r], 4); u32 m = manette.menu; int c = li.l[r].c; cadre_ = r == 2 ? c > 2 && c < 8 ? 2 : 1 : 0; if (r && m & A_GAUCHE) deplacer(-1); if (r && m & A_DROITE) deplacer(1); if (m & A_AVANT) mesure(-1); if (m & A_APRES) mesure(1);
        if (li.edite) { int p = piste_de(r, c); if (m & A_EDITER) copier(r, p); if (m & A_AUTRE) supprimer(r, p); if (m & A_OK) coller(r, p); if (m & (A_RETOUR | A_QUITTER)) { li.edite = n_presse = 0; son_bruit(B_RETOUR); } page_ligne(); aide(e, 8); montrer(); continue; }
        if (m & A_EDITER) ecouter(); if (r && m & bouton_essai()) { menu_essai(); DIRE("page track %d\n", r); continue; } if (r == 2 && changer_qui(m)) continue; if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); stop(); cadre_ = des = 0; return; } if (r && m & A_AUTRE) { stop(); li.edite = 1; n_presse = 0; son_bruit(B_OK); }
        if (m & A_OK && !r && c == 2 && !mesure_de(cur)) { son_bruit(B_REFUS); m &= ~A_OK; }   // the live entry begins in the second bar
        if (m & A_OK) { stop(); son_bruit(B_OK); ouvrir(r, c); li.l[r].h = c > 3 ? c - 3 : 0; DIRE("page track %d\n", r); continue; }
        page_ligne(); if (r) barre(a, 8, 1, r == 2 && cr->module[1][0] ? "Change character" : NULL); else aide(a0, 6); montrer();
    }
}

// --- the timeline: ten bars, four lines, and the one of the end ---------------------------------------------------------
static int dessous;                                                  // the menu of the trial is over the page
static void suivre_fenetre(void) { int m = mesure_de(cur); if (m < te.deb) te.deb = m; if (m > te.deb + 9) te.deb = m - 9; }
static void page_temps(void)
{
    int mm = mesure_de(cur), nm = mesure_de(cr->fin), r = te.r; suivre_fenetre(); int d = te.deb; vue(); if (te.edite) rectangle(0, 0, 480, 272, 0x00000080); if (!te.cache) poser(&ed[3], 481, 0, 2, 156, 240, 139, 480, 156, VIF);
    static const char *const sans[4] = {"", ", without the held ones", ", without the position and the gaze", ", without the camera and the lyrics"}; char copie[64]; if (n_presse && presse_ligne) snprintf(copie, sizeof copie, "%s: copied%s.", lignes_[presse_ligne - 1].nom, sans[presse_ligne - 1]);
    entete(te.edite ? n_presse ? copie : "Copies and deletes the lines of a bar." : te.cache ? "Shows the creation without the timeline." : r == 4 ? "Sets the bar where the song ends." : lignes_[r].info, te.edite ? "Edit mode" : "Edit", NULL, NULL); reste("Room", place_reste(), -1);
    coin(&ed[3], 0, 0, 480, 27, 0, 229, VIF); coin(&ed[3], 0, 78, 40, 14, 62, 235, VIF); rectangle(65, 238, 34, 8, 0x484848FF); ecrire(0, 82, 242, 11, 1, VIF, "1 bar"); coin(&ed[3], 40, 82, 275, 7, 102, 239, VIF); coin(&ed[3], 315, 78, 20, 14, 377, 235, VIF); coin(&ed[3], 335, 78, 20, 14, 397, 235, VIF); rectangle(380, 238, 34, 8, 0x484848FF); ecrire(0, 397, 242, 11, 1, VIF, "%d", MESURES);
    rectangle(103 + 265.f * mm / MESURES, 241, 10, 3, VIF); rectangle(107 + 265.f * nm / MESURES, 240, 2, 5, 0x90F000FF);   // where the cursor is, and the end
    if (te.cache) { rectangle(0, 49, 100, 42, 0x00000070); ecrire(0, 12, 61, 12, 0, VIF, "%s", heure(maintenant())); ecrire(0, 12, 81, 12, 0, VIF, "Bar %d", mm + 1); return; }
    signe(A_AVANT, 89, 76, d > 0); signe(A_APRES, 404, 76, d < MESURES - 10); u8 plein[4][10]; memset(plein, 0, sizeof plein);
    int a0 = mesure_debut(d), a1 = mesure_debut(d + 10); for (u32 i = 0; i < cr->combien; i++) { const Element *e = &cr->e[i]; if (e->t < a0) continue; if (e->t >= a1) break; for (int j = 0; j < 4; j++) if (dans_ligne(j, e->piste)) plein[j][mesure_de(e->t) - d] = 1; }
    for (int i = 0; i < 10 && d + i < MESURES; i++) { coin(&ed[3], 415, 78, 26, 14, 103 + 30 * i, 75, marques_[marque(mesure_debut(d + i), mesure_debut(d + i + 1))]); if (!part_ && !dessous && te.edite < 2) ecrire(0, 116 + 30 * i, 82, 12, 1, VIF, "%d", d + i + 1); }   // no numbers under a window or a question (extend)
    for (int j = 0; j < 4; j++) {
        f32 y = 105 + 25 * j; poser(&ed[3], 147, 107, 18, 16, 9, y, 18, 16, VIF); poser(&ed[3], 160, 107, 4, 16, 33.5f, y, 31, 16, VIF); poser(&ed[3], 196, 107, 53, 16, 75.5f, y, 53, 16, VIF); ecrire(0, 21, y + .4f, 12, 0, VIF, "%s", lignes_[j].nom);
        for (int i = 0; i < 10 && d + i < MESURES; i++) { f32 x = 102 + 30 * i, Y = 93 + 25 * j; if (j == 1 && !(d + i)) coin(&ed[3], 414, 93, 30, 24, x, Y, VIF); else coin(&ed[3], 382, 79, 30, 24, x, Y, VIF); if (plein[j][i]) coin(&ed[0], te.edite && n_presse && presse_ligne == j + 1 && presse_t == mesure_debut(d + i) ? 264 : 296, 130, 32, 26, x - 1, Y - 1, VIF); if (j == r && d + i == mm) coin(&ed[0], 232, 130, 32, 26, x - 1, Y - 1, VIF); }
    }
    if (te.edite < 2) ecrire(0, 15.5f, 204, 12, 0, VIF, "%s", heure(maintenant())); f32 g = d ? 87 : 107, x = nm < d + 10 ? 118 + 30 * (nm > d ? nm - d : 0) : 417; rectangle(g, 204, x - g, 1, VIF); if (r == 4 && !te.edite) coin(&ed[3], 381, 104, 32, 22, 102 + 30 * (mm - d), 193, VIF);
    if (!d) coin(&ed[0], 293, 102, 24, 14, 105, 196, VIF); if (nm >= d && nm < d + 10) coin(&ed[0], 319, 102, 21, 14, 107 + 30 * (nm - d), 196, VIF); if (mm != nm) coin(&ed[0], 319, 102, 21, 14, 107 + 30 * (mm - d), 196, 0xFFFFFF80);
}
static int demande_systeme(u32 m) { return m & bouton_systeme() || (EN_CLASSIQUE(manette.active) && m & A_QUITTER); }
static int systeme(void);
static int principal_(void)                                          // -> systeme()
{
    static const Aide a[] = {{15, "Move"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_AUTRE, "Edit"}, {A_OK, "Choose"}, {A_RETOUR, "Hide"}}, a2[] = {{A_GAUCHE | A_DROITE, "Move"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_EDITER, "Listen"}, {A_RETOUR, "Back"}}, e[] = {{15, "Move"}, {A_AVANT, ""}, {A_APRES, "Bar"}, {A_AUTRE, "Delete"}, {A_EDITER, "Copy"}, {A_OK, "Paste"}, {A_RETOUR, "Back"}};
    memset(&te, 0, sizeof te); arriver(); DIRE("page timeline\n");
    for (;;) {
        image_(); suivre(); fond_ = page_temps; u32 m = manette.menu; int n = te.edite ? 4 : 5; if (m & A_EDITER && !te.edite) ecouter();
        if (te.cache) { if (m & A_GAUCHE) deplacer(-1); if (m & A_DROITE) deplacer(1); if (m & A_AVANT) mesure(-1); if (m & A_APRES) mesure(1); if (m & (A_RETOUR | A_QUITTER)) { te.cache = 0; son_bruit(B_RETOUR); } page_temps(); aide(a2, 5); montrer(); continue; }
        te.r = bouger(te.r, n, A_HAUT, A_BAS); int mm = mesure_de(cur); if (m & A_GAUCHE) mesure(-1); if (m & A_DROITE) mesure(1);
        if (m & (A_AVANT | A_APRES)) { int v = m & A_APRES ? 10 : -10, k = mm - te.deb; te.deb = borner(te.deb + v, 0, MESURES - 10); if (te.deb + k != mm) mesure(te.deb + k - mm); } if (m & 15 || m & (A_AVANT | A_APRES)) cur = mesure_debut(mesure_de(cur));
        if (te.edite) { if (m & A_EDITER) copier(te.r, -1); if (m & A_AUTRE) supprimer(te.r, -1); if (m & A_OK) coller(te.r, -1); if (m & (A_RETOUR | A_QUITTER)) { te.edite = n_presse = 0; son_bruit(B_RETOUR); } page_temps(); aide(e, 7); montrer(); continue; }
        if (m & bouton_essai()) { menu_essai(); DIRE("page timeline\n"); continue; } if (demande_systeme(m)) { stop(); son_bruit(B_OK); int s = systeme(); if (s) return s; DIRE("page timeline\n"); continue; }
        if (m & A_RETOUR) { te.cache = 1; son_bruit(B_OK); } if (m & A_AUTRE) { stop(); te.edite = 1; n_presse = 0; if (te.r > 3) te.r = 3; son_bruit(B_OK); }
        if (m & A_OK) {
            stop(); mm = mesure_de(cur); if (te.r == 1 && !mm) { son_bruit(B_REFUS); continue; } if (te.r < 4) { son_bruit(B_OK); cur = mesure_debut(mm); page_piste(te.r); cur = mesure_debut(mesure_de(cur)); DIRE("page timeline\n"); continue; }
            int f = mesure_debut(mm); if (!mm || f >= creation_tic(musique_duree() - .5f)) son_bruit(B_REFUS); else { son_bruit(B_OK); creation_photo(); cr->fin = f; changer();   // it stops where this bar begins (extend)
                DIRE("end at tic %d\n", cr->fin); }
        }
        page_temps(); barre(a, 7, 1, "System"); montrer();
    }
}

// --- a new creation: its music, then seven steps ------------------------------------------------------------------------
static int base_;                                                      // the page comes from System: alone, without the steps before and after it
static struct { Liste l; int onglet, joue; u8 a[2 * DU_JEU]; } mu;    // a: their numbers in airs; joue: the one that is heard, -1 = none
static int chanson_de(int a) { int i = 0; while (i < n_chansons && (int)chansons[i].numero != a - DU_JEU) i++; return i; }   // the one of the lesson is after all the others
static void ligne_air(int i, f32 y, int choisie) { int a = mu.a[i]; if (a < DU_JEU && ed[5].l && airs[a].fichier[0] == 'e') poser(&ed[5], 0, 14 * a, 224, 14, 32 + 112, y + .5f, 224, 14, choisie ? VIF : PALE); else if (a >= airs_dlc && a < DU_JEU) { const Dlc *q = &dlc[a - airs_dlc]; if (q->titre.l) dlc_ecrit(&q->titre, 32, y, 400, 0, choisie ? VIF : PALE, 1); else ligne_texte(y, choisie, "No Title"); } else if (a < DU_JEU) ligne_texte(y, choisie, airs[a].nom); else titre_chanson(chanson_de(a), 32, y, 400, 0, choisie ? VIF : PALE); }
static void vide_airs(void) { if (!mu.l.n && la_liste() > 0) ecrire(0, 230, 151, 12, 1, VIF, "No music found."); }
static void page_musiques(void) { page_liste(); vide_airs(); }
static u64 mu_t;      // when the piece that is heard has started
static void taire(void) { if (mu.joue >= 0) { musique_fermer(); mu.joue = -1; } }
static const char *airs_a = "Edit Mode"; static int airs_v;            // from which page; what is done with the music there: 0 a creation is made, 1 played, 2 watched
static int page_airs(int de)                                          // a number in airs, -1 = back. de: where the cursor is put, -1 = where it was
{
    static const char *const airs_i[3][2] = {{"Makes a creation with a music of the game.", "Makes a creation with one of your own musics."}, {"Plays a creation with a music of the game.", "Plays a creation with one of your own musics."}, {"Shows a creation with a music of the game.", "Shows a creation with one of your own musics."}};
    static const Aide q[] = {{15, "Move"}, {A_AVANT, ""}, {A_APRES, "Switch"}, {A_EDITER, "Listen"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int neuf = !mu.l.n || de >= 0; static Liste gardee; if (de >= 0) mu.onglet = airs[de].fichier[0] == 'u'; mu.joue = -1; arriver(); DIRE("page musics\n");
    for (;;) {
        if (neuf) { mu.l = (Liste){0}; if (!mu.onglet) for (int i = -1; i < n_chansons; i++) { u32 k = chansons[i < 0 ? n_chansons : i].numero; if (k < DU_JEU && airs[DU_JEU + k].bpm) mu.a[mu.l.n++] = DU_JEU + k; } for (u32 i = 0; i < catalogue->airs; i++) if ((airs[i].fichier[0] == 'u') == mu.onglet) mu.a[mu.l.n++] = i; for (int i = 0; i < mu.l.n; i++) if (mu.a[i] == de) mu.l.c = i; mu.l.h = borner(mu.l.c - 2, 0, mu.l.n > 6 ? mu.l.n - 6 : 0); if (neuf > 1 && gardee.n == mu.l.n) mu.l = gardee; neuf = 0; de = -1; }
        ouvrir_page((Page){.a = base_ ? "System" : airs_a, .b = base_ ? "Basic settings" : "Music", .c = base_ ? "Music" : NULL, .info = airs_i[airs_v][mu.onglet], .tete = mu.onglet ? "Your musics" : "Music list", .l = &mu.l, .ligne = ligne_air, .large = 464, .memoire = 1, .cout = -1, .fleches = mu.onglet ? 1 : 3}); fond_ = page_musiques;      // the imported data are on its left, their musics are its last tab
        image_(); u32 m = manette.menu; liste_bouger(&mu.l, 6); if (m & A_AVANT && !mu.onglet) { taire(); son_bruit(B_PAGE); partir(); demander(fond_, 0, "There is no imported data.", NULL, NULL); continue; }
        if (m & (mu.onglet ? A_AVANT : A_APRES)) { if (mu.onglet) taire(); if (!mu.onglet) gardee = mu.l; mu.onglet ^= 1; neuf = 1 + !mu.onglet; son_bruit(B_PAGE); continue; }   // back on the list, on the same music
        if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); partir(); taire(); if (!base_) mu.l.n = mu.onglet = 0; return -1; } if (m & A_OK && mu.l.n) { son_bruit(B_OK); partir(); taire(); return mu.a[mu.l.c]; }   // from the choice of the mode it opens again on the first tab (extend)
        if (m & A_EDITER && mu.l.n) {
            int a = mu.a[mu.l.c], b = mu.joue; u64 d = gettime(); son_bruit(B_OK); taire();
            if (a != b && !musique_ouvrir(airs[a].fichier, 0, 0)) { f32 r = .165f - secondes(d); musique_retard(r > 0 ? r : 0); musique_lancer(0, 0, V_CHANSON); mu.joue = a; mu_t = d; DIRE("listen to %s\n", airs[a].fichier); }
        }
        if (mu.joue >= 0 && secondes(mu_t) > musique_duree() + .7f) taire();
        page_musiques(); aide(q, 6); montrer();
    }
}
static const char *const marches_[] = {"Edit Mode", "Music", "Module", "Motion", "Item", "Stage", "Effect", "Sound"};
static Page marche(int e, const char *info) { int i = e < 2 ? 2 : e + 1; return (Page){.a = base_ ? "System" : marches_[i - 2], .b = base_ ? "Basic settings" : marches_[i - 1], .c = marches_[i], .info = info, .etape = base_ ? 0 : e + 1, .memoire = e > 0, .cout = -1}; }   // the page of the step e: 0 and 1 the modules, 2 to 5 the things, 6 the sound
static u32 touches_pas(void) { return manette.menu & ~(base_ ? A_AVANT | A_APRES : 0); }
static void barre_pas(const Aide *q, int n, int start) { static Aide b[12]; int k = 0; for (int i = 0; i < n; i++) if (!base_ || i < 1 || i > 2) b[k++] = q[i]; if (start && cr->module[1][0]) b[k++] = (Aide){bouton_systeme(), "Change character"}; aide(b, k); }   // q[1] and q[2]: the steps before and after
static const char *nom_module(const char *c) { return c[0] ? boutique_module(c) : "None"; }
static void icone(int genre, f32 y, int choisie) { coin(&petits, 33, genre ? 94 : 79, 11, 11, 18, y - 5.5f, choisie ? VIF : PALE); }   // 0 add, 1 confirm; as pale as its line
static int e_, g_;                                                     // the step, and which list it fills; -1 = none, for the modules
static void ligne_choix(int i, f32 y, int choisie) { if (i) { icone(1, y, choisie); ligne_texte(y, choisie, "Confirm"); } else ligne_texte(y, choisie, e_ < 2 ? nom_module(cr->module[e_]) : pg.noms[0]); }
// the catalogue: one long list for each kind, in the order of the game
enum { ATTENTE = 1000 };                                              // the motion that is always there
static struct { Liste l; int vu, rien, dernier; u8 *d[2]; Scene *s[2]; Image im; u64 t0; f32 a; char m[8]; } ca;   // vu: the one that is shown on the right, -1 = none; rien: its first lines, « None » and for the motions « Idling »; dernier: 1 + the last one that was chosen since the page of this step is there; a: how the character of a module is turned; m: the module that is chosen
static int id_de(int i) { return i < ca.rien ? -1 - i : ordre_[g_][i - ca.rien]; }
static int choisi_la(int v) { if (v == -2) return 1; for (int k = 0; k < cr->n[g_]; k++) if (cr->liste[g_][k] == v) return 1; return 0; }
static void set_(f32 y) { coin(&petits, 0, 90, 20, 8, 17, y - 7, VIF); }
static void ligne_objet(int i, f32 y, int choisie) { int v = id_de(i); if (choisi_la(v)) set_(y); ligne_texte(y, choisie, v == -1 ? "None" : v < 0 ? "Idling" : catalogue_nom(g_, v)); }
static int a_deux(void) { return g_ == G_DANSE || g_ == G_OBJET; }     // what each of the two can show
static Perso *debout(void) { return clip_perso(g_ < 0 ? e_ : a_deux() ? qui : 0); }
static void apercu_fermer(void)
{
    if (ca.vu < 0) return; GX_DrawDone(); if (debout()) perso_danser(debout(), clip_fin_danse(), 0, 1); for (int i = 0; i < 2; i++) { if (ca.s[i]) scene_fermer(ca.s[i]); free(ca.d[i]); ca.s[i] = NULL; ca.d[i] = NULL; } image_rendre(&ca.im); ca.vu = -1;
}
static void apercu_placer(Perso *p, f32 a) { f32 o[3] = {0, 0, 0}; perso_placer(p, o, a); if (!(cr->libre & 2)) perso_grandir(p, GRANDEURS[perso_carrure(clip_qui(g_ < 0 ? e_ : a_deux() ? qui : 0))]); }   // as tall as in the show
static void apercu_ouvrir(int v)
{
    apercu_fermer(); if (v < 0) return; page_liste(); ecrire(0, 313.5f, 126, 11, 1, 0xFFFFFFA0, "NOW LOADING"); aide(aide_a, aide_n); montrer(); if (!clip_pret()) clip_charger(); Perso *p = debout(); if (!p) return; char f[16] = "";
    apercu_placer(p, 0); perso_visage_debut(p); perso_danser(p, clip_fin_danse(), 0, 1); int rate = 0; for (int h = 0; h < 2 && g_ == G_OBJET; h++) if (v == DEUX_MAINS || (v & 1) == h) { s32 a[5] = {0, h, TIENT}; perso_ordre(p, 20, a, 0); }   // the hand closes on it
    if (g_ == G_DECOR && v >= ILLUS) { res_nom(f, g_, v); if (v < FOND_BLANC) rate = image(&ca.im, f); }
    else if (g_ >= 0 && v != ATTENTE) for (int i = 0; i <= (g_ == G_OBJET && v == DEUX_MAINS); i++) { res_nom(f, g_, g_ == G_OBJET && v == DEUX_MAINS ? 2 + i : v); ca.d[i] = charger(f, NULL); if (ca.d[i] && g_ == G_DANSE) perso_danser(p, ca.d[i], 0, 1); else if (ca.d[i]) ca.s[i] = scene_ouvrir(ca.d[i]); rate |= !ca.d[i]; }
    (void)rate; ca.vu = v; ca.t0 = gettime(); DIRE("catalogue %d %d %s\n", g_, v, rate ? "FAILS" : "loaded");
}
static void apercu(void)                                               // she stands on the right of the list, with this thing; nobody with a stage or an effect
{
    static const f32 vues[3][6] = {{-3.65f, 4.25f, 0, 0, 0, 18}, {-1.95f, 4.0f, 0, 0, 0, 8.8f}, {0, 4.4f, 0, 30, 1.3f, 26}};
    Perso *p = debout(); if (ca.vu < 0 || !p) return; if (g_ == G_DECOR && ca.vu >= ILLUS) { fond_peint(ca.vu, &ca.im); return; } f32 t = secondes(ca.t0); if (g_ < 0 || g_ == G_OBJET) apercu_placer(p, ca.a); perso_poser(p, t, t); M44 k; f32 fov, pres, loin; if (g_ == G_DECOR && ca.s[0] && scene_camera(ca.s[0], 1, t, k, &fov, &pres, &loin)) scene_regarder(k, fov, pres, loin); else camera_voir(vues[g_ == G_OBJET ? 1 : g_ == G_DECOR ? 2 : 0]);   // a stage comes with its own camera
    if (g_ < G_DECOR) perso_dessiner(p); else if (g_ == G_DECOR && ca.s[0]) scene_dessiner(ca.s[0], 0, t, 0, 1);
    static M44 mm[2]; for (int i = 0; i < 2; i++) if (g_ == G_OBJET && ca.s[i]) { const f32 *w = perso_os(p, (ca.vu == DEUX_MAINS ? i : ca.vu & 1) ? "R_hand" : "L_hand"); if (w) { memcpy(mm[i], w, sizeof *mm); for (int k = 0; k < 3; k++) mm[i][k][3] = 0; mm[i][3][3] = 1; scene_placer(mm[i]); scene_dessiner(ca.s[i], 0, t, 0, 1); scene_placer(NULL); } }
    const Groupe *gr = g_ == G_EFFET && ca.s[0] ? scene_groupe(ca.s[0], 0) : NULL; if (gr && gr->couche != 1) scene_dessiner(ca.s[0], 0, t, 0, 1); scene_transparents(1); if (gr && gr->couche == 1) { GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE); scene_dessiner(ca.s[0], 0, t, 1, 1); scene_transparents(0); } a_plat();
}
static void sous_liste(void) { apercu(); if (a_deux()) badge(); }
static int autre(u32 m) { int v = ca.vu; if (!a_deux() || !cr->module[1][0] || !(m & bouton_systeme())) return 0; apercu_fermer(); changer_qui(m); apercu_ouvrir(v); return 1; }   // the other character shows it at once
static u32 image_perso(void)                                          // an image of a page of the modules: the stick turns her, SELECT puts her back; -> the buttons
{
    static u64 av; manettes_perso = 1; image_(); manettes_perso = 0; u64 d = gettime(); f32 dt = ticks_to_microsecs(d - av) * 1e-6f; av = d; ca.a += manette.px * 60 * (dt > .05f ? 1 / 60.f : dt);
    u32 z = bouton_essai(); if (z && manette.menu & z) { ca.a = 0; manette.menu &= ~z; } return manette.menu;
}
static void barre_perso(const Aide *q, int n) { static Aide b[12]; memcpy(b, q, n * sizeof *q); if (bouton_essai()) { b[n++] = (Aide){bouton_essai(), "Reset"}; b[n++] = (Aide){A_STICK, "Turn"}; } barre_pas(b, n, g_ == G_OBJET); }
static const char *const infos_module[2] = {"Chooses the module A.", "Chooses the module B. There can be nobody."};
static int module_la(int i, char *c) { c[0] = 0; if (i < ca.rien) return 1; module_code(i - ca.rien, c); return boutique_libre(G_MODULES, CLE_MODULE(atoi(c), atoi(c + 3))); }   // the module of a line, and whether it is theirs
static void ligne_module(int i, f32 y, int choisie) { char c[8]; int la = module_la(i, c); if (c[0] && !strcmp(c, ca.m)) set_(y); ligne_texte(y, choisie, !c[0] ? "None" : la ? boutique_module(c) : FERME); }
static void sans_import(void) { son_bruit(B_PAGE); message("There is no imported data.", NULL); }   // the tab on the right of each list
static void changer_module(int c)                                     // the list of all the modules
{
    static const Aide q[] = {{15, "Move"}, {A_AVANT, ""}, {A_APRES, "Switch"}, {A_EDITER, "Preview"}, {A_AUTRE, "Next character"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; char t[8]; strcpy(ca.m, cr->module[c]); ca.rien = c; ca.l = (Liste){modules_combien() + c, 0, 0}; for (int i = 0; i < ca.l.n; i++) { module_la(i, t); if (!strcmp(t, ca.m)) ca.l.c = i; } ca.l.h = ca.l.c < 6 ? 0 : borner(ca.l.c, 0, ca.l.n - 6); DIRE("page module list %c\n", 'A' + c);
    for (;;) {
        Page p = marche(e_ = c, infos_module[c]); p.l = &ca.l; p.ligne = ligne_module; p.tete = "Default"; p.fleches = 2; p.dessous = sous_liste; int la = module_la(ca.l.c, t); p.cout = c && la ? ecart_cout(module_cout(t) - module_cout(ca.m)) : 0; ouvrir_page(p); u32 m = image_perso(); liste_bouger(&ca.l, 6); la = module_la(ca.l.c, t); int i = ca.l.c, perso_ = t[0] ? atoi(t) : -1, fin = 0;
        if (m & A_AUTRE) { do { i = (i + 1) % ca.l.n; module_la(i, t); } while (t[0] && atoi(t) == perso_); ca.l.c = i; ca.l.h = i <= ca.rien ? 0 : borner(i, 0, ca.l.n - 6); son_bruit(B_CURSEUR); continue; }   // from « None » to Miku the list stays at its top (extend)
        if (m & A_EDITER) { son_bruit(la && t[0] ? B_OK : B_REFUS); if (la && t[0]) { apercu_fermer(); strcpy(cr->module[c], t); apercu_ouvrir(0); } }
        if (m & A_APRES) { strcpy(cr->module[c], ca.m); apercu_fermer(); sans_import(); return; } if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); fin = 1; } else if (m & A_OK) { char g[8]; strcpy(g, cr->module[c]); strcpy(cr->module[c], t); if (la && c && creation_chargement() > CAPACITE) { strcpy(cr->module[c], g); son_bruit(B_REFUS); } else { strcpy(cr->module[c], g); la &= !t[0] || strcmp(t, ca.m); son_bruit(la ? B_OK : B_REFUS); fin = 2 * la; } }   // the one that is already there is refused (extend)
        if (fin) { partir(); apercu_fermer(); strcpy(cr->module[c], fin == 2 ? t : ca.m); if (strcmp(cr->module[c], ca.m)) { if (!cr->module[1][0]) qui = 0; changer(); } return; }
        page_liste(); barre_perso(q, 7); montrer();
    }
}
static int etape_module(int c)                                        // 1 the next step, -1 the one before
{
    static const Aide q[] = {{15, "Move"}, {A_AVANT, "Before"}, {A_APRES, "Next"}, {A_EDITER, "Preview"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; static Liste l; l = (Liste){2, 0, 0}; g_ = ca.vu = -1; ca.a = 0; DIRE("page module %c\n", 'A' + c);
    for (;;) {
        Page p = marche(e_ = c, infos_module[c]); p.l = &l; p.ligne = ligne_choix; p.tete = c ? "Module B" : "Module A"; p.dessous = sous_liste; ouvrir_page(p); image_perso(); u32 m = touches_pas(); liste_bouger(&l, 6);
        if (m & A_APRES || (m & A_OK && l.c)) { son_bruit(B_OK); partir(); apercu_fermer(); return 1; } if (m & (A_AVANT | A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); partir(); apercu_fermer(); return -1; }
        if (m & A_EDITER) { son_bruit(cr->module[c][0] ? B_OK : B_REFUS); if (cr->module[c][0]) apercu_ouvrir(0); }
        if (m & A_OK) { son_bruit(B_OK); partir(); apercu_fermer(); changer_module(c); DIRE("page module %c\n", 'A' + c); continue; }
        page_liste(); barre_perso(q, 6); montrer();
    }
}
static int feuilleter(int v)                                          // v: the one of now, -1 = none; -> another one, -1 none, -2 back
{
    static const char *const des[N_RES] = {"motions", "items", "stages", "effects"}; static const Aide q[] = {{15, "Move"}, {A_AVANT, ""}, {A_APRES, "Switch"}, {A_EDITER, "Preview"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int avant = v >= 0 ? ressource_cout(g_, v) : 0, avant_ = v >= 0 ? ressource_poids(g_, v) : 0; char info[64]; ca.rien = g_ == G_DANSE ? 2 : g_ != G_DECOR || cr->n[g_] > (v >= 0);   // one stage has to stay
    int w = v < 0 ? ca.dernier - 1 : v; ca.vu = -1; ca.l = (Liste){n_ordre[g_] + ca.rien, 0, 0}; for (int i = 0; w >= 0 && i < ca.l.n; i++) if (id_de(i) == w) ca.l.c = i; if (w < 0 && base_ && g_ == G_DANSE) ca.l.c = 1;   // Idling
    ca.l.h = ca.l.c < 6 ? 0 : borner(ca.l.c, 0, ca.l.n - 6); snprintf(info, sizeof info, "Up to %d %s can be in a creation.", maxis[g_], des[g_]); DIRE("page catalogue %d\n", g_);
    for (;;) {
        int o = id_de(ca.l.c); Page p = marche(e_, info); p.a = p.b; p.b = p.c; p.c = "Change"; p.l = &ca.l; p.ligne = ligne_objet; p.tete = "Default"; p.fleches = 2; p.dessous = sous_liste; p.cout = ecart_cout((o < 0 ? 0 : ressource_cout(g_, o)) - avant); p.moins = ca.vu < 0 ? 0 : v >= 0 ? (ca.vu == ATTENTE ? 0 : ressource_cout(g_, ca.vu)) - avant : ca.vu != ATTENTE && !choisi_la(ca.vu) ? ressource_cout(g_, ca.vu) : 0; ouvrir_page(p); u32 m = g_ == G_OBJET ? image_perso() : (image_(), manette.menu); liste_bouger(&ca.l, 6); if (autre(m)) continue;
        o = id_de(ca.l.c); if (m & A_APRES) { sans_import(); apercu_fermer(); clip_change(); return -2; }
        if (m & A_EDITER) { son_bruit(o == -1 ? B_REFUS : B_OK); if (o != -1) apercu_ouvrir(o == -2 ? ATTENTE : o); } if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); partir(); apercu_fermer(); clip_change(); return -2; }
        if (m & A_OK) {
            if (o == -2 || (o >= 0 && o != v && choisi_la(o)) || (o >= 0 && (ressource_cout(g_, o) > CAPACITE - creation_chargement() + avant || ressource_poids(g_, o) > CAPACITE - creation_poids() + avant_))) son_bruit(B_REFUS);
            else { son_bruit(B_OK); partir(); apercu_fermer(); clip_change(); if (o >= 0) ca.dernier = o + 1; return o; }
        }
        page_liste(); static Aide b[9]; int k = 6; memcpy(b, q, sizeof q); if (g_ == G_OBJET && bouton_essai()) { b[k++] = (Aide){bouton_essai(), "Reset"}; b[k++] = (Aide){A_STICK, "Turn"}; } if (a_deux() && cr->module[1][0]) b[k++] = (Aide){bouton_systeme(), "Change character"}; aide(b, k); montrer();
    }
}
static void partout(int g, int id, int v)                              // on the timeline: v is there in place of id; -1: what shows id goes away, but in the first bar it becomes the first stage of the list, or nothing (extend)
{
    static const u8 p[N_RES] = {E_DANSE, E_OBJET, E_DECOR, E_EFFET}; for (int i = cr->combien; i--;) { Element *e = &cr->e[i]; if (GENRE(e->piste) != p[g] || e->v[0] != id) continue; if (v < 0 && e->t) { element_oter(i); continue; } e->v[0] = v < 0 && g == G_DECOR ? cr->liste[g][0] : v; if (g == G_OBJET) e->v[1] = v < 0 ? 0 : v & 1; }
}
static void ligne_materiel(int i, f32 y, int choisie)
{
    static const char *const plus[N_RES] = {"Add a motion", "Add an item", "Add a stage", "Add an effect"}; int d = g_ == G_DANSE, n = cr->n[g_]; if (i == n + d) icone(0, y, choisie); if (i == n + d + 1) icone(1, y, choisie);
    ligne_texte(y, choisie, i < d ? "Idling" : i < n + d ? catalogue_nom(g_, cr->liste[g_][i - d]) : i == n + d ? plus[g_] : "Confirm");
}
static int etape_liste(int g)                                          // 1 the next step, -1 the one before
{
    static const char *const infos[N_RES] = {"Sets the motions that can be used on the timeline.", "Sets the items that can be used on the timeline.", "Sets the stages that can be used on the timeline. One is needed.", "Sets the effects that can be used on the timeline."};
    static const Aide q[] = {{15, "Move"}, {A_AVANT, "Before"}, {A_APRES, "Next"}, {A_EDITER, "Preview"}, {A_AUTRE, "Remove"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; static Liste l; l = (Liste){0}; g_ = g; ca.vu = -1; ca.dernier = 0; ca.a = 0; int d = g == G_DANSE; DIRE("page materials %d\n", g);
    for (;;) {
        int n = cr->n[g]; l.n = n + d + 1 + (g != G_DECOR || n); Page p = marche(e_ = g + 2, infos[g]); p.l = &l; p.ligne = ligne_materiel; p.dessous = sous_liste; ouvrir_page(p); if (g == G_OBJET) image_perso(); else image_(); u32 m = touches_pas(); liste_bouger(&l, 7); if (autre(m)) continue; int k = l.c - d, chose = k >= 0 && k < n;
        if (m & A_APRES || (m & A_OK && k == n + 1)) { if (g == G_DECOR && !n) { son_bruit(B_REFUS); continue; } son_bruit(B_OK); partir(); apercu_fermer(); return 1; } if (m & (A_AVANT | A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); partir(); apercu_fermer(); return -1; }
        if (m & A_EDITER) { int la = k < 0 || chose; son_bruit(la ? B_OK : B_REFUS); if (la) apercu_ouvrir(k < 0 ? ATTENTE : cr->liste[g][k]); } if (m & A_OK && k < 0) son_bruit(B_REFUS);
        if (m & A_AUTRE) { if (!chose) son_bruit(B_REFUS); else if (g == G_DECOR && n < 2) son_bruit(B_REFUS); else { son_bruit(B_OK); apercu_fermer(); if (question("The selected item will be removed.", "Is that all right?", NULL)) { int id = cr->liste[g][k]; memmove(&cr->liste[g][k], &cr->liste[g][k + 1], 31 - k); cr->n[g]--; partout(g, id, -1); changer(); } } continue; }
        if (m & A_OK && k >= 0) {
            if (k == n && n == maxis[g]) { son_bruit(B_REFUS); continue; } int id = chose ? cr->liste[g][k] : -1; son_bruit(B_OK); partir(); apercu_fermer(); int v = feuilleter(chose ? cr->liste[g][k] : -1); DIRE("page materials %d\n", g); if (v == -2 || (v < 0 && !chose)) continue;
            if (v < 0) { memmove(&cr->liste[g][k], &cr->liste[g][k + 1], 31 - k); cr->n[g]--; } else { cr->liste[g][k] = v; if (k == n) cr->n[g]++; } if (chose) partout(g, id, v); changer(); continue;
        }
        page_liste(); if (g == G_OBJET) barre_perso(q, 7); else barre_pas(q, 7, a_deux()); montrer();
    }
}
static const char *nom_bruit(int n) { static char f[16]; snprintf(f, sizeof f, "e_b%02d.adx", n - 1); return n > 0 && n <= SONS ? f : NULL; }
static int bruit_de(int i) { return i ? ordre_sons[i - 1] + 1 : 0; }   // what cr->bruit is for a line of the list
static const char *nom_du_bruit(int n) { for (int i = 1; i <= n_sons; i++) if (bruit_de(i) == n) return nom_son(i - 1); return n ? "Another one" : "None"; }
static void ligne_son(int i, f32 y, int choisie) { if (i && bruit_de(i) == cr->bruit) set_(y); ligne_texte(y, choisie, i ? nom_son(i - 1) : "None"); }
static void page_bruit(void)                                           // which sound?
{
    static const Aide q[] = {{15, "Move"}, {A_EDITER, "Listen"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; static Liste l; l = (Liste){n_sons + 1, 0, 0}; for (int i = 0; i < l.n; i++) if (bruit_de(i) == cr->bruit) l.c = i; l.h = l.c < 7 ? 0 : borner(l.c, 0, l.n - 7); DIRE("page sounds\n");
    for (;;) {
        Page p = marche(6, "What is heard when a target is played."); p.a = p.b; p.b = p.c; p.c = "Change"; p.l = &l; p.ligne = ligne_son; ouvrir_page(p); image_(); u32 m = manette.menu; liste_bouger(&l, 7); if (m & A_EDITER) { bruit_note(nom_bruit(bruit_de(l.c))); if (l.c) son_bruit(B_NOTE); }
        if (m & (A_OK | A_RETOUR | A_QUITTER)) { if (m & A_OK && bruit_de(l.c) != cr->bruit) { cr->bruit = bruit_de(l.c); changer(); } bruit_note(nom_bruit(cr->bruit)); son_bruit(m & A_OK ? B_OK : B_RETOUR); partir(); return; } page_liste(); aide(q, 4); montrer();
    }
}
static int etape_bruit(void)
{
    static const Aide q[] = {{15, "Move"}, {A_AVANT, "Before"}, {A_APRES, "Next"}, {A_EDITER, "Listen"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; static Liste l; l = (Liste){2, 0, 0}; char t[32]; const char *noms[1] = {t}; DIRE("page sound of the buttons\n");
    for (;;) {
        snprintf(t, sizeof t, "%s%s", cr->bruit ? "" : "Button sound: ", nom_du_bruit(cr->bruit)); Page p = marche(e_ = 6, "Sets the sound of the buttons."); p.l = &l; p.ligne = ligne_choix; p.noms = noms; ouvrir_page(p); image_(); u32 m = touches_pas(); liste_bouger(&l, 7);
        if (m & A_APRES || (m & A_OK && l.c)) { son_bruit(B_OK); partir(); return 1; } if (m & (A_AVANT | A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); partir(); return -1; } if (m & A_EDITER) { bruit_note(nom_bruit(cr->bruit)); if (cr->bruit) son_bruit(B_NOTE); } if (m & A_OK) { son_bruit(B_OK); partir(); page_bruit(); DIRE("page sound of the buttons\n"); continue; }
        page_liste(); barre_pas(q, 6, 0); montrer();
    }
}
static int etapes(int e) { while (e >= 0 && e < 7) e += e < 2 ? etape_module(e) : e < 6 ? etape_liste(e - 2) : etape_bruit(); return e > 0; }   // 1 = to the end, 0 = back before the first one
static int musique_prete(void)                                        // the whole music of the creation in memory, silent: read again only if another one, or a part of one, has taken its place
{
    bruit_note(nom_bruit(cr->bruit)); if (musique_deja(airs[cr->musique].fichier)) { musique_arreter(); son_musique(NULL); return 1; } musique_fermer(); son_musique(NULL); if (musique_ouvrir(airs[cr->musique].fichier, 0, 0) || musique_finir()) { DIRE("music %s fails\n", airs[cr->musique].fichier); return 0; } return 1;
}
static void premier(const Element *e) { if (element_ici(e->piste, 0) < 0) element_poser(e); }
static void premiers(void)                                             // what a creation begins with, in its first bar: puts what is missing
{
    Element d = {.piste = E_DECOR}, k = {.piste = E_CAMERA}; if (cr->n[G_DECOR]) { d.v[0] = cr->liste[G_DECOR][0]; premier(&d); } camera_base(k.v); premier(&k); Element f = {.piste = E_EFFET, .v = {-1, 100}}; premier(&f);   // the effect « None »: it is copied with its bar (extend: 11 of room for the line, and not 6)
    for (int c = 0; c < 2; c++) if (cr->module[c][0]) { int x = !cr->module[1][0] ? 0 : c ? ECART : -ECART; Element p = {.piste = PISTE(c, E_PLACE), .libre = 1, .v = {x, 0, 0, 0, x}}, m = {.piste = PISTE(c, E_DANSE), .v = {-1, 100, 0, 6}}; premier(&p); premier(&m);
        static const struct { u8 p; s16 a, b; } debut[] = {{E_OBJET, -1}, {E_VISAGE, 19}, {E_JOUES}, {E_BOUCHE, 8}, {E_REGARD, 8, 100}, {E_CLIGNE}, {E_VISIBLE, 1}, {E_OMBRE, 1}}; for (int k = 0; k < (int)N(debut); k++) { Element q = {.piste = PISTE(c, debut[k].p), .v = {debut[k].a, debut[k].b}}; premier(&q); } }
}
typedef struct { char module[2][8]; u8 n[N_RES], liste[N_RES][32], bruit, musique; } Choix;   // what the steps choose
static void choix_lire(Choix *g) { memcpy(g->module, cr->module, sizeof g->module); memcpy(g->n, cr->n, sizeof g->n); memcpy(g->liste, cr->liste, sizeof g->liste); g->bruit = cr->bruit; g->musique = cr->musique; }
static int nouvelle(void)                                              // 0 = back
{
    Choix g; int a, fait = 0; creation_vider(0);                     // nothing is left of the creation that was open
    do {                                                               // another music: what has been chosen stays
        if ((a = page_airs(-1)) < 0) return 0; if (fait) choix_lire(&g);
        creation_vider(a); if (fait) { memcpy(cr->module, g.module, sizeof g.module); memcpy(cr->n, g.n, sizeof g.n); memcpy(cr->liste, g.liste, sizeof g.liste); cr->bruit = g.bruit; } fait = 1;
    } while (!etapes(0));
    illustration(); attente_tenir(1); clip_charger(); premiers(); fichier = -1; a_sauver = 1; cur = qui = 0; creation_photos_vider(); if (!musique_prete()) { dire("This music cannot be read."); return 0; } return 1;
}

// --- files ------------------------------------------------------------------------------------------------------------
enum { NIVEAUX = N_FICHIERS + DLC_PREMIER };                          // the levels of the first game are the last ones
static struct { u8 la, etoiles, musique; char titre[32], auteur[24]; u32 lien; Marque m; } fiches[N_FICHIERS + DU_DISQUE]; static u8 rang_[N_ELEMENTS(fiches)];
static void fiches_lire(void) { static Creation *t; if (!t) t = malloc(sizeof *t); for (int i = 0; i < N(fiches); i++) { if (i >= NIVEAUX) { int k = i - NIVEAUX; fiches[i].titre[0] = fiches[i].auteur[0] = 0; if ((fiches[i].la = k < n_dlc)) fiches[i].lien = dlc[k].empreinte, fiches[i].m = dlc_marque(k); continue; } fiches[i].la = t && !creation_lire(i, t, 1); if (!fiches[i].la) continue; fiches[i].lien = LIEN(t); strcpy(fiches[i].titre, t->titre); strcpy(fiches[i].auteur, t->auteur); fiches[i].etoiles = t->etoiles; fiches[i].musique = t->musique; fiches[i].m = t->record; } }
static void ligne_fichier(int i, f32 y, int choisie)
{
    int n = rang_[i]; u32 c = choisie ? VIF : PALE; if (n < N_FICHIERS) ecrire(0, 31, y, 12, 0, c, "%02d", n + 1); else ecrire(0, 26, y, 12, 0, c, "Disc"); if (!fiches[n].la) { ecrire(0, 56, y, 12, 0, c, FERME); return; }
    int k = dlc_de(fiches[n].lien); if (!fiches[n].titre[0] && (k < 0 || !dlc[k].titre.l)) ecrire(0, 56, y, 12, 0, c, "No Title"); else creation_nom(fiches[n].titre, fiches[n].lien, 0, 56, y, 190, 0, c, 1);
    if (fiches[n].auteur[0]) ecrire(0, 252, y, 12, 0, c, "%s", fiches[n].auteur); else if (k >= 0 && !fiches[n].titre[0]) dlc_ecrit(&dlc[k].edition, 252, y, 156, 0, c, 1); if (fiches[n].m.score) ecrire(0, 444, y, 12, 2, c, "%d%%", fiches[n].m.pour_cent);
}
static void page_fiches(void) { page_liste(); if (!pg.l->n && la_liste() > 0) ecrire(0, 230, 151, 12, 1, VIF, "There is no creation yet."); }
static int page_fichiers(const char *a, const char *b, const char *info, int vides)   // which one? vides: 1 the free places too, 2 only those that can be deleted; -1 = back
{
    static const Aide q[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; static int dernier; fiches_lire(); static Liste l; l = (Liste){0}; for (int i = 0; i < N(fiches); i++) if (i < N_FICHIERS ? fiches[i].la || vides == 1 : fiches[i].la && !vides) { if (i == dernier) l.c = l.n; rang_[l.n++] = i; } arriver(); DIRE("page files %d\n", l.n);
    for (;;) {
        ouvrir_page((Page){.a = a, .b = b, .info = info, .tete = "Creations", .l = &l, .ligne = ligne_fichier, .large = 464}); fond_ = page_fiches; image_(); u32 m = manette.menu; liste_bouger(&l, 6);
        if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); partir(); return -1; } if (m & A_OK && l.n) { son_bruit(B_OK); partir(); return dernier = rang_[l.c]; } page_fiches(); aide(q, 3); montrer();
    }
}
static int remplacer(int f)                                           // what is in this place, if there is something. 1 = the new one may take it
{
    if (fiches[f].la) return question("This one will be replaced.", "Is that all right?", NULL); return !creation_prise(f) || question("A creation may be here. It cannot be read now.", "Replace it all the same?", NULL);
}
static int sauver(int autre)                                          // 1 = done
{
    if (fichier < 0 || fichier >= N_FICHIERS || autre) { int f = page_fichiers("Data", "Save", "Where should it be saved?", 1); if (f < 0 || !remplacer(f)) return 0; fichier = f; }
    int r = creation_ecrire(fichier); if (r) fichier = -1; else a_sauver = 0; message(r ? "It could not be saved." : "Saved.", r ? "The memory of the console may be full." : NULL); return !r;
}
static void ancienne(void)                                            // made before the first bar held the stage, the camera and the places: they are written there as they were seen
{
    int faite = cr->libre; cr->libre |= 5; if (!(faite & 4) && !cr->bruit) cr->bruit = 1; if (faite) return; Element d = {.piste = E_DECOR, .v = {-1}}, k = {.piste = E_CAMERA, .v = {0, 400, 0, 0, 40, 1500, 0, 400, 0, 0, 40, 1500, 50}}; premier(&d); premier(&k);
    for (int c = 0; c < 2; c++) if (cr->module[c][0]) { Element p = {.piste = PISTE(c, E_PLACE), .v = {400 * c, 0, 0, 0, 400 * c}}; premier(&p); }
}
static int charger_creation(int f)                                    // behind a loading picture; 1 = it is ready. -1: it has been read
{
    if (f >= 0) { if (creation_lire(f, cr, 0)) { dire("This creation cannot be read."); return 0; } fichier = f; a_sauver = 0; cur = qui = 0; ancienne(); } const int copie = f >= 0 && creation_double; int m = clip_charger(); if (m) DIRE("creation: %d things missing\n", m); if (musique_prete()) { if (copie) dire("Its file could not be read: this is its copy."); return 1; } dire("Its music cannot be read."); return 0;
}
static void autre_musique(int a);
static void copie_dite(void) { if (creation_double) message("Its file could not be read.", "Its copy has been loaded."); }
static int choisir_creation(const char *a, const char *b, const char *info)   // its file, then its music; -1 = back, 1 = the music is not the same
{
    for (int f; (f = page_fichiers(a, b, info, 0)) >= 0;) {
        if (creation_lire(f, cr, 0)) { message("This creation cannot be read.", NULL); continue; } copie_dite(); fichier = f; a_sauver = 0; cur = qui = 0; ancienne(); airs_a = b[0] == 'C' ? a : b; airs_v = b[0] == 'C' ? 0 : b[5] == 'P' ? 1 : 2; int m = page_airs(cr->musique); airs_a = "Edit Mode"; airs_v = 0; if (m < 0) { if (b[0] == 'C') return -1; continue; } if (m == cr->musique) return 0; autre_musique(m); a_sauver = 1; return 1;
    }
    return -1;
}
static void effacer_fichier(const char *a) { int f = page_fichiers(a, "Delete", "Which creation should be deleted?", 2); if (f < 0 || !question("This creation will be deleted.", "Is that all right?", NULL)) return; int r = creation_effacer(f); if (r >= 0 && f == fichier) fichier = -1, a_sauver = 1; message(r < 0 ? "It could not be deleted." : "Deleted.", NULL); }

// --- playing it ---------------------------------------------------------------------------------------------------------
static void essayer(int regarder, int depuis)                         // then the same page again, on the same beat
{
    int r; Partie g = jeu; memset(&jeu, 0, sizeof jeu); jeu.creation = 1; jeu.niveau = 2; jeu.regarder = regarder; jeu.robot = g.robot | AUTO; jeu.depart = depuis ? creation_date(mesure_debut(borner(mesure_de(cur) - 1, 0, MESURES))) : 0; clip_libre = 0; DIRE("page test play %d %d\n", regarder, depuis);
    illustration(); clip_charger(); partie_essai = 1; barre_autre = NULL; r = partie_creation(); attente_tenir(.77f); if (r) dire("The music cannot be read."); else { while ((r = partie()) == 2) { if (!musique_entiere()) illustration(); if (!musique_prete()) break; } if ((!r || regarder) && blanc <= 0) { blanc = 1; montrer(); } }   // it stops in white
    partie_essai = 0; barre_autre = &ed[1]; jeu = g; cur = mesure_debut(mesure_de(cur)); GX_DrawDone(); pendant = montrer; musique_prete(); pendant = NULL; clip_change();   // all white while the music is read again
    if (blanc > 0) sortir_du_blanc(0, BLANC); else if (!attente_la()) fondu = 13;
}
static void menu_essai(void)                                          // over the page
{
    static const char *const l[] = {"Play from the start", "Play from one bar before", "Watch from the start", "Watch from one bar before", "Cancel"}; static const Aide a[] = {{A_HAUT | A_BAS, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Cancel"}}; Liste q = {5, 0, 0}; stop(); son_bruit(B_OK); DIRE("page test play menu\n");
    int pas_ = mesure_de(cur) ? 1 : 2; q.n = pas_ == 1 ? 5 : 3;   // in the first bar there is nothing before; the panel keeps its height
    for (;;) {
        image_(); monter(&q, 5); u32 m = manette.menu; if (m & (A_RETOUR | A_QUITTER) || (m & A_OK && q.c == q.n - 1)) { son_bruit(m & A_OK ? B_OK : B_RETOUR); return; } if (m & A_OK) { son_bruit(B_OK); int k = q.c * pas_; essayer(k > 1, k & 1); return; }
        dessous = 1; fond_(); dessous = 0; volet(143.5f, 72, 194, 5, &q); for (int i = 0; i < q.n; i++) ecrire(0, 167, 95.5f + 20 * i, 12, 0, i == q.c ? VIF : PALE, "%s", l[i * pas_]); aide(a, 3); montrer();
    }
}
static f32 part(int k, int a, int b) { return k <= a ? 0 : k >= b ? 1 : (f32)(k - a) / (b - a); }
static int page_depart(int regarder)                                  // before a creation, without any sound: 0 = back. It ends all white
{
    int premiere = 1, va = 0, k = 0; if (attente_la()) { attente_tenir(3.7f); attente_fondre(56, 8); } DIRE("page creation\n");
    for (;;) {
        lire_manettes(); u32 m = manette.menu; k += pas60; if (!va) { k = 0; va = m & (A_OK | A_PAUSE) || (jeu.robot && !AUTO) ? 1 : m & (A_RETOUR | A_QUITTER) ? 2 : 0; } if (va) { blanc = va == 1 ? part(k, 7, 47) : part(k, 8, 32); if (k > (va == 1 ? 58 : 32)) return va == 1; }
        poser(&ed[4], 0, 0, 480, 272, 240, 136, 480, 272, VIF); creation_nom(cr->titre, LIEN(cr), 0, 240, 32, 460, 1, VIF, 4 / 3.f); ecrire(2, 240, regarder ? 164 : 170, 12, 1, VIF, regarder ? "EDIT VIEWING" : "EDIT PLAY");
        touche_jeu(2, touche_de(manette.active, A_OK), 298, 247, VIF); touche_jeu(3, P_START, 321, 249, VIF); touche_jeu(2, touche_de(manette.active, A_RETOUR), 382, 247, VIF); touche_jeu(3, P_RETURN, 406, 249, VIF); montrer(); if (premiere) { premiere = 0; sortir_du_blanc(0, 54); }
    }
}
static int derouler(int regarder, int garder)                         // the creation that has just been read, from its sheet on, behind a loading picture; garder: its record is kept. 0 = back from the sheet, -1 = something of it cannot be read
{
    if (!charger_creation(-1)) return -1; Partie g = jeu; memset(&jeu, 0, sizeof jeu); jeu.creation = 1; jeu.niveau = 2; jeu.regarder = regarder; jeu.robot = g.robot | AUTO; clip_libre = 0; barre_autre = NULL; const Marque m = cr->record; const u32 h = cr->notees; int r = 0, vu;
    while ((vu = page_depart(regarder)) && !partie_creation()) { int fini = (r = partie()) == 1; DIRE("show over (%d): late images %u, longest work %u us\n", r, (unsigned)retards, (unsigned)travail_max); if (fini && !regarder) r = resultats(); if (r != 2 || (fini && !musique_prete())) break; }
    jeu = g; GX_DrawDone(); musique_fermer(); barre_autre = &ed[1]; clip_change(); if (garder && (memcmp(&cr->record, &m, sizeof m) || cr->notees != h)) { if (fichier >= NIVEAUX) dlc_garder(fichier - NIVEAUX, &cr->record, cr->notees); else creation_ecrire(fichier); } return vu;
}
static void jouer(int regarder)                                       // Edit Play, Edit Viewing: from a loading picture to another one
{
    const char *nom = regarder ? "Edit Viewing" : "Edit Play"; int f;
    while ((f = choisir_creation("Edit", nom, regarder ? "Which creation do you want to see?" : "Which creation do you want to play?")) >= 0) {
        illustration(); if (derouler(regarder, !f) > 0) break;
    }
    illustration(); attente_tenir(1);
}

// --- System -------------------------------------------------------------------------------------------------------------
static const char *const *infos_de(const char *t) { static const char *i[16]; for (int k = 0; k < 16; k++) i[k] = t; return i; }   // the same words for each line
static void paire(int n, s16 *v) { v[0] = 1 + n; placer(si.k, 18 * n, v); }   // the two targets put in each bar
static void page_simples(void)
{
    fond_page(); entete("", "System", "Simple targets", NULL); s16 v[4]; for (int n = 0; n < 2; n++) { paire(n, v); if (s_.formes == 2) dessiner_note(v[0], 1, v[1], v[2], 26); else poser(&ed[2], 430, 170 + 32 * n, 24, 31, v[1], v[2] - 2.5f, 24, 31, VIF); }
    poser(&ed[2], 0, 0, 433, 169, 240.5f, 120.5f, 433, 169, VIF); bande(E_NOTE, "Target", 0, -1); crochets(si.k + 1);
}
static int simples_question(void)                                     // the question of the game: five lines and a note, in a window of 335 x 196 (its frame is 5 dots inside what panneau_ouvre is given)
{
    static const char *const l[] = {"Two targets will be put in each bar, first to last.", "In a bar of 2 beats: on the beats 1 and 2.", "In a bar of 3 or 4 beats: on the beats 1 and 3.", "All the targets that are there will be erased.", "Is that all right?"}; static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}};
    partir(); u64 d = gettime(); int r = -1; f32 T = panneau_temps(345, 205); DIRE("page question: simple targets\n");
    for (;;) {
        musique_remplir(); lire_manettes(); f32 s = secondes(d); u32 m = manette.menu; if (r >= 0 && s > T + .067f) return r; if (r < 0 && s > T && m & (A_OK | A_RETOUR | A_QUITTER)) { r = (m & A_OK) != 0; son_bruit(r ? B_OK : B_RETOUR); d = gettime(); s = 0; }   // not image_(): the list of the page is gone, it comes back after the answer
        fond_(); aide(a, 3); rectangle(0, 0, 480, 272, 0x000000AA); f32 u = panneau_ouvre(67.5f, 33, 345, 205, r < 0 ? s : T - s); u32 c = 0xFFFFFF00 | (int)(255 * u); if (u > 0) { for (int i = 0; i < 5; i++) ecrire(0, 240, 67 + 20 * i, 12, 1, c, "%s", l[i]); ecrire(0, 240, 187, 12, 1, c, "* They are put when you go back to the timeline.");
            touche_jeu(1, touche_de(manette.active, A_OK), 177, 200, c); touche_jeu(1, T_POINTS, 192, 200, c); coin(&cadres, 186, 28, 62, 14, 199, 200, c); touche_jeu(1, touche_de(manette.active, A_RETOUR), 248, 200, c); touche_jeu(1, T_POINTS, 263, 200, c); coin(&cadres, 186, 42, 62, 14, 270, 200, c); }
        montrer();
    }
}
static int simples(void)                                              // two targets in each bar, the same everywhere; 1 = done
{
    static const Aide a[] = {{A_GAUCHE | A_DROITE, "Preset"}, {A_EDITER, "Left and right"}, {A_AUTRE, "Up and down"}, {A_OK, "Choose"}, {A_RETOUR, "Cancel"}}; int g = cur;
    if (!simples_question()) return 0; creation_photo(); effacer(E_NOTE, 0, 65535); memset(&si, 0, sizeof si); DIRE("page simple targets\n");
    for (int m = 1; m < MESURES && mesure_debut(m) < cr->fin; m++) for (int n = 0; n < 2; n++) { Element e = {.t = mesure_debut(m) + n * (mesure_temps(m) > 2 ? 2 : 1) * TIC, .piste = E_NOTE, .v = {1 + n}}; if (e.t < cr->fin) element_poser(&e); } cur = mesure_debut(1);
    for (;;) {
        fond_ = page_simples; image_(); u32 m = manette.menu; int k = si.k; si.k = bouger(k, N(prets_), A_GAUCHE, A_DROITE); if (si.k != k) si.miroir = si.renverse = 0; if (m & A_EDITER) { si.miroir ^= 1; son_bruit(B_CURSEUR); } if (m & A_AUTRE) { si.renverse ^= 1; son_bruit(B_CURSEUR); }
        if (m & (A_OK | A_RETOUR | A_QUITTER)) {
            int oui = (m & A_OK) != 0; son_bruit(oui ? B_OK : B_RETOUR); cur = g; for (u32 i = 0; i < cr->combien; i++) if (cr->e[i].piste == E_NOTE) paire(cr->e[i].v[0] - 1, cr->e[i].v); if (oui && place_reste() < 0) { oui = 0; refuser("There is not enough room."); }
            if (oui) changer(); else creation_annuler(); return oui;
        }
        page_simples(); aide(a, 5); montrer();
    }
}
static int levres(void)                                               // the mouths follow the letters of the lyrics; 1 = done
{
    static const char *const l[] = {"Module A", "Module B", "Both"}, *const infos[] = {"The lips of the module A.", "The lips of the module B.", "The lips of both."}; int c = 0, n = 0; while (choisir("System", "Automatic lips", infos, l, 3, &c)) if (question("The mouths will follow the lyrics.", "Those that are there stay as they are.", "Is that all right?")) goto oui; return 0; oui: creation_photo();
    for (u32 i = 0; i < cr->combien; i++) {
        Element q = cr->e[i]; if (q.piste != E_PAROLES || q.t >= cr->fin) continue; char v[26]; int k = 0; const char *t = (const char *)&q.v[1]; for (int j = 0; j < 26 && t[j]; j++) { const char *o = strchr("aiueoAIUEO", t[j]); if (o) v[k++] = "\0\1\2\5\2"[(o - "aiueoAIUEO") % 5]; } if (!k) continue;
        for (int p = 0; p < 2; p++) {
            if ((c != 2 && c != p) || !cr->module[p][0]) continue; int d = q.duree ? q.duree : 4 * TIC, avant = -1; if (q.t + d > cr->fin) d = cr->fin - q.t;
            for (int j = 0; j <= d / 6; j++) { int b = j < d / 6 ? v[j * k / (d / 6)] : 8; Element e = {.t = q.t + 6 * j, .piste = PISTE(p, E_BOUCHE), .v = {b}}; if (b == avant || e.t >= cr->fin || element_ici(e.piste, e.t) >= 0) continue; if (place_reste() < element_cout(E_BOUCHE) || !element_poser(&e)) break; avant = b; n++; }
        }
        i = 0; while (i < cr->combien && (cr->e[i].t != q.t || cr->e[i].piste != E_PAROLES)) i++;   // it has moved in the list
    }
    if (n) changer(); else creation_annuler(); partir(); demander(fond_, 0, "The automatic lips are done.", NULL, NULL); return n > 0;   // the game keeps this page dark
}
static int vider(void)                                                // in the whole song; 1 = something has been cleared
{
    static const char *const l[] = {"Everything", "Targets", "Character", "Stage", "Markers"}; static const s8 r[] = {-1, 1, 2, 3, 4}; int c = 0, fait = 0;   // the five lines of the game
    while (choisir("System", "Clear", infos_de("Clears it in the whole song."), l, 5, &c)) {
        if (!question("It will be cleared in the whole song.", "Is that all right?", NULL)) continue; creation_photo(); for (int i = cr->combien; i--;) if (r[c] < 0 || dans_ligne(r[c], cr->e[i].piste)) element_oter(i); premiers(); tempo_change(mesure_de(cur)); changer(); message("It has been cleared.", NULL); fait = 1;
    }
    return fait;
}
static void cadre_nom(void)                                           // on the right of Song name and of Edit name: what it is now
{
    if (!pg.l || la_liste() < 1 || pg.l->c < 3 || pg.l->c > 4) return; const char *t = pg.l->c == 3 ? cr->titre : cr->auteur; rectangle(235, 79, 240, 80, 0x000000A0); ecrire(0, 241, 96.5f, 12, 0, VIF, pg.l->c == 3 ? "Song name" : "Edit name"); if (!t[0] && pg.l->c == 3 && dlc_de(LIEN(cr)) >= 0) creation_nom(t, LIEN(cr), 0, 241, 108.5f, 230, 0, VIF, 1); else ecrire(0, 241, 108.5f, 12, 0, VIF, "%s", t[0] ? t : "* It is not entered yet.");
}
static int donnees(void)                                              // 1 = another creation is there
{
    static const char *const l[] = {"Save", "Load", "Delete", "Song name", "Edit name", "Save elsewhere", "Stars"}, *const infos[] = {"Saves this creation.", "Goes on with another creation.", "Deletes a creation.", "Changes the name of the song.", "Changes the name of this creation.", "Saves it in another place.", "How hard is it?"}; int c = 0;   // the five lines of the game, then ours
    while (sous_ = cadre_nom, choisir("System", "Data", infos, l, 7, &c)) {
        sous_ = NULL; if (!c || c == 5) sauver(c > 0); if (c == 2) effacer_fichier("Data"); if (c == 3 && clavier(cr->titre, 31, "Data", "Song name")) changer(); if (c == 4 && clavier(cr->auteur, 23, "Data", "Edit name")) changer();
        if (c == 6) { static const char *const e[] = {"1 star", "2 stars", "3 stars", "4 stars", "5 stars", "6 stars", "7 stars", "8 stars", "9 stars"}; int k = borner(cr->etoiles - 1, 0, 8); if (choisir("Data", "Stars", infos_de("How hard is it?"), e, 9, &k)) { cr->etoiles = k + 1; changer(); } }
        if (c == 1) { if (a_sauver && !question("What is not saved will be lost.", "Is that all right?", NULL)) continue; int f = page_fichiers("Data", "Load", "Which creation?", 0); if (f < 0) continue; blanchir(page_fiches); illustration(); attente_tenir(1); if (!charger_creation(f) && fichier == f) { creation_vider(cr->musique); premiers(); musique_prete(); } return 1; }
    }
    sous_ = NULL; return 0;
}
static int bout(int a) { return creation_debut(creation_tic(airs[a].duree * .001f - 1.5f)); }   // where a creation on this music ends by itself
static void autre_musique(int a)                                      // everything stays on its beat
{
    int tout = cr->fin == bout(cr->musique); if (!strcmp(cr->titre, airs[cr->musique].nom)) snprintf(cr->titre, sizeof cr->titre, "%s", airs[a].nom);
    cr->musique = a; creation_lier(); cr->decalage = airs[a].decalage; if (airs[a].bpm) cr->e[0].v[0] = airs[a].bpm; creation_regler(); int f = bout(a); if (tout || cr->fin > f) cr->fin = f; if (cur >= cr->fin) cur = 0;
}
static void page_revenue(void) { static const Aide q[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; image_(); page_liste(); aide(q, 3); montrer(); }   // it is there at once, and moves while the new music is read
static int reglages(void)                                             // the choices of the beginning, one by one; 1 = something is not the same
{
    static const char *const l[] = {"Music", "Module A", "Module B", "Motion", "Item", "Stage", "Effect", "Button sound"}, *const infos[] = {"Changes the music.", "Changes the module A.", "Changes the module B.", "Changes the motions that can be used.", "Changes the items that can be used.", "Changes the stages that can be used.", "Changes the effects that can be used.", "Changes the sound of the buttons."}; int c = 0; Choix g, h; choix_lire(&g);
    while (choisir("System", "Basic settings", infos, l, 8, &c)) {
        base_ = 1; if (!c) { int a = page_airs(cr->musique); if (a >= 0 && a != cr->musique) autre_musique(a); static Liste z; z = (Liste){8, 0, 0}; ouvrir_page((Page){.a = "System", .b = "Basic settings", .infos = infos, .noms = l, .l = &z}); pendant = page_revenue; musique_prete(); pendant = NULL; } else if (c < 3) etape_module(c - 1); else if (c < 7) etape_liste(c - 3); else etape_bruit(); base_ = 0;
    }
    choix_lire(&h); if (!memcmp(&g, &h, sizeof g)) return 0; changer(); creation_photos_vider(); int i = element_ici(E_PLACE, 0), duo = h.module[1][0] != 0; if (!duo) qui = 0;
    if (i >= 0 && duo != (g.module[1][0] != 0)) { s16 *v = cr->e[i].v; if (v[0] == v[4] && v[0] == (duo ? 0 : -ECART)) v[0] = v[4] = duo ? -ECART : 0; }   // alone she stands in the middle
    return 1;
}
static int systeme(void)                                              // 0 back to the timeline, 1 to the start, 2 to Home: these two behind a white
{
    enum { DONNEES, REGLAGES, TAILLE, SIMPLES, LEVRES, VIDER, TEMPS, DEPART, QUITTER, DEFAIRE, ESSAI, GRILLE, N_LIGNES }; static const char *l[N_LIGNES] = {"Data", "Basic settings", "Scale", "Simple targets", "Automatic lips", "Clear", "Back to the timeline", "Back to the mode choice", "Leave", "Undo", "Test play", "Grid: 1/8"};   // the nine lines of the game, then ours
    static const char *const infos[N_LIGNES] = {"Saves, loads and deletes the creations.", "Changes the modules and what can be used on the timeline.", "Sets how tall each character is.", "Puts targets on the beats of the whole song.", "Makes the mouths follow the lyrics.", "Clears a part of the creation.", "Goes back to the timeline.", "Leaves this creation and goes back to the mode choice.", "Leaves the editor and goes back to Home.", "Takes back the last change.", "Plays the creation, or shows it.", "How long a square is, in beats: 1/8 is half a beat."}; int c = 0, neuf = 0;
    for (;;) {
        l[GRILLE] = pas == 6 ? "Grid: 1/8" : "Grid: 1/16"; if (!choisir("System", NULL, infos, l, N_LIGNES, &c) || c == TEMPS) { if (neuf || !clip_pret()) { blanchir(page_liste); illustration(); attente_tenir(1); clip_charger(); premiers(); cur = 0; } return 0; } DIRE("system %d\n", c);   // then the first bar, on the same line
        if (c == DONNEES && donnees()) return 0; if (c == REGLAGES) neuf |= reglages(); if (c == SIMPLES) neuf |= simples(); if (c == LEVRES) neuf |= levres(); if (c == VIDER) neuf |= vider();
        if (c == TAILLE) { static const char *const t[] = {"ON", "OFF"}, *const it[] = {"Each character has its own height.", "All the characters have the same height."}; int k = cr->libre >> 1 & 1, k0 = k; if (choisir("System", "Scale", it, t, 2, &k) && k != k0) { cr->libre ^= 2; changer(); } }
        if (c == GRILLE) { pas = pas == 6 ? 3 : 6; cur = cur / 6 * 6; } if (c == DEFAIRE) { if (creation_annuler()) { cur = mesure_debut(mesure_de(cur)); changer(); dire("Undone."); return 0; } refuser("There is nothing to undo."); } if (c == ESSAI) { menu_essai(); }
        if ((c == DEPART || c == QUITTER) && (pg.b = c == QUITTER ? "Leaving the editor" : NULL, demander_large = 300, question(c == DEPART ? "You will go back to the mode choice." : "You will go back to Home.", "What is not saved in this creation", "will be lost. Is that all right?"))) { blanchir(page_liste); return c == DEPART ? 1 : 2; }
    }
}

// --- Edit Mode: where to begin --------------------------------------------------------------------------------------------
static const char *vide_a, *vide_b, *vide_i; static void page_vide(void) { bleu_ = 1; fond_page(); if (vide_a) entete(vide_i, vide_a, vide_b, NULL); }   // a page with nothing but its title
static void copier_creation(void)
{
    vide_a = "Edit Mode"; vide_b = "Duplicate edit data"; vide_i = "Makes a copy of a creation."; fond_ = page_vide; int f = -1, r = demander(page_vide, 1, "You can make a copy of a creation.", "Do you want to copy one?", NULL); DIRE("page copy %d\n", r); if (!r) { vide_a = NULL; return; }
    while ((f = page_fichiers(vide_a, vide_b, "Which creation should be copied?", 0)) >= 0 && creation_lire(f, cr, 0)) message("This creation cannot be read.", NULL); if (f >= 0) { copie_dite(); message("The creation has been loaded.", "Choose where the copy goes."); }
    while (f >= 0 && (f = page_fichiers(vide_a, vide_b, "Where should the copy go?", 1)) >= 0) if (remplacer(f)) { message(creation_ecrire(f) ? "It could not be saved." : "Copied.", NULL); break; } vide_a = NULL; fichier = -1;
}
static void verifier_creation(void)                                  // is everything there for it? its musics, its modules and its things
{
    int f = page_fichiers("Check added data", NULL, "Which creation should be checked?", 0), manque = 0; if (f < 0) return; if (creation_lire(f, cr, 0)) { message("This creation cannot be read.", NULL); return; } copie_dite(); fichier = -1; manque = creation_perdus; char n[24]; u64 ou; u32 t;
    for (int c = 0; c < 2; c++) if (cr->module[c][0]) { snprintf(n, sizeof n, "s%s.per", cr->module[c]); manque += disque_trouver(n, &ou, &t) != 0; } for (int g = 0; g < N_RES; g++) for (int i = 0; i < cr->n[g]; i++) if (g != G_DECOR || cr->liste[g][i] < FOND_BLANC) manque += !ressource_poids(g, cr->liste[g][i]); manque += disque_trouver(airs[cr->musique].fichier, &ou, &t) != 0;
    DIRE("check: %d missing\n", manque); vide_a = "Check added data"; vide_b = NULL; vide_i = "Checks that nothing is missing for a creation."; demander_clair = 1; if (manque) demander(page_vide, 0, "Some data of this creation", "is not on this disc.", NULL); else demander(page_vide, 0, "All the data that this creation", "needs is there.", NULL); vide_a = NULL; demander_clair = 0;
}
static void mode_edition(void)                                        // from a loading picture to another one
{
    static const char *const l[] = {"New", "Continue", "Duplicate edit data", "Check added data", "Return to Home"}, *const infos[] = {"Makes a new creation.", "Goes on with a creation.", "Makes a copy of a creation.", "Checks that nothing is missing for a creation.", "Goes back to Home."}; int c = 0, r;
    if (!(s_.suite.libre[27] & 1)) { s_.suite.libre[27] |= 1; fond_ = page_vide; arriver(); part_ = 1; demander_clair = 1; demander(page_vide, 0, "Edit Mode does not save by itself.", "Save from Data in the System menu.", NULL); demander_clair = 0; }   // the first time
    for (;;) {
        int ok = 0; r = choisir("Edit Mode", "Mode", infos, l, N(l), &c); if (!r || c == 4) { demander_sombre = 1; r = question("The editor will close and", "you will go back to Home.", "Is that all right?"); demander_sombre = 0; if (!r) continue; for (int i = 1; i <= 29; i += pas60) { musique_remplir(); lire_manettes(); page_liste(); blanc = i / 29.f; montrer(); } break; }   // slower than the other pages (extend)
        if (c == 0) ok = nouvelle(); if (c == 1 && choisir_creation("Edit Mode", "Continue", "Which creation?") >= 0) { illustration(); attente_tenir(1); ok = charger_creation(-1); }
        if (c == 2) copier_creation(); if (c == 3) verifier_creation(); if (!ok) continue; ouvert_ = 1; r = principal_(); ouvert_ = 0; stop(); musique_fermer(); if (r == 2) break;
    }
    illustration(); attente_tenir(1);
}
static int pret(void)                                                  // behind the loading picture: the catalogue and the pictures of the editor; 0 = they are there
{
    if (creation_preparer()) { DIRE("edition.bin fails\n"); return -1; }
    for (int i = 0; i < 6; i++) if (!ed[i].l) { char f[8]; snprintf(f, sizeof f, "ed%d.tex", i + 1); if (image(&ed[i], f) && i < 5) { DIRE("%s fails\n", f); return -1; } }
    pv_creation(1); barre_autre = &ed[1]; barre_y = 236; DIRE("editor ready\n"); return 0;
}
static void fermer_editeur(void) { clip_liberer(); creation_photos_vider(); pv_creation(0); for (int i = 0; i < 6; i++) image_rendre(&ed[i]); }
int edition_niveau(int k, int regarder)
{
    int r = pret(); if (!r) { fichier = NIVEAUX + k; a_sauver = 0; cur = qui = 0; dit = NULL; r = creation_lire(fichier, cr, 0) ? -1 : derouler(regarder, 1); fichier = -1; }
    illustration(); barre_autre = NULL; musique_fermer(); bruit_note(NULL); fermer_editeur(); return r < 0 ? -1 : 0;
}
void edition(void)
{
    static const char *const l[] = {"Edit Mode", "Edit Play", "Edit Viewing"}, *const t[] = {"Create a rhythm game\nor a show of your\nown.", "Play a creation.", "Watch a creation\nwithout the notes."}, *const q[] = {"Go to the edit mode?", "Go to Edit Play?", "Go to Edit Viewing?"}; static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; int c = 0, r, illisible = 0; f32 vu = 0; DIRE("page edit\n");
    for (;;) {
        hote_debut(); u32 m = manette.menu;
        if ((r = menu_parti()) >= 0) {
            if (r == 3) break; if (!menu_question(q[r], NULL, NULL)) { menu_retour(); continue; } menu_depart(1); if (pret()) illisible = 1; else if (r) jouer(r == 2); else mode_edition(); barre_autre = NULL;
            hote_remettre(); musique_fermer(); bruit_note(NULL); son_musique(NULL); son_musique("m_home.adx"); menu_arrive(1); DIRE("page edit\n"); continue;
        }
        if (illisible && blanc <= 0 && !attente_la()) { illisible = 0; menu_message("The level editor cannot be read."); continue; }
        int o = c; c = bouger(c, 3, A_HAUT, A_BAS); if (m & A_GAUCHE) c = 0; if (m & A_DROITE) c = 2; if (c != o && m & (A_GAUCHE | A_DROITE)) son_bruit(B_CURSEUR); if (m & (A_RETOUR | A_QUITTER)) menu_part(3, MENU_PAGE, B_RETOUR); else if (m & A_OK) menu_part(c, MENU_QUESTION, B_OK);
        page("Edit"); points_titre(s_.boutique.points); hote_attendre(); opacite(vu_liste); liste_psp(l, 3, c, &vu, 120, 0, 72, 0); opacite(1); texte_aide(t[c]); aide(a, 3); montrer();
    }
    fermer_editeur();
}
