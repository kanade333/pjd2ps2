// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Automatic tests, started by arguments (essai=...). Nothing here is used by the game.
#include "affichage.h"
#include "chambre.h"
#include "disque.h"
#include "editeur.h"
#include "fichiers.h"
#include "jeu.h"
#include "manette.h"
#include "menu.h"
#include "notes.h"
#include "options.h"
#include "panne.h"
#include "partie.h"
#include "progres.h"
#include "pv.h"
#include "records.h"
#include "sauvegarde.h"
#include "scene.h"
#include "secours.h"
#include "son.h"
#include <fcntl.h>
#include <unistd.h>
#include <graph.h>
#include <gif_tags.h>
#include <kernel.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void essai_niveau(int avec_carte);  // essais_editeur.c

static const char *prefixe = "";  // of the captures
static int nu;                    // the clip alone, without notes or frame

static void essai_son(void)
{
    if (!musique_ouvrir("bgm01.mus", 0))
        return;
    printf("PORTAGE: decode %d sectors to the PC\n", musique_verifier("host:decode.raw", 100));
    printf("PORTAGE: decoding %u us per sector\n", (unsigned)(son_mesures.decodage / 295));
    musique_depart(0.5f);
    u32 t0 = cycles();
    s32 avant = musique_temps(), pire = 0;
    for (int n = 1; n <= 60 * 12; n++) {
        graph_wait_vsync();
        s32 t = musique_temps();
        if (n > 90 && (t - avant < 1200 || t - avant > 2200) && t - avant > pire)
            pire = t - avant;
        avant = t;
        if (n % 60 == 0) {
            // gap between the sound clock and the processor clock
            s32 reel = (s32)((cycles() - t0) / 2949.12f) - 50000;
            printf("PORTAGE: sound %d ms, processor %d ms, measured gap %d samples, queue min %d, buffer min %d, underruns %u, jump %d\n", (int)(t / 100),
                   (int)(reel / 100), (int)son_mesures.ecart, (int)son_mesures.file_min, (int)son_mesures.reserve_min,
                   (unsigned)son_mesures.ruptures, (int)pire);
        }
        if (n % 120 == 0)
            bruit_jouer(BRUIT_CLIC);
        if (n == 300)
            musique_voix(0);
    }
    musique_fermer();
}

static void essai_accords(void);

// One press at each offset around a note: right button, wrong button, then no press at all
static void essai_jugement(void)
{
    static const char *noms[] = {"COOL", "FINE", "SAFE", "SAD", "COOL wrong", "FINE wrong", "SAFE wrong", "SAD wrong", "WORST", "-"};
    static const s32 note[7] = {1, 240000, 136000, 0, 100000, 0, 0};  // a circle
    for (int faux = 0; faux < 2; faux++)
        for (int ms = -140; ms <= 140; ms += 10) {
            notes_debut(0);
            notes_ajouter(note, 0, 1, 0);
            printf("PORTAGE: press %s at %d ms: %s\n", faux ? "wrong" : "right", ms, noms[notes_juger(SECONDE + ms * (SECONDE / 1000), faux ? PAD_CROSS : PAD_CIRCLE).code]);
        }
    notes_debut(0);
    notes_ajouter(note, 0, 1, 0);
    s32 t = 0;
    while (notes_juger(t, 0).code != WORST)
        t += SECONDE / 1000;
    printf("PORTAGE: no press, WORST at %d ms\n", (int)(t - SECONDE) / (SECONDE / 1000));
    essai_accords();
}

