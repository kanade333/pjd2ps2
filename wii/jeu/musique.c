// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Music: ADX blocks of the game (18 bytes = 32 samples, one block per side), decoded a little ahead of the sound.
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <malloc.h>
#include <gccore.h>
#include <asndlib.h>
#include "temps.h"
#include "disque.h"
#include "ecran.h"
#include "musique.h"
#define N 8
#define BLOCS 147                                           // of 32 frames at 44100 Hz: exactly 5120 at 48000
#define TRAMES 5120
#define VIDE 248                                            // blocks of silence between two turns of a music of the menus: 0.18 s
static s16 tampons[N][TRAMES * 2] ATTRIBUTE_ALIGN(32);
// The sound comes out at 48000 Hz, and at any other speed the library only takes the nearest sample, which hisses. So everything is converted here: a filter of 32 points (a sinc in a window of Kaiser), without any
// delay: the frame n that is heard is the place n * 147 / 160 of the file, and the timer of the library stays the place in the song
enum { PHASES = 320, POINTS = 32, AVANT = 48 };
typedef struct { f32 x[(AVANT + BLOCS * 32) * 2]; u32 q, pas; } Flot;   // the frames of a file, 48 already used and then the new ones; q: the place of the next one to be heard, pas: from one to the next, in 320ths of a frame
static f32 filtre[PHASES][POINTS] ATTRIBUTE_ALIGN(32); static Flot flot ATTRIBUTE_ALIGN(32);
static f32 bessel(f32 x) { f32 s = 1, t = 1; for (int k = 1; k < 30; k++) { t *= x / 2 / k * (x / 2 / k); s += t; } return s; }
static void filtre_faire(void)
{
    if (filtre[0][15] > 0) return;
    for (int p = 0; p < PHASES; p++) {
        f32 s = 0, *h = filtre[p], u = (f32)p / PHASES, y = sinf(3.14159265f * u) / 3.14159265f;
        for (int i = 0; i < POINTS; i++) { f32 d = i - 15 - u, w = 1 - d * d / 256; h[i] = (p ? (i & 1 ? -y : y) / d : i == 15) * bessel(7.86f * sqrtf(w > 0 ? w : 0)); s += h[i]; }
        for (int i = 0; i < POINTS; i++) h[i] /= s;
    }
}
static inline s16 entier(f32 v) { s32 i = (s32)(v + 65536.5f) - 65536; return i > 32767 ? 32767 : i < -32768 ? -32768 : i; }
static u32 verser(Flot *f, s16 *s, u32 b, int voies, u32 reste)   // b blocks have come after the 48 frames: what they allow goes to s, `reste` at most, and the last ones are kept. -> how many frames
{
    u32 n = ((32 + 32 * b) * PHASES - f->q + f->pas - 1) / f->pas, q = f->q % PHASES; const f32 *x = f->x + f->q / PHASES * 2 - 30; if (n > reste) n = reste; f->q += n * f->pas - 32 * b * PHASES;
    for (u32 i = 0; i < n; i++) {
        const f32 *h = filtre[q]; f32 o[2] ATTRIBUTE_ALIGN(8);
#ifdef GEKKO
        f32 g, d, c, u, v;                                  // the two sides at once
#define DEUX(i, a) "psq_l %2," #i "*8(%6),0,0\n\tpsq_l %3," #i "*16(%5),0,0\n\tpsq_l %4," #i "*16+8(%5),0,0\n\t" a
#define PLUS "ps_madds0 %0,%3,%2,%0\n\tps_madds1 %1,%4,%2,%1\n\t"
        asm volatile(DEUX(0, "ps_muls0 %0,%3,%2\n\tps_muls1 %1,%4,%2\n\t") DEUX(1, PLUS) DEUX(2, PLUS) DEUX(3, PLUS) DEUX(4, PLUS) DEUX(5, PLUS) DEUX(6, PLUS) DEUX(7, PLUS) DEUX(8, PLUS) DEUX(9, PLUS) DEUX(10, PLUS) DEUX(11, PLUS) DEUX(12, PLUS) DEUX(13, PLUS) DEUX(14, PLUS) DEUX(15, PLUS)
            "ps_add %0,%0,%1\n\tpsq_st %0,0(%7),0,0" : "=&f"(g), "=&f"(d), "=&f"(c), "=&f"(u), "=&f"(v) : "b"(x), "b"(h), "b"(o) : "memory");
#else
        o[0] = o[1] = 0; for (int k = 0; k < POINTS; k++) { o[0] += x[2 * k] * h[k]; o[1] += x[2 * k + 1] * h[k]; }
#endif
        *s++ = entier(o[0]); if (voies == 2) *s++ = entier(o[1]); q += f->pas; while (q >= PHASES) { q -= PHASES; x += 2; }
    }
    memmove(f->x, f->x + 64 * b, AVANT * 2 * sizeof(f32)); return n;
}
static int bloc_lire(const u8 *d, int voies, s32 k1, s32 k2, s32 (*p)[2], f32 *x)   // 32 frames; one side alone stays on the left. -> 1: the end of the file is written there
{
    for (int c = 0; c < voies; c++, d += 18) {
        s32 e = (d[0] << 8 | d[1]) + 1, a = p[c][0], z = p[c][1]; if (d[0] & 0x80) return 1;
        for (int i = 0; i < 32; i++) {
            s32 q = i & 1 ? d[2 + i / 2] & 15 : d[2 + i / 2] >> 4; if (q > 7) q -= 16;
            s32 v = q * e + ((k1 * a + k2 * z) >> 12); if (v > 32767) v = 32767; if (v < -32768) v = -32768;
            x[2 * i + c] = v; z = a; a = v;
        }
        p[c][0] = a; p[c][1] = z;
    }
    return 0;
}
static volatile u32 donnes; static u32 faits;                // buffers handed to the sound, buffers decoded
static u64 d_ou; static u32 d_lu, d_taille;                 // the file comes piece by piece while the music plays
static u8 *adx; static u32 anneau;                          // a very long music goes round in a smaller memory
static char la_[24];                                        // the file that was opened from its beginning to its end, "" = only a part of one
enum { ANNEAU = 48 << 16, LONGUE = 14 << 20 };
static u32 retard, attend;                                  // blocks of silence before a song, when its script starts it later than the picture; those that are left
static u32 blocs, bloc; static s32 passe[2][2]; static int en_boucle, marche, vol;
static int occupe;                                          // the disc is being read for the music itself
static Demande morceau ATTRIBUTE_ALIGN(32); static u32 demande; static u64 rate;   // bytes asked for and not there yet; since when nothing can be read any more, 0 = all is well
static f32 v_de, v_a, v_duree; static u64 v_t; static int descend;   // the volume goes from one to the other in so many seconds since v_t; descend: then it stops
static f32 monte;                                           // a music of the menus comes up in so many seconds at each turn
static int passage;                                         // a passage of a song: each turn comes up in 2 s, goes down in 2 s, and ends in a short silence
static struct { char nom[24]; f32 de, a; int volume, ms; u64 t; } apres_;   // what plays once the one of now has gone down, so many ms after t; a > 0: only from de to a
static struct { f32 avant, chute, total; } facon = {0, 1, 1};   // how the next change is made, in seconds: the one of now stays full, goes down; when the other one starts
#define SILENCE .16f
#define AVANCE .12f                                         // a volume starts to go up this long before the first sound (all this measured in the real games)
static f32 volume_la(void) { s64 d = gettime() - v_t; if (d < 0 && v_duree > 0) return v_de; f32 u = v_duree > 0 ? ticks_to_microsecs(d) * 1e-6f / v_duree : 1; return u < 1 ? v_de + (v_a - v_de) * u : v_a; }
static void volume_vers(f32 a, f32 s) { v_de = volume_la(); v_a = a; v_duree = s; v_t = gettime(); }
static void regler(void)
{
    f32 k = 1; if (passage) { f32 l = blocs * 32 / 44100.f, t = fmodf(ASND_GetTimerVoice(0) * 1e-3f, l); l -= SILENCE; k = t < 2 - AVANCE ? (t + AVANCE) / 2 : t > l ? 0 : t > l - 2 ? (l - t) / 2 : 1; }
    else if (en_boucle && monte > 0) { f32 d = blocs * 32 / 44100.f, l = d + VIDE * 32 / 44100.f, t = ASND_GetTimerVoice(0) * 1e-3f, r = fmodf(t, l); k = r > d ? 0 : t > l && r + AVANCE < monte ? (r + AVANCE) / monte : 1; }
    int v = volume_la() * k + .5f; if (v != vol) { vol = v; ASND_ChangeVolumeVoice(0, v, v); }
}
static int fort(int v) { return v > 255 ? 255 : v; }          // the library only keeps the last eight bits of a volume
static void suite(s32 voix)
{
    if ((s32)(faits - donnes) > 0 && ASND_AddVoice(voix, tampons[donnes % N], sizeof tampons[0]) == SND_OK) donnes++;
}
enum { ABANDON = 10 };                                      // seconds: a disc that refuses for so long will not come back
static int lire_morceau(int tout_de_suite)                  // one piece more: asked for, then taken once it is there; or waited for. -> -1: the disc refuses
{
    if (demande) {
        int r = tout_de_suite ? disque_tenir(&morceau) : disque_venu(&morceau); if (!r) return 0;
        if (r > 0) { d_lu += demande; rate = 0; } demande = 0; if (r > 0 && tout_de_suite) return 0; if (r < 0 && !tout_de_suite) goto refus;
    }
    u32 n = d_taille - d_lu; if (!n || (disque_occupe() && !tout_de_suite)) return 0; if (n > 1 << 16) n = 1 << 16;
    if (anneau && d_lu + n > bloc * 36 + ANNEAU) return 0;     // full of what has not been heard yet
    u8 *ou = adx + (anneau ? d_lu % ANNEAU : d_lu); if (!tout_de_suite) { demande = n; disque_demander(&morceau, ou, n, d_ou + d_lu); return 0; }
    if (!disque_lire(ou, n, d_ou + d_lu)) { d_lu += n; rate = 0; return 0; }
refus:
    if (!rate) rate = gettime(); else if (ticks_to_secs(gettime() - rate) >= ABANDON) { d_taille = d_lu; if (blocs > d_lu / 36) blocs = d_lu / 36; }
    return -1;
}
static void oublier(void) { if (demande) disque_attendre(&morceau); demande = 0; }   // the piece on its way is of no use
void musique_avancer(void) { if (!marche && d_lu < d_taille && !anneau) lire_morceau(0); }
int musique_entiere(void) { return adx && !anneau && !demande && d_lu >= d_taille; }
int musique_deja(const char *nom) { return musique_entiere() && !rate && !strcmp(la_, nom); }
int musique_finir(void) { int r = 0; if (anneau) return 0; occupe = 1; while (d_lu < d_taille && !r) r = lire_morceau(1); occupe = 0; return r; }
static void placer_lecture(u32 b) { bloc = b; if (anneau && (b * 36 + ANNEAU < d_lu || b * 36 > d_lu)) { oublier(); d_lu = b * 36 & ~0xFFFFu; } }   // this place has left the ring, or has not come yet
static void lire_bloc(f32 *x)                                // the next one of the music, or some silence
{
    if (attend) { attend--; memset(x, 0, 64 * sizeof(f32)); return; }
    if (en_boucle && bloc >= blocs + (passage ? 0 : VIDE)) { placer_lecture(0); memset(passe, 0, sizeof passe); }
    if (bloc < blocs) while ((bloc + 1) * 36 > d_lu && d_lu < d_taille) if (rate || lire_morceau(1)) break;
    if (bloc >= blocs) { memset(x, 0, 64 * sizeof(f32)); bloc += en_boucle; return; }
    if ((bloc + 1) * 36 > d_lu) { memset(x, 0, 64 * sizeof(f32)); memset(passe, 0, sizeof passe); bloc++; return; }   // the disc refuses: silence, and the time goes on
    const u8 *d = adx + 36 * bloc; u8 pli[36]; if (anneau) { u32 p = 36 * bloc % ANNEAU, k = ANNEAU - p; d = adx + p; if (k < 36) { memcpy(pli, d, k); memcpy(pli + k, adx, 36 - k); d = pli; } } bloc++;
    if (bloc_lire(d, 2, 7334, -3283, passe, x)) { blocs = bloc - 1; memset(x, 0, 64 * sizeof(f32)); }   // 500 Hz at 44.1 kHz
}
static void amorcer(u32 b)                                // to start from there: a few blocks before it, or the first frames would be wrong, and one block ahead of what is heard, for the filter
{
    attend = b < retard ? retard - b : 0; b = b > retard ? b - retard : 0;
    memset(passe, 0, sizeof passe); placer_lecture(b > 8 ? b - 8 : 0); memset(flot.x, 0, sizeof flot.x); flot.q = 16 * PHASES; flot.pas = 294;
    while (bloc < b && bloc < blocs) { lire_bloc(flot.x + 64); memcpy(flot.x, flot.x + 96, 32 * sizeof(f32)); } lire_bloc(flot.x + 32);
}
static void decoder(s16 *s) { for (int b = 0; b < BLOCS; b++) lire_bloc(flot.x + 2 * AVANT + 64 * b); verser(&flot, s, BLOCS, 2, TRAMES); }
static int ouvrir(const char *nom, f32 ou, f32 de, f32 s)   // from the fraction `ou` or from the second `de`, for s seconds (0 = to the end)
{
    musique_fermer(); u64 d; u32 n; if (disque_ouvrir() < 0 || disque_trouver(nom, &d, &n)) return -1;
    u32 t = n / 36, a = (u32)(de > 0 ? de * 1378.125f : t * ou) & ~7u, k = s * 1378.125f; if (a >= t) a = 0; if (k && t - a > k) t = a + k;
    d += 36ull * a; n = 36 * (t - a); u32 m = (n + 31) & ~31u; anneau = m > LONGUE; if (!(adx = memalign(32, anneau ? ANNEAU : m))) return -2;
    d_ou = d; d_lu = 0; d_taille = m; blocs = t - a; rate = 0; occupe = 1; int r = lire_morceau(1); occupe = 0; snprintf(la_, sizeof la_, "%s", ou > 0 || de > 0 || s > 0 ? "" : nom); if (r) musique_fermer(); return r ? -3 : 0;
}
void musique_prendre(u8 *d, u32 n) { musique_fermer(); la_[0] = 0; adx = d; anneau = 0; rate = 0; blocs = n / 36; d_lu = d_taille = (n + 31) & ~31u; }
int musique_ouvrir(const char *nom, f32 ou, int secondes) { return ouvrir(nom, ou, 0, secondes); }
void musique_lancer(int boucle, int montee, int volume)
{
    ASND_StopVoice(0); filtre_faire(); donnes = faits = 0; en_boucle = boucle > 0; passage = boucle == 2; monte = montee / 60.f; descend = 0; amorcer(0); apres_.nom[0] = 0; volume = fort(volume); v_de = montee ? 0 : volume; v_a = volume; v_duree = montee / 60.f; v_t = gettime() - (montee > 59 ? millisecs_to_ticks((int)(AVANCE * 1000)) : 0); vol = volume_la();
    for (int i = 0; i < N - 2; i++) { decoder(tampons[faits % N]); DCFlushRange(tampons[faits++ % N], sizeof tampons[0]); }
    marche = 1; donnes = 1; ASND_SetVoice(0, VOICE_STEREO_16BIT, 48000, 0, tampons[0], sizeof tampons[0], vol, vol, suite);
}
static void silence(void) { if (marche) ASND_StopVoice(0); marche = 0; }
void musique_remplir(void)
{
    if (occupe) return;                                     // a page that is drawn while the music itself waits for the disc
    if (apres_.nom[0] && (s64)(gettime() - apres_.t) >= (s64)millisecs_to_ticks(apres_.ms)) {
        static int refus; __typeof__(apres_) x = apres_; const char *nom = x.nom; int p = x.a > 0;
        if (!ouvrir(nom, 0, x.de, p ? x.a - x.de : 0)) { refus = 0; musique_lancer(1 + p, p ? 1 : !strcmp(nom, "m_home.adx") || !strcmp(nom, "m_menu.adx") ? 60 : 0, x.volume); regler(); }
        else if (++refus < 4) { apres_ = x; apres_.t = gettime(); apres_.ms = 2000; } else refus = 0;   // two seconds later, three times
        return;
    }
    if (!marche) return;
    if (descend && volume_la() <= 0) { silence(); return; }
    occupe = 1; if (d_lu < d_taille) lire_morceau(0);
    while (faits - donnes < N - 2) { decoder(tampons[faits % N]); DCFlushRange(tampons[faits % N], sizeof tampons[0]); faits++; }
    occupe = 0; regler();
}
void musique_tour(void)
{
    if (!marche || occupe) return; if (descend && volume_la() <= 0) { silence(); return; }
    while (faits - donnes < N - 2 && (d_lu >= d_taille || (bloc + BLOCS) * 36 <= d_lu)) { decoder(tampons[faits % N]); DCFlushRange(tampons[faits % N], sizeof tampons[0]); faits++; }
    regler();
}
void musique_baisser(f32 s) { apres_.nom[0] = 0; if (marche && !descend) { volume_vers(0, s); descend = 1; } }
void musique_couper(f32 apres) { if (marche && !descend) { musique_baisser(.05f); v_t += microsecs_to_ticks((u64)(apres * 1e6f)); } else apres_.nom[0] = 0; }
void musique_passage(f32 avant, f32 chute, f32 total) { facon.avant = avant; facon.chute = chute; facon.total = total; }
static void enchainer(const char *nom, f32 de, f32 a, int volume)
{
    apres_.t = gettime(); apres_.ms = marche ? facon.total * 1000 : 0; if (marche && !descend) { volume_vers(0, facon.chute); v_t += microsecs_to_ticks((u64)(facon.avant * 1e6f)); descend = 1; } facon.avant = 0; facon.chute = facon.total = 1;   // another one was already waiting: this one takes its place, and the time starts again (extend)
    snprintf(apres_.nom, sizeof apres_.nom, "%s", nom); apres_.de = de; apres_.a = a; apres_.volume = volume;
}
int musique_la(void) { return marche || apres_.nom[0]; }
void musique_enchainer(const char *nom, int volume) { enchainer(nom, 0, 0, volume); }
void musique_extrait(const char *nom, f32 de, f32 a, int volume) { enchainer(nom, de, a, volume); }
void musique_arreter(void) { apres_.nom[0] = 0; silence(); }
void musique_fermer(void) { musique_arreter(); oublier(); free(adx); adx = NULL; blocs = d_lu = d_taille = retard = 0; }
void musique_retard(f32 s) { retard = s > 0 ? (u32)(s * 1378.125f + .5f) : 0; }
f32 musique_duree(void) { return (blocs + retard) * 32 / 44100.0f; }
void musique_pause(int oui) { if (marche) ASND_PauseVoice(0, oui); }
void musique_volume(int v) { apres_.volume = v = fort(v); if (!marche || descend) return; v_a = v; v_duree = 0; regler(); }
void musique_aller(f32 t)
{
    if (!marche) return;
    ASND_StopVoice(0); u32 b = t > 0 ? (u32)(t * 44100 / 32) : 0; amorcer(b < blocs + retard ? b : blocs + retard); donnes = faits = 0;
    for (int i = 0; i < N - 2; i++) { decoder(tampons[faits % N]); DCFlushRange(tampons[faits++ % N], sizeof tampons[0]); }
    donnes = 1; ASND_SetVoice(0, VOICE_STEREO_16BIT, 48000, 0, tampons[0], sizeof tampons[0], vol, vol, suite);
}
// Sound effects: short ADX files with one side, decoded at the start
typedef struct { s16 *s; u32 taille; int voies; } Court;
static Court bruits[N_BRUITS], sons[N_SONS];
static int court(Court *o, u8 *d, u32 t)                  // decodes d (freed here)
{
    memset(o, 0, sizeof *o); if (!d) return -1;
    u32 debut = (d[2] << 8 | d[3]) + 4, f = d[8] << 24 | d[9] << 16 | d[10] << 8 | d[11], nb = d[12] << 24 | d[13] << 16 | d[14] << 8 | d[15], v = d[7]; if (t < 16 || d[0] != 0x80 || d[5] != 18 || v < 1 || v > 2 || !f || nb > 1 << 21 || debut + (nb + 31) / 32 * 18 * v > t) { free(d); return -1; }
    f32 a = 1.41421356f - cosf(6.2831853f * 500 / f), b = .41421356f, c = (a - sqrtf((a + b) * (a - b))) / b; s32 k1 = c * 8192, k2 = -c * c * 4096, h[2][2] = {{0, 0}, {0, 0}};
    nb = (nb + 31) / 32; u32 deux = f < 30000 ? 2 : 1, pas = (f * deux + 75) / 150, n = nb * 32 * deux * PHASES / (pas ? pas : 1), m = (n * 2 * v + 31) & ~31u; s16 *s = memalign(32, m); Flot *l = memalign(32, sizeof *l); if (!s || !l || pas < 1) { free(s); free(l); free(d); return -1; }
    filtre_faire(); memset(s, 0, m); memset(l, 0, sizeof *l); l->q = AVANT * PHASES; l->pas = pas; const u8 *e = d + debut; u32 i = 0, g = 0, ou = 0; f32 w[2] = {0, 0};
    for (; i <= nb; i++) {                                 // 48000 Hz for them too; one block of silence at the end lets the last frames out
        f32 *x = l->x + 2 * AVANT + 64 * g, *y = x + 64 * (deux - 1); if (i == nb) memset(x, 0, 64 * deux * sizeof(f32)); else { bloc_lire(e, v, k1, k2, h, y); e += 18 * v; }
        if (deux > 1 && i < nb) for (int j = 0; j < 32; j++) for (int c = 0; c < 2; c++) { f32 a = y[2 * j + c]; x[4 * j + c] = (w[c] + a) / 2; x[4 * j + 2 + c] = w[c] = a; }   // the real game goes from 22050 to 44100 in straight lines (measured)
        g += deux; if (g + deux > BLOCS || i == nb) { ou += verser(l, s + ou * v, g, v, n - ou); g = 0; }
    }
    DCFlushRange(s, m); o->s = s; o->taille = m; o->voies = v; free(l); free(d); return 0;
}
// The sounds of an activity of the room: prepared before it starts, then played at once
int son_preparer(int n, u8 *d, u32 t) { return court(&sons[n], d, t); }
void son_jouer(int n, int volume) { if ((u32)n >= N_SONS || !sons[n].s || volume <= 0) return; volume = fort(volume); ASND_StopVoice(8 + n); ASND_SetVoice(8 + n, sons[n].voies == 2 ? VOICE_STEREO_16BIT : VOICE_MONO_16BIT, 48000, 0, sons[n].s, sons[n].taille, volume, volume, NULL); }
void sons_liberer(void) { for (int n = 0; n < N_SONS; n++) { if (sons[n].s) ASND_StopVoice(8 + n); free(sons[n].s); memset(&sons[n], 0, sizeof sons[n]); } }
static Court autre_; static void *(*lire_)(const char *, u32 *);
int bruits_charger(void *(*lire)(const char *, u32 *))
{ lire_ = lire;
    static const char *const noms[N_BRUITS] = {"b_curseur.adx", "b_ok.adx", "b_retour.adx", "b_page.adx", "b_note.adx", "b_prix.adx", "b_refus.adx", "b_liste.adx", "b_titre.adx", "b_depart.adx", "b_anneau.adx", "b_anneau2.adx", "b_colonne.adx", "b_achat.adx", "b_impossible.adx", "b_nombre.adx", "b_rate.adx", "b_pose.adx", "b_alarme.adx", "b_tic.adx", "b_habit.adx", "b_tenue.adx", "b_echange.adx"}; int r = 0; u32 t = 0;
    for (int n = 0; n < N_BRUITS; n++) if (court(&bruits[n], lire(noms[n], &t), t)) r = -1;
    return r;
}
void bruit_note(const char *nom)
{
    static char la[16]; if (!strcmp(la, nom ? nom : "")) return; snprintf(la, sizeof la, "%s", nom ? nom : "");
    for (int k = 1; k <= 6; k++) ASND_StopVoice(k); free(autre_.s); memset(&autre_, 0, sizeof autre_); u32 t; if (nom && lire_) { u8 *d = lire_(nom, &t); if (d) court(&autre_, d, t); }
}
void bruit(int n, int volume)
{
    static int v; const Court *b = n == B_NOTE && autre_.s ? &autre_ : &bruits[n]; if (!b->s || volume <= 0) return; int k = 1 + v++ % 6; volume = fort(volume);
    ASND_StopVoice(k); ASND_SetVoice(k, VOICE_MONO_16BIT, 48000, 0, b->s, b->taille, volume, volume, NULL);
}
// The numbers of the results. The library only starts a sound every 21 ms: one by one they would come after 21 or 43 ms, never regularly. So the whole row is written beforehand
static s16 *rangee; static u32 rangee_t;
void bruit_suite_finir(void) { if (!rangee) return; ASND_StopVoice(8); free(rangee); rangee = NULL; }
int bruit_suite(int n, int fois)
{
    enum { PAS = 1600 }; bruit_suite_finir(); const Court *b = &bruits[n]; if (!b->s || fois < 1) return -1; u32 l = b->taille / 2; rangee_t = (((fois - 1) * PAS + l) * 2 + 31) & ~31u; if (!(rangee = memalign(32, rangee_t))) return -2; memset(rangee, 0, rangee_t);
    for (int k = 0; k < fois; k++) { s16 *d = rangee + k * PAS; for (u32 i = 0; i < l; i++) { s32 v = d[i] + b->s[i]; d[i] = v > 32767 ? 32767 : v < -32768 ? -32768 : v; } }
    DCFlushRange(rangee, rangee_t); return 0;
}
void bruit_suite_jouer(int volume) { volume = fort(volume); if (!rangee || volume <= 0) return; ASND_StopVoice(8); ASND_SetVoice(8, VOICE_MONO_16BIT, 48000, 0, rangee, rangee_t, volume, volume, NULL); }
// A voice over the music: a short file with the same blocks as the musics, decoded at once
static s16 *parole; static u32 parole_n; static char parole_de[20]; static struct { u8 *d; u64 ou; u32 n, lu, fait, sorti; int demande; s32 p[2][2]; Flot *f; } en_route; static Demande route ATTRIBUTE_ALIGN(32);
static void route_finie(void) { if (en_route.d && en_route.demande) disque_attendre(&route); free(en_route.d); free(en_route.f); en_route.d = NULL; en_route.f = NULL; }
void voix_arreter(void) { ASND_StopVoice(7); free(parole); parole = NULL; parole_de[0] = 0; route_finie(); }
int voix_prevoir(const char *nom)                      // asks for a voice before its time: voix() then starts it at once
{
    voix_arreter(); u32 n; if (disque_ouvrir() < 0 || disque_trouver(nom, &en_route.ou, &n) || n > 36 * 20000) return -1;
    en_route.demande = 0; en_route.n = n; en_route.lu = en_route.fait = en_route.sorti = 0; memset(en_route.p, 0, sizeof en_route.p); parole_n = (n / 36 * 32 * 160 / 147 * 4 + 31) & ~31u; en_route.d = memalign(32, (n + 31) & ~31u); en_route.f = memalign(32, sizeof(Flot)); parole = memalign(32, parole_n + 32); if (!en_route.d || !en_route.f || !parole) { voix_arreter(); return -2; }
    filtre_faire(); memset(en_route.f, 0, sizeof(Flot)); memset(parole, 0, parole_n); en_route.f->q = AVANT * PHASES; en_route.f->pas = 294;
    snprintf(parole_de, sizeof parole_de, "%s", nom); return 0;
}
int voix_avancer(u32 blocs)                            // between two images: it is read while they go on, then so many blocks are decoded. -> 1: there is more to do
{
    if (!en_route.d) return 0; u32 m = (en_route.n + 31) & ~31u, nb = en_route.n / 36;
    if (!en_route.lu) {
        if (!en_route.demande) { en_route.demande = 1; disque_demander(&route, en_route.d, m, en_route.ou); return 1; }
        int v = disque_venu(&route); if (!v) return 1; if (v < 0 && disque_lire(en_route.d, m, en_route.ou)) { voix_arreter(); return 0; } en_route.lu = m; return 1;
    }
    while (blocs && en_route.fait <= nb) {                 // one block of silence at the end lets the last frames out
        u32 b = 0; for (; b < BLOCS && b < blocs && en_route.fait <= nb; b++, en_route.fait++) { f32 *x = en_route.f->x + 2 * AVANT + 64 * b; if (en_route.fait == nb) memset(x, 0, 64 * sizeof(f32)); else bloc_lire(en_route.d + en_route.fait * 36, 2, 7334, -3283, en_route.p, x); }
        blocs -= b; en_route.sorti += verser(en_route.f, parole + 2 * en_route.sorti, b, 2, parole_n / 4 - en_route.sorti);
    }
    if (en_route.fait <= nb) return 1; route_finie(); DCFlushRange(parole, parole_n); return 0;
}
int voix(const char *nom, int volume)
{
    volume = fort(volume); if (volume <= 0) { voix_arreter(); return -1; } if (strcmp(parole_de, nom)) { int r = voix_prevoir(nom); if (r) return r; }
    while (voix_avancer(1 << 20)) if (!en_route.lu) disque_tenir(&route); if (!parole) return -2;
    parole_de[0] = 0; ASND_StopVoice(7); return ASND_SetVoice(7, VOICE_STEREO_16BIT, 48000, 0, parole, parole_n, volume, volume, NULL) == SND_OK ? 0 : -3;
}
