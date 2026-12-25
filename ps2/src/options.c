// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "options.h"
#include "jeu.h"
#include "camera.h"
#include "costume.h"
#include "fenetre.h"
#include "pv.h"
#include "script.h"
#include "son.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define L 300
#define H 240
#define VALEURS 225      // middle of the values, in the window
#define RETARD_MAX 40
#define TAILLE_MAX 8
#define GRIS 0x80A09080u
#define N_APPUIS 12     // measurements per test
#define PREMIER 100000  // first beat of the metronome (outils/metronome.py), then one every ECART
#define ECART 50000

enum { L_ECRAN, L_TAILLE, L_SON, L_IMAGE, L_MESURER, L_DEBLOCAGE, L_RETOUR, N_LIGNES };
enum { REGLAGES, AU_SON, A_L_IMAGE };

static const char *const LIGNES[N_LIGNES] = {"Screen", "Picture size", "Sound delay", "Picture delay", "Measure both delays", "Songs, costumes...", "Back"};
static const char *const ECRANS[N_ECRANS] = {"4:3", "16:9", "4:3 with bars"};
static const char *const DEBLOCAGES[2] = {"All open", "To unlock"};
static const char *const AIDES[N_LIGNES][2] = {
    {"16:9 is the original picture. The TV or the", "emulator must be set to 16:9 as well."},
    {"If the TV hides the edges, reduce it until", "the blue frame shows on all four sides."},
    {"Raise it if the music is heard late: sound", "bar, HDMI adapter, emulator."},
    {"Raise it if the picture is shown late: most", "flat TVs."},
    {"Press O on each beat, first by ear, then by", "eye: the game sets both delays."},
    {"To unlock: playing opens songs, HARD,", "costumes, room items..."},
    {"", ""}};

Options options;
static int ligne, mode, images, ouverte, n_mesures, coupee;
static float ouverture;
static s32 mesures[N_APPUIS];

void options_appliquer(void)
{
    if (options.ecran >= N_ECRANS || options.retard_son > RETARD_MAX || options.retard_image > RETARD_MAX || options.costume >= N_COSTUMES ||
        options.taille > TAILLE_MAX || options.deblocage > 1)
        memset(&options, 0, sizeof options);
    if (jeu_essai.ecran)
        options.ecran = jeu_essai.ecran - 1;
    ecran_aspect = options.ecran == ECRAN_169 ? ASPECT_JEU : 4 / 3.0f;
    ecran_cadre = options.ecran == ECRAN_BANDES;
    aff_taille = 1 - 0.02f * options.taille;
}

void options_debut(void)
{
    ligne = mode = images = 0;
    ouverture = 0;
    ouverte = 1;
}

static void mesurer(int m)
{
    mode = m;
    images = n_mesures = 0;
    coupee = 1;
    if (m == AU_SON && musique_ouvrir("bgm38.mus", 0)) {
        musique_boucle(1);
        musique_depart(0);
    } else if (m == A_L_IMAGE)
        musique_fermer();
}

int options_silence(void)
{
    int c = coupee && mode == REGLAGES;
    if (c) {
        musique_fermer();
        coupee = 0;
    }
    return c;
}

static s32 instant(void) { return mode == AU_SON ? musique_temps() : (s32)(images * (SECONDE / 59.94f)); }

static int comparer(const void *a, const void *b) { return *(const s32 *)a - *(const s32 *)b; }

// Average delay, in steps of 5 ms, leaving out the most outlying presses
static int bilan(void)
{
    s32 s = 0;
    qsort(mesures, N_APPUIS, sizeof *mesures, comparer);
    for (int i = N_APPUIS / 4; i < N_APPUIS - N_APPUIS / 4; i++)
        s += mesures[i];
    s = (s / (N_APPUIS / 2) + SECONDE / 400) / (SECONDE / 200);
    return s < 0 ? 0 : s > RETARD_MAX ? RETARD_MAX : s;
}

static void avancer_mesure(const Manette *m)
{
    images++;
    if (m->appuis & PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        mode = REGLAGES;
        return;
    }
    s32 t = instant();
    if (!(m->appuis & (PAD_CIRCLE | PAD_TRIANGLE | PAD_SQUARE)) || t < PREMIER + 3 * ECART)
        return;
    mesures[n_mesures++] = (t - PREMIER + ECART / 5) % ECART - ECART / 5;
    if (n_mesures < N_APPUIS)
        return;
    printf("PORTAGE: delay %s, from %d to %d ms\n", mode == AU_SON ? "of the sound" : "of the picture", (int)mesures[0] / 100, (int)mesures[N_APPUIS - 1] / 100);
    if (mode == AU_SON) {
        options.retard_son = bilan();
        mesurer(A_L_IMAGE);
    } else {
        options.retard_image = bilan();
        mode = REGLAGES;
        bruit_jouer(BRUIT_OK);
    }
}

