// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "niveau.h"
#include "fichiers.h"
#include "notes.h"
#include "pv.h"
#include "tables.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PHOTOS 24
#define PAR_TEMPS 48   // pixels

typedef struct { char magie[4]; u32 mesures, temps, tempo, vol; s32 debuts[]; } GrilleFichier;

Grille grille;
Niveau niveau_joueur;
static Niveau photos[PHOTOS];
static int n_photos, derniere;
static NoteNiveau presse[400];     // the copied bar
static int n_presse = -1, figure_presse;  // -1: none
static int lecture;                // next note to bring up

int grille_charger(void)
{
    const GrilleFichier *f = fichier_charger("grille.dat", NULL);
    const s32 *p;
    int code;
    Script s;
    if (!f || memcmp(f->magie, "GRI1", 4) || !f->mesures || f->mesures > MESURES_MAX)
        return 0;
    int divisions = f->temps * DIVISIONS;
    grille = (Grille){f->mesures, f->temps, f->tempo, divisions, f->mesures * divisions, f->vol / (float)SECONDE, f->debuts, (const u8 *)&f->debuts[f->mesures + 1]};
    if (script_charger(&s, "script1.dsc")) {  // the music often lasts longer than the play
        while ((code = script_suivante(&s, 0x7FFFFFFF, &p)) >= 0 && code != CMD_FIN && code != CMD_FIN_PV)
            ;
        int dernier = (int)grille_temps(s.temps - (s32)(SECONDE * tables->notes.fenetres[3]));  // the time to be judged, even late
        if (code >= 0 && dernier > 0 && dernier < grille.fin)
            grille.fin = dernier + 1;
    }
    n_photos = 0;  // undo does not reach back into the previous song
    return 1;
}

s32 grille_date(float temps)
{
    int m = temps < 0 ? 0 : (int)(temps / grille.divisions);
    if (m >= grille.mesures)
        m = grille.mesures - 1;
    float part = (temps - m * grille.divisions) / grille.divisions;
    return grille.debuts[m] + (s32)((grille.debuts[m + 1] - grille.debuts[m]) * part + 0.5f);
}

float grille_temps(s32 date)
{
    int a = 0, b = grille.mesures - 1;
    while (a < b) {
        int m = (a + b + 1) / 2;
        if (grille.debuts[m] <= date)
            a = m;
        else
            b = m - 1;
    }
    return grille.divisions * (a + (date - grille.debuts[a]) / (float)(grille.debuts[a + 1] - grille.debuts[a]));
}

float grille_vol(int temps)
{
    int m = temps / grille.divisions, n = grille.mesures;
    if (m >= n)
        m = n - 1;
    float part = (grille.debuts[m + 1] - grille.debuts[m]) / (float)(grille.debuts[n] - grille.debuts[n - 1]);
    float vol = niveau_joueur.vol ? grille.vol * niveau_joueur.vol * 0.01f : grille.vol;
    return part > 0.9f && part < 1.1f ? vol : vol * part;  // a song changes tempo
}

// ---- the notes ----
void niveau_vider(int chanson)
{
    memset(&niveau_joueur, 0, sizeof niveau_joueur);
    memcpy(niveau_joueur.magie, "NIV1", 4);
    niveau_joueur.chanson = chanson;
    niveau_joueur.etoiles = 3;
    n_photos = 0;
}

int niveau_chercher(int temps)
{
    int a = 0, b = niveau_joueur.n;
    while (a < b) {
        int m = (a + b) / 2;
        if (niveau_joueur.notes[m].temps < temps)
            a = m + 1;
        else
            b = m;
    }
    return a;
}

int niveau_trouver(int temps, int type)
{
    for (u32 i = niveau_chercher(temps); i < niveau_joueur.n && niveau_joueur.notes[i].temps == temps; i++)
        if (niveau_joueur.notes[i].type == type)
            return i;
    return -1;
}

int niveau_date_libre(int temps, int type)
{
    for (int i = niveau_chercher(temps) - 1; i >= 0 && niveau_joueur.notes[i].temps + 255 > temps; i--)
        if (niveau_joueur.notes[i].type == type)
            return niveau_joueur.notes[i].temps + niveau_joueur.notes[i].tenue < temps;
    return 1;
}

static int inserer(const NoteNiveau *n)
{
    int i = niveau_chercher(n->temps);
    while (i < (int)niveau_joueur.n && niveau_joueur.notes[i].temps == n->temps && niveau_joueur.notes[i].type < n->type)
        i++;
    if (niveau_joueur.n >= NIVEAU_NOTES || (i < (int)niveau_joueur.n && niveau_joueur.notes[i].temps == n->temps && niveau_joueur.notes[i].type == n->type))
        return -1;
    memmove(&niveau_joueur.notes[i + 1], &niveau_joueur.notes[i], (niveau_joueur.n - i) * sizeof *n);
    niveau_joueur.notes[i] = *n;
    niveau_joueur.n++;
    lecture += i <= lecture;  // during playback, it is placed at the moment it should be pressed
    return i;
}