// Chords, held notes and slide notes: each line plays a series of presses, millisecond by millisecond, around one second
static void essai_accords(void)
{
    static const char *noms[] = {"COOL", "FINE", "SAFE", "SAD", "COOL wrong", "FINE wrong", "SAFE wrong", "SAD wrong", "WORST", "-"};
    typedef struct { s16 de, a; u16 bouton; } Appui;
    static const struct { const char *titre; u8 n, types[4]; s16 tenue; Appui appuis[4]; const char *attendu; } CAS[] = {
        {"chord, together", 2, {0, 3}, 0, {{0, 50, PAD_TRIANGLE | PAD_SQUARE}}, "COOL 0"},
        {"chord, 50 ms apart", 2, {0, 3}, 0, {{0, 90, PAD_TRIANGLE}, {50, 90, PAD_SQUARE}}, "FINE 0"},
        {"half a chord", 2, {1, 2}, 0, {{0, 50, PAD_CIRCLE}}, "WORST 0"},
        {"chord, same button twice", 2, {1, 2}, 0, {{-20, 0, PAD_CIRCLE}, {20, 50, PAD_CIRCLE}, {60, 90, PAD_CROSS}}, "FINE 0"},
        {"chord, wrong button", 2, {1, 2}, 0, {{0, 50, PAD_TRIANGLE}}, "COOL wrong 0"},
        {"all four", 4, {0, 1, 2, 3}, 0, {{10, 60, PAD_TRIANGLE | PAD_CIRCLE | PAD_CROSS | PAD_SQUARE}}, "COOL 0"},
        {"slide, L1", 1, {GLISSE_G}, 0, {{0, 50, PAD_L1}}, "COOL 0"},
        {"slide, Left", 1, {GLISSE_G}, 0, {{40, 90, PAD_LEFT}}, "COOL 0"},
        {"slide, R2", 1, {GLISSE_D}, 0, {{80, 120, PAD_R2}}, "FINE 0"},
        {"slide, wrong way", 1, {GLISSE_D}, 0, {{0, 50, PAD_L1}}, "COOL wrong 0"},
        {"trigger on a plain note", 1, {1}, 0, {{-50, 0, PAD_L1}, {0, 50, PAD_CIRCLE}}, "COOL 0"},
        {"held to the end", 1, {1}, 600, {{0, 700, PAD_CIRCLE}}, "COOL 380"},
        {"held, released 100 ms early", 1, {1}, 600, {{0, 500, PAD_CIRCLE}}, "COOL 380"},
        {"held, released halfway", 1, {1}, 600, {{0, 300, PAD_CIRCLE}}, "COOL 90"},
        {"held chord", 2, {0, 3}, 600, {{0, 700, PAD_TRIANGLE | PAD_SQUARE}}, "COOL 760"},
        {"held chord, half released", 2, {0, 3}, 600, {{0, 700, PAD_TRIANGLE}, {0, 300, PAD_SQUARE}}, "COOL 470"},
        {"held slide", 1, {GLISSE_D}, 600, {{0, 700, PAD_RIGHT}}, "COOL 380"},
        {"held, never pressed", 1, {1}, 600, {{0, 0, 0}}, "WORST 0"},
        {"Up on a triangle", 1, {0}, 0, {{0, 50, PAD_UP}}, "COOL 0"},
        {"Down on a triangle", 1, {0}, 0, {{0, 50, PAD_DOWN}}, "COOL wrong 0"},
        {"chord, direction and button", 2, {0, 1}, 0, {{0, 50, PAD_UP}, {10, 50, PAD_CIRCLE}}, "COOL 0"},
        {"Left on square + slide left", 2, {3, GLISSE_G}, 0, {{0, 50, PAD_LEFT}}, "WORST 0"},
        {"square + slide left", 2, {3, GLISSE_G}, 0, {{0, 50, PAD_LEFT | PAD_SQUARE}}, "COOL 0"},
        {"Left on square + slide right", 2, {3, GLISSE_D}, 0, {{0, 50, PAD_LEFT | PAD_R1}}, "COOL 0"},
        {"held, from the button to Right", 1, {1}, 600, {{0, 300, PAD_CIRCLE}, {250, 700, PAD_RIGHT}}, "COOL 380"},
        {"held chord, wrong button", 2, {0, 3}, 600, {{0, 700, PAD_CROSS}}, "COOL wrong 0"},
        {"D-pad off, Up on a triangle", 1, {0}, 0, {{0, 50, PAD_UP}}, "WORST 0"},
        {"D-pad off, Up then the circle", 1, {1}, 0, {{-50, 0, PAD_UP}, {0, 50, PAD_CIRCLE}}, "COOL 0"},
        {"D-pad off, slide, L2", 1, {GLISSE_G}, 0, {{0, 50, PAD_L2}}, "COOL 0"},
    };
    int bons = 0, n = sizeof CAS / sizeof *CAS;
    for (int i = 0; i < n; i++) {
        if (!i || i == n - 3) {       // the last three: as in a new game
            supplement.croix = !i;
            options_appliquer();
        }
        int code = AUCUN, points = 0, maximum = 0;
        u16 avant = 0;
        char r[32];
        notes_debut(1);
        for (int k = 0; k < CAS[i].n; k++)
            notes_ajouter((s32[7]){CAS[i].types[k] | CAS[i].tenue << 8, 240000, 100000 + 40000 * k, 0, 100000, 0, 0}, 0, 1, 0);
        for (int ms = -200; ms < 1000; ms++) {
            s32 t = SECONDE + ms * (SECONDE / 1000);
            u16 b = 0;
            for (int k = 0; k < 4; k++)
                b |= ms >= CAS[i].appuis[k].de && ms < CAS[i].appuis[k].a ? CAS[i].appuis[k].bouton : 0;
            Jugement j = notes_juger(t, b & ~avant);
            code = j.code != AUCUN && code == AUCUN ? j.code : code;
            maximum += j.maximum;  // the points of a held note count in the possible score, whether it is pressed or not
            points += notes_tenir(t, b).points;
            avant = b;
        }
        sprintf(r, "%s %d", noms[code], points);
        int bon = !strcmp(r, CAS[i].attendu) && maximum == (CAS[i].tenue ? 380 * CAS[i].n : 0);
        bons += bon;
        printf("PORTAGE: %s: %s%s%s\n", CAS[i].titre, r, bon ? "" : ", EXPECTED ", bon ? "" : CAS[i].attendu);
    }
    printf("PORTAGE: chords, held notes and slide notes: %d cases right out of %d\n", bons, n);
}