int options_avancer(const Manette *m)
{
    if (mode != REGLAGES) {
        avancer_mesure(m);
        return 0;
    }
    images++;
    ouverture = fen_ouverture(ouverture, ouverte);
    if (!ouverte)
        return ouverture <= 0;
    if (ouverture < 1)
        return 0;
    int n = ligne + (m->appuis & PAD_DOWN ? 1 : m->appuis & PAD_UP ? N_LIGNES - 1 : 0);
    int d = m->appuis & PAD_RIGHT ? 1 : m->appuis & PAD_LEFT ? -1 : 0;
    if (n != ligne) {
        ligne = n % N_LIGNES;
        bruit_jouer(BRUIT_CURSEUR);
    } else if (d && ligne == L_DEBLOCAGE) {
        options.deblocage ^= 1;
        bruit_jouer(BRUIT_CURSEUR);
    } else if (d && ligne <= L_IMAGE) {
        u8 *v = ligne == L_ECRAN ? &options.ecran : ligne == L_TAILLE ? &options.taille : ligne == L_SON ? &options.retard_son : &options.retard_image;
        int maxi = ligne == L_ECRAN ? N_ECRANS - 1 : ligne == L_TAILLE ? TAILLE_MAX : RETARD_MAX;
        d = ligne == L_TAILLE ? -d : d;
        if (*v + d >= 0 && *v + d <= maxi) {
            *v += d;
            options_appliquer();
            bruit_jouer(BRUIT_CURSEUR);
        }
    } else if (m->appuis & PAD_CROSS || (m->appuis & (PAD_CIRCLE | PAD_START) && ligne == L_RETOUR)) {
        ouverte = 0;
        bruit_jouer(BRUIT_RETOUR);
    } else if (m->appuis & (PAD_CIRCLE | PAD_START) && ligne == L_MESURER) {
        bruit_jouer(BRUIT_OK);
        mesurer(AU_SON);
    }
    return 0;
}

static void dessiner_mesure(void)
{
    char s[40];
    s32 t = instant();
    plan_voile(0x80000000);
    fen_texte_centre(240, 60, BLANC, 0, mode == AU_SON ? "1/2  Listen, and press O on each beat" : "2/2  Watch, and press O when the bar is in the frame");
    if (mode == A_L_IMAGE) {  // the bar reaches the middle on each beat
        float p = (float)((t - PREMIER + ECART / 2 + 10 * ECART) % ECART) / ECART - 0.5f;
        plan_rectangle(234, 100, 12, 60, 0x80606060, AU_MILIEU);
        plan_rectangle(236, 102, 8, 56, 0x80000000, AU_MILIEU);
        plan_rectangle(240 + p * 300 - 2, 100, 4, 60, 0x80E0D040, AU_MILIEU);
    } else
        plan_rectangle(210, 128, 60, 4, 0x80606060, AU_MILIEU);
    for (int i = 0; i < N_APPUIS; i++)
        plan_rectangle(168 + 12 * i, 190, 8, 8, i < n_mesures ? 0x80E0D040 : 0x80404040, AU_MILIEU);
    sprintf(s, t < PREMIER + 3 * ECART ? "Get ready" : "%d / %d", n_mesures, N_APPUIS);
    fen_texte_centre(240, 206, BLANC, 0, s);
    fen_texte_centre(240, 240, GRIS, 0, "X: cancel");
}

void options_dessiner(void)
{
    if (mode != REGLAGES) {
        dessiner_mesure();
        return;
    }
    if (ligne == L_TAILLE && ouverte)
        plan_bords(0x80E0A000);
    if (!fen_centree(ouverture, 240, 136, L, H))
        return;
    float x = (480 - L) / 2, y = (272 - H) / 2;
    fen_choisie(x, y, L, ligne, images / 60.0f);
    for (int i = 0; i < N_LIGNES; i++) {
        char s[24] = "";
        float yi = fen_ligne(y, i);
        fen_texte(x + FEN_BORD, yi, BLANC, i == ligne ? 0x80000000 : 0, LIGNES[i]);
        if (i == L_ECRAN)
            strcpy(s, ECRANS[options.ecran]);
        else if (i == L_TAILLE)
            sprintf(s, "%d%%", 100 - 2 * options.taille);
        else if (i <= L_IMAGE)
            sprintf(s, "%d ms", 5 * (i == L_SON ? options.retard_son : options.retard_image));
        else if (i == L_DEBLOCAGE)
            strcpy(s, DEBLOCAGES[options.deblocage]);
        fen_texte_centre(x + VALEURS, yi, BLANC, i == ligne ? 0x80000000 : 0, s);
        if (i == ligne && (i <= L_IMAGE || i == L_DEBLOCAGE)) {
            fen_texte(x + VALEURS - 53, yi, BLANC, 0x80000000, "<");
            fen_texte(x + VALEURS + 46, yi, BLANC, 0x80000000, ">");
        }
    }
    for (int i = 0; i < 2; i++)
        fen_texte(x + FEN_BORD, fen_ligne(y, N_LIGNES) + 8 + 16 * i, GRIS, 0, AIDES[ligne][i]);
}