int niveau_poser(int temps, int type)
{
    static const s8 COTES[8][2] = {{0, 1}, {0, 2}, {0, -1}, {0, -2}, {1, 0}, {-1, 0}, {2, 0}, {-2, 0}};
    NoteNiveau n = {temps, type, 0, 0, 0, 0, 0};
    // the other notes of this time have a chosen position: this one goes beside them, without covering any
    int i = niveau_chercher(temps), fin = niveau_joueur.n;
    if (i < fin && niveau_joueur.notes[i].temps == temps && niveau_joueur.notes[i].x) {
        const NoteNiveau *v = &niveau_joueur.notes[i];
        int vers = v->y > 1360 ? -460 : 460, libre = 0;
        n.angle = v->angle;
        n.onde = v->onde;
        for (int e = 0; e < 8 && !libre; e++) {
            int x = v->x + COTES[e][0] * 460, y = v->y + COTES[e][1] * vers;
            libre = x >= 240 && x <= 4560 && y >= 280 && y <= 2280;
            for (int k = i; libre && k < fin && niveau_joueur.notes[k].temps == temps; k++)
                libre = abs(niveau_joueur.notes[k].x - x) >= 400 || abs(niveau_joueur.notes[k].y - y) >= 400;
            if (libre || !e) {
                n.x = x;
                n.y = y;
            }
        }
    }
    return inserer(&n);
}

void niveau_enlever(int i)
{
    if (i < 0 || i >= (int)niveau_joueur.n)
        return;
    niveau_joueur.n--;
    memmove(&niveau_joueur.notes[i], &niveau_joueur.notes[i + 1], (niveau_joueur.n - i) * sizeof(NoteNiveau));
    lecture -= i < lecture;
}

int niveau_effacer(int de, int a)
{
    int i = niveau_chercher(de), n = 0;
    while (i < (int)niveau_joueur.n && niveau_joueur.notes[i].temps < a) {
        niveau_enlever(i);
        n++;
    }
    return n;
}

void niveau_ranger(void)
{
    int suivante[6];
    memset(suivante, 0x7F, sizeof suivante);
    for (int i = niveau_joueur.n - 1; i >= 0; i--) {
        NoteNiveau *n = &niveau_joueur.notes[i];
        int place = suivante[n->type] - n->temps - 3;  // a sixteenth note before the other one
        if (n->tenue > place + 2)                       // it touches or overlaps it
            n->tenue = place > 0 ? place : 0;
        suivante[n->type] = n->temps;
    }
}

void niveau_copier(int mesure)
{
    int d = mesure * grille.divisions, i = niveau_chercher(d);
    for (n_presse = 0; i < (int)niveau_joueur.n && niveau_joueur.notes[i].temps < d + grille.divisions && n_presse < 400; i++) {
        presse[n_presse] = niveau_joueur.notes[i];
        presse[n_presse++].temps -= d;
    }
    figure_presse = niveau_joueur.figures[mesure];
}

int niveau_copiee(void) { return n_presse >= 0; }

int niveau_coller(int mesure)
{
    int d = mesure * grille.divisions, n = 0;
    niveau_effacer(d, d + grille.divisions);
    for (int i = 0; i < n_presse; i++) {
        NoteNiveau x = presse[i];
        x.temps += d;
        if (presse[i].temps >= grille.divisions || x.temps >= grille.fin)  // copied into a longer bar, or after the end
            continue;
        if (x.temps + x.tenue >= grille.fin)
            x.tenue = grille.fin - 1 - x.temps;
        n += inserer(&x) >= 0;
    }
    if (figure_presse)
        niveau_joueur.figures[mesure] = figure_presse;
    niveau_ranger();
    return n;
}

void niveau_miroir(int mesure)
{
    static const u8 INVERSE[6] = {0, 3, 2, 1, GLISSE_D, GLISSE_G};
    static NoteNiveau l[400];
    int d = mesure * grille.divisions, n = 0;
    for (u32 i = niveau_chercher(d); i < niveau_joueur.n && niveau_joueur.notes[i].temps < d + grille.divisions && n < 400; i++) {
        l[n] = niveau_joueur.notes[i];
        l[n].type = INVERSE[l[n].type];
        l[n].x = l[n].x ? 4800 - l[n].x : 0;
        l[n].angle = -l[n].angle;
        l[n].onde = -l[n].onde;
        n++;
    }
    int f = niveau_figure(mesure);
    niveau_joueur.figures[mesure] = (f ^ 3) + 1;  // other half, other direction
    niveau_effacer(d, d + grille.divisions);
    for (int i = 0; i < n; i++)
        inserer(&l[i]);
    niveau_ranger();
}

