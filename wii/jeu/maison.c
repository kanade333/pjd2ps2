// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The HOME menu. Nothing in it comes from a game nor from the console: it is drawn with flat shapes, in the colours of PrimaPort, and its four sounds were made for it.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <gccore.h>
#include <asndlib.h>
#include <wiiuse/wpad.h>
#include "garde.h"
#include "temps.h"
#include "ecran.h"
#include "manettes.h"
#include "disque.h"
#include "musique.h"
#include "sauvegarde.h"
#include "dualshock.h"
#include "jeu.h"
#include "maison.h"
u64 maison_depuis, maison_passe; int maison_titre;
static f32 depuis(u64 d) { return ticks_to_microsecs(heure_vraie() - d) * 1e-6f; }
static f32 borne(f32 t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
static f32 montee(f32 t) { t = 1 - borne(t); return 1 - t * t * t; }   // quick at first, then it settles

// --- its sounds, made for it (outils/sons_maison.py): ordinary .wav files, 48 kHz, 16 bits, their samples from byte 64 on ----------
static u8 ouvrir_[] ATTRIBUTE_ALIGN(32) = {
#embed "sons/ouvrir.wav"
};
static u8 fermer_[] ATTRIBUTE_ALIGN(32) = {
#embed "sons/fermer.wav"
};
static u8 bouger_[] ATTRIBUTE_ALIGN(32) = {
#embed "sons/bouger.wav"
};
static u8 choisir_[] ATTRIBUTE_ALIGN(32) = {
#embed "sons/choisir.wav"
};
enum { S_VIENT, S_PART, S_BOUGE, S_OUI, N_SONS_MAISON };
static struct { u8 *s; u32 t; int voies; s32 voix; u64 fin; } sons_[N_SONS_MAISON] = {{ouvrir_, sizeof ouvrir_}, {fermer_, sizeof fermer_}, {bouger_, sizeof bouger_}, {choisir_, sizeof choisir_}};
static int son_pret;
void maison_debut(void)
{
    for (int i = 0; i < N_SONS_MAISON; i++) { u8 *s = sons_[i].s; sons_[i].voies = s[22]; sons_[i].s = s += 64; sons_[i].t -= 64; for (u32 k = 0; k < sons_[i].t; k += 2) { const u8 a = s[k]; s[k] = s[k + 1]; s[k + 1] = a; } DCFlushRange(s, sons_[i].t); }   // the console wants the high byte first
    son_pret = 1;
}
static int sonne(int n) { return sons_[n].fin > heure_vraie(); }
static int force(void) { return V_BRUITS * 2 > 255 ? 255 : V_BRUITS * 2; }
static void baisser(int n, f32 a) { if (sonne(n)) ASND_ChangeVolumeVoice(sons_[n].voix, force() * a, force() * a); }
static void taire(int n) { if (sonne(n)) ASND_StopVoice(sons_[n].voix); sons_[n].fin = 0; }   // once the menu is closed, a button of the game may have taken this voice: its sound is short
static void sonner(int n)                                // on a voice that nobody uses: the ones of the game are only held
{
    const s32 v = ASND_GetFirstUnusedVoice(); const int f = force(); if (v <= 0 || f <= 0 || ASND_SetVoice(v, sons_[n].voies == 2 ? VOICE_STEREO_16BIT : VOICE_MONO_16BIT, 48000, 0, sons_[n].s, sons_[n].t, f, f, NULL) != SND_OK) return;
    sons_[n].voix = v; sons_[n].fin = heure_vraie() + microsecs_to_ticks((u64)sons_[n].t * 1000 / (96 * sons_[n].voies));
}

// --- its shapes -----------------------------------------------------------------------------------------------------------------
enum { CLAIR = (int)0xF0F9F9FF, DOUX = (int)0xA9BCBEFF, LAMPE = 0x39C5BBFF, ROSE = (int)0xFF4F9AFF, ROUGE = (int)0xFF8A80FF, FILET = (int)0xB0F0EA5A, ENCRE = 0x022220FF };
static f32 clair_ = 1; static void clarte(f32 a) { clair_ = borne(a); opacite(clair_); }   // of everything that is drawn next
static u32 voir(u32 c, f32 a) { return (c & ~255u) | (u32)((c & 255) * borne(a) + .5f); }
static u32 melange(u32 c, u32 d, f32 t) { u32 r = 0; for (int s = 0; s < 32; s += 8) { const f32 p = c >> s & 255, q = d >> s & 255; r |= (u32)(p + (q - p) * t + .5f) << s; } return r; }
static void point(f32 x, f32 y, u32 c) { GX_Position2f32(x, y); GX_Color1u32(voir(c, clair_)); GX_TexCoord2f32(0, 0); }
static void degrade(f32 x, f32 y, f32 l, f32 h, u32 haut, u32 bas) { GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR); GX_Begin(GX_QUADS, GX_VTXFMT0, 4); point(x, y, haut); point(x + l, y, haut); point(x + l, y + h, bas); point(x, y + h, bas); GX_End(); }
static void rond(f32 x, f32 y, f32 r, u32 c)             // a light, nothing left of it at its edge
{
    GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    for (int k = 0; k < 2; k++) { GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT0, 2 * 33); for (int i = 0; i <= 32; i++) { const f32 a = i * .19634954f, s = sinf(a), z = cosf(a), p = k ? .45f : 0, q = k ? 1 : .45f; point(x + s * r * p, y + z * r * p, voir(c, k ? .4f : 1)); point(x + s * r * q, y + z * r * q, voir(c, k ? 0 : .4f)); } GX_End(); }
}
enum { ARRONDI = 36 };                                       // points around a plate, nine for each corner
typedef struct { f32 x, y, l, h, r; u32 haut, bas; f32 p[ARRONDI][4]; } Plaque;   // p: the middle of its corner, then outwards
static void tailler(Plaque *p, f32 x, f32 y, f32 l, f32 h, f32 r, u32 haut, u32 bas)
{
    *p = (Plaque){x, y, l, h, r, haut, bas}; for (int i = 0; i < ARRONDI; i++) { const int c = i / 9; const f32 a = (c + i % 9 / 8.f) * 1.5707963f; p->p[i][0] = x + (c == 1 || c == 2 ? l - r : r); p->p[i][1] = y + (c > 1 ? h - r : r); p->p[i][2] = -cosf(a); p->p[i][3] = -sinf(a); }
}
static u32 teinte(const Plaque *p, f32 y, f32 a) { return voir(melange(p->haut, p->bas, borne((y - p->y) / p->h)), a); }
static void suivre(const Plaque *p, f32 d, f32 a, f32 e, f32 b)   // a strip along its edge, from d to e outwards; how much of it is seen on both sides
{
    GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT0, 2 * (ARRONDI + 1));
    for (int i = 0; i <= ARRONDI; i++) { const f32 *q = p->p[i % ARRONDI], u = q[1] + q[3] * (p->r + d), v = q[1] + q[3] * (p->r + e); point(q[0] + q[2] * (p->r + d), u, teinte(p, u, a)); point(q[0] + q[2] * (p->r + e), v, teinte(p, v, b)); }
    GX_End();
}
static void plaque(f32 x, f32 y, f32 l, f32 h, f32 r, u32 haut, u32 bas, u32 bord)   // its colour goes from the top one to the bottom one; its edges are smooth
{
    Plaque p; tailler(&p, x, y, l, h, r, haut, bas); GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GX_Begin(GX_TRIANGLEFAN, GX_VTXFMT0, ARRONDI + 2); point(x + l / 2, y + h / 2, teinte(&p, y + h / 2, 1)); for (int i = 0; i <= ARRONDI; i++) { const f32 *q = p.p[i % ARRONDI], v = q[1] + q[3] * (r - .4f); point(q[0] + q[2] * (r - .4f), v, teinte(&p, v, 1)); } GX_End();
    suivre(&p, -.4f, 1, .4f, 0); if (bord & 255) { p.haut = p.bas = bord; suivre(&p, -1.3f, 0, -.8f, 1); suivre(&p, -.8f, 1, -.1f, 1); suivre(&p, -.1f, 1, .5f, 0); }
}
static void lueur(f32 x, f32 y, f32 l, f32 h, f32 r, f32 large, u32 c) { Plaque p; tailler(&p, x, y, l, h, r, c, c); GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR); suivre(&p, -.5f, 1, large * .35f, .42f); suivre(&p, large * .35f, .42f, large, 0); }
static void bouton(f32 x, f32 y, f32 l, f32 h, f32 v, f32 bat, const char *nom)   // x, y: its middle; v: how much it is the chosen one; bat: how strong its light is
{
    x -= l / 2; y -= h / 2; if (v > 0) lueur(x, y, l, h, h / 2, 15, voir(LAMPE, v * (.34f + .16f * bat)));
    plaque(x, y, l, h, h / 2, melange(0x35525AE6, 0x60DED4FF, v), melange(0x16252AE6, 0x26ACA3FF, v), melange(0xB0F0EA5A, 0xE0FFFCB4, v)); ecrire(1, x + l / 2, y + h / 2, 0, 1, melange(CLAIR, ENCRE, v), "%s", nom);
}
static int charge(int i)                                  // what is left in the batteries of a Wii Remote, in four parts, as the console itself shows it: what the remote sends could go up to 255, but the four parts are full from 85 on
{
    static const u8 de[4] = {3, 51, 68, 85}; const int v = WPAD_BatteryLevel(i); int n = 0; while (n < 4 && v >= de[n]) n++; return n > 1 && WPAD_IsBatteryCritical(i) ? 1 : n;
}
static void pile(int i, f32 x, f32 y)                     // a Wii Remote: its number and its batteries
{
    u32 t; const int la = WPAD_Probe(i, &t) == WPAD_ERR_NONE, n = la ? charge(i) : 0;
#ifdef JOURNAL
    static int dit[4]; const int v = la ? WPAD_BatteryLevel(i) + 1 : 0; if (v != dit[i]) { dit[i] = v; SYS_Report("JEU batteries of %d: %d, %d parts\n", i + 1, v - 1, n); }
#endif
    plaque(x - 9, y - 9, 18, 18, 9, la ? 0x60DED4FF : 0x384447FF, la ? 0x26ACA3FF : 0x283235FF, 0); ecrire(0, x, y, 11, 1, la ? ENCRE : (int)0x96A8AAFF, "%d", i + 1);
    const u32 c = la ? DOUX : 0x566468FF; plaque(x + 17, y - 7.5f, 37, 15, 3.5f, 0x0B1214FF, 0x0B1214FF, c); plaque(x + 54.5f, y - 3, 2.6f, 6, 1.2f, c, c, 0);
    for (int k = 0; k < n; k++) plaque(x + 20 + k * 8, y - 4.6f, 6.6f, 9.2f, 1, n == 1 ? ROUGE : 0x60DED4FF, n == 1 ? 0xE0584EFF : 0x26ACA3FF, 0);
}
static int vise_, sur_fermer; static f32 bord_fermer = 400;   // a Wii Remote points at the screen; it points at the word « Close »; the left edge of that word
static f32 signe(f32 x, f32 y, u32 action, const char *nom, u32 c)   // right edge on x -> its left edge
{
    ombre_texte = 0; const f32 l = ecrire(0, x, y, 11, 2, c, "%s", nom); touche(vise_ && action == A_OK && manette.active == M_WIIMOTE ? T_W_A : touche_de(manette.active, action), x - l - 12, y, 17); return x - l - 22;   // pointed at the screen, a Wii Remote is no longer held sideways
}
// The leek: what the Wii Remotes point with. It comes from the game of each person, drawn from its own model when their disc is made (pointeur.py). For the controllers that point at nothing, it rests on the chosen button.
enum { REPOS = 4 };
static struct { f32 x, y, angle, la; int sous; } leek[REPOS + 1]; static f32 tape;   // sous: what is under it; tape: it has just knocked
static void poireau_poser(f32 x, f32 y, f32 angle, f32 a, int numero)   // the end of its leaves on x, y
{
    angle -= .3f * sinf(3.1415927f * tape); const f32 k = 49 / 96.f, u = (48 - 8.5f) * k, v = (48 - 7.3f) * k, s = sinf(angle), c = cosf(angle); x += u * c - v * s; y += u * s + v * c;
    clarte(a); poser_tourne(&poireau, 0, 0, 96, 96, x + 1.4f, y + 2.2f, 49, 49, angle, 0x00000078); poser_tourne(&poireau, 0, 0, 96, 96, x, y, 49, 49, angle, 0xFFFFFFFF);
    if (numero) { x += 1.05f * (u * c - v * s); y += 1.05f * (u * s + v * c); plaque(x - 7, y - 7, 14, 14, 7, 0x60DED4FF, 0x26ACA3FF, 0); ecrire(0, x, y, 9, 1, ENCRE, "%d", numero); }
}
static f32 colonne(int n) { return n > 2 ? 149 : 192; }     // from a button to the next one, when there are n of them
static int dessous(f32 x, f32 y, int demande, int n)       // the button that is there; 8 the word « Close », -1 nothing
{
    if (y < 42) return x > bord_fermer ? 8 : -1; const f32 p = demande ? 148 : colonne(n), l = demande ? 128 : p - (n > 2 ? 9 : 24), h = demande ? 44 : 52, m = demande ? 156 : 134; if (demande) n = 2;
    for (int i = 0; i < n; i++) if (fabsf(x - 240 - (i - (n - 1) * .5f) * p) <= l / 2 && fabsf(y - m) <= h / 2) return i; return -1;
}
static void fond_maison(f32 o)                            // the picture of the game, dark, and the two bands; o: how much of it all is there
{
    clarte(1); a_plat(); photo_poser(); clarte(o); degrade(0, 0, 480, 272, 0x0F181BC8, 0x06090ADC); rond(470, 0, 250, 0x39C5BB4A);
    f32 y = -46 * (1 - o); degrade(0, y, 480, 42, 0x141C1FFA, 0x0B1113FA); rectangle(0, y + 42, 480, .8f, FILET); ombre_texte = 0; const f32 l = ecrire(1, 28, y + 22, 0, 0, CLAIR, "HOME Menu"); rectangle(28, y + 39.6f, l, 2.8f, ROSE);
    bord_fermer = signe(452, y + 22, A_QUITTER, "Close", sur_fermer ? CLAIR : DOUX); signe(bord_fermer - 10, y + 22, A_OK, "Choose", DOUX); if (sur_fermer) rectangle(bord_fermer + 2, y + 32, 450 - bord_fermer, 1.4f, LAMPE);
    y = 272 - 48 + 52 * (1 - o); degrade(0, y, 480, 48, 0x0B1113FA, 0x06090AFA); rectangle(0, y - .8f, 480, .8f, FILET); for (int i = 0; i < 4; i++) pile(i, 57 + i * 108, y + 22);
}

