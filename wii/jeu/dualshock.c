// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// DualShock 3, by its USB cable: from the pads that the console gives through /dev/usb/hid. Nothing here ever waits: each request is sent, and its answer
// comes from an interrupt, which sends the next one. There are two ways to ask, and the IOS decides: « 4 » (IOS 37 to 56) and « 5 » (57 to 59). A question of one
// asked to the other may never be answered, and then the USB drive the game is read from may not answer either: the first question is one that both know.
// Written from the documentation of WiiBrew, from libogc (usb.c, Michael Wiedenbauer, Dave Murphy and tueidj) and from hid-sony.c of Linux for what the pad expects.
#include <string.h>
#include <unistd.h>
#include <gccore.h>
#include <ogc/lwp_watchdog.h>                             // the true time: this goes on behind the HOME menu
#include <ogc/machine/processor.h>
#include <wiiuse/wpad.h>
#include "dualshock.h"
#ifndef DS3_MARQUE                                        // trial: another pad in its place, that the emulator knows how to imitate
#define DS3_MARQUE 0x054C
#define DS3_MODELE 0x0268
#endif
#ifdef JOURNAL
#define DIT(...) SYS_Report("DS3 " __VA_ARGS__)
#else
#define DIT(...) ((void)0)
#endif
enum { V4_LISTE, V4_CONTROLE = 2, V4_ECOUTE, V4_FERME = 7, V4_ANNULE, VERSION_4 = 6, V4 = 0x40001 };
enum { VERSION_5, V5_LISTE, V5_FERME, V5_FICHE, V5_LISTE_VUE = 6, V5_REVEIL = 16, V5_ANNULE, V5_CONTROLE, V5_ECOUTE, V5 = 0x50001 };
// libogc takes this way for itself when the Bluetooth starts (USB_Initialize), does nothing with it here, and only one program may follow the pads that come and go:
// it is told that there is none (-Wl,--wrap=IOS_Open, in the scripts that build the game)
#define CHEMIN "/dev/usb/hid"
s32 __real_IOS_Open(const char *f, u32 m); s32 __wrap_IOS_Open(const char *f, u32 m) { return f && !strcmp(f, CHEMIN) ? -6 : __real_IOS_Open(f, m); }
typedef struct {                                          // what the console reads and writes, in the memory made for that: each on its own 32 bytes
    u8 liste[0x600], corps[0x80], message[64], ecoute[64], rapport[64], annule[32]; ioctlv v[4], w[4];
} Boite;
static Boite *o; static s32 tas = -1;
static struct { s32 fd; int version; volatile int oui, etat, en_cours, arret, pas, ecoute; volatile u32 id; volatile u64 vue, relire; u32 connue; u64 depuis; int essai; } d = {.fd = -1};   // en_cours: requests that have not been answered; pas: where the start of the pad is; ecoute: a report has been asked for; connue: its number before the program was started again; essai: this number is being tried
static volatile u8 vu[10]; static syswd_t reveil = SYS_WD_NULL;
static void parti(s32 r) { if (r < 0) d.en_cours--; }     // refused at once: it will not be answered
#define ENVOI(x) do { u32 n_; _CPU_ISR_Disable(n_); d.en_cours++; parti(x); _CPU_ISR_Restore(n_); } while (0)
#define NUMERO (d.id - (d.version == 4))                  // way 4 counts the pads from 0: here, 0 is « none »
static s32 pas_(s32 r, void *rien);
static s32 entendu(s32 r, void *rien);