void niveau_photo(void)
{
    derniere = (derniere + 1) % PHOTOS;
    photos[derniere] = niveau_joueur;
    n_photos += n_photos < PHOTOS;
}

int niveau_annuler(void)
{
    u32 ordre = niveau_joueur.ordre;  // the one on the card does not go back
    int etoiles = niveau_joueur.etoiles;
    if (!n_photos)
        return 0;
    niveau_joueur = photos[derniere];
    niveau_joueur.ordre = ordre;
    niveau_joueur.etoiles = etoiles;
    derniere = (derniere + PHOTOS - 1) % PHOTOS;
    n_photos--;
    return 1;
}

void niveau_importer(Script *s)
{
    const s32 *p;
    int code;
    float vol = 2;
    Script l = *s;
    script_debut(&l);
    while ((code = script_suivante(&l, 0x7FFFFFFF, &p)) >= 0) {
        if (code == CMD_MESURE && p[0] > 0)
            vol = 60.0f / p[0] * (p[1] + 1);
        if (code != CMD_NOTE)
            continue;
        s32 coup = l.temps + (s32)(vol * SECONDE);
        NoteNiveau n = {(u16)(grille_temps(coup) + 0.5f), p[0] & 7, 0, (p[1] + 50) / 100, (p[2] + 50) / 100, p[3] / 100, p[6]};
        if (p[0] >> 8)
            n.tenue = (int)(grille_temps(coup + (p[0] >> 8) * (SECONDE / 1000)) + 0.5f) - n.temps;
        n.x += !n.x;
        inserer(&n);
    }
    int part = (int)(vol / grille.vol * 100 + 0.5f);       // Easy and Normal of an added song leave more time than Hard
    niveau_joueur.vol = part == 100 || part > 255 ? 0 : part;
}

// ---- the figures: number = shape << 2 | right half << 1 | leftward ----
enum { BAS, MILIEU, HAUT, MONTE, DESCEND, ARCHE, BOL, ZIGZAG };
#define FIG(forme, droite, gauche) ((forme) << 2 | (droite) << 1 | (gauche))

int niveau_figure(int mesure)
{
    // with no choice from the player, the eye goes around the screen, and two consecutive bars do not overlap
    static const u8 TOUR[16] = {FIG(BAS, 0, 0), FIG(BAS, 1, 0), FIG(HAUT, 1, 1), FIG(HAUT, 0, 1), FIG(BOL, 0, 0), FIG(BOL, 1, 0), FIG(HAUT, 1, 1), FIG(HAUT, 0, 1),
                                FIG(MONTE, 0, 0), FIG(DESCEND, 1, 0), FIG(HAUT, 1, 1), FIG(HAUT, 0, 1), FIG(BAS, 0, 0), FIG(BAS, 1, 0), FIG(ARCHE, 1, 1), FIG(ARCHE, 0, 1)};
    if (mesure < 0 || mesure >= MESURES_MAX)
        return 0;
    return niveau_joueur.figures[mesure] ? niveau_joueur.figures[mesure] - 1 : TOUR[mesure % 16];
}

void niveau_figure_nom(char *nom, int figure)
{
    static const char *const FORMES[8] = {"Low", "Middle", "High", "Rise", "Fall", "Arch", "Bowl", "Zigzag"};
    sprintf(nom, "%s %s %s", FORMES[figure >> 2 & 7], figure & 2 ? "right" : "left", figure & 1 ? "<" : ">");
}

static void figure_place(int figure, float t, float *px, float *py, float *angle, int *onde)  // t: in beats, since the start of the bar
{
    float gauche = figure & 2 ? 192 : 0, s = figure & 1 ? -1 : 1, x, y, a, k;
    int forme = figure >> 2 & 7;
    x = gauche + (s > 0 ? 68 + 41.6f * t : 220 - 41.6f * t);
    switch (forme) {
    case MONTE:
    case DESCEND:
        k = forme == MONTE ? 1 : -1;
        y = 136 + k * (46 - 24 * t);
        a = -50 * s * k;
        break;
    case ARCHE:
    case BOL:
        k = PAR_TEMPS * t / 61.1f;
        x = gauche + 144 - s * 61.1f * cosf(k);
        y = forme == ARCHE ? 118 - 61.1f * sinf(k) : 134 + 61.1f * sinf(k);
        a = (forme == ARCHE ? -168 : -12) * s;
        break;
    case ZIGZAG:
        k = t - 2 * (int)(t / 2);
        y = 192 - 24 * (k < 1 ? k : 2 - k);
        a = -12 * s;
        break;
    default:
        x = gauche + (s > 0 ? 60 + PAR_TEMPS * t : 228 - PAR_TEMPS * t);
        y = forme == BAS ? 192 : forme == MILIEU ? 144 : 52;
        a = (y > 136 ? -12 : -168) * s;
    }
    *px = x;
    *py = y;
    *angle = a;
    *onde = (int)(tables->notes.ondulation * s);
}

