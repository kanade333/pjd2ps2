// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "son.h"
#include "affichage.h"
#include "disque.h"
#include "fichiers.h"
#include "manette.h"
#include "panne.h"
#include "secours.h"
#include <audsrv.h>
#include <fcntl.h>
#include <iopheap.h>
#include <kernel.h>
#include <loadfile.h>
#include <malloc.h>
#include <sbv_patches.h>
#include <sifrpc.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define SECTEUR 2048
#define RESERVE 128          // sectors read ahead
#define LECTURE 16           // sectors per read
#define TRAMES_MAX 1792      // samples per sector, at most
#define FILE_MAX 18000        // bytes waiting in audsrv, at most (its ring holds 18800): about 100 ms
#define RETOUR 8             // sectors already played, kept for the pause
#define FIN_PROCHE 9000      // bytes left in audsrv when silence has to come: three frames. Once empty, it would play its last tenth of a second forever
#define REPRISE 32           // sectors read before the music starts again
#define HZ 294912000.0f

typedef struct {
    char magie[4];  // MUS1
    s32 voies, cadence, total, trames, secteurs, c1, c2;
    u32 marque;     // not 0: each sector ends with its number, then the sum of that number, of this one and of its words
} Entete;

MesuresSon son_mesures;
static Entete e;
static int fichier = -1;
static u8 *reserve;
static volatile u32 lus, pris;        // sectors
static volatile int en_marche, en_pause, en_boucle;
static volatile int sec, retenue;     // musique_a_sec, musique_retenir
static volatile int gel;              // 1: the mixing thread is asked to leave audsrv alone, 2: it does
static int fil_son;
static volatile int voix = 256;       // out of 256
static int histoire[4][2], histoires[RETOUR][4][2];  // decoder state; states at the start of the last sectors
static s16 pcm[TRAMES_MAX * 2] __attribute__((aligned(64)));
static u32 silence;                   // samples of silence left before the start
static int a_sauter;                  // samples of the next sector already heard before the pause
static int montee;                       // the same, of the rise that each time around begins with; 0: none
static volatile int volume = 65536, vol_pas;  // out of 65536; vol_pas: decrease per sample, negative while it rises
static int force_bruits = 68, force_musique = MAX_VOLUME;
static s32 origine;                   // samples submitted before the first one of the music
static s32 premier;                   // first sample played (0, except in tests)
static volatile s32 soumis;           // samples given to audsrv since the start
static int s_image, s_place, s_fini, s_verrou;  // semaphores

// clock: position measured, then extended with the processor's counter
static volatile float h_pos;          // samples
static volatile u32 h_cycles;
static volatile int h_valide;
static volatile float h_fige;         // position while the clock is not running

static audsrv_adpcm_t bruits[N_BRUITS];
static u16 durees[N_BRUITS];          // of the sound effects, in frames
static int voie_bruit;
#define ENSEMBLE 4                    // sound effects heard together, as on the PSP
static struct { int canal; u32 debut, fin; } entendus[ENSEMBLE];
static u32 joues, horloge;            // sound effects played; frames
// audsrv turns a percentage into one of 26 levels that are not regular. These ones give v tenths of the level of the game, where an
// effect is 3 dB under the music on each side, except the voice of the first logo
static const u8 MUSIQUE[11] = {0, 36, 52, 64, 72, 76, 84, 88, 92, 96, 100}, BRUITS[11] = {0, 16, 24, 36, 40, 48, 52, 56, 60, 64, 68},
                LOGO[11] = {0, 20, 36, 44, 52, 60, 64, 68, 72, 76, 80};
static int force_logo = 80;

static int image_debut(int cause)
{
    (void)cause;
    iSignalSema(s_image);
    ExitHandler();
    return 0;
}

// ---- without sound ----
// When no sound module starts, the game goes on in silence. Its clock is the sound being heard: the queue of audsrv is imitated, what is given to it goes
// away at the same pace.
static int muet;
static float muet_file;               // bytes
static u32 muet_cycles;

static int file_restante(void)
{
    if (!muet)
        return audsrv_queued();
    const u32 t = cycles();
    muet_file -= (t - muet_cycles) * (44100 * 4 / HZ);
    muet_cycles = t;
    if (muet_file < 0)
        muet_file = 0;
    return (int)muet_file & ~3;
}

static void file_donner(const s16 *d, int n)
{
    if (!muet) {
        audsrv_play_audio((const char *)d, n);
        return;
    }
    file_restante();
    muet_file += n;
}

static int semaphore(int depart, int maxi)
{
    ee_sema_t s = {0};
    s.init_count = depart;
    s.max_count = maxi;
    return CreateSema(&s);
}

