// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// One play: notes, judgement, score, pause, results.
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <asndlib.h>
#include "temps.h"
#include "generique.h"
#include "jeu.h"
#include "accueil.h"
#include "scene.h"
#include "menus.h"
#include "musique.h"
#include "disque.h"
#include "chambre.h"
#include "boutique.h"
#include "creation.h"
#include "dlc.h"
#include "sauvegarde.h"
typedef struct { f32 coup, vol; s32 type; f32 tenue; s32 lache; f32 x, y, angle, dist, amp, freq; } Note;
typedef struct { u32 ou, nombre; f32 fin; } Niveau;
typedef struct { Niveau n[4]; f32 chance[4][2]; } Niveaux;
enum { COOL, FINE, SAFE, SAD, WORST, FAUX, PRIS };                    // FAUX: a WORST for a wrong button, the note itself flies on (2nd); PRIS: the wrong button takes the note (extend)
Partie jeu; Chanson *chansons; int n_chansons; Image *titres, *vignettes;
const char *const noms_objets[N_OBJETS] = {"None", "Play Assist", "Combo Guard", "Recovery", "COOL & FINE", "Survival", "Assist System", "Combo Support System", "Combo Follow System", "Combo Guard System", "Rescue System", "Recovery System"};
const char *const textes_objets[N_OBJETS] = {"", "SAD and WORST count\nas SAFE, but the rank\nis CHEAP.", "Up to ten SAFE or SAD\ncount as FINE.", "When the gauge is empty,\nit fills up completely,\nonce.", "All but COOL and FINE\ncount as WORST.\nTwice the points.", "The gauge never goes up\nand falls faster.\nFour times the points.",
    "SAD and WORST count\nas SAFE, but the rank\nis CHEAP.", "Up to three SAFE or SAD\ncount as FINE.", "Up to five SAFE or SAD\ncount as FINE.", "Up to ten SAFE or SAD\ncount as FINE.", "When the gauge is empty,\nit fills up to the half,\nonce.", "When the gauge is empty,\nit fills up completely,\nonce."};
int objet_effet(int o) { return o == O2_AIDE ? O_AIDE : o > O2_AIDE && o < O2_MOITIE ? O_COMBO : o > O2_AIDE ? O_VIE : o; }
static int boucliers(void) { return jeu.objet == O2_COMBO3 ? 3 : jeu.objet == O2_COMBO5 ? 5 : 10; }   // how many times it saves the combo
void objet_mettre(int i) { if (!boutique_libre(G_AIDES, i)) { son_bruit(B_REFUS); return; } s_.objet = s_.objet == i ? 0 : i; son_bruit(B_OK); DIRE("item %d\n", s_.objet); }
static Niveaux *niveaux; static Note *notes; static int n_notes, premier, tient, tete; static f32 tenu_t; static u8 *etat; static f32 fin, vu_t, vu_x, vu_y, chance[2], montre_t, fleche_t, alerte_t;
static int vu, vu_n, combo, combo_max, jauge, compte[5], garde, sauve, pts_note, pts_combo, pts_chance, chance_n, chance_b, prime, montre, fleche;
static int plus, plus_base, plus_haut; static f32 plus_t, plus_x, plus_y;       // the « +N » above the word: what the Chance Time and the notes that are held give
static u64 origine; static f64 derive; static f32 base;