// --- back to the title: as « Reset » does in the games of this console, the program is read again from the disc and starts from its beginning. Nothing is left of the pages that were open ---
u32 maison_reprise[4] __attribute__((section(".data"))) = {0x484F4D45, 0, 0, 0};
extern u32 maison_talon[], maison_talon_fin[];            // puts each piece in its place, then goes there. Works from a copy of itself, as its own place is one of those it writes on
__asm__(".text\n.balign 32\n.globl maison_talon\nmaison_talon:\n"
    "1: lwz 5,0(3)\nlwz 6,4(3)\nlwz 7,8(3)\naddi 3,3,12\ncmpwi 7,0\nbeq 3f\nmtctr 7\n"
    "2: lwz 8,0(5)\nlwz 9,4(5)\nlwz 10,8(5)\nlwz 11,12(5)\nstw 8,0(6)\nstw 9,4(6)\nstw 10,8(6)\nstw 11,12(6)\nlwz 8,16(5)\nlwz 9,20(5)\nlwz 10,24(5)\nlwz 11,28(5)\nstw 8,16(6)\nstw 9,20(6)\nstw 10,24(6)\nstw 11,28(6)\n"
    "dcbst 0,6\nsync\nicbi 0,6\naddi 5,5,32\naddi 6,6,32\nbdnz 2b\nb 1b\n"
    "3: sync\nisync\nmtctr 4\nbctr\n.globl maison_talon_fin\nmaison_talon_fin:\n");
