// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "disque.h"
#include "fichiers.h"
#include "panne.h"
#include <fcntl.h>
#include <kernel.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define N_OUVERTS 6
#define N_DEMANDES 8     // at most one for each thread that reads: the game, the file asked for in advance, the music, its changes, the video, the card
#define SIESTE 30        // vertical blanks between two tries

typedef struct {
    char nom[24];
    int pris, fd;                // fd: -1 when it has to be opened again
    u32 taille, place, tete;     // place: where the next read starts; tete: where the file is
    int cru;                     // it is not the one the sums were made from: no longer checked
} Ouvert;

enum { OUVRIR = 1, LIRE, FERMER };
enum { LIBRE, DEMANDEE, EN_COURS, FAITE };
typedef struct {
    volatile int etat;
    int genre, f, n, r;
    u32 rang, a;
    void *d;
    int (*juste)(const void *d, int n, u32 a);
} Demande;

volatile u32 disque_heure;
static Ouvert ouverts[N_OUVERTS];
static Demande demandes[N_DEMANDES];
static int finis[N_DEMANDES];                    // semaphores
static Demande *volatile en_cours;
static u32 rangs;
static volatile u32 vivant;                      // when the operation in progress was taken up
static int fil, s_travail = -1, principal = -1;
static volatile int sieste, attend = -1;         // attend: semaphore of the thread that draws, while it waits
static u8 pile[16384] __attribute__((aligned(16)));
static struct { char nom[24]; const void *contenu; u32 taille; } temoin;

// ---- tests: the storage is lost ----
// 1: a read says that all went well, and leaves what was there before: Open PS2 Loader, when the stick is pulled out; 2: the same once,
// then nothing answers any more until the I/O processor starts again: its network drive, when the connection is closed; 3: errors;
// 4: like 2, without the first one: the cable; 5: the memory card alone, until the I/O processor starts again; 6: 4 and 5 together: Open PS2
// Loader again, when the card is a file on the same drive; 7: the memory card, for good
float disque_coupe, disque_retour;
int disque_coupe_genre, disque_coupe_hasard;
static u32 perdu_a;                              // when it was lost, 0: it is not
static int trompe, relances;

static void tirer_coupe(void)                    // the next one
{
    static u32 x;
    x = (x ? x : (u32)disque_coupe_hasard) * 1664525 + 1013904223;
    disque_coupe = disque_heure / 60.0f + 3 + (x >> 8) % 40;
    disque_coupe_genre = 1 + (x >> 16) % 4;
    disque_retour = 0.5f + (x >> 20) % 50;
}

int disque_carte_perdue(void) { return disque_coupe && disque_coupe_genre >= 5 && disque_heure >= disque_coupe * 60 && (disque_coupe_genre == 7 || !relances); }

static int perdu(void)                           // 1: this operation must not be done
{
    if (disque_coupe_hasard && !disque_coupe)
        tirer_coupe();
    if (!disque_coupe || disque_heure < disque_coupe * 60 || disque_coupe_genre == 5 || disque_coupe_genre == 7)
        return 0;
    if (!perdu_a) {
        perdu_a = disque_heure;
        trompe = relances = 0;
        printf("PORTAGE: storage lost, way %d, for %d s\n", disque_coupe_genre, (int)disque_retour);
    }
    if (disque_coupe_genre == 2 && !trompe++)
        return 1;
    if (!(disque_coupe_genre & 1) && !relances) {     // the thread waiting for the answer keeps every other one out
        extern int _fio_io_sema;
        WaitSema(_fio_io_sema);
        for (;;)
            SleepThread();
    }
    while (!disque_retour || disque_heure - perdu_a < disque_retour * 60) {
        if (disque_coupe_genre & 1)
            return 1;
        sieste = SIESTE;                              // the connection is being made again: the opening does not come back
        SleepThread();
    }
    printf("PORTAGE: storage back\n");
    disque_coupe = perdu_a = 0;
    return 0;
}