// One sector -> 16-bit stereo frames. voix: volume of the second track, out of 256.
static int decoder(const u8 *d, s16 *sortie, int v)
{
    int blocs = e.trames / 32, c1 = e.c1, c2 = e.c2, voies = e.voies;
    static s32 melange[TRAMES_MAX * 2];
    memset(melange, 0, e.trames * 8);
    for (int k = 0; k < voies; k++) {
        const u8 *b = d + k * 18;
        s32 *m = melange + (k & 1);
        int a1 = histoire[k][0], a2 = histoire[k][1], gain = k < 2 ? 256 : v;
        for (int i = 0; i < blocs; i++, b += 18 * voies) {
            int ech = ((b[0] << 8 | b[1]) & 0x1FFF) + 1;
            for (int j = 2; j < 18; j++) {
                int y = ((s8)b[j] >> 4) * ech + ((c1 * a1 + c2 * a2) >> 12);
                y = y > 32767 ? 32767 : y < -32768 ? -32768 : y;
                a2 = y;
                m[0] += y * gain;
                y = ((s8)(b[j] << 4) >> 4) * ech + ((c1 * a2 + c2 * a1) >> 12);
                y = y > 32767 ? 32767 : y < -32768 ? -32768 : y;
                a1 = y;
                m[2] += y * gain;
                m += 4;
            }
        }
        histoire[k][0] = a1;
        histoire[k][1] = a2;
    }
    for (int i = 0; i < e.trames * 2; i++) {
        int y = melange[i] >> 8;
        sortie[i] = y > 32767 ? 32767 : y < -32768 ? -32768 : y;
    }
    if (vol_pas || volume < 65536)
        for (int i = 0, w = volume; i < e.trames; i++) {
            sortie[2 * i] = sortie[2 * i] * (w >> 8) >> 8;
            sortie[2 * i + 1] = sortie[2 * i + 1] * (w >> 8) >> 8;
            w = w > vol_pas ? w - vol_pas : 0;
            if (w >= 65536) {  // risen all the way
                w = 65536;
                vol_pas = 0;
            }
            if (i == e.trames - 1)
                volume = w;
        }
    return e.trames;
}

static int secteurs_justes(const void *d, int n, u32 premier)
{
    for (const u32 *p = d; n > 0; n -= SECTEUR, p += SECTEUR / 4, premier++)
        if (p[504] != premier || p[505] != premier + e.marque + fichier_somme(p, 504 * 4))
            return 0;
    return 1;
}

static int tete_juste(const void *d, int n, u32 a)
{
    (void)n, (void)a;
    return !memcmp(d, "MUS1", 4);
}

static int lire_suite(void)
{
    u32 ou = lus % e.secteurs, n = e.secteurs - ou < LECTURE ? e.secteurs - ou : LECTURE;
    if (n > RESERVE - lus % RESERVE)
        n = RESERVE - lus % RESERVE;
    if (!ou && lus)
        disque_placer(fichier, SECTEUR);
    int r = disque_lire(fichier, reserve + lus % RESERVE * SECTEUR, n * SECTEUR, e.marque ? secteurs_justes : NULL, ou + 1);
    if (r != (int)(n * SECTEUR)) {
        printf("ERROR: music, read %d at sector %u\n", r, (unsigned)lus);
        return 0;
    }
    lus += n;
    return 1;
}

static void fil_lecture(void *a)
{
    (void)a;
    for (;;) {
        WaitSema(s_place);
        while (fichier >= 0 && en_marche && (en_boucle || lus < (u32)e.secteurs) && lus - pris <= RESERVE - LECTURE - RETOUR)
            if (!lire_suite())
                en_marche = 0;
        SignalSema(s_fini);
    }
}

static float position(void);

// Back to the point being heard now: what is in the queue will still be played to the end
static void figer(void)
{
    h_fige = position();
    h_valide = 0;
    int p = (int)h_fige, q = p - origine;
    a_sauter = 0;
    silence = q < premier ? premier - q : 0;
    soumis = p;
    if (q >= premier && q / e.trames < (int)pris && (u32)(q / e.trames) + RETOUR >= pris) {
        pris = q / e.trames;
        a_sauter = q % e.trames;
        memcpy(histoire, histoires[pris % RETOUR], sizeof histoire);
    }
}

static int assez(void) { return lus - pris >= REPRISE || (!en_boucle && lus >= (u32)e.secteurs); }