static int lire(void *ou, u32 taille, u64 de)              // without the page behind it
{
    static Demande d ATTRIBUTE_ALIGN(32); for (int i = 0; i < 6; i++) { disque_demander(&d, ou, taille, de); disque_attendre(&d); if (disque_venu(&d) > 0) return 0; } return -1;
}
static int recommencer(void)                               // comes back only if it cannot be done
{
    static u32 t[8] ATTRIBUTE_ALIGN(32), e[64] ATTRIBUTE_ALIGN(32), liste[19 * 3], code[64] ATTRIBUTE_ALIGN(32); const u32 lc = (u32)maison_talon_fin - (u32)maison_talon;
    if (disque_ouvrir() < 0 || lire(t, 32, 0x420)) return -1; const u64 ou = (u64)t[0] << 2; if (!ou || lire(e, 256, ou) || lc > sizeof code) return -2;   // e: where each piece is in the file, where it goes, how long it is
    u32 fin = 0; for (int i = 0; i < 18; i++) if (e[36 + i] && e[i] + e[36 + i] > fin) fin = e[i] + e[36 + i];
    if (fin < 256 || fin > 8 << 20) return -3; fin = (fin + 31) & ~31u; u8 *p = memalign(32, fin); if (!p) return -4;
    for (u32 i = 0, k; i < fin; i += k) { k = fin - i < 1 << 18 ? fin - i : 1 << 18; if (lire(p + i, k, ou + i)) { free(p); return -5; } }
    int n = 0; memset(liste, 0, sizeof liste); u32 *mot = NULL;
    for (int i = 0; i < 18; i++) if (e[36 + i]) {
        const u32 a = e[18 + i], b = a + e[36 + i], r = (u32)maison_reprise - a; if (a & 3 || a < 0x80003000 || (b > (u32)p && a < (u32)p + fin) || (b > (u32)code && a < (u32)code + sizeof code) || (b > (u32)liste && a < (u32)liste + sizeof liste)) { free(p); return -6; }
        if (r + 16 <= e[36 + i] && *(u32 *)(p + e[i] + r) == maison_reprise[0]) { mot = (u32 *)(p + e[i] + r); mot[1] = 1; }
        liste[n++] = (u32)p + e[i]; liste[n++] = a; liste[n++] = (e[36 + i] + 31) >> 5;
    }
    DIRE("starts again: %d pieces, %u bytes, at %08x\n", n / 3, (unsigned)fin, (unsigned)e[56]); memcpy(code, maison_talon, lc); DCFlushRange(code, sizeof code); ICInvalidateRange(code, sizeof code);
    sauvegarde_ecrire(); sauvegarde_attendre(); garde_proteger(sauvegarde_la); VIDEO_SetBlack(true); VIDEO_Flush(); VIDEO_WaitVSync(); ASND_Pause(1); ASND_End(); GX_DrawDone(); const u32 pad = dualshock_fin(); if (mot) mot[2] = pad; disque_fermer(); for (int i = 0; i < 4; i++) WPAD_Disconnect(i);   // the Wii Remotes go off, and come back at once with any of their buttons
    SYS_ResetSystem(SYS_SHUTDOWN, 0, 0); IRQ_Disable(); ((void (*)(u32 *, u32))code)(liste, e[56]); return -7;
}

