// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Controllers. Everything the screens show comes from the same tables as what the buttons do.
#include <math.h>
#include <string.h>
#include <gccore.h>
#include <wiiuse/wpad.h>
#include "manettes.h"
#include "dualshock.h"
#include "temps.h"
extern int pas60;                                                // how many images of the real game the last one was (ecran.c)
#include "habillage.h"
#ifndef FORMAT
#define FORMAT WPAD_FMT_BTNS
#endif

Manette manette;
const char *const noms_manettes[N_MANETTES] = {"Wii Remote", "Wii Remote + Nunchuk", "Classic Controller", "GameCube Controller", "DualShock 3"};
// The sticks are turned into directions here, in 4 bits that the buttons of each controller leave free.
#define S(m) (EN_CLASSIQUE(m) ? 0 : 28)
typedef struct { u32 b; int t; } Touche;
static const Touche t_remote[] = {{WPAD_BUTTON_A, T_W_A}, {WPAD_BUTTON_B, T_W_B}, {WPAD_BUTTON_1, T_W_1}, {WPAD_BUTTON_2, T_W_2}, {WPAD_BUTTON_PLUS, T_PLUS}, {WPAD_BUTTON_MINUS, T_MOINS}, {WPAD_BUTTON_HOME, T_HOME}, {0, 0}};
static const Touche t_nunchuk[] = {{WPAD_BUTTON_A, T_W_A}, {WPAD_BUTTON_B, T_W_B}, {WPAD_NUNCHUK_BUTTON_Z, T_Z}, {WPAD_NUNCHUK_BUTTON_C, T_C}, {WPAD_BUTTON_PLUS, T_PLUS}, {WPAD_BUTTON_MINUS, T_MOINS}, {WPAD_BUTTON_1, T_W_1}, {WPAD_BUTTON_2, T_W_2}, {WPAD_BUTTON_HOME, T_HOME}, {0, 0}};
static const Touche t_classique[] = {{WPAD_CLASSIC_BUTTON_A, T_CL_A}, {WPAD_CLASSIC_BUTTON_B, T_CL_B}, {WPAD_CLASSIC_BUTTON_X, T_CL_X}, {WPAD_CLASSIC_BUTTON_Y, T_CL_Y}, {WPAD_CLASSIC_BUTTON_FULL_L, T_CL_L}, {WPAD_CLASSIC_BUTTON_FULL_R, T_CL_R}, {WPAD_CLASSIC_BUTTON_ZL, T_CL_ZL}, {WPAD_CLASSIC_BUTTON_ZR, T_CL_ZR}, {WPAD_CLASSIC_BUTTON_PLUS, T_PLUS}, {WPAD_CLASSIC_BUTTON_MINUS, T_MOINS}, {WPAD_CLASSIC_BUTTON_HOME, T_HOME}, {0, 0}};
static const Touche t_gamecube[] = {{PAD_BUTTON_A, T_GC_A}, {PAD_BUTTON_B, T_GC_B}, {PAD_BUTTON_X, T_GC_X}, {PAD_BUTTON_Y, T_GC_Y}, {PAD_TRIGGER_Z, T_GC_Z}, {PAD_TRIGGER_L, T_GC_L}, {PAD_TRIGGER_R, T_GC_R}, {PAD_BUTTON_START, T_GC_START}, {0, 0}};
static const Touche t_dualshock[] = {{WPAD_CLASSIC_BUTTON_A, T_CERCLE}, {WPAD_CLASSIC_BUTTON_B, T_CROIX_F}, {WPAD_CLASSIC_BUTTON_X, T_TRIANGLE}, {WPAD_CLASSIC_BUTTON_Y, T_CARRE}, {WPAD_CLASSIC_BUTTON_FULL_L, T_PS_L1}, {WPAD_CLASSIC_BUTTON_FULL_R, T_PS_R1}, {WPAD_CLASSIC_BUTTON_ZL, T_PS_L2}, {WPAD_CLASSIC_BUTTON_ZR, T_PS_R2}, {WPAD_CLASSIC_BUTTON_PLUS, T_PS_START}, {WPAD_CLASSIC_BUTTON_MINUS, T_PS_SELECT}, {WPAD_CLASSIC_BUTTON_HOME, T_PS_PS}, {0, 0}};
static const Touche *const touches[N_MANETTES] = {t_remote, t_nunchuk, t_classique, t_gamecube, t_dualshock};
static const struct { u32 action, b[N_MANETTES]; } menus[] = {
    {A_OK, {WPAD_BUTTON_2, WPAD_BUTTON_A, WPAD_CLASSIC_BUTTON_A, PAD_BUTTON_A, WPAD_CLASSIC_BUTTON_A}},
    {A_RETOUR, {WPAD_BUTTON_1, WPAD_BUTTON_B, WPAD_CLASSIC_BUTTON_B, PAD_BUTTON_B, WPAD_CLASSIC_BUTTON_B}},
    {A_AUTRE, {WPAD_BUTTON_A, WPAD_NUNCHUK_BUTTON_Z, WPAD_CLASSIC_BUTTON_X, PAD_BUTTON_X, WPAD_CLASSIC_BUTTON_X}},
    {A_AVANT, {WPAD_BUTTON_MINUS, WPAD_BUTTON_MINUS, WPAD_CLASSIC_BUTTON_FULL_L, PAD_TRIGGER_L, WPAD_CLASSIC_BUTTON_FULL_L}},
    {A_APRES, {WPAD_BUTTON_PLUS, WPAD_BUTTON_PLUS, WPAD_CLASSIC_BUTTON_FULL_R, PAD_TRIGGER_R, WPAD_CLASSIC_BUTTON_FULL_R}},
    {A_PAUSE, {WPAD_BUTTON_PLUS, WPAD_BUTTON_PLUS, WPAD_CLASSIC_BUTTON_PLUS, PAD_BUTTON_START, WPAD_CLASSIC_BUTTON_PLUS}},
    {A_QUITTER, {WPAD_BUTTON_HOME, WPAD_BUTTON_HOME, WPAD_CLASSIC_BUTTON_HOME, PAD_TRIGGER_Z, WPAD_CLASSIC_BUTTON_HOME}},
    {A_EDITER, {WPAD_BUTTON_B, WPAD_NUNCHUK_BUTTON_C, WPAD_CLASSIC_BUTTON_Y, PAD_BUTTON_Y, WPAD_CLASSIC_BUTTON_Y}},
    {A_ESSAI, {0, WPAD_BUTTON_1, WPAD_CLASSIC_BUTTON_MINUS, 0, WPAD_CLASSIC_BUTTON_MINUS}},
    {A_ECOUTER, {WPAD_BUTTON_B, WPAD_BUTTON_2, WPAD_CLASSIC_BUTTON_Y, PAD_TRIGGER_Z, WPAD_CLASSIC_BUTTON_Y}},
    {A_REMETTRE, {0, WPAD_BUTTON_1, WPAD_CLASSIC_BUTTON_MINUS, PAD_BUTTON_Y, WPAD_CLASSIC_BUTTON_MINUS}}};   // Wii Remote alone: A and B together, let go at once