static void fil_melange(void *a)
{
    (void)a;
    for (;;) {
        WaitSema(s_image);
        if (gel) {
            gel = 2;
            continue;
        }
        int file = file_restante();
        static int avant, pareil;    // the queue is always fed, even in silence: when it no longer goes down, the sound is lost
        pareil = !muet && file == avant && file > FIN_PROCHE ? pareil + 1 : 0;
        avant = file;
        if (pareil > 90) {
            printf("ERROR: the music queue no longer moves\n");
            secours_note("the music queue no longer moves");
            audsrv_set_volume(0);    // the chip would repeat its last hundredth of a second for ever
            muet_file = file;
            muet_cycles = cycles();
            muet = 1;                // the clock goes on, in silence
        }
        WaitSema(s_verrou);
        if (sec && !en_pause) {
            sec++;
            if (!assez())
                SignalSema(s_place);
            else if (!retenue)
                sec = 0;
        }
        if (!en_marche || en_pause || sec) {  // silence, so that the queue never runs empty
            memset(pcm, 0, sizeof pcm);
            for (; file + (int)sizeof pcm <= FILE_MAX; file += sizeof pcm)
                file_donner(pcm, sizeof pcm);
            SignalSema(s_verrou);
            continue;
        }
        u32 t = cycles();
        // position played: what has been submitted minus what is still waiting
        float mesure = soumis - file / 4;
        if (!h_valide) {
            h_pos = mesure;
            h_cycles = t;
            h_valide = 1;
        } else {
            float prevu = h_pos + (t - h_cycles) * (e.cadence / HZ), ecart = mesure - prevu;
            if (ecart > 4000 || ecart < -4000)
                h_pos = mesure;  // underrun: we resynchronize at once
            else
                h_pos = prevu + ecart * 0.02f;
            h_cycles = t;
            son_mesures.ecart = (s32)ecart;
        }
        if (son_mesures.remplie) {
            if (file < (int)son_mesures.file_min)
                son_mesures.file_min = file;
            if (file == 0)
                son_mesures.ruptures++;
            if (lus - pris < son_mesures.reserve_min && (en_boucle || lus < (u32)e.secteurs))
                son_mesures.reserve_min = lus - pris;
        }
        int tard = 0;
        while (!tard && file + e.trames * 4 <= FILE_MAX) {
            int n, debut = 0;
            if (silence) {
                n = silence < (u32)e.trames ? silence : (u32)e.trames;
                memset(pcm, 0, n * 4);
                silence -= n;
            } else if (pris < lus) {
                u32 t0 = cycles();
                if (pris % e.secteurs == 0) {
                    memset(histoire, 0, sizeof histoire);
                    if (montee && vol_pas <= 0) {
                        volume = 0;
                        vol_pas = -montee;
                    }
                }
                memcpy(histoires[pris % RETOUR], histoire, sizeof histoire);
                n = decoder(reserve + pris % RESERVE * SECTEUR, pcm, voix) - a_sauter;
                debut = a_sauter;
                a_sauter = 0;
                int reste = e.total - (int)(pris % e.secteurs) * e.trames - debut;
                if (en_boucle && n > reste)
                    n = reste;  // continues without a gap
                son_mesures.decodage = cycles() - t0;
                pris++;
                if (lus - pris <= RESERVE - LECTURE - RETOUR)
                    SignalSema(s_place);
            } else if (!en_boucle && pris >= (u32)e.secteurs) {
                n = e.trames;  // end: silence, the clock goes on
                memset(pcm, 0, n * 4);
            } else {
                tard = 1;  // the disc is late
                break;
            }
            file_donner(pcm + debut * 2, n * 4);
            soumis += n;
            file += n * 4;
        }
        if (tard && file < FIN_PROCHE) {
            figer();
            sec = 1;
            son_mesures.ruptures++;
            memset(pcm, 0, sizeof pcm);
            file_donner(pcm, sizeof pcm);
        }
        son_mesures.remplie = 1;
        SignalSema(s_verrou);
    }
}

static int s_change;                 // of the thread that changes the music in the menus
static void fil_changement(void *a);

// ---- the start of the sound modules ----
// They may never answer: on a console, the sound chip keeps what the launcher left in it, and the library of the console waits without end for
// a transfer that does not finish; audsrv_init also waits without end for its module, even when it is not there. So the chip is made quiet first,
// and all this is done by a thread that can be left behind: the I/O processor then starts again, and the next way is tried.
// CALMER: iop/silence.c first; LIB_KIT: the library of the kit instead of the one of the console; NOS_ENVOIS: iop/envoi.c sends the sound effects;
// NOTRE_MUSIQUE: and the music too (only with NOS_ENVOIS).
// Second line: boot ROM older than 1.60. On one of these consoles (SCPH-30001, version 1.50), the first sound effect sent never ended: an older library of
// Sony keeps one of its two channels for the music and the other one for the effects, and audsrv does the reverse. There, no way leaves the effects to
// the library: in the one of the kit, the wait for the end, among the interrupts, has no limit, and the I/O processor could then never start again.
enum { CALMER = 1, LIB_KIT = 2, NOS_ENVOIS = 4, NOTRE_MUSIQUE = 8 };
#define N_MANIERES 4
static const u8 MANIERES[2][N_MANIERES] = {{CALMER, CALMER | LIB_KIT | NOS_ENVOIS, 0, CALMER | LIB_KIT | NOS_ENVOIS | NOTRE_MUSIQUE},
    {CALMER | LIB_KIT | NOS_ENVOIS, CALMER | LIB_KIT | NOS_ENVOIS | NOTRE_MUSIQUE, CALMER | NOS_ENVOIS | NOTRE_MUSIQUE, CALMER | LIB_KIT | NOS_ENVOIS}};
static int ancienne(void) { return *secours_console && strcmp(secours_console, "0160") < 0; }
#define PATIENCE_SON 20              // seconds for each step, and for each sound effect; well under one is enough for everything when all is well
int son_essai_bloque;                // tests: so many ways never answer; +10, +20: the I/O processor is stuck for good, with its interrupts on, off
                                     // +30: they start, but no sound effect ever arrives; 50: nothing at the start, all of them after a new start
static int maniere;                  // the one that worked
static volatile int reponse;         // -1: not yet
static const char *volatile etape;   // what the start is doing
static volatile int pas_faits;       // how far it is: it changes with each step and with each sound effect
static int s_battement;
static char trouve[2][88];           // the state of the sound chip at the very start: said again if all is lost

#define MODULE(nom, r) ({extern unsigned char nom##_irx[]; extern unsigned int size_##nom##_irx; SifExecModuleBuffer(nom##_irx, size_##nom##_irx, 0, NULL, r);})
#define ABSENT(id, r) ((id) < 0 || ((r) & 3) == 1)   // not loaded, or it did not stay