// ---- the thread ----
static void abandonner(Ouvert *o)
{
    if (o->fd >= 0)
        close(o->fd);
    o->fd = -1;
}

static int ouvrir_vrai(const char *nom)
{
    char chemin[CHEMIN_MAX];
    fichier_chemin(chemin, nom);
    return perdu() && disque_coupe_genre == 3 ? -1 : open(chemin, O_RDONLY);
}

static int lire_vrai(int fd, void *d, int n) { return !perdu() ? read(fd, d, n) : disque_coupe_genre == 3 ? -1 : n; }

static int rouvrir(Ouvert *o)                    // 1: open, and at the right place
{
    if (o->fd < 0) {
        o->fd = ouvrir_vrai(o->nom);
        o->tete = 0;
    }
    if (o->fd >= 0 && o->tete != o->place) {
        if (lseek(o->fd, o->place, SEEK_SET) == (int)o->place)
            o->tete = o->place;
        else
            abandonner(o);
    }
    return o->fd >= 0;
}

static void souffler(void)
{
    sieste = SIESTE;
    SleepThread();
}

static int temoin_juste(void)                    // 1: the storage still reads well a file known by heart
{
    int f = ouvrir_vrai(temoin.contenu ? temoin.nom : "commun.pak"), bon = f >= 0;
    void *d = bon && temoin.contenu ? memalign(64, temoin.taille + 64) : NULL;
    if (d) {
        memset(d, 0, temoin.taille);
        bon = lire_vrai(f, d, temoin.taille) == (int)temoin.taille && !memcmp(d, temoin.contenu, temoin.taille);
        free(d);
    }
    if (f >= 0)
        close(f);
    return bon;
}

static int ouvrir(int k)
{
    Ouvert *o = &ouverts[k];
    for (;; souffler()) {
        if (rouvrir(o)) {
            int n = lseek(o->fd, 0, SEEK_END);
            if (n >= 0) {
                o->taille = o->tete = n;
                return k;
            }
            abandonner(o);
        }
        if (principal < 0 || temoin_juste()) {
            o->pris = 0;
            return -1;
        }
        fichiers_ailleurs();
    }
}

static int lire(const Demande *q)
{
    Ouvert *o = &ouverts[q->f];
    u32 avant = 0;
    int vue = 0;
    for (;; souffler()) {
        int la = rouvrir(o), r = la ? lire_vrai(o->fd, q->d, q->n) : -1;
        if (r == q->n) {
            o->tete += r;
            if (!q->juste || o->cru || q->juste(q->d, r, q->a))
                break;
            // either the storage says that it has read when it has not, or this file is not the one the sums were made from
            u32 s = fichier_somme(q->d, r);
            printf("PORTAGE: %s, wrong sum at %u\n", o->nom, (unsigned)o->place);
            o->cru = vue && s == avant && temoin_juste();
            if (o->cru)
                break;
            avant = s;
            vue = 1;
        } else if (principal < 0)
            return r;
        else
            vue = 0;
        abandonner(o);
        if (!la)
            fichiers_ailleurs();
    }
    o->place += q->n;
    return q->n;
}

static Demande *suivante(void)
{
    Demande *q = NULL;
    for (int i = 0; i < N_DEMANDES; i++)
        if (demandes[i].etat == DEMANDEE && (!q || demandes[i].rang < q->rang))
            q = &demandes[i];
    return q;
}

static void fil_disque(void *a)
{
    (void)a;
    for (;;) {
        if (!en_cours) {                         // otherwise the previous thread has left this one unfinished
            WaitSema(s_travail);
            Demande *q = suivante();
            q->etat = EN_COURS;
            vivant = disque_heure;
            en_cours = q;
        }
        Demande *q = en_cours;
        if (q->genre == OUVRIR)
            q->r = ouvrir(q->f);
        else if (q->genre == LIRE)
            q->r = lire(q);
        else {
            abandonner(&ouverts[q->f]);
            ouverts[q->f].pris = 0;
        }
        en_cours = NULL;
        q->etat = FAITE;
        SignalSema(finis[q - demandes]);
    }
}