// --- a request to the pad itself: genre 0xA1 gives something, 0x21 takes something -------------
static void controle(u8 genre, u8 quoi, u16 valeur, u16 taille)
{
    memset(o->message, 0, 64); const int vient = genre >> 7; u8 *m = o->message; if (!vient) DCFlushRange(o->corps, 0x80); else DCInvalidateRange(o->corps, 0x80);
    if (d.version == 4) {
        *(u32 *)(m + 16) = NUMERO; m[20] = genre; m[21] = quoi; *(u16 *)(m + 22) = valeur; *(u16 *)(m + 26) = taille; *(u32 *)(m + 28) = MEM_VIRTUAL_TO_PHYSICAL(o->corps);
        ENVOI(IOS_IoctlAsync(d.fd, V4_CONTROLE, m, 32, NULL, 0, pas_, NULL)); return;
    }
    *(u32 *)m = d.id; m[8] = genre; m[9] = quoi; *(u16 *)(m + 10) = valeur; *(u16 *)(m + 14) = taille; *(u32 *)(m + 16) = (u32)o->corps;
    o->v[0].data = m; o->v[0].len = 64; o->v[1].data = o->corps; o->v[1].len = taille; ENVOI(IOS_IoctlvAsync(d.fd, V5_CONTROLE, 2 - vient, vient, o->v, pas_, NULL));
}
static void ecouter(void)                                 // its next report
{
    if (d.arret || d.ecoute || !d.id) return; d.ecoute = 1; u8 *m = o->ecoute; memset(m, 0, 64);
    if (d.version == 4) {
        *(u32 *)(m + 16) = NUMERO; *(u32 *)(m + 20) = 0x81; *(u32 *)(m + 24) = 64; *(u32 *)(m + 28) = MEM_VIRTUAL_TO_PHYSICAL(o->rapport); DCInvalidateRange(o->rapport, 64);
        ENVOI(IOS_IoctlAsync(d.fd, V4_ECOUTE, m, 32, NULL, 0, entendu, NULL)); return;
    }
    *(u32 *)m = d.id; o->w[0].data = m; o->w[0].len = 64; o->w[1].data = o->rapport; o->w[1].len = 64; ENVOI(IOS_IoctlvAsync(d.fd, V5_ECOUTE, 1, 1, o->w, entendu, NULL));
}
static void encore(syswd_t quoi, void *rien) { ecouter(); }
static s32 entendu(s32 r, void *rien)
{
    d.en_cours--; d.ecoute = 0; if (d.arret) return 0;
    if (r < 0) { DIT("no report: %d\n", (int)r); d.relire = gettime() + millisecs_to_ticks(500); return 0; }   // unplugged, most of the time: dualshock_lire asks again if it is still in the list
    const u8 *q = o->rapport; if (d.version == 4) DCInvalidateRange(o->rapport, 64);
#ifdef DS3_FAUX
    { extern int ds3_faux(u8 *); static u8 f[64]; if (ds3_faux(f)) q = f; }
#endif
    if (r >= 10 && q[0] == 1 && (q[6] | q[7] | q[8] | q[9])) { for (int i = 0; i < 10; i++) vu[i] = q[i]; d.vue = gettime(); if (d.etat != DS3_LA) DIT("there\n"); d.etat = DS3_LA; }   // just plugged in, its sticks are still at 0
    struct timespec t = {0, 3000000}; SYS_SetAlarm(reveil, &t, encore, NULL); return 0;     // it could speak a thousand times a second: one report every three or four milliseconds is enough
}
static s32 pas_(s32 r, void *rien)                        // the start of the pad, one request after the other. It may refuse some of them: not all these pads are the same
{
    d.en_cours--; if (d.arret || !d.id) return 0; DIT("start %d: %d\n", d.pas, (int)r); u32 *m = (u32 *)o->message;
    if (d.essai && d.pas == 2) { d.essai = 0; const u16 *f = (const u16 *)(o->corps + 44); if (r < 0 || f[0] != DS3_MARQUE || f[1] != DS3_MODELE) { DIT("no longer it: %04x %04x\n", f[0], f[1]); d.id = 0; d.etat = DS3_CHERCHE; return 0; } }   // its descriptors say what this number is now
    switch (d.pas++) {
    case 0: memset(m, 0, 32); m[0] = d.id; m[2] = 1; ENVOI(IOS_IoctlAsync(d.fd, V5_REVEIL, m, 32, NULL, 0, pas_, NULL)); break;
    case 1: memset(m, 0, 32); m[0] = d.id; ENVOI(IOS_IoctlAsync(d.fd, V5_FICHE, m, 32, o->corps, 0x60, pas_, NULL)); break;     // way 5 wants its descriptors to have been read
    case 2: controle(0xA1, 1, 0x03F2, 17); break;         // from then on it speaks
    case 3: controle(0xA1, 1, 0x03F5, 8); break;          // some copies wait for this one too
    case 4: { static const u8 l[5] = {0xFF, 0x27, 0x10, 0x00, 0x32}; memset(o->corps, 0, 0x80); o->corps[1] = o->corps[3] = 0xFF; o->corps[9] = 2; for (int i = 0; i < 4; i++) memcpy(o->corps + 10 + 5 * i, l, 5); controle(0x21, 9, 0x0201, 48); break; }   // its first light, and no vibration
    default: ecouter();
    }
    return 0;
}

