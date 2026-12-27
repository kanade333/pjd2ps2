// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "son.h"
#include "affichage.h"
#include "fichiers.h"
#include "secours.h"
#include <audsrv.h>
#include <fcntl.h>
#include <iopheap.h>
#include <kernel.h>
#include <loadfile.h>
#include <malloc.h>
#include <sbv_patches.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define SECTEUR 2048
#define RESERVE 128          // sectors read ahead
#define LECTURE 16           // sectors per read
#define TRAMES_MAX 1792      // samples per sector, at most
#define FILE_MAX 18000        // bytes waiting in audsrv, at most (its ring holds 18800): about 100 ms
#define RETOUR 8             // sectors already played, kept for the pause
#define HZ 294912000.0f

extern unsigned char audsrv_irx[];
extern unsigned int size_audsrv_irx;

typedef struct {
    char magie[4];  // MUS1
    s32 voies, cadence, total, trames, secteurs, c1, c2;
} Entete;

MesuresSon son_mesures;
static Entete e;
static int fichier = -1;
static u8 *reserve;
static volatile u32 lus, pris;        // sectors
static volatile int en_marche, en_pause, en_boucle;
static volatile int voix = 256;       // out of 256
static int histoire[4][2], histoires[RETOUR][4][2];  // decoder state; states at the start of the last sectors
static s16 pcm[TRAMES_MAX * 2] __attribute__((aligned(64)));
static u32 silence;                   // samples of silence left before the start
static int a_sauter;                  // samples of the next sector already heard before the pause
static volatile int volume = 65536, vol_pas;  // out of 65536; vol_pas: decrease per sample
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
static int voie_bruit;

static int image_debut(int cause)
{
    (void)cause;
    iSignalSema(s_image);
    ExitHandler();
    return 0;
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
            if (i == e.trames - 1)
                volume = w;
        }
    return e.trames;
}

static int lire_suite(void)
{
    u32 ou = lus % e.secteurs, n = e.secteurs - ou < LECTURE ? e.secteurs - ou : LECTURE;
    if (n > RESERVE - lus % RESERVE)
        n = RESERVE - lus % RESERVE;
    if (!ou && lus)
        lseek(fichier, SECTEUR, SEEK_SET);
    int r = read(fichier, reserve + lus % RESERVE * SECTEUR, n * SECTEUR);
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

static void fil_melange(void *a)
{
    (void)a;
    for (;;) {
        WaitSema(s_image);
        int file = audsrv_queued();
        WaitSema(s_verrou);
        if (!en_marche || en_pause) {  // silence, so that the queue never runs empty
            memset(pcm, 0, sizeof pcm);
            for (; file + (int)sizeof pcm <= FILE_MAX; file += sizeof pcm)
                audsrv_play_audio((char *)pcm, sizeof pcm);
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
        while (file + e.trames * 4 <= FILE_MAX) {
            int n, debut = 0;
            if (silence) {
                n = silence < (u32)e.trames ? silence : (u32)e.trames;
                memset(pcm, 0, n * 4);
                silence -= n;
            } else if (pris < lus) {
                u32 t0 = cycles();
                if (pris % e.secteurs == 0)
                    memset(histoire, 0, sizeof histoire);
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
            } else
                break;  // the disc is late
            audsrv_play_audio((char *)(pcm + debut * 2), n * 4);
            soumis += n;
            file += n * 4;
        }
        son_mesures.remplie = 1;
        SignalSema(s_verrou);
    }
}

int son_init(void)
{
    int r;
    SifInitIopHeap();
    SifLoadFileInit();
    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();
    int a = SifLoadModule("rom0:LIBSD", 0, NULL);
    int b = SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, NULL, &r);
    int c = audsrv_init();
    if (a < 0 || b < 0 || c != 0) {
        printf("ERROR: sound, LIBSD %d audsrv %d init %d\n", a, b, c);
        return 0;
    }
    struct audsrv_fmt_t f = {44100, 16, 2};
    audsrv_adpcm_init();
    audsrv_set_format(&f);
    audsrv_set_volume(MAX_VOLUME);
    printf("PORTAGE: sound ready, %d bytes of queue\n", audsrv_available());
    reserve = memalign(64, RESERVE * SECTEUR);
    s_image = semaphore(0, 1);
    s_place = semaphore(0, 4);
    s_fini = semaphore(0, 1);
    s_verrou = semaphore(1, 1);
    fil_lancer(fil_melange, 20);
    fil_lancer(fil_lecture, 30);
    AddIntcHandler(INTC_VBLANK_S, image_debut, 0);
    EnableIntc(INTC_VBLANK_S);
    return 1;
}

int musique_ouvrir(const char *nom, float debut)
{
    char chemin[CHEMIN_MAX];
    static u8 tete[SECTEUR] __attribute__((aligned(64)));
    musique_fermer();
    en_boucle = 0;
    fichier_chemin(chemin, nom);
    secours_note("music %s", chemin);
    fichier = open(chemin, O_RDONLY);
    if (fichier < 0 || read(fichier, tete, SECTEUR) != SECTEUR || memcmp(tete, "MUS1", 4)) {
        printf("ERROR: music %s\n", chemin);
        musique_fermer();
        return 0;
    }
    memcpy(&e, tete, sizeof e);
    if (debut < 0)
        debut += (float)e.total / e.cadence;
    lus = pris = debut > 0 ? (u32)(debut * e.cadence / e.trames) % e.secteurs : 0;
    if (lus)
        lseek(fichier, (lus + 1) * SECTEUR, SEEK_SET);
    memset(histoire, 0, sizeof histoire);
    // first buffer read here, before the start
    while (lus < (u32)e.secteurs && lus - pris <= RESERVE - LECTURE)
        if (!lire_suite())
            return 0;
    return 1;
}

void musique_depart(float attente)
{
    WaitSema(s_verrou);
    silence = origine = (s32)(attente * e.cadence);
    soumis = premier = pris * e.trames;
    a_sauter = 0;
    h_valide = 0;
    h_fige = soumis;
    voix = 256;
    volume = 65536;
    vol_pas = 0;
    en_pause = 0;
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
        // the queue will be played to the end: we go back to the point being heard now
        h_fige = position();
        h_valide = 0;
        en_pause = 1;
        int p = (int)h_fige, q = p - origine;
        a_sauter = 0;
        silence = q < premier ? premier - q : 0;
        soumis = p;
        if (q >= premier && q / e.trames < (int)pris && (u32)(q / e.trames) + RETOUR >= pris) {
            pris = q / e.trames;
            a_sauter = q % e.trames;
            memcpy(histoire, histoires[pris % RETOUR], sizeof histoire);
        }
    } else if (!oui)
        en_pause = 0;
    SignalSema(s_verrou);
}