// Draws and saves given instants: "24,63.5,..." -> cap_00.brut, cap_01.brut... next to the program
static int capturer(const char *liste, int numero)
{
    for (char *p = (char *)liste, *q; *p; p = *q == ',' ? q + 1 : q) {
        float t = strtof(p, &q);
        char nom[64];
        if (q == p)     // not a number
            break;
        partie_avancer((s32)(t * SECONDE), 0, 0);
        if (nu) {
            partie_vue(aff_debut(0, 0, 0), 0);
            aff_fin();
        } else
            partie_image();
        aff_attendre();
        sprintf(nom, "host:cap_%s%03d.brut", prefixe, numero++);
        printf("PORTAGE: t %d ms, compute %u us, drawing %u us, textures %u KB, pieces %u (%u off screen, %u redone, %u polygons; poses %u us, clipping %u us), capture %d\n",
               (int)(t * 1000), (unsigned)(aff_mesures.ee / 295), (unsigned)(aff_mesures.dessin / 295), (unsigned)aff_mesures.copies / 1024,
               (unsigned)scene_mesures.pieces, (unsigned)scene_mesures.ecartees, (unsigned)scene_mesures.reprises,
               (unsigned)scene_mesures.polygones, (unsigned)scene_mesures.poser / 295, (unsigned)scene_mesures.couper / 295, aff_capture(nom));
        printf("PORTAGE: score %d, life %d, combo %d (max %d), judgements %d %d %d %d / %d %d %d %d / %d, chance %d\n", partie.score, partie.vie, partie.combo,
               partie.combo_max, partie.compte[0], partie.compte[1], partie.compte[2], partie.compte[3], partie.compte[4], partie.compte[5],
               partie.compte[6], partie.compte[7], partie.compte[8], partie.chance_points);
    }
    return numero;
}

// How much two lines of the picture differ, from 0 to 255 on average, and the share of the points that clearly change
static float ecart(const u32 *px, int y, int z, float *net)
{
    const u8 *a = (const u8 *)(px + y * LARGEUR), *b = (const u8 *)(px + z * LARGEUR);
    int somme = 0, nets = 0;
    for (int x = 0; x < LARGEUR * 4; x += 4) {
        int e = 0;
        for (int k = 0; k < 3; k++) {
            int d = a[x + k] > b[x + k] ? a[x + k] - b[x + k] : b[x + k] - a[x + k];
            e = d > e ? d : e;
        }
        somme += e;
        nets += e > 12;
    }
    *net = nets / (float)LARGEUR;
    return somme / (float)LARGEUR;
}

// Lines of a single color at the top or at the bottom, up to a clear cut: the stage stops there
static int bande_unie(const u32 *px, int bas)
{
    for (int n = 0; n < 150; n++) {
        const u8 *l = (const u8 *)(px + (bas ? HAUTEUR - 1 - n : n) * LARGEUR);
        int large = 0;
        for (int k = 0; k < 3; k++) {
            int mini = 255, maxi = 0;
            for (int x = k; x < LARGEUR * 4; x += 8)
                mini = l[x] < mini ? l[x] : mini, maxi = l[x] > maxi ? l[x] : maxi;
            large = maxi - mini > large ? maxi - mini : large;
        }
        if (large > 14) {
            float net;
            return n && ecart(px, bas ? HAUTEUR - n : n - 1, bas ? HAUTEUR - 2 - n : n + 1, &net) > 10 ? n : 0;
        }
    }
    return 0;
}