static void lire_iop(void *la, void *ici, int n)       // 64 bytes at most from the memory of the I/O processor
{
    static u8 ligne[64] __attribute__((aligned(64)));  // a whole line of the cache, always read outside of it: nothing old can be seen there
    SifRpcReceiveData_t d;
    SifWriteBackDCache(ligne, sizeof ligne);
    SifRpcGetOtherData(&d, la, ligne, n, 0);
    memcpy(ici, UNCACHED_SEG(ligne), n);
}

static void calmer(void)             // iop/silence.c
{
    static struct { u32 essais, bon, canaux[2], signaux[2]; u16 reglage[2], etat[2], automatique[2], reglage_apres[2], etat_apres[2], reste[2]; u32 autour[4]; } r __attribute__((aligned(64)));
    extern unsigned char silence_irx[];
    extern unsigned int size_silence_irx;
    char adresse[12];
    int rendu = 0;
    void *la = SifAllocIopHeap(sizeof r);
    sprintf(adresse, "%x", (unsigned)la);
    const int id = SifExecModuleBuffer(silence_irx, size_silence_irx, strlen(adresse) + 1, adresse, &rendu);
    memset(&r, 0, sizeof r);
    if (la) {
        lire_iop(la, &r, sizeof r);
        SifFreeIopHeap(la);
    }
    char dit[2][88];
    snprintf(dit[0], sizeof dit[0], "sound chip as found: %04x %04x, %04x %04x, %x %x (module %d, %x)", r.reglage[0], r.reglage[1], r.etat[0], r.etat[1],
             r.automatique[0], r.automatique[1], id, rendu);
    snprintf(dit[1], sizeof dit[1], "its transfers: %08x %08x, %08x %08x", (unsigned)r.canaux[0], (unsigned)r.canaux[1], (unsigned)r.signaux[0], (unsigned)r.signaux[1]);
    for (int i = 0; i < 2; i++) {
        secours_note("%s", dit[i]);
        if (!*trouve[i])
            memcpy(trouve[i], dit[i], sizeof trouve[i]);
    }
    secours_note("sound chip after %u: %s, %04x %04x, %04x %04x", (unsigned)r.essais, r.bon ? "answers" : "NO ANSWER", r.reglage_apres[0], r.reglage_apres[1],
                 r.etat_apres[0], r.etat_apres[1]);
    secours_note("around it: interrupts %x of %x, gates %08x %08x", (unsigned)r.autour[0], (unsigned)r.autour[1], (unsigned)r.autour[2], (unsigned)r.autour[3]);
}

static void *bilan_envois;           // where iop/envoi.c counts, in the memory of the I/O processor
static int envois(int *r, int musique)
{
    extern unsigned char envoi_irx[];
    extern unsigned int size_envoi_irx;
    char adresse[12];
    bilan_envois = SifAllocIopHeap(32);
    sprintf(adresse, "%x", (unsigned)bilan_envois | (musique != 0));
    return SifExecModuleBuffer(envoi_irx, size_envoi_irx, strlen(adresse) + 1, adresse, r);
}

static struct { u32 envois, octets, retards, vues, blocs, bloques, ecrits, pire, reste[8]; } b __attribute__((aligned(64)));
static void lire_bilan(void)
{
    memset(&b, 0, sizeof b);
    if (bilan_envois)
        lire_iop(bilan_envois, &b, 32);
}

static int envois_bons(int ms)       // audsrv does not know that one of them was given up
{
    lire_bilan();
    secours_note("sound effects: %u sent in %d ms, %u late, %u seen", (unsigned)b.envois, ms, (unsigned)b.retards, (unsigned)b.vues);
    printf("PORTAGE: %u sound effects sent our way in %d ms, %u bytes, %u late, %u seen\n", (unsigned)b.envois, ms, (unsigned)b.octets, (unsigned)b.retards, (unsigned)b.vues);
    return b.envois == BRUIT_CHAMBRE && !b.retards;
}

static int file_avance(void)         // the music goes out, and at its pace: the clock of the game depends on it
{
    static s16 rien[4410];           // 50 ms of silence, added to those it begins with
    audsrv_play_audio((const char *)rien, sizeof rien);
    const int depart = audsrv_queued();
    const u32 t = cycles();
    int reste;
    u32 ms;
    do {
        reste = audsrv_queued();
        ms = (cycles() - t) / 294912;
    } while (reste > depart / 4 && ms < 1000);
    const u32 parti = (depart - reste) * 10 / 1764;
    secours_note("music queue: %u ms of sound gone in %u", (unsigned)parti, (unsigned)ms);
    printf("PORTAGE: music queue, %u ms of sound gone in %u\n", (unsigned)parti, (unsigned)ms);
    return ms < 1000 && ms * 3 > parti;
}

static int charger_bruits(const char *genre, int premier, int n, void *(*chercher)(const char *, u32 *));