void musique_boucle(int oui) { en_boucle = oui; }

void musique_fondu(float duree) { vol_pas = duree > 0 ? (int)(65536 / (duree * e.cadence)) + 1 : 65536; }

void musique_fermer(void)
{
    WaitSema(s_verrou);
    en_marche = 0;
    SignalSema(s_verrou);
    if (fichier >= 0) {
        while (PollSema(s_fini) >= 0)
            ;
        SignalSema(s_place);  // waits for the current read to finish
        WaitSema(s_fini);
        close(fichier);
        fichier = -1;
    }
}

void musique_voix(int pour_cent) { voix = pour_cent * 256 / 100; }

s32 musique_temps(void)
{
    return e.cadence ? (s32)((position() - origine) * (100000.0f / e.cadence)) : 0;
}

s32 musique_duree(void) { return (s32)(e.total * (100000.0f / e.cadence)); }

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

static int charger_bruits(const char *genre, int premier, int n)
{
    int bons = 0;
    for (int i = 0; i < n; i++) {
        char nom[20];
        u32 taille;
        sprintf(nom, genre, i);
        void *d = fichier_charger(nom, &taille);
        int r = d ? audsrv_load_adpcm(&bruits[premier + i], d, taille) : -1;
        if (r != 0) {
            printf("ERROR: sound effect %s (%d)\n", nom, r);
            bruits[premier + i].size = 0;
        } else
            bons++;
    }
    return bons == n;
}

int bruits_charger(void) { return charger_bruits("bruit%02d.vag", 0, BRUIT_CHAMBRE); }

void bruits_chambre(void)
{
    if (!bruits[BRUIT_CHAMBRE].size)  // they then stay in the sound memory
        charger_bruits("son%02d.vag", BRUIT_CHAMBRE, BRUIT_GENERIQUE - BRUIT_CHAMBRE);
}

void bruits_generique(void)
{
    if (!bruits[BRUIT_GENERIQUE].size)
        charger_bruits("gen%d.vag", BRUIT_GENERIQUE, N_BRUITS - BRUIT_GENERIQUE);
}

void bruit_jouer(int n)
{
    if ((u32)n >= N_BRUITS || !bruits[n].size)
        return;
    int joue = 0;
    for (int i = 0; i < 4 && !joue; i++) {  // a channel whose sound is not finished refuses it: the next one may be free
        audsrv_adpcm_set_volume(voie_bruit, MAX_VOLUME);
        joue = audsrv_ch_play_adpcm(voie_bruit, &bruits[n]) >= 0;
        voie_bruit = (voie_bruit + 1) % 24;
    }
    son_mesures.bruits++;
    son_mesures.muets += !joue;
}
