// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "video.h"
#include "affichage.h"
#include "disque.h"
#include "fichiers.h"
#include "panne.h"
#include <ee_regs.h>
#include <kernel.h>
#include <libmpeg.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLOC UNITE
#define N_BLOCS 32      // 2 MB: 8 s ahead
#define LECTURE 8       // blocks read in a row: the drive head moves less often between the video and the sound
#define IMAGE (VIDEO_L * VIDEO_H * 4)
#define DUREE(n) ((s32)((n) * 100100LL / 30))  // 29.97 frames per second

MesuresVideo video_mesures;
static int fichier = -1, s_place, s_lu, s_arrete;
static u8 *reserve, *images[2];
static int tailles[N_BLOCS];
static volatile u32 lus, pris;       // blocks
static volatile int tout_lu, arret;
static int en_cours;                 // a block is on its way to the IPU
static int decodees, balayages, nouvelle, finie;
static const u32 *sommes;            // of its blocks

static void fil_video(void *a)
{
    (void)a;
    for (;;) {
        WaitSema(s_place);
        while (!arret && !tout_lu && lus - pris <= N_BLOCS - LECTURE)
            for (int i = 0; i < LECTURE && !arret && !tout_lu; i++) {
                int n = disque_lire(fichier, reserve + lus % N_BLOCS * BLOC, BLOC, sommes ? fichier_juste : NULL, (u32)(sommes + lus));
                if (n > 0) {
                    tailles[lus % N_BLOCS] = n;
                    lus++;
                }
                if (n < BLOC)
                    tout_lu = 1;
                SignalSema(s_lu);
            }
        if (arret)
            SignalSema(s_arrete);
    }
}

// The IPU has consumed the previous block: give it the next one. 0: there are none left.
static int donner(void *a)
{
    (void)a;
    while (*R_EE_D4_CHCR & 0x100)
        ;
    if (en_cours) {
        en_cours = 0;
        pris++;
        SignalSema(s_place);
    }
    for (;;) {
        int dernier = tout_lu;  // read before `lus`: the thread stores the block, then announces the end
        if (lus != pris)
            break;
        if (dernier)
            return 0;
        video_mesures.attentes++;
        while (PollSema(s_lu) < 0)
            panne_guetter();
    }
    *R_EE_D4_MADR = (u32)(reserve + pris % N_BLOCS * BLOC) & 0x1fffffff;
    *R_EE_D4_QWC = tailles[pris % N_BLOCS] / 16;
    *R_EE_D4_CHCR = 0x101;
    en_cours = 1;
    return 1;
}

static void *sequence(void *a, MPEGSequenceInfo *info)
{
    (void)a;
    if (info->m_Width != VIDEO_L || info->m_Height != VIDEO_H) {
        printf("ERROR: video of %d x %d\n", info->m_Width, info->m_Height);
        finie = 1;
    }
    return images[0];
}

static void decoder(void)
{
    s64 pts;
    u32 t = cycles();
    if (!MPEG_Picture(images[decodees & 1], &pts))
        finie = 1;
    else {
        decodees++;
        nouvelle = 1;
    }
    t = cycles() - t;
    if (t > video_mesures.decodage)
        video_mesures.decodage = t;
}

int video_presente(const char *nom)
{
    int f = disque_ouvrir(nom);
    if (f >= 0)
        disque_fermer(f);
    return f >= 0;
}

int video_ouvrir(const char *nom)
{
    static s64 pts;
    video_fermer();
    fichier = disque_ouvrir(nom);
    if (fichier < 0) {
        printf("ERROR: %s not found\n", nom);
        return 0;
    }
    sommes = fichier_sommes(nom, disque_taille(fichier));
    if (!s_place) {
        ee_sema_t s = {0};
        s.max_count = 1;
        s_place = CreateSema(&s);
        s_lu = CreateSema(&s);
        s_arrete = CreateSema(&s);
        fil_lancer(fil_video, 32);
    }
    aff_attendre();
    reserve = memalign(64, N_BLOCS * BLOC);
    images[0] = memalign(64, 2 * IMAGE);
    images[1] = images[0] + IMAGE;
    if (!reserve || !images[0]) {
        printf("ERROR: video, memory\n");
        video_fermer();
        return 0;
    }
    memset(images[0], 0, 2 * IMAGE);
    FlushCache(0);  // the IPU and the disc write directly to memory
    lus = pris = tout_lu = arret = en_cours = decodees = balayages = nouvelle = finie = 0;
    video_mesures = (MesuresVideo){0, 0, 0};
    SignalSema(s_place);
    MPEG_Initialize(donner, NULL, sequence, NULL, &pts);
    decoder();
    if (finie) {
        printf("ERROR: %s unreadable\n", nom);
        video_fermer();
        return 0;
    }
    video_mesures.decodage = video_mesures.attentes = 0;  // the first one waited for the disc
    return 1;
}

int video_avancer(s32 t)
{
    int n = 0;
    if (fichier < 0)
        return 0;
    balayages++;
    while (!finie && n < 4) {
        // two fields per frame; one more or one less only if the gap with the sound becomes clear
        s32 retard = t - DUREE(decodees);
        if (retard < (n ? DUREE(1) : balayages >= 2 ? -1200 : 1000))
            break;
        decoder();
        n++;
    }
    if (n)
        balayages = 0;
    if (n > 1)
        video_mesures.sautees += n - 1;
    return !finie;
}

const u8 *video_image(void)
{
    if (!nouvelle)
        return NULL;
    nouvelle = 0;
    return images[(decodees - 1) & 1];
}

void video_revenir(void) { nouvelle = decodees > 0; }

void video_fermer(void)
{
    if (fichier < 0)
        return;
    if (reserve && images[0]) {
        aff_attendre();
        // cutting the DMA to the IPU: all channels paused while its own is stopped
        u32 v = *R_EE_D_ENABLER;
        *R_EE_D_ENABLEW = v | 0x10000;
        *R_EE_D4_CHCR = 0;
        *R_EE_D4_QWC = 0;
        *R_EE_D_ENABLEW = v & ~0x10000;
        MPEG_Destroy();
        arret = 1;
        while (PollSema(s_arrete) >= 0)
            ;
        SignalSema(s_place);
        while (PollSema(s_arrete) < 0)
            panne_guetter();
    }
    disque_fermer(fichier);
    fichier = -1;
    decodees = nouvelle = 0;
    free(reserve);
    free(images[0]);
    reserve = images[0] = NULL;
}
