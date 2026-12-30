// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "options.h"
#include "camera.h"
#include "fenetre.h"
#include "habillage.h"
#include "jeu.h"
#include "notes.h"
#include "pv.h"
#include "sauvegarde.h"
#include "costume.h"
#include "son.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RETARD_MAX 40
#define TAILLE_MAX 8
#define VOLUME 7
#define GRIS 0x80A09080u
#define ETEINT 0x80605850u
#define N_APPUIS 12     // measurements per test
#define PREMIER 100000  // first beat of the metronome (outils/metronome.py), then one every ECART
#define ECART 50000
#define ATTENTE 360     // frames to press the new button

enum { FINI, AU_SON, A_L_IMAGE, TOUCHES };     // the screen that a line opens

static const char *const LIGNES[N_OPTIONS] = {NULL, NULL, "Button Settings", "D-Pad in Songs", "Screen", "Picture Size", "Sound Delay", "Picture Delay", "Measure Delays"};
static const char *const ECRANS[N_ECRANS] = {"4:3", "16:9", "4:3 bars"};
static const char *const AIDES[N_OPTIONS][4] = {   // 22 characters at most in the panel
    [O_TOUCHES] = {"Choose the two buttons", "of each note."},
    [O_CROIX] = {"The D-pad can play the", "notes too, like the", "four buttons."},
    [O_ECRAN] = {"16:9 is the original", "picture: set the TV or", "the emulator to 16:9", "as well."},
    [O_TAILLE] = {"If the TV hides the", "edges, reduce it until", "the blue frame shows", "on all sides."},
    [O_SON] = {"Raise it if the music", "is heard late: sound", "bar, HDMI adapter,", "emulator."},
    [O_IMAGE] = {"Raise it if the", "picture is shown late:", "most flat TVs."},
    [O_MESURER] = {"Press O on each beat:", "the game sets both", "delays."}};

Options options;
Supplement supplement;
int options_ligne;
static int mode, images, n_mesures, coupee;
static s32 mesures[N_APPUIS];

// ---- buttons of the notes ----
#define N_NOTES 6
#define CROIX (PAD_UP | PAD_RIGHT | PAD_DOWN | PAD_LEFT)
static const u16 BOUTONS[] = {PAD_TRIANGLE, PAD_CIRCLE, PAD_CROSS, PAD_SQUARE, PAD_UP, PAD_RIGHT, PAD_DOWN, PAD_LEFT, PAD_L1, PAD_R1, PAD_L2, PAD_R2, PAD_L3, PAD_R3};
#define N_BOUTONS ((int)(sizeof BOUTONS / sizeof *BOUTONS))
static const u8 USINE[N_NOTES * 2] = {1, 5, 2, 6, 3, 7, 4, 8, 9, 11, 10, 12};   // rank in BOUTONS + 1
static const char *const NOMS_BOUTONS[N_BOUTONS] = {"Triangle", "Circle", "Cross", "Square", "Up", "Right", "Down", "Left", "L1", "R1", "L2", "R2", "L3", "R3"};
static const char *const NOMS_NOTES[N_NOTES + 1] = {"Triangle note", "Circle note", "Cross note", "Square note", "Slide to the left", "Slide to the right", "Default buttons"};
static int case_, attendue, message, battement;   // case_: line x 2 + column; attendue: frames left to press the new button

static void appliquer_touches(void)
{
    static const u16 D_USINE[N_NOTES] = {NOTES_TOUCHES};
    u16 t[N_NOTES];
    int pris = 0;
    for (int i = 0; i < N_NOTES * 2; i++)
        if (supplement.touches[i] > N_BOUTONS || (pris >> supplement.touches[i] & 1 && supplement.touches[i]))
            memset(supplement.touches, 0, sizeof supplement.touches);
        else
            pris |= 1 << supplement.touches[i];
    if (!supplement.touches[0] || !memcmp(supplement.touches, USINE, sizeof USINE)) {
        memcpy(supplement.touches, USINE, sizeof USINE);
        memcpy(t, D_USINE, sizeof t);
    } else
        for (int i = 0; i < N_NOTES; i++)
            t[i] = BOUTONS[supplement.touches[2 * i] - 1] | BOUTONS[supplement.touches[2 * i + 1] - 1];
    for (int i = 0; i < N_NOTES; i++)
        if (!supplement.croix && t[i] & ~CROIX)   // a note that has nothing else keeps its directions
            t[i] &= ~CROIX;
    notes_touches(t);
}

