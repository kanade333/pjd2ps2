// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "son.h"
#include "affichage.h"
#include "disque.h"
#include "fichiers.h"
#include "panne.h"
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
#define FIN_PROCHE 9000      // bytes left in audsrv when silence has to come: three frames. Once empty, it would play its last tenth of a second forever
#define REPRISE 32           // sectors read before the music starts again
#define HZ 294912000.0f

extern unsigned char audsrv_irx[];
extern unsigned int size_audsrv_irx;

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
        int file = audsrv_queued();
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
            audsrv_play_audio((char *)(pcm + debut * 2), n * 4);
            soumis += n;
            file += n * 4;
        }
        if (tard && file < FIN_PROCHE) {
            figer();
            sec = 1;
            son_mesures.ruptures++;
            memset(pcm, 0, sizeof pcm);
            audsrv_play_audio((char *)pcm, sizeof pcm);
        }
        son_mesures.remplie = 1;
        SignalSema(s_verrou);
    }
}

static int s_change;                 // of the thread that changes the music in the menus
static void fil_changement(void *a);

static int modules(void)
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
    audsrv_set_volume(force_musique);
    printf("PORTAGE: sound ready, %d bytes of queue\n", audsrv_available());
    return 1;
}

int son_init(void)
{
    if (!modules())
        return 0;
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
void musique_volume(int v) { audsrv_set_volume(force_musique = MUSIQUE[dix(v)]); }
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
    for (int i = 0; i < n; i++) {
        char nom[20];
        u32 taille;
        sprintf(nom, genre, i);
        void *d = chercher(nom, &taille);
        int r = d ? audsrv_load_adpcm(&bruits[premier + i], d, taille) : -1;
        if (r != 0) {
            printf("ERROR: sound effect %s (%d)\n", nom, r);
            bruits[premier + i].size = 0;
        } else {
            const u32 *h = d;             // header made by outils/musique.py: ..., pitch (4096 = 48 kHz), samples
            durees[premier + i] = h[3] * 60.0f / (48000 / 4096.0f * h[2]) + 2;
            bons++;
        }
    }
    return bons == n;
}

int bruits_charger(void) { return charger_bruits("bruit%02d.vag", 0, BRUIT_CHAMBRE, fichier_charger); }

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
    if (bruits[BRUIT_DLC].size) {
        bruits_taire();
        audsrv_free_adpcm(&bruits[BRUIT_DLC]);
        bruits[BRUIT_DLC].size = 0;
    }
    return oui && fichier_present("clic.vag", NULL) && charger_bruits("clic.vag", BRUIT_DLC, 1, fichier_present) ? BRUIT_DLC : -1;
}

void bruits_taire(void)
{
    for (int i = 0; i < 24; i++)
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
    if ((u32)n >= N_BRUITS || !bruits[n].size)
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
    // audsrv_init was not made to be called twice: its thread is still there, with its queue of requests
    extern struct { u32 autres[10]; int *file; } _sif_rpc_data;      // file: the first queue, which begins with the number of its thread
    if (_sif_rpc_data.file) {
        TerminateThread(*_sif_rpc_data.file);
        DeleteThread(*_sif_rpc_data.file);
        _sif_rpc_data.file = NULL;
    }
    if (!modules())
        return 0;
    // the sound memory is empty: what is still in a pack goes back in, the rest is read again when it is needed
    static const struct { const char *genre; int de, a; } GROUPES[] = {{"bruit%02d.vag", 0, BRUIT_CHAMBRE}, {"son%02d.vag", BRUIT_CHAMBRE, BRUIT_GENERIQUE},
        {"gen%d.vag", BRUIT_GENERIQUE, BRUIT_LOGOS}, {"sega%d.vag", BRUIT_LOGOS, BRUIT_DLC}, {"clic.vag", BRUIT_DLC, N_BRUITS}};
    for (int i = 0; i < 5; i++) {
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