// --- which pads are there ------------------------------------------------------------------------
static s32 liste_vue(s32 r, void *rien);
static void demander_liste(void) { if (d.version == 4) ENVOI(IOS_IoctlAsync(d.fd, V4_LISTE, NULL, 0, o->liste, 0x600, liste_vue, NULL)); else ENVOI(IOS_IoctlAsync(d.fd, V5_LISTE, NULL, 0, o->liste, 0x180, liste_vue, NULL)); }
static u32 chercher(s32 n, int *la)                       // -> its number, la = 1 if there is one. The console answers when something has been plugged in or out, the first time at once
{
    *la = 0;
    if (d.version == 4) for (int p = 0; p + 20 <= 0x600; ) { const u32 *e = (const u32 *)(o->liste + p); if (e[0] == 0xFFFFFFFF || e[0] < 20 || p + e[0] > 0x600) break; if (*(const u16 *)(o->liste + p + 16) == DS3_MARQUE && *(const u16 *)(o->liste + p + 18) == DS3_MODELE) { *la = 1; return e[1]; } p += (e[0] + 3) & ~3u; }
    else for (int i = 0; i < n && i < 32; i++) { const u8 *e = o->liste + 12 * i; if (*(const u16 *)(e + 4) == DS3_MARQUE && *(const u16 *)(e + 6) == DS3_MODELE) { *la = 1; return *(const u32 *)e; } }
    return 0;
}
static void suivre(s32 n)
{
    int la; const u32 id = chercher(n, &la) + (d.version == 4); DIT("list: %d, pad %d\n", (int)n, la);
    if (!la) { d.id = 0; d.etat = DS3_CHERCHE; return; }
    if (d.id == id) return; d.id = id; d.etat = DS3_REVEIL; d.pas = d.version == 4 ? 2 : 0; d.en_cours++; pas_(0, NULL);
}
static s32 liste_retenue(s32 r, void *rien) { d.en_cours--; if (!d.arret && r >= 0) demander_liste(); return 0; }
static s32 liste_vue(s32 r, void *rien)
{
    d.en_cours--; if (d.arret) return 0; if (r < 0) { DIT("list refused: %d\n", (int)r); d.etat = DS3_SANS; return 0; }
    suivre(r); if (d.version == 4) demander_liste(); else ENVOI(IOS_IoctlAsync(d.fd, V5_LISTE_VUE, NULL, 0, NULL, 0, liste_retenue, NULL)); return 0;
}

// --- does this IOS know pads, and how --------------------------------------------------------------
static s32 fermee(s32 r, void *rien) { d.en_cours--; return 0; }
static void sans(void) { d.etat = DS3_SANS; ENVOI(IOS_CloseAsync(d.fd, fermee, NULL)); d.fd = -1; }
static s32 est_5(s32 r, void *rien) { d.en_cours--; if (d.arret) return 0; const u32 v = *(const u32 *)o->corps; DIT("way 5: %d %x\n", (int)r, (unsigned)v); if (r || v != V5) { sans(); return 0; } d.version = 5; d.etat = DS3_CHERCHE; demander_liste(); return 0; }
static s32 est_4(s32 r, void *rien) { d.en_cours--; if (d.arret) return 0; DIT("way 4: %x\n", (unsigned)r); if (r == V4) { d.version = 4; d.etat = DS3_CHERCHE; demander_liste(); } else ENVOI(IOS_IoctlAsync(d.fd, VERSION_5, NULL, 0, o->corps, 0x20, est_5, NULL)); return 0; }
static s32 ouverte(s32 r, void *rien) { d.en_cours--; DIT("open: %d\n", (int)r); if (r < 0) { d.etat = DS3_SANS; return 0; } d.fd = r; if (!d.arret) ENVOI(IOS_IoctlAsync(r, VERSION_4, NULL, 0, NULL, 0, est_4, NULL)); return 0; }