void son_bruit(int n) { bruit(n, n == B_NOTE ? V_NOTES : n == B_NOMBRE ? V_NOMBRES : n == B_TIC ? V_TIC : V_BRUITS); }
void bruit_chanson(int oui)
{
    static const u8 e[9] = {0, 3, 4, 5, 10, 41, 42, 36, 37};   // the nine of extend among the ones of its editor
    char f[16]; int b = s_.suite.bruit ? s_.suite.bruit : 1; snprintf(f, sizeof f, "e_b%02d.adx", b < 10 ? e[b - 1] : 0); bruit_note(oui && b < 10 ? f : NULL);
}
static void son_note(void) { if (jeu.creation ? cr->bruit : s_.suite.bruit != 10) son_bruit(B_NOTE); }   // a creation without a button sound is silent, as in the game
void lire_manettes(void) { manettes_lire(s_.voulue); }
static char avant[24]; static struct { char nom[24]; int ms; u64 d; } prete_;   // the music of the menus; the one that waits for the white to go
static int montee_de(const char *nom) { return !strcmp(nom, "m_home.adx") || !strcmp(nom, "m_menu.adx") ? 60 : 0; }   // the ones of the menus come up, the others start at once
void son_attendre(void) { for (u64 d = gettime(); musique_la() && ticks_to_millisecs(gettime() - d) < 400;) { VIDEO_WaitVSync(); musique_remplir(); attente_tour(); } }   // the one of before ends
void son_sortie(const char *nom, int ms)                 // behind a loading picture or a full white: this one is read now, and starts so long after the white begins to go
{
    son_attendre(); son_musique(NULL); (void)musique_ouvrir(nom, 0, 0); snprintf(prete_.nom, sizeof prete_.nom, "%s", nom); prete_.ms = ms; prete_.d = 0;   // refused by a disc that wakes up: son_sortir() asks again
}
void son_sortir(void)                                    // the white goes: montrer() says it at each image
{
    if (!prete_.nom[0]) return; if (!prete_.d) prete_.d = gettime(); if ((int)ticks_to_millisecs(gettime() - prete_.d) < prete_.ms) return;
    char nom[24]; memcpy(nom, prete_.nom, sizeof nom); prete_.nom[0] = 0; if (musique_duree() <= 0) { son_musique(nom); return; } memcpy(avant, nom, sizeof nom); DIRE("music %s\n", nom); musique_lancer(1, montee_de(nom), V_MENUS);
}
void son_musique(const char *nom)
{
    prete_.nom[0] = 0; if (!nom) { avant[0] = 0; return; }
    int la = musique_la(); if (la && !strcmp(avant, nom)) return; DIRE("music %s%s\n", nom, la ? ", the other one goes down" : "");
    snprintf(avant, sizeof avant, "%s", nom); if (la) musique_enchainer(nom, V_MENUS); else if (!musique_ouvrir(nom, 0, 0)) musique_lancer(1, montee_de(nom), V_MENUS); else musique_enchainer(nom, V_MENUS);   // refused by a disc that wakes up: asked again
}
void mots_image(Image *m, int sx, int sy, int l, int h, f32 x, f32 y, f32 large, int cale, u32 c, f32 z)
{
    f32 e = l * z > large ? large / l : z; x -= cale * l * e / 2; if (ombre_texte != 1) sans_ombre(m, sx, sy, l, h, x + l * e / 2, y + .5f, l * e, h * e, c); else poser(m, sx, sy, l, h, x + l * e / 2, y + .5f, l * e, h * e, c);
}
void titre_de(int i, f32 x, f32 y, f32 large, int cale, u32 c, f32 z)    // x: its left, its middle or its right; z: how much bigger than the letters of a list
{
    if (jeu.creation && i == jeu.chanson) { creation_nom(cr->titre, LIEN(cr), 1, x, y, large, cale, c, z); return; } if (DLC_RANG(i) >= 0) { dlc_ecrit(&dlc[DLC_RANG(i)].titre, x, y, large, cale, c, z); return; }
    const Chanson *s = &chansons[i]; mots_image(&noms_img, s->x0, s->y0, s->x1 - s->x0, s->y1 - s->y0, x, y, large, cale, c, z);
}
void titre_chanson(int i, f32 x, f32 y, f32 large, int cale, u32 c) { titre_de(i, x, y, large, cale, c, 1); }   // in the small letters, as every list of the game does
static f32 temps(void)                                   // the clock of the console, held to the one of the sound
{
    f64 t = ticks_to_microsecs(gettime() - origine) * 1e-6, s = base + ASND_GetTimerVoice(0) * 1e-3, e = s - t - derive;
    if (s > base + 0.2) derive += fabs(e) > 0.1 ? e : e * 0.02;
    return (f32)(t + derive);
}
static int total(void) { int n = 0; for (int i = 0; i < 5; i++) n += compte[i]; return n; }
static int bons(void) { return compte[COOL] + compte[FINE]; }
static void coup_noter(int type, f32 x, f32 y, f32 t);
static int deux_la(void) { return chansons[jeu.chanson].jeu && !jeu.creation; }   // a song of 2nd
#define PERDUE .165f                                                 // past this, a note is lost and the presses go to the next one (measured in 2nd and in extend): until then it takes them, too late for a SAD
#define MOT_PERDUE (deux_la() ? .165f : .18f)                         // and its WORST comes at this time
static int en_l_air(int i, f32 t) { return etat[i] == 2 && t < notes[i].coup + PERDUE; }
static int tenu_points(f32 t) { return (int)((t - tenu_t) / .06f + .01f) * 10; }   // ten points every six hundredths of a second (measured, exact on six songs)
static int en_chance(f32 t) { return chance[1] > 0 && t >= chance[0] && t <= chance[1] + .001f; }   // the last note may fall on its very end (74): it is in it
static int hauteur(void) { return jauge / 16; }                       // 0 nothing left, 1 to 3 the alert, 15 full
static int prime_chance(void) { int p = chance_n ? 100 * chance_b / chance_n : 0; return p > 99 ? 50000 : p >= 90 ? 40000 : p >= 85 ? 15000 : p >= 80 ? 10000 : 0; }   // on the share of COOL and FINE in the Chance Time
static int lecon_la(void) { return !jeu.creation && chansons[jeu.chanson].numero == LECON; }   // in the lesson the gauge does not move, nothing is lost and nothing is won
static int brut; static f32 sauve_t;                                 // brut: the last judgement before the item of the song changed it. The effect on the target, the note that is held and its points follow this one; the word, the combo, the score and the gauge follow the other one (seen in both games)
static int juger(int i, int j, f32 t)                    // -> what it counts as, with the item of the song
{
    int faux = j == FAUX, bulle = j >= FAUX; if (j == PRIS) j = WORST; brut = j; const int o = objet_effet(jeu.objet); if (o == O_AIDE && j >= SAD) j = SAFE; else if (o == O_COOL_FINE && (j == SAFE || j == SAD)) j = WORST; else if (o == O_COMBO && garde < boucliers() && (j == SAFE || j == SAD)) { garde++; j = FINE; }
    static const int points[5] = {500, 300, 100, 50, 0}, effet[3][5] = {{5, 5, 0, -3, -5}, {2, 1, 0, -5, -10}, {1, 1, 0, -5, -10}}; int e = effet[chansons[jeu.chanson].jeu && !jeu.creation ? 2 : jeu.niveau || jeu.creation][j < WORST ? j : WORST];   // measured in the real games: EASY of extend, its other levels, all those of 2nd
    int ch = en_chance(notes[i].coup), avant = hauteur(), pts; if (j == FAUX) j = WORST; pts = points[j]; if (!faux) etat[i] = 1; compte[j]++; vu = j; vu_t = t; vu_x = notes[i].x; vu_y = notes[i].y;
    if (j <= FINE) { combo++; int c = combo / 10; pts_combo += (c > 5 ? 5 : c) * 50; } else combo = 0;
    if (combo > combo_max) combo_max = combo;
    vu_n = j <= FINE ? combo : 0; if (brut < WORST) coup_noter(brut, vu_x, vu_y, t); else if (bulle && !faux && !deux_la()) coup_noter(4, vu_x, vu_y, t);
    int v = ch ? 2 * pts : 0, l = i == tient && brut < (ch ? WORST : SAFE) ? tenu_points(t) : 0;   // a held note that ends on SAFE or SAD is only worth the word, except in the Chance Time (both games)
    if (l) { if (brut < SAFE) pts_note += l + (ch && deux_la() ? pts : 0); v += plus_base + l; }   // SAFE or SAD in the Chance Time: shown, but not in the total (both games).
      // in 2nd the end of a held note also counts once outside the Chance Time
    else if (ch && bulle && !faux && i == tient && j == SAFE && !deux_la()) v += plus_base + tenu_points(t);   // Play Assist: another button ends it, and the number shows all that the note was worth
    if (v) { plus = v; plus_haut = 0; plus_base = ch && notes[i].tenue > 0 ? v : 0; plus_t = t; plus_x = vu_x; plus_y = vu_y; } else if (ch && i == tient) { plus_base = 0; plus_t = t; plus_haut = 1; } else if (i == tient) plus = plus_base = 0;   // let go too early in the Chance Time: the number stays there for a while, but nothing is won. The next notes leave it there until its second is over (six times in the two games)
    if (!ch) pts_note += pts;
    else {                                                        // twice the points, shown above the word; the gauge does not move
        pts_chance += 2 * pts; chance_n++; chance_b += j <= FINE;
        DIRE("note %d type %d judged %d gap %d ms, chance\n", i, (int)notes[i].type, j, (int)((t - notes[i].coup) * 1000)); return j;
    }
    if (jeu.objet == O_SURVIE) e = e > 0 ? 0 : 3 * e;
    if (lecon_la() || partie_essai) e = 0; jauge += e; if (jauge > 255) jauge = 255; if (jauge < 0) jauge = 0;
    if (!jauge && o == O_VIE && !sauve) { sauve = 1; sauve_t = t; jauge = jeu.objet == O2_MOITIE ? 119 : 255; }   // it is full, or half full, again at once, and shows it little by little: jauge_vue()
    else if (hauteur() != avant) { fleche = hauteur() > avant ? 1 : -1; fleche_t = t; }
    if (avant > 3 && hauteur() < 4) alerte_t = t;
    DIRE("note %d type %d judged %d gap %d ms\n", i, (int)notes[i].type, j, (int)((t - notes[i].coup) * 1000)); return j;
}
static int jauge_vue(f32 t)                              // Recovery, Rescue: empty for a moment, then one level every thirtieth of a second, up to what it holds; the pearl goes away then. What is missed meanwhile counts already
{
    if (sauve != 1) return jauge; int k = (int)((t - sauve_t - .08f) * 30 + 1), v = t < sauve_t + .08f ? 0 : k < 15 ? 17 * k : 255; if (v >= jauge) { sauve = 2; fleche = 0; return jauge; } fleche = 1; fleche_t = sauve_t + .18f; return v;
}
static int ecart(f32 e) { e = fabsf(e); return e <= 0.03f ? COOL : e <= 0.07f ? FINE : e <= 0.10f ? SAFE : e <= 0.13f ? SAD : -1; }
static int appuyee(f32 e) { int j = ecart(e); return j < 0 && e > 0 ? WORST : j; }   // of a press: too late, the note takes it all the same
static int debut_de(int i) { for (int k = i - 1; k >= 0; k--) if (notes[k].tenue > 0 && notes[k].type == notes[i].type) return k; return -1; }
static int fin_de(int i) { for (int k = i + 1; k < n_notes; k++) if (notes[k].lache && notes[k].type == notes[i].type) return k; return -1; }
static void place(const Note *n, f32 t, f32 *x, f32 *y)              // same path as on the PSP
{
    f32 p = 1 - (n->coup - t) / n->vol, a = n->angle * 0.017453293f, dx = -sinf(a), dy = -cosf(a), d = n->dist * (p - 1);
    f32 o = n->amp * sinf(fabsf(n->freq) * 3.14159265f * p + (n->freq < 0 ? 3.14159265f : 0));
    *x = n->x + dx * d + dy * o; *y = n->y - dy * d + dx * o;
}
// ---- the signs of the game: the scenes of target.igb and ep00_00_*.igb, in front of a camera of their own, as on the PSP ----
enum { G_ARRIVEE, G_CIBLE, G_NOTE = 13, G_NUE = 25, G_MAIN = 37 };    // groups of notes.dcw: four buttons, four arrows, four notes to hold. G_NUE: a target without its hand
enum { EFFETS = 5 };                                                 // of COOL, FINE, SAFE, SAD and of a wrong button; the combos have none in these games
#define UNITE 23.333f                                                // pixels of the PSP in one unit, where the notes are
static Scene *cibles, *effets[EFFETS]; static Image lignes; static f32 duree_effet[EFFETS];
static struct { f32 t, x, y; int type; } coups[24]; static int n_coups;   // the effects of the notes that have been hit
int notes_charger(void)
{
    u8 *f = charger("notes.dcw", NULL); if (!f || !(cibles = scene_ouvrir(f))) return -1;
    for (int i = 0; i < EFFETS; i++) { char n[12]; snprintf(n, sizeof n, "ep%d.dcw", i); if (!(f = charger(n, NULL)) || !(effets[i] = scene_ouvrir(f))) return -1; duree_effet[i] = scene_groupe(effets[i], 0)->duree; }
    int r = image(&lignes, "lignes.tex"); GX_InitTexObjWrapMode(&lignes.o, GX_REPEAT, GX_CLAMP); return r;
}
static void vers_signes(void) { static const M44 o = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 20, 1}}; scene_regarder(o, 54.43f, 1, 100); }
static void apres_signes(void) { scene_transparents(0); a_plat(); }
static void signe(Scene *s, int g, f32 t, f32 x, f32 y, f32 e)
{
    if (e <= 0) return; f32 a = (x - 240) / UNITE, b = (136 - y) / UNITE;  // these scenes have relief: as on the PSP they stay upright and turn around their point to face the eye
    f32 d = e / sqrtf(a * a + b * b + 400), h = 1 / sqrtf(a * a + 400), dx = -a * d, dy = -b * d, dz = 20 * d;
    const M44 m = {{e * 20 * h, 0, e * a * h, 0}, {dy * a * h, (dz * 20 - dx * a) * h, -dy * 20 * h, 0}, {dx, dy, dz, 0}, {a, b, 0, 1}};
    scene_placer(m); scene_dessiner(s, g, t, 2, 1); scene_placer(NULL);
}
static int genre(const Note *n) { return n->tenue > 0 || n->lache ? 8 + (n->type & 3) : n->type & 7; }
static f32 taille(const Note *n, f32 t)                              // of a target: larger for a fifth of a second when it comes, smaller and smaller once it is late. In 2nd the end of a held note stays as it is for two images, then it is gone
{
    f32 a = t - n->coup + n->vol, r = t - n->coup; return r > 0 && n->lache && deux_la() ? r < .035f : r > .04f ? r < .17f ? 1 - (r - .04f) / .13f : 0 : a > .06f && a < .26f ? 1.3f : 1;
}
static void image_note(int type, int cible, f32 x, f32 y, f32 c)     // with the buttons of the controller in use (they are not in the game: our own drawings)
{
    int k = type & 3, f = type >= 4 && type < 8, m = manette.active; poser(&notes_img, k * 64, (f ? 2 : 0) * 64 + (cible ? 0 : 64), 64, 64, x, y, c, c, 0xFFFFFFFF);
    int t = f ? touche_fleche(m, k, 0) : touche_note(m, k); static const s8 ax[4] = {0, -3, 0, 3}, ay[4] = {3, 0, -3, 0};
    if (t >= 0) touche_teinte(t, x + (f ? ax[k] * c / 36 : 0), y + (f ? ay[k] * c / 36 : 0), c * (f ? .44f : .64f), cible ? 0xFFFFFFB0 : 0xFFFFFFFF);
}
void dessiner_note(int type, int cible, f32 x, f32 y, f32 c)
{
    if (s_.formes == 2) { image_note(type, cible, x, y, c); return; }
    vers_signes(); signe(cibles, (cible ? G_NUE : G_NOTE) + (type < 12 ? type : type & 3), 0, x, y, c / 32); apres_signes();
}
void dessiner_aiguille(f32 x, f32 y, f32 p) { vers_signes(); signe(cibles, G_MAIN, p < 0 ? 0 : p > .999f ? .999f : p, x, y, 1); apres_signes(); }
static void corps(const Note *n, f32 t, int tenue)                   // the body of a note to hold: where it was, or will be, thirty times a second; it stays on the target while the note is held
{
    f32 ne = n->coup - n->vol, a = tenue && t > n->coup ? n->coup : t, b = t - n->tenue; if (b < ne) b = ne; if (a - b < .005f) return;
    f32 d = n->angle * .017453293f, sx = -cosf(d) * .4f * UNITE, sy = -sinf(d) * .4f * UNITE; int m = (a - b) * 30 + 2, v = 64 + 32 * (n->type & 3); Point p[128]; if (m > 64) m = 64;
    for (int i = 0; i < m; i++) { f32 x, y, w = a + (b - a) * i / (m - 1); place(n, w, &x, &y); for (int j = 0; j < 2; j++) p[2 * i + j] = (Point){x + (j ? sx : -sx), y + (j ? sy : -sy), (a - w) * 128, v + 32 - 32 * j, 0xFFFFFFFF}; }
    bandeau(&lignes, p, 2 * m);
}
static void trainee(const Note *n, f32 t)                            // twenty points, one every thirtieth of a second, on the wave of the game; a rainbow for the notes born in the Chance Time
{
    static const u32 teinte[4] = {0xF0FFAF00, 0xF5404800, 0xB2FEFE00, 0xFFD0FF00}; f32 ne = n->coup - n->vol, age = t - ne, d = n->angle * .017453293f, sx = -cosf(d) * .4f * UNITE, sy = -sinf(d) * .4f * UNITE;
    int arc = en_chance(ne); u32 c = arc ? 0xFFFFFF00 : teinte[n->type & 3]; Point p[40];
    for (int i = 0; i < 20; i++) {
        f32 x, y, w = t - i / 30.f; place(n, w > ne ? w : ne, &x, &y); u32 k = c | (int)(!i ? 0 : i < 10 ? 255 : 25.5f * (19 - i));
        for (int j = 0; j < 2; j++) p[2 * i + j] = (Point){x + (j ? sx : -sx), y + (j ? sy : -sy), (age - floorf(age) + 1 - i / 20.f) * 128, (arc ? 64 : 32) - 32 * j, k};
    }
    bandeau(&lignes, p, 40);
}
static void coup_noter(int type, f32 x, f32 y, f32 t) { if (n_coups == 24) memmove(coups, coups + 1, 23 * sizeof *coups), n_coups--; coups[n_coups].t = t; coups[n_coups].x = x; coups[n_coups].y = y; coups[n_coups++].type = type; }
static void coup_dessiner(int i, f32 t) { f32 u = t - coups[i].t; if (u >= 0) signe(effets[coups[i].type], 0, u, coups[i].x, coups[i].y, 1); }
static void notes_dessiner(f32 t)                                    // trails, targets, then the notes and the effects, from the oldest to the latest
{
    int psp = s_.formes != 2, o = premier, c = 0, g = 0; f32 x, y; while (o < n_notes && notes[o].coup - notes[o].vol <= t) o++;
    for (int i = 0; i < n_coups; i++) if (t - coups[i].t < duree_effet[coups[i].type]) coups[g++] = coups[i];
    n_coups = g; if (tient >= 0) corps(&notes[tete], t, 1);
    for (int q = premier; q < o; q++) if (!etat[q] || en_l_air(q, t)) { if (notes[q].tenue > 0) corps(&notes[q], t, 0); else if (!notes[q].lache) trainee(&notes[q], t); }
    if (!psp) for (int q = premier; q < o; q++) if (!etat[q] || en_l_air(q, t)) image_note(notes[q].type, 1, notes[q].x, notes[q].y, 34 * taille(&notes[q], t));
    vers_signes(); if (tient >= 0 && t < notes[tient].coup - notes[tient].vol) signe(cibles, psp ? G_CIBLE + genre(&notes[tient]) : G_MAIN, 0, notes[tient].x, notes[tient].y, 1);
    for (int q = premier; q < o; q++) if (!etat[q] || en_l_air(q, t)) { const Note *n = &notes[q]; signe(cibles, psp ? G_CIBLE + genre(n) : G_MAIN, 1 - (n->coup - t) / n->vol, n->x, n->y, taille(n, t)); }
    if (!psp) { apres_signes(); for (int q = premier; q < o; q++) if (!etat[q] || en_l_air(q, t)) { place(&notes[q], t, &x, &y); image_note(notes[q].type, 0, x, y, 34 * (t > notes[q].coup ? taille(&notes[q], t) : 1)); } vers_signes(); }
    for (int q = premier; q < o; q++) if (!etat[q] || en_l_air(q, t)) {
        const Note *n = &notes[q]; f32 ne = n->coup - n->vol; for (; c < n_coups && coups[c].t < ne; c++) coup_dessiner(c, t);
        if (psp) { place(n, t, &x, &y); signe(cibles, G_NOTE + genre(n), 0, x, y, t > n->coup ? taille(n, t) : 1); }
        if (t - ne < .633f) signe(cibles, G_ARRIVEE, t - ne, n->x, n->y, 1);
    }
    for (; c < n_coups; c++) coup_dessiner(c, t);
    apres_signes();
}
static void planches(int deux)                                       // each game has its own words, digits, arc and names of the levels
{
    static int vu; if (deux == vu) return;
    vu = deux; image_relire(&sprites, deux ? "sprites2.tex" : "sprites.tex"); image_relire(&chiffres, deux ? "chiffres2.tex" : "chiffres.tex"); image_relire(&resultat, deux ? "resultat2.tex" : "resultat.tex");
}
static void bilan_lire(int q) { static int la; if (q != la) image_relire(&bilan, q == 2 ? "bilan3.tex" : q ? "bilan2.tex" : "bilan.tex"); la = q; }   // the table of the results: the one of extend, 1 of a creation (neither level, stars, points nor items), 2 of 2nd
static void lecon_lire(void);
static int courte;                                       // seconds of music to read: 0 = all of it
enum { BOUCHEE = 1 << 15 };
static struct { char nom[12]; u8 *d; u32 taille, lu; u64 ou; } prevu[3]; static int prevue = -1, en_vol = -1; static u32 part; static Demande gorgee ATTRIBUTE_ALIGN(32);   // the song of the next demonstration, and its heavy files: they come little by little while the title waits
static int au_sort(void) { static u32 g; if (!g) g = gettime(); g = g * 1103515245 + 12345; return (g >> 16) % n_chansons; }
static void avaler(void)                                 // the mouthful on its way: part of the file en_vol
{
    if (en_vol < 0) return; int i = en_vol; en_vol = -1; disque_attendre(&gorgee); if (disque_venu(&gorgee) > 0) prevu[i].lu += part; else { free(prevu[i].d); prevu[i].d = NULL; }
}
void demonstration_oublier(void) { avaler(); for (int i = 0; i < 3; i++) { free(prevu[i].d); prevu[i].d = NULL; } prevue = -1; }
void demonstration_prevoir(void)                         // one mouthful at each call, without waiting
{
    if (en_vol >= 0 && !disque_venu(&gorgee)) return; avaler();
    if (prevue < 0) {
        if (disque_ouvrir() < 0) return; static const char *const f[3] = {"%02d.pv", "%02d.dan", "%02d_b.dan"}; char g[12]; u64 o; u32 t; int k = 0; do { prevue = au_sort(); snprintf(g, sizeof g, f[0], (int)chansons[prevue].numero); } while (disque_trouver(g, &o, &t) && ++k < 300);
        for (int i = 0; i < 3; i++) { snprintf(prevu[i].nom, sizeof prevu[i].nom, f[i], (int)chansons[prevue].numero); prevu[i].lu = 0; prevu[i].d = disque_trouver(prevu[i].nom, &prevu[i].ou, &prevu[i].taille) ? NULL : memalign(32, prevu[i].taille + 32); }
    }
    if (disque_occupe()) return;
    for (int i = 0; i < 3; i++) if (prevu[i].d && prevu[i].lu < prevu[i].taille) { u32 k = prevu[i].taille - prevu[i].lu; part = k = k < BOUCHEE ? (k + 31) & ~31u : BOUCHEE; en_vol = i; disque_demander(&gorgee, prevu[i].d + prevu[i].lu, k, prevu[i].ou + prevu[i].lu); return; }
}
static void *lire_prevu(const char *nom, u32 *t)         // what is already there, and the end of it; the rest as usual
{
    avaler(); for (int i = 0; i < 3; i++) if (prevu[i].d && !strcmp(nom, prevu[i].nom)) {
        u8 *d = prevu[i].d; prevu[i].d = NULL; for (u32 l = prevu[i].lu, m = (prevu[i].taille + 31) & ~31u; l < m; l += 1 << 18) if (disque_lire(d + l, m - l < 1 << 18 ? m - l : 1 << 18, prevu[i].ou + l)) { free(d); return NULL; }
        if (t) *t = prevu[i].taille; return d;
    }
    return charger(nom, t);
}
int partie_charger(void)
{
    if (!courte) { planches(chansons[jeu.chanson].jeu); bilan_lire(chansons[jeu.chanson].jeu * 2); } char g[24]; int n = chansons[jeu.chanson].numero; musique_fermer(); son_musique(NULL); if (n == LECON) lecon_lire(); free(niveaux); niveaux = NULL; snprintf(g, sizeof g, "%02d.niv", n);
    if (!(niveaux = charger(g, NULL))) return -1; if (!jeu.regarder && n != LECON) fin_ouvrir();
    int r = pv_charger(n, courte ? lire_prevu : charger, jeu.costume[0], jeu.costume[1]); if (r) return -10 + r;
    snprintf(g, sizeof g, "%02d.adx", n); return musique_ouvrir(g, 0, courte) || musique_finir() ? -20 : 0;
}
int partie_creation(void)
{
    planches(0);
    musique_arreter(); son_musique(NULL); free(niveaux); if (!(niveaux = creation_niveaux())) return -1; pv_creation(1); const char *f = airs[cr->musique].fichier; return musique_deja(f) ? 0 : musique_ouvrir(f, 0, 0) || musique_finir() ? -20 : 0;
}
static void lancer_chanson(void) { musique_retard(pv_musique()); musique_lancer(0, 0, V_CHANSON); }
static void aller(f32 t) { if (t < 0) t = 0; musique_aller(t); base = t; origine = gettime() - microsecs_to_ticks((u64)(t * 1e6f)); derive = 0; pv_debut(); }
void horloge_aller(f32 t) { if (t < 0) t = 0; musique_lancer(0, 0, V_CHANSON); aller(t); }
f32 horloge(void) { return temps(); }