u16 options_glissade(int sens) { return BOUTONS[supplement.touches[8 + 2 * sens] - 1]; }

static int volume(int n) { return options.volumes[n] ? options.volumes[n] - 1 : VOLUME; }

void options_appliquer(void)
{
    if (options.ecran >= N_ECRANS || options.retard_son > RETARD_MAX || options.retard_image > RETARD_MAX || options.costume >= N_COSTUMES ||
        options.taille > TAILLE_MAX || options.volumes[0] > 11 || options.volumes[1] > 11)
        memset(&options, 0, sizeof options);
    if (jeu_essai.ecran)
        options.ecran = jeu_essai.ecran - 1;
    ecran_aspect = options.ecran == ECRAN_169 ? ASPECT_JEU : 4 / 3.0f;
    ecran_cadre = options.ecran == ECRAN_BANDES;
    aff_taille = 1 - 0.02f * options.taille;
    options_volumes(1);
    appliquer_touches();
}

void options_volumes(int les_siens)
{
    musique_volume(les_siens ? volume(0) : VOLUME);
    bruits_volume(les_siens ? volume(1) : VOLUME);
}

// ---- the lines of the page ----
const char *options_nom(int i) { return i <= O_SE ? hab_texte(T_OPTIONS + i) : LIGNES[i]; }

const char *options_valeur(int i)
{
    static char s[16];
    if (i <= O_SE)
        sprintf(s, "%2d", volume(i));
    else if (i == O_CROIX)
        return supplement.croix ? "ON" : "OFF";
    else if (i == O_ECRAN)
        return ECRANS[options.ecran];
    else if (i == O_TAILLE)
        sprintf(s, "%d%%", 100 - 2 * options.taille);
    else if (i == O_SON || i == O_IMAGE)
        sprintf(s, "%d ms", 5 * (i == O_SON ? options.retard_son : options.retard_image));
    else
        return NULL;
    return s;
}

const char *options_aide(int i, int l) { return i > O_SE ? AIDES[i][l] : l < 2 ? hab_texte(T_OPTIONS_AIDE + 2 * i + l) : NULL; }

int options_regler(int i, int d)
{
    if (i <= O_SE) {
        int v = volume(i) + d;
        if (v < 0 || v > 10)
            return 0;
        options.volumes[i] = v + 1;
    } else if (i == O_TOUCHES || i == O_MESURER)
        return 0;
    else if (i == O_CROIX)
        supplement.croix = !supplement.croix;
    else {
        u8 *v = i == O_ECRAN ? &options.ecran : i == O_TAILLE ? &options.taille : i == O_SON ? &options.retard_son : &options.retard_image;
        int maxi = i == O_ECRAN ? N_ECRANS - 1 : i == O_TAILLE ? TAILLE_MAX : RETARD_MAX;
        d = i == O_TAILLE ? -d : d;
        if (*v + d < 0 || *v + d > maxi)
            return 0;
        *v += d;
    }
    options_appliquer();
    return 1;
}

// ---- measure of the delays ----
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
    int c = coupee && mode == FINI;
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
        mode = FINI;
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
        mode = FINI;
        bruit_jouer(BRUIT_OK);
    }
}

// ---- the screen of the buttons ----
static int nouveau_bouton(const Manette *m)   // rank in BOUTONS + 1, 0: none
{
    for (int i = 0; i < N_BOUTONS; i++)
        if (m->appuis & BOUTONS[i])
            return i + 1;
    return 0;
}