// --- the menu ---------------------------------------------------------------------------------------------------------------------
int maison_prete(void) { return police.l > 0 && touches_img.l > 0 && son_pret; }
enum { F_WII, F_PAGE, F_TITRE };
#define SON_FINI 1.6f                                         // the console or the title waits that long at most for the end of the last sound
int editeur_a_sauver(void);
void maison_ouvrir(void)
{
    static int dedans; if (dedans) return; dedans = 1; DIRE("page HOME\n");
    maison_depuis = heure_vraie(); for (int i = 0; i < N_SONS_MAISON; i++) taire(i); u32 voix = 0; for (int v = 0; v < 16; v++) if (ASND_StatusVoice(v) == SND_WORKING) { ASND_PauseVoice(v, 1); voix |= 1u << v; }
    const int avant = manette.active, perso = manettes_perso, ombre = ombre_texte; const char *p = avant != M_GAMECUBE ? aide_de(A_QUITTER) : NULL; char page_[28] = ""; if (p) snprintf(page_, sizeof page_, "%s", p);   // what the button did on that page: the game of the PSP has more buttons there than a Wii Remote
    const char *const nom[3] = {"Wii Menu", page_, "Title Screen"}; int quoi[3] = {F_WII, F_TITRE, F_TITRE}, n = 2; if (p) { quoi[1] = F_PAGE; n = 3; }
    manettes_perso = 0; if (manette.maison > 0 && manette.maison <= N_MANETTES) manette.active = manette.maison - 1; manette.maison = 0; for (int i = 0; i < 4; i++) { u32 t; if (WPAD_Probe(i, &t) == WPAD_ERR_NONE) WPAD_PadStatus(i); }   // how the batteries are now
    manettes_viser(1); memset(leek, 0, sizeof leek); tape = 0; vise_ = 0; for (int i = 0; i < 4; i++) leek[i].sous = -2;
    int c = p ? 1 : 0, demande = -1, question = F_WII, avant_c = 0, faire = -1, rendre = 0; f32 vif[3] = {0, 0, 0}, q = 0, oui = 1; u64 d = heure_vraie(), fin = 0, noir = 0, image = d, change = d; const char *dit = NULL; vif[c] = 1; sonner(S_VIENT);
    for (;;) {
        manettes_lire(-1); u32 m = manette.menu, dir = manette.dir_b;
        if (manette.active == M_WIIMOTE) { if (m & A_AUTRE) m |= A_OK; if (m & A_EDITER) m |= A_RETOUR; if (vise_) dir = (dir & A_HAUT ? A_DROITE : 0) | (dir & A_BAS ? A_GAUCHE : 0); else { if (dir & A_HAUT) dir |= A_DROITE; if (dir & A_BAS) dir |= A_GAUCHE; } }   // held upright, as one holds it to press HOME: A, B and the Control Pad do what they do there
         const f32 s = depuis(d), pas = borne(depuis(image) * 9); image = heure_vraie(); const f32 o = fin ? 1 - montee(depuis(fin) / .17f) : montee(s / .28f); if (fin) baisser(S_VIENT, o); if (fin && o <= 0) break;
        const int libre = !fin && !noir && s > .1f, vu = c; int ferme = 0; vise_ = sur_fermer = 0;
        for (int i = 0; i < 4; i++) {                      // what a leek comes on becomes the chosen one
            const Visee w = manette_visee(i); const int z = w.la ? dessous(w.x, w.y, demande >= 0, n) : -1; if (w.la) { leek[i].x = w.x; leek[i].y = w.y; leek[i].angle = w.angle; vise_++; } leek[i].la += (w.la - leek[i].la) * borne(pas * 1.5f);
            if (z == 8) sur_fermer = 1; else if (libre && z >= 0 && (z != leek[i].sous || w.a)) c = z; if (w.a && z == 8) ferme = 1; else if (w.a && z >= 0) m |= A_OK; leek[i].sous = z;
        }
        if (depuis(change) < .25f) m &= ~A_OK;              // pressed twice at once: the question has not been read
        if (libre) {
            const int k = demande < 0 ? n : 2; if (dir & A_GAUCHE && c > 0) c--; if (dir & A_DROITE && c < k - 1) c++; if (c != vu && depuis(change) > .1f) sonner(S_BOUGE); const int page = demande; if (m & A_OK) tape = 1;
            if (manette.maison || ferme || m & A_QUITTER || (m & A_RETOUR && demande < 0)) { fin = heure_vraie(); sonner(S_PART); }
            else if (m & A_RETOUR) { demande = -1; c = avant_c; sonner(S_PART); }
            else if (m & A_OK && demande >= 0) { if (c) { demande = -1; c = avant_c; sonner(S_PART); } else { faire = demande; noir = heure_vraie(); sonner(S_OUI); } }
            else if (m & A_OK && quoi[c] == F_PAGE) { rendre = 1; fin = heure_vraie(); sonner(S_OUI); }
            else if (m & A_OK && quoi[c] == F_TITRE && maison_titre) { fin = heure_vraie(); sonner(S_PART); }
            else if (m & A_OK) { demande = quoi[c]; avant_c = c; c = editeur_a_sauver(); question = demande; oui = !c; dit = NULL; sonner(S_OUI); DIRE("page HOME question %d\n", demande); }
            if (demande != page) { change = heure_vraie(); for (int i = 0; i < 4; i++) leek[i].sous = -2; }
        }
        tape -= (f32)borne(pas * .55f); if (tape < 0) tape = 0;
        manette.maison = 0; q += ((demande >= 0) - q) * borne(pas * 1.6f); const int garde = demande >= 0 ? avant_c : c; for (int i = 0; i < 3; i++) vif[i] += ((i == garde) - vif[i]) * borne(pas * 2);
        if (demande >= 0) oui += (!c - oui) * borne(pas * 2); const f32 bat = sinf(s * 3.9f), a = montee((s - .05f) / .28f) * (fin ? o : 1), y = 134 + 9 * (1 - a);
        fond_maison(o);
        if (q < .98f) {
            clarte(a * (1 - q)); const f32 e = colonne(n), l = e - (n > 2 ? 9 : 24), x = 240 - (n - 1) * e / 2; for (int i = 0; i < n; i++) bouton(x + i * e, y, l, 52, vif[i], bat, nom[quoi[i]]);
            const int non = sauvegarde_erreur; const char *const texte[3] = {non ? "Leaves the game. It cannot be saved." : "Leaves the game. It is saved first.", "What this button does on this page.", non ? "Goes back to the start of the game. It cannot be saved." : "Goes back to the start of the game. It is saved first."}; ecrire(0, 240, y + 68, 11, 1, dit ? ROUGE : DOUX, "%s", dit ? dit : quoi[c < n ? c : 0] == F_TITRE && maison_titre ? "The title screen is already there." : texte[quoi[demande < 0 && c < n ? c : garde]]);
        }
        if (q > .02f) {
            clarte(o * q); rectangle(0, 42.8f, 480, 180.4f, 0x06090A96); clarte(a * q); ecrire(1, 240, y - 48, 0, 1, CLAIR, question == F_WII ? "Go back to the Wii Menu?" : "Go back to the title screen?"); ecrire(0, 240, y - 26, 11, 1, DOUX, sauvegarde_erreur ? "It cannot be saved: what you did last will be lost." : editeur_a_sauver() ? "What is not saved in the editor will be lost." : "The game is saved first.");
            bouton(240 - 74, y + 22, 128, 44, oui, bat, "Yes"); bouton(240 + 74, y + 22, 128, 44, 1 - oui, bat, "No");
        }
        if (poireau.l) {
            const f32 tx = demande >= 0 ? 240 + (c ? 74 : -74) + 38 : 240 + (c - (n - 1) * .5f) * colonne(n) + (n > 2 ? 42 : 50), ty = demande >= 0 ? 161 : 139; if (leek[REPOS].x <= 0) { leek[REPOS].x = tx + 30; leek[REPOS].y = ty + 40; }
            leek[REPOS].x += (tx - leek[REPOS].x) * borne(pas * 1.6f); leek[REPOS].y += (ty - leek[REPOS].y) * borne(pas * 1.6f); leek[REPOS].la += ((vise_ == 0) - leek[REPOS].la) * borne(pas * 1.5f);
            for (int i = REPOS; i >= 0; i--) if (leek[i].la > .02f) poireau_poser(leek[i].x, leek[i].y + (i == REPOS ? 1.4f * sinf(s * 2.6f) : 0), i == REPOS ? .05f * sinf(s * 2.6f + 1) : leek[i].angle, leek[i].la * a, i < REPOS && vise_ > 1 ? i + 1 : 0);
#ifdef JOURNAL
            static int c_; if (++c_ % 20 == 0) for (int i = 0; i < 4; i++) if (leek[i].la > .5f) SYS_Report("JEU leek %d at %d %d, %d degrees, on %d, chosen %d\n", i, (int)leek[i].x, (int)leek[i].y, (int)(leek[i].angle * 57.3f), leek[i].sous, c);
#endif
        }
        clarte(1); const f32 z = noir ? borne(depuis(noir) / .4f) : 0; if (z > 0) rectangle(0, 0, 480, 272, (int)(255 * z)); montrer_seule(); if (noir) { baisser(S_VIENT, 1 - z); baisser(S_OUI, borne((SON_FINI - depuis(noir)) * 3)); }
        if (z >= 1 && (!sonne(S_OUI) || depuis(noir) >= SON_FINI)) { if (faire == F_WII) { maison_passe += heure_vraie() - maison_depuis; maison_depuis = 0; quitter_console(SYS_RETURNTOMENU); } const int r = recommencer(); DIRE("page HOME: cannot start again %d\n", r); (void)r; dit = "The disc cannot be read. Please try again."; demande = -1; c = avant_c; noir = 0; q = 0; }
    }
    taire(S_VIENT); manettes_viser(0); if (rendre) { manette.active = avant; manette_rendre(); } else if (manette.branchees >> avant & 1) manette.active = avant;
    manettes_perso = perso; ombre_texte = ombre; manette.b = manette.r = manette.menu = manette.dir_b = manette.dir_r = manette.face_b = manette.face_r = 0; manette.fleche_b = 0; manette.maison = 0;   // what closed it is not for the page
    for (int v = 0; v < 16; v++) if (voix >> v & 1) ASND_PauseVoice(v, 0);
    maison_passe += heure_vraie() - maison_depuis; maison_depuis = 0; photo_rendre(); dedans = 0; DIRE("page HOME closed\n");
}