// Looks for what 4:3 should not show, twice per second: places with nothing behind, a band of a single color at the top or at the
// bottom, or a straight line right across the picture outside the original 16:9 frame
static void bords(int chanson)
{
    enum { VIDE, HAUT, BAS, LIGNE, SORTES };
    static const char *noms[SORTES] = {"nothing behind, %", "band at the top, lines", "band at the bottom, lines", "straight line at"};
    s32 debut[SORTES], fin[SORTES] = {0};
    int pire[SORTES] = {0}, vues = 0;
    for (s32 t = SECONDE / 2; t < 220 * SECONDE; t += SECONDE / 2, vues++) {
        int v[SORTES] = {0}, reste = !partie.finie && t < 219 * SECONDE;
        if (reste) {
            partie_avancer(t, 0, 0);
            Chaine *c = aff_debut(255, 0, 255);
            pv_dessiner(c, t);
            aff_fin();
            u32 *px = (u32 *)aff_lire();
            for (int i = 0; i < LARGEUR * HAUTEUR; i += 2)
                v[VIDE] += (px[i] & 0xffffff) == 0xff00ff;
            v[VIDE] = v[VIDE] * 200 / (LARGEUR * HAUTEUR);
            v[HAUT] = bande_unie(px, 0);
            v[BAS] = bande_unie(px, 1);
            for (int y = 1; y < HAUTEUR; y++) {
                float net;
                if ((y < 57 || y > 391) && (ecart(px, y - 1, y, &net), net > 0.5f))
                    v[LIGNE] = y;
            }
            free(px);
        }
        for (int k = 0; k < SORTES; k++) {
            if (v[k]) {
                debut[k] = pire[k] ? debut[k] : t;
                fin[k] = t;
                pire[k] = v[k] > pire[k] ? v[k] : pire[k];
            } else if (pire[k]) {
                printf("PORTAGE: song %d, %5.1f to %5.1f s: %s %d\n", chanson, (double)debut[k] / SECONDE, (double)fin[k] / SECONDE, noms[k], pire[k]);
                pire[k] = 0;
            }
        }
        if (!reste)
            break;
    }
    printf("PORTAGE: song %d, %d views\n", chanson, vues);
}

// Compute, drawing and clipping times all along a song, two frames per second (STRICT=lent for the drawing)
static void mesurer(int chanson)
{
    static const char *noms[3] = {"compute", "drawing", "clipping"};
    u32 pire[3] = {0}, n = 0;
    s32 quand[3] = {0};
    float somme[3] = {0};
    for (s32 t = 0; !partie.finie && t < 260 * SECONDE; t += SECONDE / 2, n++) {
        partie_avancer(t, 0, 0);
        partie_image();
        aff_attendre();
        u32 v[3] = {aff_mesures.ee, aff_mesures.dessin, scene_mesures.couper};
        for (int k = 0; k < 3; k++) {
            somme[k] += v[k] / 294.912f;
            if (v[k] > pire[k])
                pire[k] = v[k], quand[k] = t;
        }
    }
    printf("PORTAGE: measure %02d", chanson);
    for (int k = 0; k < 3; k++)
        printf(" | %s %5d average, %5u at worst at %3d s", noms[k], (int)(somme[k] / n), (unsigned)(pire[k] / 295), (int)(quand[k] / SECONDE));
    printf("\n");
}

// Along a song, ten pictures per second: the moments when the triangles thrown away as on the PSP change the picture
static void portee(int chanson)
{
    s32 debut = -1, fin = 0, quand = 0;
    int pire = 0;
    for (s32 t = 0; t < 260 * SECONDE; t += SECONDE / 10) {
        int points = 0, reste = !partie.finie;
        if (reste) {
            partie_avancer(t, 0, 0);
            partie_image();
            if (scene_mesures.jetes) {
                u32 *a = (u32 *)aff_lire();
                scene_garder = 1;
                partie_image();
                scene_garder = 0;
                u32 *b = (u32 *)aff_lire();
                for (int i = 0; i < LARGEUR * HAUTEUR; i++)
                    for (int k = 0; k < 24; k += 8)
                        if (abs((int)(a[i] >> k & 255) - (int)(b[i] >> k & 255)) > 6) {
                            points++;
                            break;
                        }
                free(a);
                free(b);
            }
        }
        if (points > 30) {
            debut = debut < 0 ? t : debut;
            fin = t;
            if (points > pire)
                pire = points, quand = t;
        } else if (debut >= 0) {
            printf("PORTAGE: reach %02d | %5.1f to %5.1f s | %d dots at %.1f s\n", chanson, (double)debut / SECONDE, (double)fin / SECONDE, pire, (double)quand / SECONDE);
            debut = -1;
            pire = 0;
        }
        if (!reste)
            break;
    }
    printf("PORTAGE: reach %02d done\n", chanson);
}

// GS load all along a song, two frames per second: pixels drawn, in full screens (0.24 ms each at best on
// the console), and textures copied (0.85 ms per MB at best)
static void remplir(int chanson)
{
    u32 n = 0, copies = 0;
    float somme = 0, pire = 0, somme_copies = 0;
    s32 quand = 0, quand_copies = 0;
    for (s32 t = 0; !partie.finie && t < 260 * SECONDE; t += SECONDE / 2, n++) {
        partie_avancer(t, 0, 0);
        partie_image();
        somme_copies += aff_mesures.copies / 1024.0f;
        if (aff_mesures.copies > copies)
            copies = aff_mesures.copies, quand_copies = t;
        u8 *px = aff_lire();
        u32 points = 0;
        for (int i = 0; i < LARGEUR * HAUTEUR * 4; i += 4)
            points += px[i];
        free(px);
        float v = points / (float)(LARGEUR * HAUTEUR);
        somme += v;
        if (v > pire)
            pire = v, quand = t;
    }
    printf("PORTAGE: pixels %02d | %d tenths of a screen on average, %d at worst at %d s | textures %d KB on average, %u at worst at %d s\n", chanson,
           (int)(somme / n * 10), (int)(pire * 10), (int)(quand / SECONDE), (int)(somme_copies / n), (unsigned)copies / 1024, (int)(quand_copies / SECONDE));
}