static int modules(int m)
{
    const int facon = MANIERES[ancienne()][m];
    int r = 0, id;
    etape = "loader";
    SifInitIopHeap();
    SifLoadFileInit();
    const int lmb = sbv_patch_enable_lmb();
    etape = "sound chip";
    if (son_essai_bloque % 10 > m && son_essai_bloque < 30) {
        printf("PORTAGE: test, the sound does not answer\n");
        SifLoadModule(son_essai_bloque < 10 ? "host:panne_fil.irx" : son_essai_bloque < 20 ? "host:panne_boucle.irx" : "host:panne_coupe.irx", 0, NULL);
    }
    if (facon & CALMER)
        calmer();
    etape = "sound library";
    id = facon & LIB_KIT ? -1 : SifLoadStartModule("rom0:LIBSD", 0, NULL, &r);
    const int console = !ABSENT(id, r);
    if (!console)
        id = MODULE(libsd, &r);
    secours_note("sound library of the %s: %d, %x", console ? "console" : "kit", id, r);
    if (son_essai_bloque % 10 > m && son_essai_bloque >= 30)
        SifLoadModule("host:panne_envoi.irx", 0, NULL);
    r = 0;
    if (facon & NOS_ENVOIS) {
        id = envois(&r, facon & NOTRE_MUSIQUE);
        secours_note("sound effects%s sent our way: %d, %x", facon & NOTRE_MUSIQUE ? " and music" : "", id, r);
        if (ABSENT(id, r))
            return 0;                // the library would send them, and we would not know it
        r = 0;
    }
    etape = "sound server";
    id = MODULE(audsrv, &r);
    secours_note("sound server: %d, %x, %d", id, r, lmb);
    if (ABSENT(id, r))
        return 0;
    etape = "first call to it";
    if ((r = audsrv_init())) {
        secours_note("sound server: error %d", r);
        return 0;
    }
    etape = "sound settings";
    struct audsrv_fmt_t f = {44100, 16, 2};
    audsrv_adpcm_init();
    audsrv_set_format(&f);
    audsrv_set_volume(force_musique);
    etape = "sound effects";
    const u32 t = cycles();
    if (!charger_bruits("bruit%02d.vag", 0, BRUIT_CHAMBRE, fichier_present)) {
        secours_note("sound effects: refused");
        return 0;
    }
    const int ms = (cycles() - t) / 294912;
    if (!(facon & NOS_ENVOIS))
        secours_note("sound effects: sent in %d ms", ms);
    else if (!envois_bons(ms))
        return 0;
    etape = "music queue";
    const int avance = file_avance();
    if (facon & NOTRE_MUSIQUE) {
        lire_bilan();
        secours_note("music our way: %u blocks, %u stuck, %u by hand, longest %u ms", (unsigned)b.blocs, (unsigned)b.bloques, (unsigned)b.ecrits, (unsigned)b.pire);
        printf("PORTAGE: music our way, %u blocks, %u stuck, %u by hand, longest %u ms\n", (unsigned)b.blocs, (unsigned)b.bloques, (unsigned)b.ecrits, (unsigned)b.pire);
    } else if (!avance)
        secours_puce();              // what its channel was doing
    if (!avance)
        return 0;
    printf("PORTAGE: sound ready, %d bytes of queue, way %d (%d)\n", audsrv_available(), m + 1, facon);
    return 1;
}

static void fil_modules(void *a)
{
    (void)a;
    reponse = modules(maniere);
    SleepThread();
}

static int battement(int cause)
{
    (void)cause;
    iSignalSema(s_battement);
    ExitHandler();
    return 0;
}

static int lancer_modules(void)
{
    // audsrv_init was not made to be called twice: its thread is still there, with its queue of requests
    extern struct { u32 autres[10]; int *file; } _sif_rpc_data;      // file: the first queue, which begins with the number of its thread
    if (_sif_rpc_data.file) {
        TerminateThread(*_sif_rpc_data.file);
        DeleteThread(*_sif_rpc_data.file);
        _sif_rpc_data.file = NULL;
    }
    static u8 pile[16384] __attribute__((aligned(16)));
    ee_thread_t t = {0};
    t.func = fil_modules;
    t.stack = pile;
    t.stack_size = sizeof pile;
    t.gp_reg = &_gp;
    t.initial_priority = 63;         // just above the main one
    pas_faits = 0;
    reponse = -1;
    s_battement = semaphore(0, 1);
    const int coup = AddIntcHandler(INTC_VBLANK_E, battement, 0), fil = CreateThread(&t);
    StartThread(fil, NULL);
    const char *la = NULL;
    for (int i = 0, vus = 0; reponse < 0 && i < 60 * (son_essai_bloque ? 5 : PATIENCE_SON); i++) {     // the threads of audsrv are below this one: it has to sleep
        WaitSema(s_battement);
        if (la != etape || vus != pas_faits) {
            la = etape;
            vus = pas_faits;
            i = 0;
            secours_avance();
        }
    }
    RemoveIntcHandler(INTC_VBLANK_E, coup);
    if (reponse < 0) {
        char ou[40];
        snprintf(ou, sizeof ou, pas_faits ? "%s, %d done" : "%s", etape, pas_faits);
        secours_constat(ou);
        secours_puce();
    }
    TerminateThread(fil);
    DeleteThread(fil);
    DeleteSema(s_battement);
    return reponse == 1;
}

static void souffler(void)           // three seconds after a new start of the I/O processor
{
    for (int i = 0; i < 30; i++)
        for (u32 t = cycles(); cycles() - t < 29491200;)
            ;
}

static void sans_son(void)
{
    muet = 1;
    for (int i = 0; i < N_BRUITS; i++)
        bruits[i].size = 0;          // audsrv may never answer again: nothing is asked of it any more
    muet_file = 0;
    muet_cycles = cycles();
    printf("ERROR: no sound\n");
}

int son_avant(void) { return !muet && maniere > 0; }