static int battement(int cause)
{
    (void)cause;
    disque_heure++;
    if (sieste && !--sieste)
        iWakeupThread(fil);
    if (attend >= 0 && en_cours && disque_heure - vivant > DISQUE_PATIENCE) {
        iSignalSema(attend);
        attend = -1;
    }
    ExitHandler();
    return 0;
}

static void lancer(void)
{
    ee_thread_t t = {0};
    t.func = fil_disque;
    t.stack = pile;
    t.stack_size = sizeof pile;
    t.gp_reg = &_gp;
    t.initial_priority = 25;                     // it does little but wait: before all those who read, after the one that feeds the sound
    fil = CreateThread(&t);
    StartThread(fil, NULL);
}

// ---- the others ----
static int demander(int genre, int f, void *d, int n, int (*juste)(const void *, int, u32), u32 a)
{
    DI();
    int i = 0;
    while (demandes[i].etat)
        i++;
    Demande *q = &demandes[i];
    *q = (Demande){DEMANDEE, genre, f, n, 0, ++rangs, a, d, juste};
    EI();
    while (PollSema(finis[i]) >= 0)
        ;
    SignalSema(s_travail);
    if (!disque_est_principal())
        WaitSema(finis[i]);
    else
        while (q->etat != FAITE) {
            attend = finis[i];
            WaitSema(finis[i]);
            attend = -1;
            if (q->etat != FAITE)
                panne_passer(0);
        }
    int r = q->r;
    q->etat = LIBRE;
    return r;
}

int disque_ouvrir(const char *nom)
{
    if (s_travail < 0) {
        ee_sema_t s = {0};
        s.max_count = 100;
        for (int i = 0; i < N_DEMANDES; i++)
            finis[i] = CreateSema(&s);
        s_travail = CreateSema(&s);
        AddIntcHandler(INTC_VBLANK_S, battement, 0);
        EnableIntc(INTC_VBLANK_S);
        lancer();
    }
    DI();
    int k = 0;
    while (k < N_OUVERTS && ouverts[k].pris)
        k++;
    if (k < N_OUVERTS) {
        ouverts[k] = (Ouvert){.pris = 1, .fd = -1};
        strncpy(ouverts[k].nom, nom, sizeof ouverts[k].nom - 1);
    }
    EI();
    if (k == N_OUVERTS) {
        printf("ERROR: %s, too many open files\n", nom);
        return -1;
    }
    return demander(OUVRIR, k, NULL, 0, NULL, 0);
}

u32 disque_taille(int f) { return ouverts[f].taille; }
void disque_placer(int f, u32 ou) { ouverts[f].place = ou; }

int disque_lire(int f, void *d, int n, int (*juste)(const void *d, int n, u32 a), u32 a)
{
    const Ouvert *o = &ouverts[f];
    if (o->place >= o->taille)
        return 0;
    if ((u32)n > o->taille - o->place)
        n = o->taille - o->place;
    return demander(LIRE, f, d, n, juste, a);
}

void disque_fermer(int f) { demander(FERMER, f, NULL, 0, NULL, 0); }

int disque_silence(void)
{
    DI();
    int n = en_cours ? disque_heure - vivant : 0;
    EI();
    return n;
}

const char *disque_attendu(void)
{
    const Demande *q = en_cours;
    return q ? ouverts[q->f].nom : "";
}

void disque_temoin(const char *nom, const void *contenu, u32 taille)
{
    strncpy(temoin.nom, nom, sizeof temoin.nom - 1);
    temoin.taille = taille;
    temoin.contenu = contenu;
}

void disque_principal(void) { principal = GetThreadId(); }
int disque_est_principal(void) { return GetThreadId() == principal; }

void disque_arreter(void)
{
    sieste = 0;
    TerminateThread(fil);
    DeleteThread(fil);
    for (int i = 0; i < N_OUVERTS; i++)
        ouverts[i].fd = -1;                      // from now on, unknown to the I/O processor
    relances++;
}

void disque_reprendre(void) { lancer(); }