static void tableau(f32 t); static void lecon(int p);
static void montre_clip(f32 t)                                       // the show at this moment, with what is written on it
{
    pv_dessiner(t > 0 ? t : 0); a_plat(); if (jeu.creation) clip_paroles(t); else if (!jeu.regarder && chansons[jeu.chanson].numero == LECON) lecon(pv_page()); if (jeu.regarder) coin(&petits, 0, 50, 32, 32, 440, 8, 0xFFFFFF51);
}
static int pause(f32 t, int perdue)                                  // 0 go on, 1 again, 2 leave. Neither its opening nor the button that opens it makes a sound. There is no timing for a show
{
    static const char *const l[2][4] = {{"RESUME", "RETRY", "TIMING", "RETURN"}, {"RESUME", "RETRY", "RETURN"}}; u64 d = gettime(); int c = 0, r = 0, n = 4 - jeu.regarder, cale = 6 - n; Fenetre f = {d, 0, 0, 136, 1}; musique_pause(1); DIRE("page pause\n");   // cale: the line of the timing, or 3, which is not there
    for (;;) {
        lire_manettes(); int la = fenetre_prete(&f), v = c; u32 m = la ? manette.menu : 0, neuf = la ? manette.dir_b : 0; if (manette.perdue) perdue = 1; else if (manette.b) perdue = 0;   // held, a direction does nothing more (both games), but on the line of the timing, which is ours
       
        if (neuf & A_BAS) c = (c + 1) % n; if (neuf & A_HAUT) c = (c + n - 1) % n; if (neuf & (A_GAUCHE | A_DROITE) && c != cale) c = m & A_DROITE ? n - 1 : 0; else if (c == cale && m & (A_GAUCHE | A_DROITE)) { v = -1; s_.calage += m & A_DROITE ? 5 : -5; if (s_.calage > 200) s_.calage = 200; if (s_.calage < -200) s_.calage = -200; } if (c != v) son_bruit(B_CURSEUR);
        if (m & A_OK && c != cale) { r = c < 2 ? c : 2; son_bruit(B_OK); fenetre_fermer(&f); } else if (m & A_RETOUR) { son_bruit(B_RETOUR); fenetre_fermer(&f); } else if (m & (A_PAUSE | A_QUITTER)) fenetre_fermer(&f);
        montre_clip(t); if (!jeu.regarder) tableau(t); f32 y, a = fenetre_cadre(&f, 0, n, &y);
        if (a > 0) for (int i = 0; i < n; i++, y += 20) { u32 k = 0xFFFFFF00 | (int)(255 * a); if (la && i == c) curseur(182, y - 10, 117); if (i == cale) ecrire(0, 240, y, 10.5f, 1, k, i == c ? "< %s %+d ms >" : "%s %+d ms", l[0][i], s_.calage); else ecrire(0, 240, y, 11.5f, 1, k, "%s", l[jeu.regarder][i]); }
        if (perdue && la) ecrire(0, 240, 224, 12, 1, 0xFFD040FF, "%s", manette.branchees ? "The controller has changed" : "No controller: turn one on");
        montrer(); if (a < 0) break;
    }
    musique_pause(0); origine += gettime() - d; derniere = depart = gettime(); return r;
}
#define CH_RETARD .05f                                                // the Chance Time opens and closes a picture and a half of the PSP after its order, in both games
static int sans_titre;                                               // 2nd: the title goes away as soon as a song ends
static f32 rideau(f32 t)                                             // 0 the usual frame, 1 the one of the Chance Time: one second from one to the other
{
    f32 a = t - chance[0] - CH_RETARD, b = t - chance[1] - CH_RETARD; if (chance[1] <= 0 || a <= 0) return 0;
    return b > 0 ? b < 1 ? 1 - b : 0 : a < 1 ? a : 1;
}
static void suivre(f32 t)                                            // the score shown runs after the real one, thirty times a second; the bonus comes with the end of the Chance Time
{
    if (chance[1] > 0 && prime < 0 && t >= chance[1] + CH_RETARD) { prime = prime_chance(); pts_chance += prime; DIRE("chance %d of %d, bonus %d\n", chance_b, chance_n, prime); }
    if (montre_t > t || montre_t < t - 1) montre_t = t;
    for (; montre_t + 1 / 30.f <= t; montre_t += 1 / 30.f) { int e = pts_note + pts_combo + pts_chance - montre; montre += e <= 20 ? e : e <= 140 ? 20 : e * 2 / 5; }
}
static void tableau(f32 t)                                           // the frame of the game around the notes
{
    const u32 blanc = 0xFFFFFFFF; f32 e = rideau(t), la = deux_la() ? 2.8f : 1.87f, a = (la - t) / (deux_la() ? 2 : 1); a = a < 0 ? 0 : a > 1 ? 1 : a; f32 o = a > e ? a : e, haut = -28 * o, bas = 54 * o;   // at the beginning of the song it comes from above and from below, straight: in two seconds in 2nd, in one in extend
    int j = jauge_vue(t), alerte = j < 64, rose = alerte && j && sauve != 1 && fmodf(t - alerte_t, 16 / 30.f) < 8 / 30.f, g = j / 16;
    for (int i = 0; i <= rose; i++) { poser(&chiffres, .5f, i ? 398.5f : 309.5f, 479, 23, 240, 12 + haut, 480, 24, blanc); poser(&chiffres, .5f, i ? 422.5f : 333.5f, 479, 59, 240, 242 + bas, 480, 60, blanc); }   // the red frame goes over the usual one. Half a point inside its drawing: enlarged, the next one would show at its edges
    static const u16 seuil[2][17] = {{3000, 2910, 2850, 2700, 2550, 2400, 2250, 2100, 1950, 1800, 1650, 1500, 1200, 900, 600, 300, 0}, {3000, 2910, 2890, 2870, 2850, 2775, 2700, 2625, 2550, 1700, 850, 0}};
    const u16 *s = seuil[chansons[jeu.chanson].jeu && !jeu.creation]; int f = bons(), q = 0; while (3000 * f < s[q] * n_notes) q++;   // the arc: share of COOL and FINE in 3000ths, measured in extend, then in 2nd
    if (f) { coin(&sprites, q < 9 ? q * 56 : (q - 9) * 56, q < 9 ? 134 : 184, 56, 50, 5, 218 + bas, blanc); }
    if (g) coin(&sprites, alerte ? 114 + g * 38 : (g - 1) % 13 * 38, alerte || g > 13 ? 38 : 0, 38, 38, 13, 228 + bas, blanc);
    if (g > 14) { f32 p = fmodf(t, 1.5f) / .75f; coin(&sprites, 76, 38, 38, 38, 13, 228 + bas, 0xFFFFFF00 | (int)(127 * (p < 1 ? p : 2 - p))); }   // full: it breathes
    f32 v = t - fleche_t; if (fleche && !alerte && g < 15 && v >= 0 && v < 1) poser(&sprites, (1 + (int)(v * 10)) % 5 * 38, 76, 38, 38, 32, 247 + bas, 38, fleche > 0 ? 38 : -38, blanc);   // when the level of the gauge changes
    else if (alerte || g > 14) coin(&sprites, alerte ? 228 : 190, 76, 38, 38, 13, 228 + bas, blanc);
    static const u8 ny[4] = {80, 66, 52, 38}; if (!jeu.creation) coin(&sprites, 266, ny[jeu.niveau], 78, 14, 277, 1 + haut, blanc);
    nombre(montre, 7, 470, 8 + haut, 0); static const u16 perle[N_OBJETS] = {0, 384, 344, 352, 360, 368, 384, 344, 352, 360, 368, 376}; const int eff = objet_effet(jeu.objet), perles = eff == O_COMBO ? boucliers() - garde : eff && !(eff == O_VIE && sauve > 1); for (int i = 0; i < perles; i++) coin(&sprites, perle[jeu.objet], 38, 8, 8, 424 + 10 * (i % 5), 250 + 9 * (i / 5) + bas, blanc);   // what is left of the item
    if (e > 0) { rectangle(0, 52 * e - 82, 480, 52, 0x000000FF); rectangle(0, 302 - 52 * e, 480, 52, 0x000000FF); }                 // two black bands instead of the frame
    coin(&sprites, 494, 0, 11, 11, 5, 3 - 28 * a, blanc); if (t > la + (deux_la() ? .08f : .02f) && !sans_titre) titre_chanson(jeu.chanson, 21, 8, 240, 0, blanc);   // its sign slides, the title comes at once when everything is there
    if (e > 0) { f32 p = fmodf(t - chance[0] - CH_RETARD - 1, 2); coin(&chiffres, 198, 0, 81, 22, 0, 302 - 52 * e, 0xFFFFFF00 | (int)(255 * (e < 1 ? 1 : .5f + .5f * fabsf(1 - p)))); }
    for (int i = 0; i < 2 && chance[1] > 0; i++) {                 // CHANCE TIME START, CHANCE TIME END and what it has given
        f32 u = t - chance[i] - CH_RETARD; if (u <= 0 || u >= 3.03f) continue; u32 c = 0xFFFFFF00 | (int)(255 * (u < .5f ? u * 2 : u > 2.53f ? (3.03f - u) * 2 : 1));
        coin(&chiffres, 0, i ? 128 : 104, 368, 23, 56, 225, c); if (i && prime > 0) { int l = 1; for (int q = prime; q >= 10; q /= 10) l++; chiffres_jeu(1, prime, 240 - (12 * (l - 1) + 13) / 2.f, 208, c); }
    }
}
// The pages of the lesson, on its blackboard. The real ones are pictures of 512 x 256 with the buttons of the PSP: their drawings are taken from them (lecon.tex, made by lecon.py)
// and put back at the same places; the text is in English, in the letters of the game, and the buttons are those of the controller in use
static Image lecon_img; static int lecon_prete;
static void lecon_lire(void) { if (lecon_prete < 1) lecon_prete = image(&lecon_img, "lecon.tex") ? -1 : 1; }
#define LX(x) ((x) * .94f - .625f)
#define LY(y) ((y) * .94f + 3.3125f)
static void dessin(int sx, int sy, int l, int h, f32 x, f32 y) { poser(&lecon_img, sx, sy, l, h, LX(x + l / 2.f), LY(y + h / 2.f), l * .94f, h * .94f, 0xFFFFFFFF); }
static const char *lettre_de(int t)                                  // what is written on a button
{
    static const char *const n[T_TRIANGLE] = {[T_W_A] = "A", [T_W_B] = "B", [T_W_1] = "1", [T_W_2] = "2", [T_PLUS] = "+", [T_MOINS] = "-", [T_HOME] = "Home", [T_C] = "C", [T_Z] = "Z", [T_CL_A] = "a", [T_CL_B] = "b", [T_CL_X] = "x", [T_CL_Y] = "y",
        [T_CL_L] = "L", [T_CL_R] = "R", [T_CL_ZL] = "ZL", [T_CL_ZR] = "ZR", [T_GC_A] = "A", [T_GC_B] = "B", [T_GC_X] = "X", [T_GC_Y] = "Y", [T_GC_Z] = "Z", [T_GC_L] = "L", [T_GC_R] = "R", [T_GC_START] = "START"};
    static const char *const p[] = {[T_TRIANGLE - T_TRIANGLE] = "triangle", [T_CERCLE - T_TRIANGLE] = "circle", [T_CROIX_F - T_TRIANGLE] = "cross", [T_CARRE - T_TRIANGLE] = "square", [T_PS_L1 - T_TRIANGLE] = "L1", [T_PS_R1 - T_TRIANGLE] = "R1", [T_PS_L2 - T_TRIANGLE] = "L2", [T_PS_R2 - T_TRIANGLE] = "R2", [T_PS_SELECT - T_TRIANGLE] = "SELECT", [T_PS_START - T_TRIANGLE] = "START", [T_PS_PS - T_TRIANGLE] = "PS"};
    if (t >= T_TRIANGLE && t < T_TRIANGLE + N_ELEMENTS(p) && p[t - T_TRIANGLE]) return p[t - T_TRIANGLE];
    return t >= 0 && t < T_TRIANGLE && n[t] ? n[t] : "?";
}
static void rond(int t, int vif, f32 x, f32 y) { dessin(vif ? 408 : 384, 64, 22, 22, x - 11, y - 11); if (t >= T_TRIANGLE && t <= T_CARRE) touche(t, LX(x), LY(y), 12); else ecrire(0, LX(x), LY(y), 11, 1, vif ? 0xE8E8F0FF : 0xB4B4BCFF, "%s", lettre_de(t)); }     // a round button of the game, with the letter of ours
static void ligne(f32 y, const char *f, ...)                         // of the text, centred as there; \1 to \4 are the signs of the notes
{
    char s[96], m[96]; va_list a; va_start(a, f); vsnprintf(s, sizeof s, f, a); va_end(a); f32 l = 0, x = 0; int c = manette.active; y = LY(y);
    for (int tour = 0; tour < 2; tour++) {
        if (tour) x = floorf(LX(244) - l / 2 + .5f);
        for (const char *p = s; *p; ) {
            if (*p <= 4) { int k = *p++ - 1; if (!tour) l += 19; else { if (s_.formes == 2) touche(touche_note(c, k), x + 9, y, 19); else poser(&lecon_img, 384 + k * 20, 0, 20, 20, x + 9, y - .3f, 18.8f, 18.8f, 0xFFFFFFFF); x += 19; } continue; }
            int n = 0; while (p[n] > 4) { m[n] = p[n]; n++; } m[n] = 0; p += n; if (!tour) { l += ecrire(2, 0, 0, 0, 0, 0, "%s", m); continue; }
            ecrire(2, x + 1, y + 2, 0, 0, 0x00000048, "%s", m); ecrire(2, x + 1, y + 1, 0, 0, 0x00000070, "%s", m); x += ecrire(2, x, y, 0, 0, 0xFFFFFFFF, "%s", m);
        }
    }
}
static void lecon(int p)
{
    static const char *const cote[4] = {"up", "right", "down", "left"}; if (p < 1 || p > 17) return; if (lecon_prete < 1) return;
    int m = manette.active, croix = m < M_CLASSIQUE, k = (p - 3) % 5, b = touche_fleche(m, 0, 0), c = touche_fleche(m, 0, 1); char deux[24]; snprintf(deux, sizeof deux, c >= 0 ? "%s or %s" : "%s", lettre_de(b), lettre_de(c));       // croix: the notes are played with the Control Pad, and those with an arrow take a button more
    if (p == 1) {
        ligne(78.3f, "Melody icons will come flying in,"); ligne(106.3f, croix ? "so press the direction of each icon!" : "so press the button of each icon!"); static const s16 ici[4] = {181, 221, 259, 297};
        if (s_.formes == 2) for (int i = 0; i < 4; i++) dessiner_note(i, 0, LX(ici[i]), LY(181), 30); else { dessin(0, 128, 156, 32, 163, 166); for (int i = 0; i < 4; i++) if (croix) touche(T_HAUT + i, LX(ici[i]), LY(215), 22); else rond(touche_note(m, i), 1, ici[i], 215); }
    } else if (p == 2) {
        ligne(78.3f, croix ? "Use the Control Pad: each direction" : "The Control Pad does the same thing!"); ligne(106.3f, croix ? "matches the place of an icon!" : "Each direction matches a button.");
        dessin(0, 0, 64, 64, 166, 150); if (croix) dessin(0, 64, 64, 64, 248, 150); else { static const s16 x[4] = {280, 300, 280, 260}, y[4] = {163, 183, 203, 183}; dessin(320, 64, 64, 64, 248, 150); for (int i = 0; i < 4; i++) rond(touche_note(m, i), 0, x[i], y[i]); }
    } else if (p == 7) { ligne(64, "For arrow-shaped melody icons,"); if (croix) ligne(92, "press the Control Pad and %s", deux); else ligne(92, "press the Control Pad and a button"); ligne(120, "at the same time!"); if (s_.formes == 2) for (int i = 0; i < 4; i++) dessiner_note(4 + i, 0, LX(181 + i * 39), LY(182), 30); else dessin(0, 160, 156, 32, 163, 166); }
    else if (p == 12) { ligne(64, "When an icon with a long ribbon comes,"); ligne(92, "start holding it down at its start"); ligne(120, "and let go of it at its end!"); dessin(160, 128, 176, 88, 155, 139); }
    else if (p == 17) { dessin(0, 224, 252, 28, 104, 88); ligne(130.5f, "Finnish folk song"); ligne(158, "Arranged by Otomania"); ligne(184.5f, "Hachune Miku design: Tamago"); }
    else {
        int g = p < 7 ? 0 : p < 12 ? 1 : 2; const char *l = lettre_de(touche_note(m, k)); static const s16 x[4] = {241, 261, 241, 221}, y[4] = {163, 183, 203, 183};     // a note, one with an arrow, one to hold
        if (!g) { ligne(64, "Here comes a %c icon!", k + 1); ligne(92, "Get the timing right and press"); if (croix) ligne(120, "%s on the Control Pad!", cote[k]); else ligne(120, "%s on the Control Pad or %s!", cote[k], l); }
        else if (g == 1) { ligne(64, "Get the timing right and press"); ligne(92, "%s on the Control Pad and %s", cote[k], croix ? deux : l); ligne(120, "at the same time!"); }
        else { ligne(64, "Get the timing right,"); if (croix) ligne(92, "start holding %s on the pad,", cote[k]); else ligne(92, "start holding %s down,", l); ligne(120, "and let go at the end of the ribbon!"); }
        dessin(320, 0, 57, 57, 303, 154); if (g < 2) dessin(64 + 64 * k, 0, 64, 64, 127, 150);
        if (!croix) { dessin(320, 64, 64, 64, 209, 150); for (int i = 0; i < 4; i++) rond(touche_note(m, i), i == k, x[i], y[i]); }
        else if (!g) dessin(64 + 64 * k, 64, 64, 64, 209, 150); else if (g == 2) dessin(64 + 64 * k, 0, 64, 64, 209, 150); else { rond(b, 1, c >= 0 ? 228 : 241, 183); if (c >= 0) { ecrire(0, LX(241), LY(183), 11, 1, 0xFFFFFFFF, "/"); rond(c, 1, 254, 183); } }
    }
}
// The show alone, as in the game: its mark in a corner and two small signs, no window and no sound of button.
// OK stops and goes on, left starts over behind a flash, the Listen button repeats the song at its end, the last one leaves behind a white that rises.
// The one of a creation knows only the pause of a play
static int quitter(f32 t, int r);
int clip_suite;
static int clip(void)
{
    u64 eclair = gettime(), arret = 0, sortie = 0, recule = 0, reprend = 0; int boucle = 0, fini = 0, change = 0; f32 t = 0, duree = 1; fondu = fondu_blanc = 0; blanc = 0; DIRE("page clip %d\n", (int)chansons[jeu.chanson].numero);
    for (;;) {
        musique_remplir(); lire_manettes(); u32 m = sortie ? 0 : manette.menu;
        if (jeu.creation) { int p = m & (A_PAUSE | A_QUITTER) || (manette.perdue && !sortie && !jeu.robot); m = 0; if (p) { int r = pause(t, manette.perdue); if (r) return quitter(t, r); continue; } }
        if (arret) m &= change ? A_OK | A_RETOUR | A_QUITTER : A_OK;   // stopped: only OK does something, unless a controller did it
        if (m & A_ECOUTER) { m &= ~A_QUITTER; boucle ^= 1; DIRE("clip repeat %d\n", boucle); }
        if (m & A_OK || (manette.perdue && !arret && !jeu.robot)) {
            if (arret) { musique_pause(0); origine += gettime() - arret; arret = 0; } else { arret = gettime(); musique_pause(1); change = !(m & A_OK); }
            DIRE("clip %s at %d ms\n", arret ? "stopped" : "goes on", (int)(t * 1000));
        }
        if (!arret && !reprend) { t = temps(); if (t < 0) t = 0; }
        if (m & A_DROITE && manette.dir_b & A_DROITE && clip_suite & 1 && !arret) { sortie = gettime(); duree = .5f; fini = 3; }
        if (m & A_GAUCHE && manette.dir_b & A_GAUCHE && !arret) { if (clip_suite & 2 && recule && ticks_to_millisecs(gettime() - recule) < 250) { sortie = gettime(); duree = .5f; fini = 4; } else if (!reprend) { reprend = recule = gettime(); musique_pause(1); } } else if (!sortie && !arret && !reprend && (t > fin || (jeu.creation && t > musique_duree()))) { if (boucle) t = -1; else { sortie = gettime(); fini = 1; } }
        if (reprend && !arret && ticks_to_millisecs(gettime() - reprend) >= 160) { reprend = 0; musique_pause(0); t = -1; }   // the picture waits, without a sound, then the flash
        if (t < 0) { aller(t = 0); eclair = gettime(); DIRE("clip from the start\n"); }
        if (m & (A_RETOUR | A_QUITTER)) { sortie = gettime(); duree = .5f; }
        f32 b = 1 - ((f32)ticks_to_millisecs(gettime() - eclair) - 85) / 750; if (sortie) b = fini == 1 ? (ticks_to_millisecs(gettime() - sortie) * .001f - .12f) / .98f : ticks_to_millisecs(gettime() - sortie) * .001f / duree; if (b > 1) b = 1;   // both whites come a little late, as in the real games
        pv_avancer(t); montre_clip(t); if (boucle) coin(&petits, 61, 54, 16, 11, 425, 249, 0xFFFFFFFF); if (arret) coin(&petits, 109, 54, 11, 11, 457, 249, 0xFFFFFFFF);
        if (arret && (change || !manette.branchees)) ecrire(0, 240, 254, 12, 1, 0xFFFFFFFF, manette.branchees ? "The controller has changed: press OK" : "No controller: turn one on");
        if (b > 0) rectangle(0, 0, 480, 272, 0xFFFFFF00 | (int)(255 * b)); montrer();
        if (sortie && b >= 1) { musique_arreter(); return fini; }
    }
}
static void image_partie(f32 t, int avec) { pv_avancer(t > 0 ? t : 0); montre_clip(t); if (avec) notes_dessiner(t); if (!jeu.regarder) { suivre(t); tableau(t); } }   // avec: with the notes. They go under the frame, as in the game
static int quitter(f32 t, int r)                                     // RETRY or RETURN of the pause: a white rises, and the next page comes out of it
{
    const int vite = r == 1 && deux_la(); musique_arreter(); for (int i = vite ? 1 : -3; i <= (vite ? 1 : r == 1 ? 26 : 12); i += pas60) { image_partie(t, 0); blanc = i > 0 ? i < 12 && !vite ? i / 12.f : 1 : 0; montrer(); } return r == 1 ? 2 : 0;   // vite: a RETRY of 2nd goes from the dark picture of the pause to the white at once, and the song comes out of it
}
int partie_essai;
#ifndef FORCE_RANG
#define FORCE_RANG -1                                             // for the tests of the results
#endif
static char parle[16]; int bilan_rate;                              // the last results were those of a lost song
static int rang_de(int objet)                                        // 0 the best, 5 lost. As in the game: 97, 95, 85 per cent
{
    int tous = n_notes, b = bons(); return FORCE_RANG >= 0 ? FORCE_RANG : jauge < 1 ? 5 : objet_effet(objet) == O_AIDE ? 4 : b == tous && total() == b ? 0 : b >= tous * .97f ? 1 : b >= tous * .95f ? 2 : b >= tous * .85f ? 3 : 4;
}
static int finir(f32 t, int perdue)                                  // the show goes on while it goes to black, with its notes when the song is lost, then the results; the voice is read in the meantime: two for each rank, from the best to the failure
{
    sans_titre = deux_la(); if (perdue) musique_arreter(); else musique_baisser(.67f); if (!partie_essai && !lecon_la()) { int v = rang_de(jeu.objet) + 1; if (deux_la() && pv_qui(0) == 7 && (v == 3 || v == 4)) v = 7 - v; snprintf(parle, sizeof parle, "v%02d_%02d.adx", pv_qui(0), v + (deux_la() ? 0 : (int)(gettime() >> 8 & 1) * 6)); voix_prevoir(parle); }   // the files are the ones of extend: Haku says two of them the other way round in 2nd
    for (int i = 1; i <= 42; i += pas60) { musique_remplir(); voix_avancer(300); image_partie(t + i / 60.f, perdue); if (partie_essai) blanc = i / 42.f; else rectangle(0, 0, 480, 272, i * 255 / 42); montrer(); } musique_arreter(); return 1;
}
#ifndef FIN_A
#define FIN_A 1e9f                                               // for the tests of the results: the second where a song ends
#endif
int partie(void)
{
    sans_titre = 0; if (attente_la()) montrer(); else if (blanc > 0) sortir_du_blanc(deux_la() ? 4 : 5, 44); else fondu = 13;
    notes = (Note *)((u8 *)niveaux + niveaux->n[jeu.niveau].ou); n_notes = niveaux->n[jeu.niveau].nombre; fin = niveaux->n[jeu.niveau].fin; chance[0] = niveaux->chance[jeu.niveau][0]; chance[1] = niveaux->chance[jeu.niveau][1];
    free(etat); etat = calloc(n_notes + 1, 1); memset(compte, 0, sizeof compte); pv_debut(); combo = combo_max = premier = garde = sauve = pts_note = pts_combo = pts_chance = chance_n = chance_b = montre = fleche = 0; prime = -1; jauge = 127; tient = -1; vu_t = fleche_t = -9; montre_t = 0; plus = plus_base = n_coups = 0;
    lancer_chanson(); base = 0; derive = 0; origine = depart = derniere = gettime(); retards = travail_max = 0; if (jeu.creation && jeu.depart > 0) { aller(jeu.depart); for (int i = 0; i < n_notes && notes[i].coup < jeu.depart + .3f; i++) { etat[i] = 1; int f = notes[i].tenue > 0 ? fin_de(i) : -1; if (f >= 0) etat[f] = 1; } }
    if (jeu.regarder) return clip();
    f32 t_avant = 0; DIRE("page song %d level %d notes %d\n", (int)chansons[jeu.chanson].numero, jeu.niveau, n_notes);
    for (;;) {
        musique_remplir(); f32 t = temps() + s_.calage * 0.001f; lire_manettes();
        if ((manette.menu & (A_PAUSE | A_QUITTER)) || (manette.perdue && !jeu.robot)) {
            int r = pause(t > 0 ? t : 0, manette.perdue); if (!r) continue; if (r > 1 && jeu.objet >= O2_AIDE && !jeu.robot) { if (s_.boutique.verrou) boutique_prendre(jeu.objet); s_.objet = 0; } return quitter(t, r);   // in 2nd RETURN uses the item up, RETRY does not; in extend neither does
        }
        u32 dir = manette.dir_b, face = manette.face_b, d = dir | face, l = manette.dir_r | manette.face_r, tenu = manette.dir_h | manette.face_h; int remote = manette.active < M_CLASSIQUE, appui = manette.fleche_b;
        while (premier < n_notes && etat[premier] && !en_l_air(premier, t)) premier++;
        if (jeu.robot) { d = dir = face = l = 0; appui = 0; for (int i = premier; i < n_notes && notes[i].coup <= t; i++) if (!etat[i]) { juger(i, COOL, notes[i].coup); if (!notes[i].lache) son_note(); if (i == tient) tient = -1; if (notes[i].tenue > 0) { tient = fin_de(i); tete = i; tenu_t = notes[i].coup; } } }
        if (d || appui) son_note();                              // every press is heard, even with no note on the screen
        if (chance[1] > 0 && t_avant < chance[0] + .035f && t >= chance[0] + .035f) { plus = plus_base = 0; if (deux_la()) vu_n = 0; }   // the Chance Time wipes the « +N », and in 2nd the combo too, not the word
        t_avant = t;
        for (int q = premier; q < n_notes && notes[q].coup < t - PERDUE; q++) if (!etat[q] && !notes[q].lache) juger(q, WORST, notes[q].coup + MOT_PERDUE);   // lost before this press, which is for the next one
        // the oldest note only, except releases, which follow their own hold
        int i = premier; while (i < n_notes && (etat[i] || notes[i].lache)) i++;
        const int seul = !deux_la();   // extend: a note counts once, and another button takes it away; in 2nd it can still be hit (both measured)
        int tenait = tient; if (!jeu.robot && tient < 0 && i < n_notes && notes[i].coup - t < 0.13f) {
            Note *n = &notes[i]; int k = n->type & 3, j = -1, faux = 0, fl = n->type >= 4 && n->type < 8;
            if (seul && d & ~(1u << k)) j = PRIS;       // at once, and so does another direction for an arrow (photos of 94 on NORMAL); a SAFE with Play Assist
            else if (fl) {                              // arrow: the direction and the button held together, whatever the first; the last one gives the time, and the other buttons count for nothing
                const u32 *c = touches_choisies[manette.active]; int b = remote ? (manette.h & (c[4] | c[5])) != 0 : manette.face_h >> k & 1;
                if ((d >> k & 1 || appui) && (manette.dir_h >> k & 1) && b) j = appuyee(t - n->coup);
            } else if (d) { if (d >> k & 1) j = appuyee(t - n->coup); faux = (d & ~(1u << k)) && t >= n->coup - .07f; }   // from the instant when a FINE is possible until the note is lost
            if (j >= 0) {
                juger(i, j, t);
                if (n->tenue > 0) { int f = fin_de(i); if (f >= 0) { if (brut < (objet_effet(jeu.objet) == O_AIDE ? WORST : SAD)) { tient = f; tete = i; tenu_t = t; } else if (objet_effet(jeu.objet) == O_AIDE) etat[f] = 1; else juger(f, WORST, t); } }   // begun too late, it is lost at once, whatever the item says
            }
            if (faux) juger(i, FAUX, t);                     // a wrong button costs a WORST at once, but the note flies on and can still be hit
        }
        if (!jeu.robot && tient >= 0) {
            Note *n = &notes[tient]; int k = n->type & 3, j = ecart(t - n->coup), garde_ = tenu >> k & 1;
            if (tient == tenait && (d & ~(1u << k))) { juger(tient, seul ? PRIS : FAUX, t); if (seul) tient = -1; }   // another button: the note is lost at once in extend; in 2nd it costs a WORST at any time, but the note is still held
            if (tient >= 0 && !garde_) { juger(tient, j < 0 ? PRIS : j, t); if (j >= 0) son_note(); tient = -1; }
        }
        (void)l;
        for (int q = premier; q < n_notes && notes[q].coup < t - PERDUE; q++) if (!etat[q]) {
            juger(q, WORST, notes[q].coup + MOT_PERDUE); if (q == tient) tient = -1;
        }
        for (int q = premier; q < n_notes; q++) if (notes[q].lache && !etat[q] && q != tient) {   // the end of a note that is not held is lost with it
            int h = debut_de(q); if (h >= 0 && etat[h] && t > notes[h].coup + PERDUE) { if (objet_effet(jeu.objet) == O_AIDE) etat[q] = 1; else juger(q, WORST, t); }   // with Play Assist it is not even counted
        }
        image_partie(t, 1);
        f32 u = t - vu_t;                                        // the word, the combo beside it, and above them what the Chance Time gives
        if (u >= 0 && u < .667f) {
            const f32 x = vu_x < 440 ? vu_x : vu_x - 32; u32 c = 0xFFFFFF00 | (int)(u < .467f ? 255 : 255 * (1 - (u - .467f) * 2.5f)); coin(&sprites, vu * 58, 114, 58, 18, x - (vu == WORST ? 24 : vu == SAD ? 40 : 36), vu_y - 28, c);   // each word has its own place in its drawing; near the right edge they come back 32 dots (measured in both games)
            if (vu_n > 1) chiffres_jeu(0, vu_n, x + (vu_n > 99 ? 18 : vu_n > 9 ? 20 : 22), vu_y - 28, c);
        }
        if (tient >= 0) { plus = plus_base + tenu_points(t); plus_haut = 0; plus_x = notes[tient].x; plus_y = notes[tient].y; plus_t = t; }   // it counts for as long as the note is held
        u = t - plus_t; if (plus && u >= 0 && u < 1.05f) { int l = 25; for (int q = plus; q >= 10; q /= 10) l += 10; chiffres_jeu(2, plus, plus_x - l / 2.f, plus_y - 32 - (plus_haut ? 0 : 30 * u), 0xFFFFFFFF); }
        montrer();
        if (jeu.creation ? t > fin || t > musique_duree() : t > fin + .17f || t > FIN_A) return finir(t, 0); if (jauge < 1 && !jeu.robot) return finir(t, 1);   // its script ends a song, even when the music is over before
    }
}
static u64 noir_; static void points_tard(void) { if (ticks_to_millisecs(gettime() - noir_) > 800) { pendant = NULL; attente(NULL); } }   // the loading dots come late (extend)
int demonstration(void)
{
    static Image im; f32 t; int sort = 0, i, touche_ = 0; noir_ = gettime(); titre_fermer(); pendant = points_tard; memset(&jeu, 0, sizeof jeu); jeu.regarder = 1; courte = 32; for (i = 0; i < 3; i++) { jeu.chanson = prevue < 0 ? au_sort() : prevue; int r = partie_charger(); demonstration_oublier(); if (!r) break; } courte = 0; pendant = NULL; if (i == 3) { jeu.regarder = 0; return -1; }
    image_relire(&im, "demo.tex"); if (!attente_la()) attente(NULL); attente_tenir(2.85f); rectangle(0, 0, 480, 272, 255); montrer(); while (ticks_to_millisecs(gettime() - noir_) < 3900) VIDEO_WaitVSync(); pv_debut(); lancer_chanson(); base = 0; derive = 0; origine = gettime(); DIRE("page demonstration %d\n", (int)chansons[jeu.chanson].numero);
    while (sort < 60) {
        musique_remplir(); lire_manettes(); t = temps(); if (t < 0) t = 0; pv_avancer(t); pv_dessiner(t); a_plat(); coin(&petits, 0, 50, 32, 32, 440, 8, 0xFFFFFF51); poser(&im, 0, 0, 128, 32, 64, 253, 128, 32, 0xFFFFFFFF); if (t < .45f) rectangle(0, 0, 480, 272, (int)(255 * (1 - t / .45f)));
        if (!sort && (t > 30 || manette.menu & ~(15 | A_REMETTRE))) { sort = 1; touche_ = t <= 30; musique_baisser(.7f); } if (sort) blanc = (sort += pas60) / 60.f; montrer();
    }
    musique_fermer(); son_musique(NULL); GX_DrawDone(); pv_liberer(); jeu.regarder = 0; return touche_;
}
void saluer(Perso *p, f32 s, f32 dx) { perso_poser(p, s, s); perso_suivre(p, dx, 3.9f, 16, s < .05f); perso_dessiner(p); a_plat(); }   // full length, on a drawn page
void saluer_pres(Perso *p, f32 s) { perso_poser(p, s, s); perso_suivre(p, 0, 4.9f, 11.5f, s < .05f); perso_dessiner(p); a_plat(); }
static int crans_de(int v) { int n = 0; do n += v % 10 + 2; while (v /= 10); return n; }
static void chiffres_bilan(int *crans, int v, f32 x, f32 y, int g)   // a number of the table, from the right: each digit turns from 0 up to itself, thirty times a second, and waits for the one before; crans: what is left for the next ones
{
    static const u16 p[3][5] = {{162, 210, 10, 10, 9}, {262, 210, 10, 12, 11}, {424, 168, 6, 10, 6}}; const u16 *q = p[g];   // g: 0 the counts, 1 the score and the points, 2 the percentage. In the picture 0 comes after 9; then how far they stand from one another
    do { int d = v % 10, k = *crans <= d ? *crans - 1 : d; if (*crans < 1) return; poser(&resultat, q[0] + (k ? k - 1 : 9) * q[2], q[1], q[2], q[3], x, y, q[2], q[3], 0xFFFFFFFF); *crans -= d + 2; x -= q[4]; } while (v /= 10);
}
static f32 luit(f32 t, f32 tour) { t = t > 0 ? fmodf(t, tour) / tour * 2 : 0; return t < 1 ? t : 2 - t; }
const char *objet_ligne(int o) { return o >= O2_AIDE ? "%s" : o < O_COOL_FINE ? "[HELP] %s" : "[CHALLENGE] %s"; }   // 2nd has no kinds
void objet_compte(f32 x, f32 y, u32 c, int n) { ecrire(0, x - 22.4f, y, 12, 0, c, "x"); ecrire(0, x + .5f, y, 12, 2, c, "%d", n); }   // the sign of the game is a wide letter
static void ligne_aide(int i, f32 y, int choisie)
{
    u32 k = choisie ? 0xFFFFFFFF : 0xFFFFFF80; i += OBJETS_DE(deux_la()); ecrire(0, deux_la() ? 32 : 34, y, 12, 0, k, objet_ligne(i), noms_objets[i]);
    if (s_.boutique.verrou) objet_compte(deux_la() ? 193 : 205, y, k, boutique_nombre(G_AIDES, i)); if (s_.objet == i) coin(&petits, 0, 90, 20, 8, deux_la() ? 17 : 15, y - 8, 0xFFFFFFFF);
}
static void bande_aide(const Aide *a, int n, int vite) { if (vite) aide_vite(a, n); poser(&resultat, 0, 22, 480, 26, (int)aide_debut(a, n) + 1, 259, 480, 26, 0xFFFFFFFF); aide_nue(a, n); }   // the frame of the results begins 8 dots before the first sign
static void page_aides(int c, f32 vu, int tout)                      // the items for another try, on the empty stage. vu: how visible the list is; tout: with its text and its help
{
    static const Aide a[] = {{15, "Move"}, {A_OK, "Choose"}, {A_RETOUR, "Back"}}; Liste q = {OBJETS_N(deux_la()), c, 0}; opacite(vu); liste_dessiner(&q, 67.5f, 230, 6, "Help items", 0, ligne_aide); opacite(1); if (!tout) return;
    rectangle(260, 84, 155, 66, 0x00000080); texte_lignes(265, 96, 12, 20, 0xFFFFFFFF, textes_objets[c + OBJETS_DE(deux_la())]); bande_aide(a, 3, 1);   // its text and its whole bar on the same image (both games)
}
#ifndef BILAN
#define BILAN -1                                                  // for the tests of Home
#endif
int bilan_rang = BILAN;
void humeur_suit(int q, int gain)                                    // the mood is a number, 0 at first, as measured in extend: 10 more for a present, 4 for an EXCELLENT, 1 for a CHEAP, 1 less for a song that is failed. BAD under 0, HAPPY from 15 on
{
    enum { HAPPY = 15, LOIN = 100 }; u8 *h = &s_.suite.libre[q], *n = &s_.suite.libre[18 + q]; int v = (s8)*n; if (*h == 1 && v < HAPPY) v = HAPPY;   // written by the first versions of the room
    v += gain; v = v > LOIN ? LOIN : v < -LOIN ? -LOIN : v; *n = v; *h = v >= HAPPY ? 1 : v < 0 ? 2 : 0;
}
static void neuf_ranger(u32 *l, int *n, u32 k) { int j = (*n)++; for (; j && l[j - 1] > k; j--) l[j] = l[j - 1]; l[j] = k; }
static u32 neuf_ordre(int i)                                         // the order of the window of extend: modules, rooms, themes, items. Among the modules the sets of a character come first, then from the easiest level on, the cheap ones first
{
    const Article *a = &articles[i]; int m = a->genre == G_MODULES, serie = m && (a->chansons[1] || (a->rayon > 5 && a->prix == 15000)); return (u32)(a->rayon < 9 ? 0 : a->rayon < 11 ? a->rayon - 8 : 3) << 28 | !serie << 27 | (a->niveau & 7) << 24 | (m ? a->prix >> 8 : 0) << 12 | (i + 1);
}
static int tout_reussi(void)                                         // every song of extend was cleared once, at any level
{
    for (int i = 0; i < n_chansons; i++) if (!chansons[i].jeu && chansons[i].numero < LECON) { const u16 *q = s_.suite.reussites[chansons[i].numero]; if (!(q[0] | q[1] | q[2] | q[3])) return 0; } return 1;
}
int resultats(void)
{
    static const struct { u16 x, y; } noms[6] = {{0, 48}, {0, 96}, {0, 144}, {212, 48}, {212, 96}, {212, 144}}; static const u16 ny[4] = {258, 172, 86, 0};
    static const Aide a2[] = {{15, "Move"}, {A_OK, "Choose"}}; static u8 avant[1024]; static u32 neuf[1028]; int n_neuf = 0, page_neuf = 0, tetes = 0, compte_ = !jeu.robot && !jeu.creation && !lecon_la(), objet = jeu.objet; for (int i = 0; i < n_articles; i++) avant[i] = boutique_remplie(&articles[i]) != 0;
    const int lec = lecon_la(), deux = !lec && deux_la(); int tous = n_notes, b = bons(), pc = tous ? b * 100 / tous : 0, r = rang_de(objet);
    int points = pts_note + pts_combo + pts_chance, c = 1, record = 0, n = chansons[jeu.chanson].numero; if (!lec) { s_.parties++; s_.notes += tous; } else if (!jeu.robot && r < 4) s_.suite.reussites[LECON][0] = 1; int gain = compte_ ? points_gain(&chansons[jeu.chanson], jeu.niveau, 5 - (deux ? rang_de(0) : r), objet) : 0;   // in 2nd a play with the Assist System says CHEAP but pays what it was worth
    points_ajouter(gain); if (compte_) for (int i = 0; i < 2; i++) if (pv_perso(i) && (!i || pv_qui(1) != pv_qui(0))) { int q = pv_qui(i); if (!i && s_.boutique.jouees[q] < 60000) s_.boutique.jouees[q]++; humeur_suit(q, r > 4 ? -1 : 5 - r); }
    if (jeu.creation && !jeu.robot && jeu.depart <= 0) { u32 h = creation_somme_notes(); Marque *m = &cr->record; if (cr->notees != h) memset(m, 0, sizeof *m); cr->notees = h; int rang = r < 4 ? 4 - r : 0; if (points > (int)m->score) { m->score = points; record = 1; } if (combo_max > m->combo) m->combo = combo_max; if (rang > m->rang) m->rang = rang; if (pc > m->pour_cent && r < 5) m->pour_cent = pc; }
#ifdef PRESQUE                                                      // for the tests: all the others are cleared already
    for (int i = 0; i < n_chansons; i++) if (chansons[i].numero != n) s_.suite.reussites[chansons[i].numero][0] = 1;
#endif
    const int tous_avant = tout_reussi();
    if (compte_ && n < TOUT) {
        Marque *m = &s_.marques[n][jeu.niveau]; int rang = r < 4 ? 4 - r : 0; u16 *u = &s_.suite.jouees[n][jeu.niveau], *w = &s_.suite.reussites[n][jeu.niveau]; if ((*u & ~AVEC_AIDE) < 9999) ++*u; if (rang && *w < 9999) ++*w;
        int mieux = m->rang ? 4 - m->rang : m->pour_cent ? 4 : 5, aide_ = objet && objet_effet(objet) < O_COOL_FINE; if (r < mieux || (r == mieux && r < 5 && !aide_)) *u = (*u & ~AVEC_AIDE) | (aide_ ? AVEC_AIDE : 0);
        if (points > (int)m->score) { m->score = points; record = 1; } if (combo_max > m->combo) m->combo = combo_max; if (rang > m->rang) m->rang = rang; if (r < 5 && (pc ? pc : 1) > m->pour_cent) m->pour_cent = pc ? pc : 1;   // never 0 once it was played to the end
    }
    if (!tous_avant && tout_reussi()) generique_du = 1;
    if (compte_) { if (objet && s_.boutique.verrou) boutique_prendre(objet); s_.objet = 0; }   // one is gone, won or lost, and none is on for the next song
    if (s_.boutique.verrou && !jeu.creation) for (int i = 0; i < n_articles; i++) if (!avant[i] && boutique_remplie(&articles[i])) {   // each of them by its name, as in the game, under the head of its shelf
        u32 k = neuf_ordre(i), g = k >> 28; if (!(tetes >> g & 1)) { tetes |= 1 << g; neuf_ranger(neuf, &n_neuf, g << 28); } neuf_ranger(neuf, &n_neuf, k);
    }
    if (!lec) bilan_rang = r < 4 ? 4 - r : 0; u64 d = gettime(); sauvegarde_ecrire(); int geste = r < 5 ? 5 - r : 6;   // in the files: from the worst rank to the best, then the failure
    static const u8 airs[6][4] = {{1, 5, 3, 2}, {1, 8, 1, 1}, {10, 8, 1, 2}, {1, 8, 0, 0}, {0, 8, 2, 2}, {8, 8, 2, 2}};   // for each rank: the face, the mouth, the left and the right hand (0 the fingers apart, 1 a fist, 2 open, 3 a V)
    Perso *fins[2] = {lec || deux ? NULL : pv_perso(0), lec || deux || jeu.creation || pv_double() ? NULL : pv_perso(1)}; const int paire = fins[1] != NULL;   // of extend: both dancers of a duet are there, the second one mirrored; never the double of 81 (seen)
    static const f32 chute[3][3] = {{2, 0, -2}, {4.4f, 0, -.9f}, {-4.38f, 0, -3.12f}}, joie[5][2][3] = {{{.15f, 0, -.95f}, {-.145f, 0, -2.84f}}, {{1.11f, 0, 0}, {-.306f, 0, -2.65f}}, {{1.1f, 0, 0}, {-.495f, 0, -3}}, {{1.1f, 0, 0}, {-1.094f, 0, .05f}}, {{.907f, 0, -.1f}, {-1.098f, 0, -2.52f}}}, tombe[3] = {.45f, 0, -1.9f}; f32 zero[3] = {0, 0, 0};   // where they fall under the light: alone, the first one, the second one. And where the two of them stand, for each rank
    if (deux) for (int i = 0; i < 2; i++) { perso_visage_debut(pv_perso(i)); perso_danser(pv_perso(i), pv_danse(i), geste, 0); }   // of 2nd: everyone of the song, in a pose that does not move, with a quiet face
    for (int k = 0; k <= paire; k++) if (fins[k]) {
        Perso *q = fins[k]; s32 e[5] = {0, airs[r][0], airs[r][1]}; perso_taille(q, GRANDEURS[perso_carrure(pv_qui(k))]); perso_placer(q, r > 4 ? jeu.creation ? tombe : chute[paire + k] : paire ? joie[r][k] : zero, r > 4 && jeu.creation ? -7.2f : 0); perso_visage_debut(q); perso_ordre(q, 22, e, 0); perso_ordre(q, 19, e, 0);
        for (int i = 0; i < 2; i++) { e[1] = i; e[2] = airs[r][2 + (i ^ k)]; perso_ordre(q, 20, e, 0); } e[1] = 2; if (airs[r][0] != 1) perso_ordre(q, 100, e, 0); perso_danser(q, pv_danse(k), geste, r == 3);   // the clapping of STANDARD never stops
    }
    DIRE("points +%d = %u\n", gain, (unsigned)s_.boutique.points); DIRE("page results score %d cool %d fine %d safe %d sad %d worst %d combo %d\n", points, compte[0], compte[1], compte[2], compte[3], compte[4], combo_max);
    // the numbers of the table, in the order in which they are written; then the rank, then the buttons. In seconds since the table, which comes after the flash of light
    const int ecrits[15] = {compte_ && (int)chansons[jeu.chanson].notes[jeu.niveau] > tous ? (int)chansons[jeu.chanson].notes[jeu.niveau] : tous, b, pc, combo_max, compte[0], compte[1], compte[2], compte[3], compte[4], pts_note, pts_combo, pts_chance, points, gain, s_.boutique.points};
    static const u8 oy[2][15] = {{105, 123, 123, 141, 159, 177, 195, 213, 231, 105, 123, 141, 160, 182, 202}, {105, 0, 0, 123, 141, 159, 177, 195, 213, 105, 123, 141, 160, 182, 202}}; static const f32 eclair[6] = {2.05f, 3.05f, 2.57f, 2.87f, 4.07f, 3.05f};   // 2nd has no CLEAR RATING
    static const u16 tx[3] = {144, 96, 120}, bx[3] = {318, 370, 422}; int rate = r > 4, fait = 0, tics = -1, aides = -1, revenu = 0, va = 0, sort = 0, z_ = 0, nombres = jeu.creation ? 13 : 15; for (int i = 0; i < nombres; i++) if (oy[deux][i]) z_ += crans_de(ecrits[i]);   // a creation gives no points
    f32 liste_a = 0, texte = deux ? 1.42f : eclair[r], table = lec ? 0 : texte + 1.567f, z = .033f + z_ / 30.f, rang_a = deux ? rate ? .38f : .89f : 1.07f, bouton_a = rang_a + .88f; Fenetre f = {0, 0, 0, 0};   // fait: 1 the voice, 2 the table, 4 the rank, 8 the buttons, 16 the mouth. rang_a, bouton_a: since the last number
    bilan_rate = rate; bilan_lire(jeu.creation ? 1 : deux * 2); fin_ouvrir(); for (int k = 0; k <= paire; k++) perso_poser(deux ? pv_perso(k) : fins[k], 0, 0); DIRE("results ready in %d ms\n", (int)ticks_to_millisecs(gettime() - d)); do VIDEO_WaitVSync(); while (ticks_to_millisecs(gettime() - d) < (deux ? 290 : 260)); d = gettime();
    bruit_suite(B_NOMBRE, z_);
    for (int im = 0;; im++) {
        musique_remplir(); lire_manettes(); u32 m = va || sort ? 0 : manette.menu; f32 s = ticks_to_microsecs(gettime() - d) * 1e-6f, t = s - table;
        if (!lec && !(fait & 1) && s > (deux ? .54f : rate ? .14f : 1.16f)) { fait |= 1; int x = voix(parle, V_VOIX); DIRE("voice %s %d\n", parle, x); (void)x; }
        if (!lec && !deux && r == 4 && !(fait & 16) && s > 1.47f) { fait |= 16; s32 o[4] = {0, 0, 0, 350}; for (int k = 0; k <= paire; k++) perso_ordre(fins[k], 19, o, s); }   // she opens her mouth
        if (jeu.robot && im > (AUTO ? 900 : 420)) { voix_arreter(); bruit_suite_finir(); fin_fermer(); return 0; }
        if (deux) {                                               // the first character comes in from the right, the second one from the left, straight, while the light comes: at 0.4 s all is there at once
            fin_dessiner2(rate); for (int i = 0; i < 2 - pv_double() && aides < 0; i++) { Perso *q = pv_perso(i); f32 ici[3] = {s < .42f ? (i ? -13.25f : 13.25f) * (.42f - s) : 0, 0, 0}; perso_placer(q, ici, 0); perso_poser(q, 0, s); perso_dessiner(q); } a_plat(); if (s < .4f) rectangle(0, 0, 480, 272, (int)(255 * (1 - s / .747f)));
        } else fin_dessiner(s, r, paire | pv_double() << 1 | jeu.creation << 2);
        if (aides < 0 && !lec && !deux) { f32 v = rate && !paire && !pv_double() ? s + .07f : s; for (int k = 0; k <= paire; k++) { perso_poser(fins[k], v, v); if (rate) perso_ombre(fins[k], .03f); } for (int k = paire; k >= 0; k--) perso_dessiner(fins[k]); }
        a_plat();
        if (!rate && !deux && s < .72f) rectangle(0, 0, 480, 272, (int)(255 * (1 - s / .747f)));
        if (t < 0) {                                              // first the character, then what it is worth; nothing can be done before the table
            opacite(0); aide_nue(a2, 2); opacite(1);              // the help is there with the table, at once
            f32 u = s - texte; if (u > .53f && u < 1.53f) poser(&resultat, 0, rate || r == 4 ? 228 : 278, 480, 50, 240, 222, 480, 50, 0xFFFFFFFF); if (u > 0 && u < .497f) rectangle(0, 0, 480, 272, 0xFFFFFF00 | (int)(255 * (u < .22f ? u * 4 : u < .28f ? 1 : 1 - (u - .267f) * 4)));
        } else if (aides >= 0) {
            const int n_ = OBJETS_N(deux_la()); if (!va) aides = menu_bouger(aides, n_, A_HAUT, A_BAS); const int v = aides; if (m & A_DROITE) aides = n_ - 1; if (m & A_GAUCHE) aides = 0; if (aides != v) son_bruit(B_CURSEUR); if (m & A_OK) objet_mettre(aides + OBJETS_DE(deux_la())); if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); va = 1; }
            liste_a = va > 14 ? 0 : liste_a + (va ? -.11f : .13f); if (liste_a > 1) liste_a = 1; if (liste_a > 0) page_aides(aides, liste_a, !va);   // once the white is gone; and gone again before it is whole
        } else {
            if (!(fait & 2)) { fait |= 2; DIRE("page results table\n"); }
            poser(&resultat, 0, 0, 480, 22, 240, 11, 480, 22, 0xFFFFFFFF); ecrire(1, 24, 9, 13, 0, 0xDEFAFCFF, "Result"); titre_chanson(jeu.chanson, 254, 8, 216, 0, 0xFFFFFFFF); poser(&bilan, 0, 0, 480, 256, 240, 128, 480, 256, 0xFFFFFFFF);
            if (!jeu.creation) {
                poser(&resultat, ny[jeu.niveau], 192, 86, 17, 162, 79.5f, 86, 17, 0xFFFFFFFF); int et = chansons[jeu.chanson].etoiles >> (28 - 4 * jeu.niveau) & 15; if (et > 9) et = 9;
                poser(&resultat, 0, 210, 144, 18, 292, 80, 144, 18, 0xFFFFFFFF); for (int i = 0; i < et; i++) poser(&resultat, 144, 210, 18, 18, 228 + i * 16, 80, 18, 18, 0xFFFFFFFF);
            }
            int crans = t < .033f ? 0 : (t - .033f) * 30 + 1, k = t < z && crans; if (k && tics < 0) bruit_suite_jouer(V_NOMBRES); if (k) tics = 1; for (int i = 0; i < nombres; i++) if (oy[deux][i]) chiffres_bilan(&crans, ecrits[i], i == 2 ? 144 : i < 9 ? 194 : 438, oy[deux][i], i == 2 ? 2 : i > 11);
            f32 u = t - z, a = (u - rang_a) * 2; u32 w = 0xFFFFFF00 | (int)(255 * (a < 0 ? 0 : a < 1 ? a : 1)); if (record && u > 0) poser(&resultat, 344, 192, 40, 18, 344, 160, 40, 18, 0xFFFFFF00 | (int)(u < .5f ? 510 * u : 255));
            if (a > 0) {
                if (!(fait & 4)) { fait |= 4; son_bruit(r > 3 ? B_RATE : B_PRIX); } poser(&resultat, noms[r].x, noms[r].y, 212, 24, 240, 52, 212, 24, w); poser(&resultat, noms[r].x, noms[r].y + 24, 212, 24, 240, 52, 212, 24, 0xFFFFFF00 | (int)((w & 255) * (.3f + .7f * luit(u - rang_a - .53f, 1.5f))));
                if (objet) for (int i = 0; i < 2; i++) poser(&resultat, objet_effet(objet) > O_VIE ? 426 : 383, 192, objet_effet(objet) > O_VIE ? 52 : 42, 18, 239.5f + (i ? 1 : -1) * (r == 2 || r == 4 ? 83 : r ? 130 : 103), 52, objet_effet(objet) > O_VIE ? 52 : 42, 18, w);   // nearer a short name
            }
            int pret = u > bouton_a && !n_neuf, by = deux ? 225 : 228; if (pret) { if (!(fait & 8)) { fait |= 8; DIRE("page results buttons\n"); } rectangle(bx[c] - 21, by - 5, 42, 11, 0x101214FF); poser(&resultat, 424, 48, 56, 24, bx[c], by, 56, 24, 0xFFFFFFFF); poser(&resultat, 424, 72, 56, 24, bx[c], by, 56, 24, 0xFFFFFF00 | (int)(76.5f + 178.5f * luit(u - bouton_a, 1.2f))); poser_forme(&resultat, 424, tx[c], 56, 24, bx[c], by, 56, 24, 0x040A3DFF); }
            bande_aide(a2, 2, revenu);                            // back from HELP ITEM its words are there at once
            if (n_neuf && u > bouton_a - .06f) {                  // what this song has opened
                static const char *const tete[4] = {"Modules added to the shop.", "Rooms added to the shop.", "Room themes added to the shop.", "Room items added to the shop."};
                static f32 large; if (!f.d) { f.d = gettime(); DIRE("page results news: %d lines, %s\n", n_neuf, articles[(neuf[1] & 4095) - 1].nom); f.serre = 1; large = 0; for (int i = 0; i < n_neuf; i++) { int o = neuf[i] & 4095; f32 w = 6 * (o ? strlen(articles[o - 1].nom) + 2 : strlen(tete[neuf[i] >> 28])); if (w > large) large = w; } } int rangs = n_neuf < 10 ? n_neuf : 10; f32 q = fenetre_cadre(&f, large, rangs, NULL);   // as wide as the longest line of all its pages, as high as its first page: ten lines at most, then it closes and opens again with the rest
                if (q < 0 && page_neuf + 10 < n_neuf) { page_neuf += 10; f = (Fenetre){gettime(), 0, 0, 0, 1}; q = fenetre_cadre(&f, large, rangs, NULL); }
                if (q > 0) for (int i = page_neuf; i < n_neuf && i < page_neuf + 10; i++) { int o = neuf[i] & 4095; ecrire(0, 240, 137 - 10 * (rangs - 1) + 20 * (i - page_neuf), 12, 1, 0xFFFFFF00 | (int)(255 * q), o ? "[%s]" : "%s", o ? articles[o - 1].nom : tete[neuf[i] >> 28]); }
                if (fenetre_prete(&f) && m & (A_OK | A_RETOUR)) { son_bruit(B_OK); fenetre_fermer(&f); } if (q < 0) n_neuf = 0;
            } else if (!pret) { if (u < 0 && m & A_OK) { d = gettime() - millisecs_to_ticks((u32)((table + z) * 1000)); bruit_suite_finir(); } }   // all the numbers at once
            else {
                const u32 neuf = va || sort ? 0 : manette.dir_b; int v = (neuf & (A_DROITE | A_BAS) ? 1 : 0) - (neuf & (A_GAUCHE | A_HAUT) ? 1 : 0); if (v) { c = (c + 3 + v) % 3; if (jeu.creation && !c) c = v > 0 ? 1 : 2; son_bruit(B_CURSEUR); }
                if (m & A_OK) { son_bruit(B_OK); if (c) sort = 1; else va = 1; }
            }
        }
        if (lec && s < .67f) rectangle(0, 0, 480, 272, (int)(255 * (1 - s / .67f)));
        if (va) { int f = va < 15 ? aides >= 0 : aides < 0; const int du = f ? 16 : 19, long_ = deux_la() ? 15 : f ? 12 : 18; blanc = va >= du ? (du + long_ - va) / (f32)long_ : f ? va / 13.f : (va - 1) / 14.f; if (blanc < 0) blanc = 0; va += pas60; if (PASSE(va, 15)) { aides = aides < 0 ? 0 : -1; revenu = 1; } if (va > du + long_) va = 0, blanc = 0; }   // f: on the way back; du, long_: when the white goes and in how many images
        if (sort) { int q = c == 1 ? rate ? 14 : 12 : 60; blanc = (sort - 1.f) / q; if ((sort += pas60) > q + 3) { montrer(); voix_arreter(); bruit_suite_finir(); if (c != 1 || jeu.creation) fin_fermer(); jeu.objet = s_.objet; return c == 1 ? 2 : 0; } }
        montrer();
    }
}