void dualshock_regler(int oui)
{
    if (!!oui == d.oui) return; d.oui = !!oui; if (!oui) { dualshock_fin(); return; }
    static const char chemin[] ATTRIBUTE_ALIGN(32) = CHEMIN; if (tas < 0) tas = iosCreateHeap(sizeof *o + 256); if (tas >= 0 && !o) o = iosAlloc(tas, sizeof *o); if (reveil == SYS_WD_NULL) SYS_CreateAlarm(&reveil);
    if (!o || d.en_cours || d.fd >= 0) { d.etat = DS3_SANS; return; }      // something of the last time has never been answered: not asked again before the console is started again
    d.arret = d.pas = d.ecoute = d.essai = 0; d.id = 0; d.depuis = gettime(); d.vue = d.relire = 0; d.etat = DS3_CHERCHE; ENVOI(IOS_OpenAsync(chemin, 0, ouverte, NULL)); if (!d.en_cours) d.etat = DS3_SANS;
}
int dualshock_etat(void) { return d.oui ? d.etat : DS3_ETEINTE; }
static f32 axe(int v) { v -= 128; return v > 0 ? v / 127.f : v / 128.f; }
int dualshock_lire(u32 *b, f32 *g, f32 *dr)
{
    if (!d.oui || d.arret) return 0; const u64 la = gettime(); u32 n;
    if (d.connue && d.etat == DS3_CHERCHE && ticks_to_millisecs(la - d.depuis) > 1000) { _CPU_ISR_Disable(n); if (d.version == 5 && !d.id) { d.id = d.connue; d.essai = 1; d.pas = 0; d.etat = DS3_REVEIL; d.en_cours++; pas_(0, NULL); } d.connue = 0; _CPU_ISR_Restore(n); }
    _CPU_ISR_Disable(n); u8 r[10]; for (int i = 0; i < 10; i++) r[i] = vu[i]; const u64 vue = d.vue; const int redemander = d.relire && la > d.relire && d.id && !d.ecoute; if (redemander) { d.relire = 0; ecouter(); } _CPU_ISR_Restore(n);
    if (!d.id || d.etat != DS3_LA || !vue) return 0;
    if (la > vue && ticks_to_millisecs(la - vue) > 700) { d.etat = DS3_REVEIL; return 0; }          // it speaks all the time, even when nothing changes
    static const u32 t[17] = {WPAD_CLASSIC_BUTTON_MINUS, 0, 0, WPAD_CLASSIC_BUTTON_PLUS, WPAD_CLASSIC_BUTTON_UP, WPAD_CLASSIC_BUTTON_RIGHT, WPAD_CLASSIC_BUTTON_DOWN, WPAD_CLASSIC_BUTTON_LEFT,
        WPAD_CLASSIC_BUTTON_ZL, WPAD_CLASSIC_BUTTON_ZR, WPAD_CLASSIC_BUTTON_FULL_L, WPAD_CLASSIC_BUTTON_FULL_R, WPAD_CLASSIC_BUTTON_X, WPAD_CLASSIC_BUTTON_A, WPAD_CLASSIC_BUTTON_B, WPAD_CLASSIC_BUTTON_Y, WPAD_CLASSIC_BUTTON_HOME};   // SELECT L3 R3 START, the pad, L2 R2 L1 R1, triangle circle cross square, PS
    const u32 q = r[2] | r[3] << 8 | (r[4] & 1) << 16; *b = 0; for (int i = 0; i < 17; i++) if (q >> i & 1) *b |= t[i];
    g[0] = axe(r[6]); g[1] = -axe(r[7]); dr[0] = axe(r[8]); dr[1] = -axe(r[9]); return 1;
}
static int attendre(int ms) { const u64 t = gettime(); while (d.en_cours > 0 && ticks_to_millisecs(gettime() - t) < ms) usleep(1000); return d.en_cours <= 0; }
void dualshock_connue(u32 n) { d.connue = n; }
u32 dualshock_fin(void)
{
    if (d.arret || !o) return 0; d.arret = 1; if (reveil != SYS_WD_NULL) SYS_CancelAlarm(reveil); if (d.fd < 0) { attendre(300); return 0; }
    const u32 id = d.id, dire = d.version == 5 ? id : 0; d.id = 0; u32 *m = (u32 *)o->annule; memset(m, 0, 32);
    if (d.version == 4) { if (d.ecoute) { m[0] = id - 1; ((u8 *)m)[4] = 0x81; ENVOI(IOS_IoctlAsync(d.fd, V4_ANNULE, m, 8, NULL, 0, fermee, NULL)); } ENVOI(IOS_IoctlAsync(d.fd, V4_FERME, NULL, 0, NULL, 0, fermee, NULL)); }
    else if (d.version == 5) { if (d.ecoute) { m[0] = id; ((u8 *)m)[8] = 1; ENVOI(IOS_IoctlAsync(d.fd, V5_ANNULE, m, 32, NULL, 0, fermee, NULL)); } ENVOI(IOS_IoctlAsync(d.fd, V5_FERME, NULL, 0, NULL, 0, fermee, NULL)); }
    const int fini = attendre(500); DIT("closed, all answered: %d\n", fini); (void)fini; if (d.fd >= 0) { ENVOI(IOS_CloseAsync(d.fd, fermee, NULL)); d.fd = -1; attendre(300); } d.version = 0; return dire;
}