static void avancer_touches(const Manette *m)
{
    u8 *t = supplement.touches;
    battement++;
    if (attendue) {
        int k = nouveau_bouton(m);
        if (k) {
            for (int i = 0; i < N_NOTES * 2; i++)
                if (t[i] == k)
                    t[i] = t[case_];          // already used: they are swapped
            t[case_] = k;
            message = !supplement.croix && BOUTONS[k - 1] & CROIX ? 2 : 0;
            if (message)                          // a direction is asked for: the D-pad comes back
                supplement.croix = 1;
            appliquer_touches();
            bruit_jouer(BRUIT_OK);
            attendue = 0;
        } else if (!--attendue || m->appuis & (PAD_START | PAD_SELECT)) {
            bruit_jouer(BRUIT_RETOUR);
            attendue = 0;
        }
        return;
    }
    int k = case_, n = 2 * (N_NOTES + 1);
    if (m->appuis & PAD_UP)
        k = (k + n - 2) % n;
    if (m->appuis & PAD_DOWN)
        k = (k + 2) % n;
    if (m->appuis & (PAD_LEFT | PAD_RIGHT) && k < 2 * N_NOTES)
        k ^= 1;
    if (k != case_)
        bruit_jouer(BRUIT_CURSEUR);
    case_ = k;
    if (m->appuis & PAD_CROSS) {
        bruit_jouer(BRUIT_RETOUR);
        mode = FINI;
    } else if (m->appuis & PAD_CIRCLE) {
        bruit_jouer(BRUIT_OK);
        if (case_ < 2 * N_NOTES)
            attendue = ATTENTE;
        else {
            memcpy(t, USINE, sizeof USINE);
            supplement.croix = 0;
            appliquer_touches();
            message = 1;
        }
    }
}

static void dessiner_touches(void)
{
    const float l = 372, h = 20 * 9 + 42, x = 240 - l / 2, y = 138 - h / 2, colonnes[2] = {262, 352};
    int ligne = case_ / 2;
    plan_voile(0x59000000);
    fen_boite(x, y, l, h);
    fen_texte_centre(240, y + 25, BLANC, 0, attendue ? "Press the new button" : message == 2 ? "The D-pad plays the notes again." : message ? "The default buttons are back." : "Buttons of the notes");
    float yi = y + 55;
    if (ligne < N_NOTES)
        fen_lueur(colonnes[case_ & 1] - 49, yi + 20 * ligne - 11, 98, battement / 60.0f);
    else
        fen_lueur(x + 10, yi + 20 * ligne - 11, 150, battement / 60.0f);
    for (int i = 0; i <= N_NOTES; i++, yi += 20) {
        fen_texte(x + 28, yi, BLANC, 0x80000000, NOMS_NOTES[i]);
        for (int k = 0; k < 2 && i < N_NOTES; k++)     // grey: a direction while the D-pad is off
            fen_texte_centre(colonnes[k], yi, !supplement.croix && BOUTONS[supplement.touches[2 * i + k] - 1] & CROIX && !(BOUTONS[supplement.touches[2 * i + !k] - 1] & CROIX) ? ETEINT : BLANC, 0x80000000,
                             attendue && case_ == 2 * i + k ? battement / 20 & 1 ? "" : "?" : NOMS_BOUTONS[supplement.touches[2 * i + k] - 1]);
    }
    hab_aides(3, (const u8[]){AIDE_BOUGER, AIDE_OK, AIDE_RETOUR});
}

void options_ouvrir(int i)
{
    case_ = attendue = message = 0;
    if (i == O_MESURER)
        mesurer(AU_SON);
    else
        mode = TOUCHES;
}

int options_avancer(const Manette *m)
{
    if (mode == TOUCHES)
        avancer_touches(m);
    else if (mode != FINI)
        avancer_mesure(m);
    if (mode == FINI)
        sauvegarde_ecrire();
    return mode == FINI;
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
    if (mode == TOUCHES)
        dessiner_touches();
    else if (mode != FINI)
        dessiner_mesure();
}