int son_init(int premiere)
{
    // The first way comes after the controllers and a first file. The next ones change everything that comes before the sound: it starts alone, three
    // seconds after the reset, and the controllers then have the modules of the kit.
    static char bilans[N_MANIERES][88];
    int bon = premiere >= N_MANIERES;
    if (bon)
        sans_son();
    for (maniere = bon ? 0 : premiere; !bon && maniere < N_MANIERES; maniere += !bon) {
        if (maniere) {
            secours_note("I/O processor reset, then the sound another way: please wait");
            if (!ancienne())
                manette_prudente();  // the modules of the old ones have just answered
            iop_neuf();
            souffler();
            secours_note("sound modules, way %d", maniere + 1);
        }
        bon = lancer_modules();
        if (!bon)
            snprintf(bilans[maniere], sizeof bilans[0], "way %d, %s %d: %.46s", maniere + 1, etape, pas_faits, reponse < 0 ? secours_lieu : "refused");
    }
    if (!bon) {
        secours_note("I/O processor reset, then the game without sound: please wait");
        sans_son();
        if (!ancienne())
            manette_prudente();
        iop_neuf();
    }
    if (maniere && !iop_suite())
        return 0;
    if (!bon || (maniere && strstr(version, "beta"))) {
        for (int i = 0; i < 2 && *trouve[0]; i++)
            secours_note("first: %.69s", trouve[i]);
        for (int i = premiere; i < (bon ? maniere : N_MANIERES); i++)
            secours_note("%.76s", bilans[i]);
        secours_pause(bon ? "The sound started another way. Please take a photo of this screen,\n   then press any button: the game goes on."
                          : "The sound does not start on this console. Please take a photo of this screen,\n   then press any button: the game goes on without sound.");
    }
    reserve = memalign(64, RESERVE * SECTEUR);
    s_image = semaphore(0, 1);
    s_place = semaphore(0, 4);
    s_fini = semaphore(0, 1);
    s_verrou = semaphore(1, 1);
    fil_son = fil_lancer(fil_melange, 20);
    fil_lancer(fil_lecture, 30);
    s_change = semaphore(0, 1);
    fil_lancer(fil_changement, 60);
    AddIntcHandler(INTC_VBLANK_S, image_debut, 0);
    EnableIntc(INTC_VBLANK_S);
    return 1;
}

// ---- changes of music in the menus: the fades are counted here, the slow part (the disc) is done by a thread ----
static struct {
    char nom[24];                    // "": silence
    float debut, duree, sortie, entree;
} change;
enum { C_RIEN, C_SORTIE, C_OUVERTURE, C_JOUE, C_FIN };
static int c_etape, c_images;
static volatile int c_ouvre;         // the thread is opening the file

static int ouvrir(const char *nom, float debut);
static void fermer(void);
static void depart(float attente, float entree);

static void fil_changement(void *a)
{
    (void)a;
    for (;;) {
        WaitSema(s_change);
        fermer();
        if (*change.nom && ouvrir(change.nom, change.debut)) {
            en_boucle = 1;
            depart(0, change.entree);
        }
        c_ouvre = 0;
    }
}

static void laisser_ouvrir(void)     // the other functions wait for the end of an opening
{
    while (c_ouvre)  // it has a higher priority than us
        panne_guetter();
    c_etape = C_RIEN;
}

static int pas_sortie(float duree) { return duree > 0 ? (int)(volume / (duree * e.cadence)) + 1 : 65536; }   // from where the volume is

void musique_changer(const char *nom, float debut, float duree, float sortie, float entree)
{
    laisser_ouvrir();
    strncpy(change.nom, nom ? nom : "", sizeof change.nom - 1);
    change.debut = debut;
    change.duree = duree;
    change.sortie = sortie;
    change.entree = entree;
    c_etape = C_SORTIE;
    // the time of the fade passes even in silence
    const int entendue = en_marche && volume;
    c_images = (int)(sortie * 60) + (entendue ? 2 : 0);
    if (entendue)
        vol_pas = pas_sortie(sortie);
}

void musique_image(void)
{
    horloge++;
    if (c_etape == C_RIEN || c_ouvre || (c_images > 0 && --c_images))
        return;
    if (c_etape == C_SORTIE) {
        c_etape = C_OUVERTURE;
        c_ouvre = 1;
        SignalSema(s_change);
    } else if (c_etape == C_OUVERTURE) {
        c_etape = change.duree > 0 && en_marche ? C_JOUE : C_RIEN;
        c_images = (int)((change.duree + change.entree) * 60);
    } else if (c_etape == C_JOUE) {  // the end of an excerpt, which then starts again
        c_etape = C_SORTIE;
        c_images = (int)(change.entree * 60) + 2;
        vol_pas = pas_sortie(change.entree);
    }
}

int musique_ouvrir(const char *nom, float debut)
{
    laisser_ouvrir();
    return ouvrir(nom, debut);
}

static int ouvrir(const char *nom, float debut)
{
    char chemin[CHEMIN_MAX];
    static u8 tete[SECTEUR] __attribute__((aligned(64)));
    fermer();
    en_boucle = 0;
    fichier_chemin(chemin, nom);
    secours_note("music %s", chemin);
    memset(tete, 0, sizeof tete);      // of the previous one: it would look right
    SyncDCache(tete, tete + sizeof tete);
    fichier = disque_ouvrir(nom);
    if (fichier < 0 || disque_lire(fichier, tete, SECTEUR, tete_juste, 0) != SECTEUR || memcmp(tete, "MUS1", 4)) {
        printf("ERROR: music %s\n", chemin);
        fermer();
        return 0;
    }
    memcpy(&e, tete, sizeof e);
    if (debut < 0)
        debut += (float)e.total / e.cadence;
    lus = pris = debut > 0 ? (u32)(debut * e.cadence / e.trames) % e.secteurs : 0;
    disque_placer(fichier, (lus + 1) * SECTEUR);
    memset(histoire, 0, sizeof histoire);
    // first buffer read here, before the start
    while (lus < (u32)e.secteurs && lus - pris <= RESERVE - LECTURE)
        if (!lire_suite())
            return 0;
    return 1;
}