// Notes played together: around the position given by the figure, each on the side of its button
static void ecarter(int boutons, int type, float *dx, float *dy)
{
    static const s8 X[4] = {0, 1, 0, -1}, Y[4] = {-1, 0, 1, 0};
    int n = 0, rang = 0;
    for (int i = 0; i < 4; i++) {
        n += boutons >> i & 1;
        rang += i < type && boutons >> i & 1;
    }
    *dx = *dy = 0;
    if (n > 2) {
        *dx = X[type] * 31;
        *dy = Y[type] * 31;
    } else if (n == 2) {
        if (boutons == 10)  // square and circle: side by side
            *dx = X[type] * 23;
        else
            *dy = (rang ? 1 : -1) * (boutons == 5 ? 30 : 23);
    }
}

void niveau_place(int i, float *x, float *y, float *angle, int *onde)
{
    const NoteNiveau *n = &niveau_joueur.notes[i];
    if (n->x) {
        *x = n->x / 10.0f;
        *y = n->y / 10.0f;
        *angle = n->angle / 10.0f;
        *onde = n->onde;
        return;
    }
    int m = n->temps / grille.divisions, boutons = 0;
    for (u32 k = niveau_chercher(n->temps); k < niveau_joueur.n && niveau_joueur.notes[k].temps == n->temps; k++)
        boutons |= 1 << niveau_joueur.notes[k].type;
    float t = (n->temps - m * grille.divisions) / (float)DIVISIONS, dx, dy;
    figure_place(niveau_figure(m), t, x, y, angle, onde);
    if (n->type >= GLISSE_G) {  // it arrives horizontally, away from the line of notes
        int ecart = boutons & 15 & ((boutons & 15) - 1) ? 80 : 42;  // and from the chord, which takes more room
        *y += *y > 136 ? -ecart : ecart;
        if ((boutons & 48) == 48)
            *x += n->type == GLISSE_G ? -26 : 26;
        *angle = n->type == GLISSE_G ? 90 : -90;
        *onde = 0;
        return;
    }
    ecarter(boutons & 15, n->type, &dx, &dy);
    if (dx || dy) {  // without leaving the screen
        *x = *x < 56 ? 56 : *x > 424 ? 424 : *x;
        *y = *y < 60 ? 60 : *y > 196 ? 196 : *y;
    }
    *x += dx;
    *y += dy;
}

void niveau_fixer(int i)
{
    NoteNiveau *n = &niveau_joueur.notes[i];
    float x, y, a;
    int o;
    if (n->x)
        return;
    niveau_place(i, &x, &y, &a, &o);
    n->x = (u16)(x * 10 + 0.5f);
    n->y = (u16)(y * 10 + 0.5f);
    n->angle = (s16)(a * 10);
    n->onde = o;
}

// ---- playback ----
void niveau_lecture(s32 t)
{
    lecture = 0;
    while (lecture < (int)niveau_joueur.n && grille_date(niveau_joueur.notes[lecture].temps) < t)
        lecture++;
}

int niveau_suivante(s32 t, s32 p[7], s32 *date, float *vol)
{
    if (lecture >= (int)niveau_joueur.n)
        return 0;
    const NoteNiveau *n = &niveau_joueur.notes[lecture];
    s32 coup = grille_date(n->temps);
    float x, y, a;
    int o;
    *vol = grille_vol(n->temps);
    *date = coup - (s32)(*vol * SECONDE);
    if (*date > t)
        return 0;
    niveau_place(lecture++, &x, &y, &a, &o);
    p[0] = n->type;
    if (n->tenue)
        p[0] |= (grille_date(n->temps + n->tenue) - coup) / (SECONDE / 1000) << 8;
    p[1] = (s32)(x * 1000);
    p[2] = (s32)(y * 1000);
    p[3] = (s32)(a * 1000);
    p[4] = tables->notes.distance;
    p[5] = o ? tables->notes.amplitude : 0;
    p[6] = o;
    return 1;
}