// In real time: the music clock must advance like the processor clock, with no underrun and no late frame
static void suivre(int image, int fin)
{
    static int avant = -1, depuis;
    static u32 dernier, retards;
    static double temps, ecart_de, ecart_min, ecart_max;
    u32 c = cycles();
    temps += (c - dernier) / (double)294912;  // ms
    dernier = c;
    if (image == 1)
        temps = 0;
    int e = jeu_etat(), bilan = e != avant || image >= fin;
    if (bilan && avant >= 0)
        printf("PORTAGE: %d s, screen %d for %d frames: music %d ms, clocks %d to %d us, underruns %u, queue min %d, buffer min %d, late frames %u, compute %u us, sound effects %u of which %u silent\n",
               image / 60, avant, depuis, (int)(musique_temps() / 100), (int)((ecart_min - ecart_de) * 1000), (int)((ecart_max - ecart_de) * 1000),
               (unsigned)son_mesures.ruptures, (int)son_mesures.file_min, (int)son_mesures.reserve_min, (unsigned)(aff_mesures.retards - retards),
               (unsigned)(aff_mesures.ee / 295), (unsigned)son_mesures.bruits, (unsigned)son_mesures.muets);
    if (e != avant) {
        avant = e;
        depuis = 0;
        retards = aff_mesures.retards;
    }
    double ecart = musique_temps() / (double)100 - temps;
    if (++depuis <= 60)
        ecart_de = ecart_min = ecart_max = ecart;  // the time for the clock to settle
    if (ecart < ecart_min)
        ecart_min = ecart;
    if (ecart > ecart_max)
        ecart_max = ecart;
}

// Runs the game frame by frame with a controller script written in advance: touches=0.5:START,2-2.5:BAS,6x12:ROND (twelve times,
// every 0.5 s); capture=instants, 4-5.5 for one frame out of two. The argument line must not exceed 250 characters.
// fin: in real time with sound, up to that instant; 0: silent, as fast as possible
static int robot;  // the notes are played by the simulated controller, as a player would: press, hold, release

static void derouler(const char *touches, const char *captures, int chanson, int niveau, float fin)
{
    static const struct { const char *nom; u16 bouton; } NOMS[] = {
        {"HAUT", PAD_UP}, {"BAS", PAD_DOWN}, {"GAUCHE", PAD_LEFT}, {"DROITE", PAD_RIGHT}, {"ROND", PAD_CIRCLE}, {"CROIX", PAD_CROSS},
        {"TRIANGLE", PAD_TRIANGLE}, {"CARRE", PAD_SQUARE}, {"START", PAD_START}, {"SELECT", PAD_SELECT}, {"L1", PAD_L1}, {"R1", PAD_R1},
        {"L2", PAD_L2}, {"R2", PAD_R2}, {"FACES", PAD_TRIANGLE | PAD_CIRCLE | PAD_CROSS | PAD_SQUARE}, {"TC", PAD_TRIANGLE | PAD_SQUARE}, {"OX", PAD_CIRCLE | PAD_CROSS},
        {"H", PAD_UP}, {"B", PAD_DOWN}, {"G", PAD_LEFT}, {"D", PAD_RIGHT}, {"O", PAD_CIRCLE}, {"X", PAD_CROSS}, {"T", PAD_TRIANGLE}, {"C", PAD_SQUARE}, {"S", PAD_START}, {"E", PAD_SELECT}};
    static struct { int de, a; u16 bouton; } t[200];
    int n = 0, numero = 0;
    u16 avant = 0;
    for (char *p = (char *)touches; p && *p && n < 200;) {
        t[n].de = t[n].a = (int)(strtof(p, &p) * 60);
        if (*p == '-')
            t[n].a = (int)(strtof(p + 1, &p) * 60);
        int fois = *p == 'x' ? strtol(p + 1, &p, 10) : 1;
        p++;
        for (u32 k = 0; k < sizeof NOMS / sizeof *NOMS; k++) {
            size_t l = strlen(NOMS[k].nom);
            if (!strncmp(p, NOMS[k].nom, l) && (p[l] == ',' || !p[l]))
                t[n].bouton = NOMS[k].bouton;
        }
        for (n++; --fois > 0 && n < 200; n++) {
            t[n] = t[n - 1];
            t[n].de = t[n].a += 30;
        }
        while (*p && *p++ != ',')
            ;
    }
    jeu_essai.muet = !fin;
    jeu_essai.manette = 1;
    jeu_debut(chanson, niveau);
    for (int i = 1; fin ? i <= (int)(fin * 60) : captures && *captures; i++) {
        Manette m = {1};
        if (panne_en_jeu())
            jeu_reprendre();
        if (disque_coupe_hasard && jeu_etat() == J_PAUSE && i % 64 == 0)
            m.boutons = PAD_CIRCLE;
        for (int k = 0; k < n; k++)
            if (i >= t[k].de && i <= t[k].a)
                m.boutons |= t[k].bouton;
        if (robot && jeu_etat() == J_PARTIE)
            m.boutons |= (notes_demonstration(jeu_temps() + SECONDE / 60, 0) | notes_a_tenir()) & ~(PAD_LEFT | PAD_L2 | PAD_RIGHT | PAD_R2 | PAD_UP | PAD_DOWN);
        m.appuis = m.boutons & ~avant;
        avant = m.boutons;
        jeu_avancer(&m);
        while (!fin && sauvegarde_occupee()) {  // the memory card does take its real time
            graph_wait_vsync();
            sauvegarde_image();
        }
        if (fin) {
            jeu_image();
            suivre(i, (int)(fin * 60));
            continue;
        }
        char *suite;
        int de = (int)(strtof(captures, &suite) * 60), a = *suite == '-' ? (int)(strtof(suite + 1, &suite) * 60) : de;
        if (i < de || (i - de) & 1)
            continue;
        if (i + 2 > a)
            captures = *suite ? suite + 1 : suite;
        char nom[64];
        jeu_image();
        aff_attendre();
        sprintf(nom, "host:cap_%s%03d.brut", prefixe, numero++);
        printf("PORTAGE: frame %d, screen %d at %d ms, compute %u us, drawing %u us, textures %u KB, memory %d KB, score %d, life %d, rank %d, combo %d, resync %d ms, chain %u KB, capture %d\n", i, jeu_etat(), (int)(jeu_temps() / 100),
               (unsigned)(aff_mesures.ee / 295), (unsigned)(aff_mesures.dessin / 295), (unsigned)aff_mesures.copies / 1024,
               (int)mallinfo().uordblks / 1024, partie.score, partie.vie, partie_rang(), partie.combo, editeur_recalage, (unsigned)aff_mesures.chaine / 1024, aff_capture(nom));
    }
}