void musique_depart(float attente) { depart(attente, 0); }

static void depart(float attente, float entree)
{
    WaitSema(s_verrou);
    silence = origine = (s32)(attente * e.cadence);
    soumis = premier = pris * e.trames;
    a_sauter = 0;
    h_valide = 0;
    h_fige = soumis;
    voix = 256;
    volume = entree > 0 ? 0 : 65536;
    montee = entree > 0 ? (int)(65536 / (entree * e.cadence)) + 1 : 0;
    vol_pas = -montee;
    en_pause = 0;
    sec = retenue;
    son_mesures = (MesuresSon){0, 1 << 30, 1 << 30, 0, 0, 0};
    en_marche = 1;
    SignalSema(s_verrou);
}

// Samples heard since the start, including the initial silence
static float position(void)
{
    if (!h_valide)
        return h_fige;
    DIntr();
    float p = h_pos;
    u32 t = h_cycles;
    EIntr();
    return p + (cycles() - t) * (e.cadence / HZ);
}

void musique_pause(int oui)
{
    if (fichier < 0)
        return;
    WaitSema(s_verrou);
    if (oui && !en_pause) {
        if (h_valide)
            figer();
        en_pause = 1;
    } else if (!oui)
        en_pause = 0;
    SignalSema(s_verrou);
}

void musique_boucle(int oui) { en_boucle = oui; }

static int dix(int v) { return v < 0 ? 0 : v > 10 ? 10 : v; }
void musique_volume(int v)
{
    force_musique = MUSIQUE[dix(v)];
    if (!muet)
        audsrv_set_volume(force_musique);
}
void bruits_volume(int v)
{
    force_bruits = BRUITS[dix(v)];
    force_logo = LOGO[dix(v)];
}

void musique_fondu(float duree)
{
    laisser_ouvrir();
    vol_pas = pas_sortie(duree);
}

void musique_fermer(void)
{
    laisser_ouvrir();
    fermer();
}

static void fermer(void)
{
    WaitSema(s_verrou);
    en_marche = sec = 0;
    SignalSema(s_verrou);
    if (fichier >= 0) {
        while (PollSema(s_fini) >= 0)
            ;
        SignalSema(s_place);  // waits for the current read to finish
        if (disque_est_principal())
            while (PollSema(s_fini) < 0)
                panne_guetter();
        else
            WaitSema(s_fini);
        disque_fermer(fichier);
        fichier = -1;
    }
}

void musique_voix(int pour_cent) { voix = pour_cent * 256 / 100; }

s32 musique_temps(void)
{
    return e.cadence ? (s32)((position() - origine) * (100000.0f / e.cadence)) : 0;
}

s32 musique_duree(void) { return (s32)(e.total * (100000.0f / e.cadence)); }
int musique_a_sec(void) { return en_marche && !en_pause ? sec : 0; }
int musique_prete(void) { return !musique_a_sec() || assez(); }

void musique_retenir(int oui)
{
    WaitSema(s_verrou);
    retenue = oui;
    if (!oui)
        sec = sec != 0;
    else if (en_marche && !en_pause && !sec) {
        if (h_valide)
            figer();
        sec = 1;
    }
    SignalSema(s_verrou);
}

int musique_verifier(const char *sortie, int secteurs)
{
    int f = open(sortie, O_CREAT | O_WRONLY | O_TRUNC, 0666), n = 0;
    memset(histoire, 0, sizeof histoire);
    for (int i = 0; i < secteurs && i < (int)lus; i++) {
        u32 t0 = cycles();
        int k = decoder(reserve + i * SECTEUR, pcm, 256);
        son_mesures.decodage = cycles() - t0;
        n += write(f, pcm, k * 4) == k * 4;
    }
    close(f);
    memset(histoire, 0, sizeof histoire);
    return n;
}

static int charger_bruits(const char *genre, int premier, int n, void *(*chercher)(const char *, u32 *))
{
    int bons = 0;
    for (int i = muet ? n : 0; i < n; i++) {
        char nom[20];
        u32 taille;
        sprintf(nom, genre, i);
        void *d = chercher(nom, &taille);
        int r = d ? audsrv_load_adpcm(&bruits[premier + i], d, taille) : -1;
        pas_faits++;
        if (r != 0) {
            printf("ERROR: sound effect %s (%d)\n", nom, r);
            bruits[premier + i].size = 0;
        } else {
            const u32 *h = d;             // header made by outils/musique.py: ..., pitch (4096 = 48 kHz), samples
            durees[premier + i] = h[3] * 60.0f / (48000 / 4096.0f * h[2]) + 2;
            bons++;
        }
    }
    return muet || bons == n;
}