static const u32 defaut[N_MANETTES][N_CHOIX] = {
    {0, 0, 0, 0, WPAD_BUTTON_2, WPAD_BUTTON_1}, {0, 0, 0, 0, WPAD_BUTTON_B, WPAD_NUNCHUK_BUTTON_Z},
    {WPAD_CLASSIC_BUTTON_X, WPAD_CLASSIC_BUTTON_A, WPAD_CLASSIC_BUTTON_B, WPAD_CLASSIC_BUTTON_Y, 0, 0},
    {PAD_BUTTON_Y, PAD_BUTTON_X, PAD_BUTTON_A, PAD_BUTTON_B, 0, 0}, {WPAD_CLASSIC_BUTTON_X, WPAD_CLASSIC_BUTTON_A, WPAD_CLASSIC_BUTTON_B, WPAD_CLASSIC_BUTTON_Y, 0, 0}};
u32 touches_choisies[N_MANETTES][N_CHOIX]; u8 touches_secondes[3][4];
static u32 seconde(int m, int k) { int n = m >= M_CLASSIQUE ? touches_secondes[m - M_CLASSIQUE][k] : 0; return n && n <= 32 ? 1u << (n - 1) : 0; }

void manettes_defaut(int m) { memcpy(touches_choisies[m], defaut[m], sizeof defaut[m]); if (m >= M_CLASSIQUE) memset(touches_secondes[m - M_CLASSIQUE], 0, 4); }
void manettes_debut(void)
{
    PAD_Init(); WPAD_Init(); WPAD_SetIdleTimeout(1200); if (FORMAT >= 0) for (int i = 0; i < 4; i++) WPAD_SetDataFormat(i, FORMAT);
    for (int m = 0; m < N_MANETTES; m++) manettes_defaut(m);
    manette.active = M_WIIMOTE;
}
static u32 baton(int x, int y, int seuil, u32 avant)      // a stick as directions: one at a time, released a little later than taken
{
    int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y; if (avant) seuil = seuil * 3 / 5;
    if (ax < seuil && ay < seuil) return 0;
    return ax > ay ? (x > 0 ? 2 : 8) : (y > 0 ? 1 : 4);
}
static int axe(const joystick_t *j, int vertical)         // -100 to 100, from the calibration
{
    int v = vertical ? j->pos.y : j->pos.x, c = vertical ? j->center.y : j->center.x, a = vertical ? j->min.y : j->min.x, z = vertical ? j->max.y : j->max.x;
    if (v >= c) return z > c ? (v - c) * 100 / (z - c) : 0;
    return c > a ? (v - c) * 100 / (c - a) : 0;
}
// The character of the menus. On the PSP the stick turns her and the Control Pad moves the lists: the stick of the Nunchuk does the same on those pages.
int manettes_perso; static u32 muet;                      // muet: directions of that stick which are not for the lists
static f32 cran(f32 v) { if (v > 1) v = 1; if (v < -1) v = -1; return fabsf(v) < .25f ? 0 : v; }   // measured on the PSP, each axis alone: nothing under a quarter, then as much as it is pushed
static void plus_fort(f32 *v, f32 x, f32 y)               // pushed to its end, a stick gives 1 or a little more: cran() cuts it
{ if (fabsf(x) + fabsf(y) > fabsf(v[0]) + fabsf(v[1])) { v[0] = x; v[1] = y; } }
// The Wii Remote alone has no stick: tilted while A and B are held. How it was when both went down is the zero; its sensor only works meanwhile.
#define AB (WPAD_BUTTON_A | WPAD_BUTTON_B)
static struct { int canal, n, cote, remue; f32 u[3], r, p, v[2]; } pente = {.canal = -1};   // cote: held sideways, else pointed at the screen; u: where up is for it; r, p: its roll and pitch at the start
static f32 penchant(f32 a) { f32 s = (fabsf(a) - .105f) / .42f; return s <= 0 ? 0 : a < 0 ? (s < 1 ? -s : -1) : s < 1 ? s : 1; }   // radians: nothing under 6 degrees, as a stick pushed to its end from 30
static int format_ = FORMAT;                             // what the Wii Remotes send
static void pencher_fin(void) { if (pente.canal >= 0 && FORMAT >= 0) WPAD_SetDataFormat(pente.canal, format_); pente.canal = -1; pente.v[0] = pente.v[1] = 0; }
static void pencher(int i, const WPADData *d)
{
    if (pente.canal != i) { pencher_fin(); pente.canal = i; pente.n = 0; WPAD_SetDataFormat(i, WPAD_FMT_BTNS_ACC); return; }
    f32 g[3] = {d->gforce.x, d->gforce.y, d->gforce.z}, l = sqrtf(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]); if (!(d->data_present & WPAD_DATA_ACCEL) || !(l > .5f && l < 1.6f)) return;   // a shock says nothing
    for (int k = 0; k < 3; k++) pente.u[k] = pente.n ? pente.u[k] + (g[k] / l - pente.u[k]) * .25f : g[k] / l;   // the hand trembles
    f32 q = -pente.u[1], r = atan2f(pente.u[0], pente.u[2]), p = asinf(q > 1 ? 1 : q < -1 ? -1 : q);         // r: to the right, p: its front end up
    if (pente.n < 5) { pente.n++; pente.r = r; pente.p = p; pente.cote = r < -.35f; return; }                 // sideways its buttons look at the player, more than 20 degrees; pointed they look up
    r -= pente.r; if (r > M_PI) r -= 2 * M_PI; if (r < -M_PI) r += 2 * M_PI; p -= pente.p;
    pente.v[0] = penchant(pente.cote ? p : r); pente.v[1] = penchant(pente.cote ? r : p); if (pente.v[0] || pente.v[1]) pente.remue = 1;   // sideways: as a steering wheel, and leaned forward to come nearer; pointed: the wrist, and its end up