// Deliberate failures, to see the rescue screen
static void panne(const char *laquelle)
{
    if (!strcmp(laquelle, "plante"))
        __asm__ volatile("li $16, 0x1234\nteq $0, $0" : : : "$16");
    else if (!strcmp(laquelle, "fige"))
        for (volatile int x = 0;; x++)
            ;
    else if (!strcmp(laquelle, "ecran")) {
        Chaine *c = aff_debut(0, 0, 0);
        ch_tag(c, DMA_CNT, 0, 0, 0x7F000000, 0x7F000000);  // unknown code: the VIF stops
        aff_fin();
        aff_fin();
    } else if (!strcmp(laquelle, "gif")) {
        Chaine *c = aff_debut(0, 0, 0);
        ch_tag(c, DMA_CNT, 1, 0, VIF_NOP, 0x50000001);      // a picture that never comes is announced: the GIF waits for it, and the text of secours.c would wait behind
        ((u64 *)c->p)[0] = GIF_SET_TAG(1000, 1, 0, 0, 2, 0);
        ((u64 *)c->p)[1] = 0;
        c->p++;
        aff_fin();
        aff_fin();
    }
    secours_arret("Test message.");
}

// Opens each game file through the path the game uses (folders of the disc and of the USB stick)
static int bons, absents;

static void ouvrir_un(const char *modele, int k)
{
    char nom[32], chemin[128];
    sprintf(nom, modele, k);
    fichier_chemin(chemin, nom);
    int f = open(chemin, O_RDONLY);
    if (f >= 0) {
        close(f);
        bons++;
    } else {
        absents++;
        printf("ERROR: %s missing\n", chemin);
    }
}

static void essai_fichiers(void)
{
    static const struct { const char *nom; int de, a; } LISTE[] = {
        {"commun.pak", 0, 0}, {"sommes.dat", 0, 0}, {"accueil.pak", 0, 0}, {"logos.pak", 0, 0}, {"tunnel.scn", 0, 0}, {"titre%d.scn", 1, 5}, {"chambre.pak", 0, 0}, {"galerie.pak", 0, 0}, {"credits.pak", 0, 0}, {"intro.m2v", 0, 0}, {"intro.mus", 0, 0},
        {"att%02d.pln", 0, 58}, {"gal%03d.pln", 0, 136},
        {"bgm%02d.mus", 0, 38}, {"bgm%02d.mus", 40, 57}, {"ch%02d.pak", 1, 36}, {"c1_%02d.dan", 1, 36}, {"c2_%02d.dan", 1, 36},
        {"cost%02d.pak", 0, 52}, {"acte%d.pak", 0, 9}, {"piece%d.scn", 0, 9}, {"obj%03d.scn", 0, 111},
        {"danses.dan", 0, 0}, {"danses%d.dan", 0, 2}, {"dec%02d.scn", 0, 31}};      // these three: for the added songs
    int ajoutees = 0;
    for (int k = 1; k <= N_PERSO + N_DLC; k++)
        ajoutees += menu_chanson(PERSO + k)->numero == PERSO + k;
    for (u32 i = 0; i < sizeof LISTE / sizeof *LISTE - (ajoutees ? 0 : 3); i++)
        for (int k = LISTE[i].de; k <= LISTE[i].a; k++)
            ouvrir_un(LISTE[i].nom, k);
    for (int k = 1; k <= N_PERSO + N_DLC; k++)
        if (menu_chanson(PERSO + k)->numero == PERSO + k) {
            ouvrir_un("per%02d.pak", k);
            ouvrir_un("per%02d.mus", k);
        }
    printf("PORTAGE: %d files opened, %d missing\n", bons, absents);
}