void bruits_chambre(void)
{
    if (!bruits[BRUIT_CHAMBRE].size)  // they then stay in the sound memory
        charger_bruits("son%02d.vag", BRUIT_CHAMBRE, BRUIT_GENERIQUE - BRUIT_CHAMBRE, fichier_charger);
}

void bruits_generique(void)
{
    if (!bruits[BRUIT_GENERIQUE].size)
        charger_bruits("gen%d.vag", BRUIT_GENERIQUE, BRUIT_LOGOS - BRUIT_GENERIQUE, fichier_charger);
}

void bruits_logos(void)
{
    if (!bruits[BRUIT_LOGOS].size)
        charger_bruits("sega%d.vag", BRUIT_LOGOS, BRUIT_DLC - BRUIT_LOGOS, fichier_charger);
}

int bruit_dlc(int oui)      // the sound memory only takes back its end: this one always comes after all the others, and leaves before they do
{
    if (!muet && bruits[BRUIT_DLC].size) {
        bruits_taire();
        audsrv_free_adpcm(&bruits[BRUIT_DLC]);
        bruits[BRUIT_DLC].size = 0;
    }
    return oui && fichier_present("clic.vag", NULL) && charger_bruits("clic.vag", BRUIT_DLC, 1, fichier_present) ? BRUIT_DLC : -1;
}

void bruits_taire(void)
{
    for (int i = muet ? 24 : 0; i < 24; i++)
        audsrv_adpcm_set_volume(i, 0);
    memset(entendus, 0, sizeof entendus);
}

void bruit_couper(int canal)
{
    for (int i = 0; i < ENSEMBLE; i++)
        if (canal >= 0 && entendus[i].canal == canal && entendus[i].fin > horloge) {
            audsrv_adpcm_set_volume(canal, 0);
            entendus[i].fin = 0;
        }
}

int bruit_jouer(int n)
{
    if (muet || (u32)n >= N_BRUITS || !bruits[n].size)
        return -1;
    int v = 0, canal = -1;
    for (int i = 0; i < ENSEMBLE; i++) {    // instead of one that is over, otherwise of the oldest
        if (entendus[i].fin <= horloge) {
            v = i;
            break;
        }
        if (entendus[i].debut < entendus[v].debut)
            v = i;
    }
    if (entendus[v].fin > horloge)
        audsrv_adpcm_set_volume(entendus[v].canal, 0);
    for (int i = 0; i < 4 && canal < 0; i++) {  // a channel whose sound is not finished refuses it: the next one may be free
        audsrv_adpcm_set_volume(voie_bruit, n == BRUIT_LOGOS ? force_logo : force_bruits);
        if (audsrv_ch_play_adpcm(voie_bruit, &bruits[n]) >= 0)
            canal = voie_bruit;
        voie_bruit = (voie_bruit + 1) % 24;
    }
    entendus[v].canal = canal;
    entendus[v].debut = ++joues;
    entendus[v].fin = canal < 0 ? 0 : horloge + durees[n];
    son_mesures.bruits++;
    son_mesures.muets += canal < 0;
    return canal;
}

// ---- the I/O processor starts again ----
void son_arreter(void)
{
    const u32 debut = disque_heure;
    int libre = 0;
    while (!(libre = PollSema(s_verrou) >= 0) && disque_heure - debut < 60)
        ;
    if (h_valide)
        figer();
    if (en_marche)
        sec = sec ? sec : 1;     // it starts again once there is enough to play
    gel = 1;
    if (libre)
        SignalSema(s_verrou);
    while (gel == 1 && disque_heure - debut < 90)      // the mixing thread notes it at its next turn
        ;
    if (gel == 1) {              // it is waiting for an answer that will never come
        TerminateThread(fil_son);
        DeleteThread(fil_son);
        fil_son = 0;
        DeleteSema(s_verrou);
        s_verrou = semaphore(1, 1);
    }
}

int son_relancer(void)
{
    const int avait = !muet;
    if (son_essai_bloque == 50)
        son_essai_bloque = 9;
    if (son_avant())
        souffler();
    if (avait && !lancer_modules())
        sans_son();              // the game goes on, in silence
    if (muet) {
        memset(entendus, 0, sizeof entendus);
        if (!fil_son)
            fil_son = fil_lancer(fil_melange, 20);
        gel = 0;
        return !avait;
    }
    // the sound memory was empty; the first ones are back: what is still in a pack goes back in, the rest is read again when it is needed
    static const struct { const char *genre; int de, a; } GROUPES[] = {{"son%02d.vag", BRUIT_CHAMBRE, BRUIT_GENERIQUE},
        {"gen%d.vag", BRUIT_GENERIQUE, BRUIT_LOGOS}, {"sega%d.vag", BRUIT_LOGOS, BRUIT_DLC}, {"clic.vag", BRUIT_DLC, N_BRUITS}};
    for (int i = 0; i < 4; i++) {
        char nom[20];
        sprintf(nom, GROUPES[i].genre, 0);
        if (bruits[GROUPES[i].de].size && fichier_present(nom, NULL))
            charger_bruits(GROUPES[i].genre, GROUPES[i].de, GROUPES[i].a - GROUPES[i].de, fichier_present);
        else
            for (int k = GROUPES[i].de; k < GROUPES[i].a; k++)
                bruits[k].size = 0;
    }
    memset(entendus, 0, sizeof entendus);
    if (!fil_son)
        fil_son = fil_lancer(fil_melange, 20);
    gel = 0;
    return 1;
}