#ifdef JOURNAL
    static u32 c; if (++c % 15 == 0) SYS_Report("PAD tilt %s: from %d %d, now %+d %+d, gives %d %d\n", pente.cote ? "sideways" : "pointed", (int)(pente.r * 57.3f), (int)(pente.p * 57.3f), (int)(r * 57.3f), (int)(p * 57.3f), (int)(pente.v[0] * 100), (int)(pente.v[1] * 100));
#endif
}
// So A or B alone waits for the other one: it acts when it is let go (a tenth of a second for a normal press), or after 0.3 s. On this controller neither is OK nor Back.
static u32 attend; static int attendu, deux;             // deux: both have been held, for so many images; nothing else answers until both are let go
static u32 accord(u32 b, u32 h, int *remettre)            // what the menus hear of the buttons pressed
{
    if ((h & AB) == AB) { if (!deux) pente.remue = 0; deux++; attend = 0; return 0; }
    if (deux) { if (!(h & AB)) { *remettre = deux < 18 && !pente.remue; deux = 0; } return 0; }
    if (b & AB) { attend = b & AB; attendu = 0; return b & ~AB; }
    if (attend && (b || !(h & attend) || ++attendu >= 18)) { b |= attend; attend = 0; }
    return b;
}
// The code of the title screen: the last seven presses, as the player sees them; the same ones on every controller. A is the button with this letter, whatever it does in the menus.
static u8 presses[7];
static void presser(u32 d, int a, int autre)             // directions, the button A, another one
{
    for (int k = 0; k < 6; k++) if (k < 4 ? d >> k & 1 : k == 4 ? a : autre) { memmove(presses, presses + 1, 6); presses[6] = k < 4 ? 1 << k : k == 4 ? A_OK : 0; }
}
int manette_code(int prendre)
{
    static const u8 code[7] = {A_BAS, A_BAS, A_DROITE, A_HAUT, A_HAUT, A_GAUCHE, A_OK}; int la = !memcmp(presses, code, 7); if (la && prendre) memset(presses, 0, 7); return la;
}
static u32 directions(int m, u32 b)
{
    static const u32 d[N_MANETTES][4] = {
        {WPAD_BUTTON_RIGHT, WPAD_BUTTON_DOWN, WPAD_BUTTON_LEFT, WPAD_BUTTON_UP}, {WPAD_BUTTON_UP, WPAD_BUTTON_RIGHT, WPAD_BUTTON_DOWN, WPAD_BUTTON_LEFT},
        {WPAD_CLASSIC_BUTTON_UP, WPAD_CLASSIC_BUTTON_RIGHT, WPAD_CLASSIC_BUTTON_DOWN, WPAD_CLASSIC_BUTTON_LEFT}, {PAD_BUTTON_UP, PAD_BUTTON_RIGHT, PAD_BUTTON_DOWN, PAD_BUTTON_LEFT},
        {WPAD_CLASSIC_BUTTON_UP, WPAD_CLASSIC_BUTTON_RIGHT, WPAD_CLASSIC_BUTTON_DOWN, WPAD_CLASSIC_BUTTON_LEFT}};
    if (m == M_NUNCHUK) b &= ~muet;
    u32 r = b >> S(m) & 15; for (int k = 0; k < 4; k++) if (b & d[m][k]) r |= 1u << k;
    return r;
}
void manettes_viser(int oui)
{
    if (FORMAT < 0) return; pencher_fin(); format_ = oui ? WPAD_FMT_BTNS_ACC_IR : FORMAT; for (int i = 0; i < 4; i++) { WPAD_SetDataFormat(i, format_); if (oui) WPAD_SetVRes(i, 480 + 2 * VISEE_BORD, 272 + 2 * VISEE_BORD); }
}
Visee manette_visee(int i)
{
    Visee r = {0, 0, 0, 0, 0}; u32 t; if (format_ != WPAD_FMT_BTNS_ACC_IR || WPAD_Probe(i, &t) != WPAD_ERR_NONE) return r; r.a = (WPAD_ButtonsDown(i) & WPAD_BUTTON_A) != 0;
    ir_t p; WPAD_IR(i, &p); if (!p.valid) return r; r.la = 1; r.x = p.x - VISEE_BORD; r.y = p.y - VISEE_BORD; r.angle = p.angle * (M_PI / 180); return r;
}
// HOME opens the menu of that name, whatever the page: no page hears it, unless that menu gives it back. The GameCube controller has none: Z and START together
#define ZS (PAD_TRIGGER_Z | PAD_BUTTON_START)
static int zs_prise; static u32 zs_avant;
static u32 zs_filtre(u32 q)                              // what the page hears of them: neither of the two when they come together, so each one alone is heard three images later
{
    static int n; const u32 v = q & ZS; if (v == ZS) zs_prise = 1;
    if (!v) { const u32 court = n > 0 && n < 4 && !zs_prise ? zs_avant : 0; n = zs_prise = 0; return q | court; }   // let go already: heard now
    if (zs_prise || ++n < 4) { zs_avant = v; return q & ~ZS; } return q;
}
static int maison_tenue, rendre; int manettes_lues;
void manette_rendre(void) { rendre = 1; }
static void maison_noter(int m) { if (m >= 0 && !maison_tenue) manette.maison = m + 1; maison_tenue = m >= 0; }
int manettes_guetter(int tout)
{
    static u64 vu; const u64 la_ = heure_vraie(); if (!tout && ticks_to_millisecs(la_ - vu) < 8) return 0; vu = la_;   // it is called at each image, or every quarter of a millisecond while the disc is read
    WPAD_ScanPads(); int q = -1; u32 la = PAD_ScanPads(); for (int i = 0; i < 4; i++) if (la >> i & 1 && (PAD_ButtonsHeld(i) & ZS) == ZS) { q = M_GAMECUBE; zs_prise = 1; }
    for (int i = 0; i < 4; i++) { u32 t; if (WPAD_Probe(i, &t) != WPAD_ERR_NONE) continue; la |= 16; const WPADData *d = WPAD_Data(i); if (d && d->btns_h & (WPAD_BUTTON_HOME | (t == WPAD_EXP_CLASSIC ? WPAD_CLASSIC_BUTTON_HOME : 0))) q = t == WPAD_EXP_NUNCHUK ? M_NUNCHUK : t == WPAD_EXP_CLASSIC ? M_CLASSIQUE : M_WIIMOTE; }
    { u32 b; f32 g[2], e[2]; if (dualshock_lire(&b, g, e)) { la |= 32; if (b & WPAD_CLASSIC_BUTTON_HOME) q = M_DUALSHOCK; } }
    if (la) maison_noter(q); return manette.maison;
}
#ifdef DS3_FAUX                                           // trial: what the GameCube controller of the emulator does, said as a DualShock 3 would
int ds3_faux(u8 *r)
{
    const u32 q = PAD_ButtonsHeld(0); static const struct { u32 b; u8 o, k; } t[] = {{PAD_BUTTON_A, 3, 5}, {PAD_BUTTON_B, 3, 6}, {PAD_BUTTON_X, 3, 4}, {PAD_BUTTON_Y, 3, 7}, {PAD_TRIGGER_L, 3, 2}, {PAD_TRIGGER_R, 3, 3}, {PAD_TRIGGER_Z, 4, 0}, {PAD_BUTTON_START, 2, 3}, {PAD_BUTTON_UP, 2, 4}, {PAD_BUTTON_RIGHT, 2, 5}, {PAD_BUTTON_DOWN, 2, 6}, {PAD_BUTTON_LEFT, 2, 7}};
    memset(r, 0, 64); r[0] = 1; for (u32 i = 0; i < sizeof t / sizeof *t; i++) if (q & t[i].b) r[t[i].o] |= 1 << t[i].k; r[6] = 128 + PAD_StickX(0); r[7] = 127 - PAD_StickY(0); r[8] = 128 + PAD_SubStickX(0); r[9] = 127 - PAD_SubStickY(0); return 1;
}
#endif
void manettes_lire(int voulue)
{
    manettes_lues = 1;
    static u32 tenu[N_MANETTES], pris[N_MANETTES]; static int genre[4] = {-1, -1, -1, -1}; static int repete; u32 h[N_MANETTES] = {0}; int la = 0, canal = -1; f32 dr[N_MANETTES][2] = {{0}};
    WPAD_ScanPads();
    for (int i = 0; i < 4; i++) {
        u32 t; if (WPAD_Probe(i, &t) != WPAD_ERR_NONE) { genre[i] = -1; continue; }
        WPADData *d = WPAD_Data(i); if (!d) continue;
        int m = t == WPAD_EXP_NUNCHUK ? M_NUNCHUK : t == WPAD_EXP_CLASSIC ? M_CLASSIQUE : M_WIIMOTE; u32 q = d->btns_h;
#ifdef JOURNAL
        { static u32 v[4], n[4]; if (v[i] != d->btns_h || n[i] != t) SYS_Report("PAD %d type %u exp %d held %08x err %d\n", i, (unsigned)t, (int)d->exp.type, (unsigned)d->btns_h, (int)d->err); v[i] = d->btns_h; n[i] = t; static u32 c; if (++c % 60 == 0) SYS_Report("PAD present %04x stick %d %d of %d..%d\n", (unsigned)d->data_present, d->exp.classic.ljs.pos.x, d->exp.classic.ljs.pos.y, d->exp.classic.ljs.min.x, d->exp.classic.ljs.max.x); }
#endif
        static u8 attendue[4]; int exp = m == M_WIIMOTE || d->exp.type == (int)t; if (exp) attendue[i] = 0; else if (attendue[i] < 60) { attendue[i]++; continue; }   // just plugged in: its sticks are not filled in yet
        int neuve = genre[i] >= 0 && genre[i] != m; genre[i] = m;
        if (m == M_WIIMOTE) q &= 0xFFFF;                  // nothing left from an extension just taken out
        if (m == M_WIIMOTE && (q & AB) == AB) canal = i;
        if (m == M_NUNCHUK && exp) plus_fort(dr[m], axe(&d->exp.nunchuk.js, 0) / 90.f, axe(&d->exp.nunchuk.js, 1) / 90.f);
        if (m == M_NUNCHUK && exp) q |= baton(axe(&d->exp.nunchuk.js, 0), axe(&d->exp.nunchuk.js, 1), 55, tenu[m] >> S(m) & 15) << S(m);
        if (m == M_CLASSIQUE && exp) { q = (q & ~0xFFFFu) | (q & WPAD_BUTTON_HOME ? WPAD_CLASSIC_BUTTON_HOME : 0); q |= baton(axe(&d->exp.classic.ljs, 0), axe(&d->exp.classic.ljs, 1), 55, tenu[m] >> S(m) & 15) << S(m); plus_fort(dr[m], axe(&d->exp.classic.rjs, 0) / 90.f, axe(&d->exp.classic.rjs, 1) / 90.f); }
        h[m] |= q; la |= 1 << m; if (neuve) pris[m] = q;
    }
    u32 p = PAD_ScanPads();
#ifdef DS3_FAUX
    if (dualshock_etat() == DS3_LA) p = 0;
#endif
#ifdef JOURNAL
    { static u32 v, n; if (v != PAD_ButtonsHeld(0) || n != p) SYS_Report("PAD GC present %x held %04x\n", (unsigned)p, (unsigned)PAD_ButtonsHeld(0)); v = PAD_ButtonsHeld(0); n = p; }
#endif
    for (int i = 0; i < 4; i++) if (p >> i & 1) { u32 q = PAD_ButtonsHeld(i) | (u32)baton(PAD_StickX(i), PAD_StickY(i), 40, tenu[M_GAMECUBE] >> 28) << 28; h[M_GAMECUBE] |= q; la |= 1 << M_GAMECUBE; plus_fort(dr[M_GAMECUBE], PAD_SubStickX(i) / 75.f, PAD_SubStickY(i) / 75.f); }
    static u8 sans; if (la >> M_GAMECUBE & 1) { sans = 0; h[M_GAMECUBE] = zs_filtre(h[M_GAMECUBE]); } else if (sans < 12 && ++sans == 12) zs_filtre(0);   // a reading missed in the middle of a press does not make two of it
    { u32 q; f32 g[2], e[2]; if (dualshock_lire(&q, g, e)) { h[M_DUALSHOCK] = q | baton(g[0] * 100, g[1] * 100, 55, tenu[M_DUALSHOCK] >> S(M_DUALSHOCK) & 15) << S(M_DUALSHOCK); la |= 1 << M_DUALSHOCK; plus_fort(dr[M_DUALSHOCK], e[0] * 1.1f, e[1] * 1.1f); } }
#ifdef PERDRE                                             // trial: the controller goes away for a while, at that reading
    { static u32 n; if (++n > PERDRE && n < PERDRE + 180) { la = 0; memset(h, 0, sizeof h); } }
#endif
    if (la) maison_noter(h[M_WIIMOTE] & WPAD_BUTTON_HOME ? M_WIIMOTE : h[M_NUNCHUK] & WPAD_BUTTON_HOME ? M_NUNCHUK : h[M_CLASSIQUE] & WPAD_CLASSIC_BUTTON_HOME ? M_CLASSIQUE : h[M_DUALSHOCK] & WPAD_CLASSIC_BUTTON_HOME ? M_DUALSHOCK : zs_prise ? M_GAMECUBE : -1);
    h[M_WIIMOTE] &= ~WPAD_BUTTON_HOME; h[M_NUNCHUK] &= ~WPAD_BUTTON_HOME; h[M_CLASSIQUE] &= ~WPAD_CLASSIC_BUTTON_HOME; h[M_DUALSHOCK] &= ~WPAD_CLASSIC_BUTTON_HOME; if (rendre) { rendre = 0; if (manette.active != M_GAMECUBE) h[manette.active] |= menus[6].b[manette.active]; }
    // a controller that misses a few readings is still there, with its buttons as they were: otherwise one press would count twice
    static u8 absente[N_MANETTES]; for (int i = 0; i < N_MANETTES; i++) { if (la >> i & 1) absente[i] = 0; else if (manette.branchees >> i & 1 && ++absente[i] < 12) { la |= 1 << i; h[i] = tenu[i]; } }
    int avant = manette.active, m = avant; manette.perdue = 0; static u8 loin[N_MANETTES]; if (manettes_perso == 1) muet = 15u << S(M_NUNCHUK); else muet &= h[M_NUNCHUK];   // still held on the next page: it waits
    if (voulue >= 0 && la >> voulue & 1) m = voulue;      // the one chosen in the settings; if it is not there, any of them so as never to be stuck
    else {
        for (int i = 0; i < N_MANETTES; i++) if ((h[i] & ~tenu[i]) && i != avant) { m = i; break; }
        if (m == avant && manettes_perso == 1) for (int i = 0; i < N_MANETTES; i++) if (!loin[i] && fabsf(dr[i][0]) + fabsf(dr[i][1]) > .5f) m = i;   // a stick that has just been pushed is enough too
        if (!(la >> m & 1) && la) { m = 0; while (!(la >> m & 1)) m++; }
    }
    for (int i = 0; i < N_MANETTES; i++) loin[i] = fabsf(dr[i][0]) + fabsf(dr[i][1]) > .5f;
    if ((manette.branchees >> avant & 1) && !(la >> avant & 1)) manette.perdue = 1;
    if (m != avant) for (int i = 0; i < N_MANETTES; i++) if (i != m) pris[i] = 0;
    manette.active = m; manette.branchees = la; u32 old = m == avant || (h[m] & ~tenu[m]) ? tenu[m] : h[m];
    manette.h = h[m]; manette.b = h[m] & ~old & ~pris[m]; manette.r = old & ~h[m]; const u32 g = pris[m]; pris[m] &= h[m]; memcpy(tenu, h, sizeof tenu);
    u32 d = directions(m, manette.h & ~pris[m]), v = directions(m, old & ~g); manette.dir_h = d; manette.dir_b = d & ~v; manette.dir_r = v & ~d;   // what was already held when the controller was plugged in waits to be let go
    static const u32 lettre[N_MANETTES] = {WPAD_BUTTON_A, WPAD_BUTTON_A, WPAD_CLASSIC_BUTTON_A, PAD_BUTTON_A, WPAD_CLASSIC_BUTTON_A}; int a = (manette.b & lettre[m]) != 0; presser(manette.dir_b, a, manette.b && !manette.dir_b && !a);
    manette.face_b = manette.face_h = manette.face_r = 0; const u32 *c = touches_choisies[m];
    for (int k = 0; k < 4; k++) { u32 q = c[k] | seconde(m, k); if (manette.b & q) manette.face_b |= 1u << k; if (manette.h & q) manette.face_h |= 1u << k; if (manette.r & q && !(manette.h & q)) manette.face_r |= 1u << k; }
    manette.fleche_b = (manette.b & (c[C_FLECHE] | c[C_AUTRE_FLECHE])) != 0;
    u32 pousse = manette.b; int remettre = 0; if (m == M_WIIMOTE && manettes_perso) pousse = accord(manette.b, manette.h, &remettre); else attend = deux = 0;
    if (deux) manette.dir_b = manette.dir_h = manette.dir_r = d = 0; if (!deux || (manette.h & AB) != AB) pencher_fin(); else if (canal >= 0) pencher(canal, WPAD_Data(canal));
    manette.px = manettes_perso != 1 ? 0 : m == M_WIIMOTE ? pente.v[0] : cran(dr[m][0]); manette.py = manettes_perso != 1 ? 0 : m == M_WIIMOTE ? pente.v[1] : cran(dr[m][1]);
    manette.menu = manette.dir_b; repete = d && !manette.dir_b ? repete + pas60 : 0; if (repete >= 12 && repete / 3 != (repete - pas60) / 3) manette.menu |= d;   // as on the PSP: the second step after a fifth of a second, then twenty a second
    for (u32 i = 0; i < sizeof menus / sizeof *menus; i++) if (pousse & menus[i].b[m] && (manettes_perso || menus[i].action != A_REMETTRE)) manette.menu |= menus[i].action;
    if (remettre) manette.menu |= A_REMETTRE;
}
static int icone(int m, u32 b) { for (const Touche *t = touches[m]; t->b; t++) if (t->b & b) return t->t; return -1; }
int touche_de(int m, u32 action)
{
    if (action == (A_HAUT | A_BAS)) return T_VERTICAL;
    if (action == (A_GAUCHE | A_DROITE)) return T_HORIZONTAL;
    if (action == (A_HAUT | A_BAS | A_GAUCHE | A_DROITE)) return T_CROIX;
    if (action < 16) return action == A_HAUT ? T_HAUT : action == A_DROITE ? T_DROITE : action == A_BAS ? T_BAS : T_GAUCHE;
    if (action == A_STICK) return m == M_WIIMOTE ? -1 : m == M_GAMECUBE ? T_GC_C : T_STICK;
    for (u32 i = 0; i < sizeof menus / sizeof *menus; i++) if (menus[i].action == action) return icone(m, menus[i].b[m]);
    return -1;
}
int manette_tenue(u32 action) { for (u32 i = 0; i < sizeof menus / sizeof *menus; i++) if (menus[i].action == action) return (manette.h & menus[i].b[manette.active]) != 0; return 0; }
int touche_note(int m, int k) { return m >= M_CLASSIQUE ? icone(m, touches_choisies[m][k]) : T_HAUT + k; }
int touche_fleche(int m, int k, int i) { return m >= M_CLASSIQUE ? (i ? -1 : icone(m, touches_choisies[m][k])) : icone(m, touches_choisies[m][C_FLECHE + i]); }
int manette_choix(int m, int c) { return m >= M_CLASSIQUE ? c < 4 : c >= 4; }
int manette_changer(int m, int c, u32 b)
{
    b &= ~(15u << S(m)); for (u32 i = 1; i; i <<= 1) if ((b & i) && icone(m, i) >= 0) { b = i; break; } if (!b || icone(m, b) < 0 || !manette_choix(m, c)) return 0;   // one button, with a name; not a direction
    if (b == menus[5].b[m] || b == menus[6].b[m]) return 0;                                      // pause and leave keep theirs
    for (int i = 0; i < N_CHOIX; i++) if (i != c && manette_choix(m, i) && touches_choisies[m][i] == b) { touches_choisies[m][i] = touches_choisies[m][c]; touches_choisies[m][c] = b; return 2; }
    if (m >= M_CLASSIQUE) for (int k = 0; k < 4; k++) if (seconde(m, k) == b) touches_secondes[m - M_CLASSIQUE][k] = 0;
    touches_choisies[m][c] = b; return 1;
}
int touche_seconde(int m, int k) { u32 b = seconde(m, k); return b ? icone(m, b) : -1; }
int manette_seconde(int m, int k, u32 b)
{
    b &= ~(15u << S(m)); int n = 0; for (; n < 32; n++) if (b >> n & 1 && icone(m, 1u << n) >= 0) break;
    if (m < M_CLASSIQUE || n == 32) return 0;
    b = 1u << n; if (b == menus[5].b[m] || b == menus[6].b[m]) return 0;
    u8 *t = touches_secondes[m - M_CLASSIQUE]; for (int i = 0; i < 4; i++) if (touches_choisies[m][i] == b) return 3;
    if (t[k] == n + 1) { t[k] = 0; return 2; }
    for (int i = 0; i < 4; i++) if (t[i] == n + 1) t[i] = 0;
    t[k] = n + 1; return 1;
}