// essai=visages: a close-up of each expression; essai=visages=3.6.8.0.2: expression, mouth, gaze, hands (-1: at rest)
static void essai_visages(const char *lequel)
{
    s32 v[5] = {0, -1, -1, 0, 0};
    int seul = *lequel == '=';
    for (int i = 0; seul && i < 5 && *lequel; i++)
        v[i] = strtol(lequel + 1, (char **)&lequel, 10);
    if (!paquet_charger(PAQUET_COSTUME, "cost00.pak") || !pv_flotter(1)) {
        printf("ERROR: costume\n");
        return;
    }
    for (int e = seul ? v[0] : 0; e < (seul ? v[0] + 1 : 14); e++) {
        char nom[64];
        v[0] = e;
        for (int i = 0; i < 4; i++) {
            Chaine *c = aff_debut(150, 160, 175);
            pv_portrait(c, SECONDE, v);
            aff_fin();
        }
        aff_attendre();
        sprintf(nom, "host:cap_%s%03d.brut", prefixe, e);
        printf("PORTAGE: expression %d, capture %d\n", e, aff_capture(nom));
    }
}

// essai=jeu: the whole game, from the title screen or from chanson=, saut=instant where the songs start, fin=duration in real time
// generique=second: straight to the credits; presque: all the songs are already cleared, except the requested one
// chambre=activity.gesture suite=activity piece=0-9 objets=1.2.3.4.5: straight into Miku's room
// chanson=3 or chanson=1-36, niveau=0-2, auto (no mistakes) or auto2 (with errors), capture=instants
int essais(int argc, char **argv)
{
    int de = 1, a = 0, niveau = 1, numero = 0, chercher_bords = 0, mesure = 0, jeu = 0, entiers = 0;
    const char *liste = NULL, *touches = NULL;
    int presque = 0;
    float fin = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "essai=son")) {
            essai_son();
            printf("PORTAGE: DONE\n");
            return 1;
        }
        if (!strcmp(argv[i], "essai=fichiers")) {
            essai_fichiers();
            printf("PORTAGE: DONE\n");
            return 1;
        }
        if (!strncmp(argv[i], "essai=visages", 13)) {
            essai_visages(argv[i] + 13);
            printf("PORTAGE: DONE\n");
            return 1;
        }
        if (!strcmp(argv[i], "essai=niveau")) {
            essai_niveau(argc > i + 1 && !strcmp(argv[i + 1], "carte"));
            printf("PORTAGE: DONE\n");
            return 1;
        }
        if (!strcmp(argv[i], "essai=jugement")) {
            essai_jugement();
            printf("PORTAGE: DONE\n");
            return 1;
        }
        if (!strncmp(argv[i], "coupe=", 6)) {  // coupe=12.2.30: the storage is lost 12 s from now, in the second way (disque.c), for 30 s
            char *p;
            disque_coupe = disque_heure / 60.0f + strtol(argv[i] + 6, &p, 10);
            disque_coupe_genre = *p == '.' ? strtol(p + 1, &p, 10) : 1;
            disque_retour = *p == '.' ? atoi(p + 1) : 0;
        }
        if (!strncmp(argv[i], "hasard=", 7))   // it is lost again and again
            disque_coupe_hasard = atoi(argv[i] + 7);
        if (!strncmp(argv[i], "panne=", 6))
            panne(argv[i] + 6);
        if (!strncmp(argv[i], "chanson=", 8)) {
            char *p;
            de = a = strtol(argv[i] + 8, &p, 10);
            if (*p == '-')
                a = atoi(p + 1);
        } else if (!strncmp(argv[i], "niveau=", 7))
            niveau = atoi(argv[i] + 7);
        else if (!strncmp(argv[i], "auto", 4))
            partie.demonstration = argv[i][4] ? 2 : 1;
        else if (!strncmp(argv[i], "capture=", 8))
            liste = argv[i] + 8;
        else if (!strcmp(argv[i], "robot"))
            robot = 1;
        else if (!strcmp(argv[i], "cale"))
            partie_cale = 1;
        else if (!strcmp(argv[i], "nu"))
            nu = 1;
        else if (!strcmp(argv[i], "bords"))
            chercher_bords = 1;
        else if (!strcmp(argv[i], "mesure"))
            mesure = 1;
        else if (!strcmp(argv[i], "portee"))
            mesure = 2;
        else if (!strcmp(argv[i], "entiers"))  // the triangles the PSP throws away are kept
            entiers = 1;
        else if (!strcmp(argv[i], "compter"))
            aff_compter = 1;
        else if (!strcmp(argv[i], "essai=jeu"))
            jeu = 1;
        else if (!strncmp(argv[i], "touches=", 8))
            touches = argv[i] + 8;
        else if (!strncmp(argv[i], "saut=", 5))
            jeu_essai.saut = strtof(argv[i] + 5, NULL);
        else if (!strncmp(argv[i], "fin=", 4))
            fin = strtof(argv[i] + 4, NULL);
        else if (!strncmp(argv[i], "ecran=", 6))
            options.ecran = atoi(argv[i] + 6);
        else if (!strncmp(argv[i], "taille=", 7))
            options.taille = atoi(argv[i] + 7);
        else if (!strncmp(argv[i], "costume=", 8))
            options.costume = atoi(argv[i] + 8);
        else if (!strncmp(argv[i], "chambre", 7)) {  // chambre=activity.gesture, each one optional
            char *p = argv[i] + 7;
            jeu = jeu_essai.chambre = 1;
            if (*p == '=' && p[1] != '.')
                chambre_essai.acte = strtol(p + 1, &p, 10) + 1;
            p = strchr(p, '.');
            if (p)
                chambre_essai.geste = atoi(p + 1) + 1;
        } else if (!strncmp(argv[i], "suite=", 6))
            chambre_essai.suite = atoi(argv[i] + 6) + 1;
        else if (!strncmp(argv[i], "piece=", 6))
            options.piece = atoi(argv[i] + 6);
        else if (!strncmp(argv[i], "objets=", 7)) {  // 1.2.3.4.5, 0 = none
            char *p = argv[i] + 7;
            for (int k = 0; k < 5 && *p; k++, p += *p == '.')
                options.objets[k] = strtol(p, &p, 10);
        } else if (!strcmp(argv[i], "carte"))
            jeu_essai.carte = 1;
        else if (!strncmp(argv[i], "generique=", 10))
            jeu = 1, jeu_essai.generique = atoi(argv[i] + 10) + 1;
        else if (!strncmp(argv[i], "editeur", 7))  // editeur or editeur=2
            jeu = 1, jeu_essai.editeur = argv[i][7] ? atoi(argv[i] + 8) : 1;
        else if (!strcmp(argv[i], "clip"))
            jeu = jeu_essai.clip = 1;
        else if (!strcmp(argv[i], "logos"))
            jeu = jeu_essai.logos = 1;
        else if (!strncmp(argv[i], "accueil=", 8))
            jeu = 1, jeu_essai.accueil = atoi(argv[i] + 8) + 1;
        else if (!strcmp(argv[i], "deblocage"))
            jeu_essai.deblocage = 1;
        else if (!strcmp(argv[i], "merite"))
            jeu_essai.merite = 1;
        else if (!strncmp(argv[i], "prefixe=", 8))
            prefixe = argv[i] + 8;
        else if (!strncmp(argv[i], "rang=", 5))
            jeu_essai.rang = atoi(argv[i] + 5) + 1;
        else if (!strcmp(argv[i], "presque"))
            presque = 1;
    }
    for (int k = 1; presque && k <= N_CHANSONS; k++)
        if (k != de)
            records_noter(records_place(k, 1), 1000, 10, 2);
    options_appliquer();
    if (jeu) {
        derouler(touches, liste, a ? de : 0, niveau, fin);
        printf("PORTAGE: DONE\n");
        return 1;
    }
    if (!liste && !chercher_bords && !mesure && !aff_compter)
        return 0;
    progres_tout();                          // costume= must be allowed
    for (int k = de; k <= (a ? a : de); k++) {
        u32 depart = cycles();
        if (!partie_charger(k, niveau, menu_costume(k))) {
            printf("ERROR: song %d\n", k);
            continue;
        }
        printf("PORTAGE: song %d loaded in %u ms, memory used %d KB\n", k, (unsigned)(cycles() - depart) / 294912, (int)mallinfo().uordblks / 1024);
        scene_garder |= entiers;
        if (chercher_bords)
            bords(k);
        else if (mesure == 2)
            portee(k);
        else if (mesure)
            mesurer(k);
        else if (aff_compter && !liste)
            remplir(k);
        else
            numero = capturer(liste, numero);
        partie_liberer();
    }
    printf("PORTAGE: DONE\n");
    return 1;
}
