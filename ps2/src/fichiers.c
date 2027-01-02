// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "fichiers.h"
#include "affichage.h"
#include "disque.h"
#include "formats.h"
#include "nom.h"
#include "secours.h"
#include <ctype.h>
#include <fcntl.h>
#include <iopheap.h>
#include <kernel.h>
#include <loadfile.h>
#include <malloc.h>
#include <sbv_patches.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MORCEAU (64 * 2048)

static enum { HOTE, DISQUE, CLE } lieu;
static int sd;          // CLE is an SD card in an MX4SIO adapter
static int pret;        // the I/O processor accepts our modules
static char base[160];  // USB stick or SD card: "mass0:/PORTAGE/"
static PaquetFichier *paquets[N_PAQUETS];
void (*fichiers_pendant)(void);

static int presents(void)
{
    char chemin[CHEMIN_MAX];
    fichier_chemin(chemin, "commun.pak");
    int f = open(chemin, O_RDONLY);
    if (f < 0)
        return 0;
    close(f);
    return 1;
}

static void patienter(int ms)
{
    for (u32 t = cycles(); cycles() - t < (u32)ms * 294912;)
        ;
}

int fichiers_sd(void) { return sd; }

int pilote_lancer(void *module, u32 taille)
{
    if (!pret) {
        pret = 1;
        SifInitIopHeap();
        SifLoadFileInit();
        sbv_patch_enable_lmb();
    }
    int r = 0;
    return SifExecModuleBuffer(module, taille, 0, NULL, &r) >= 0 && r != 1;  // 1: it did not stay in memory
}

// PCSX2 does not imitate the MX4SIO adapter: its driver would freeze the I/O processor for good. On a console, the result of a VU0
// division arrives a few cycles late; in PCSX2, at once.
int console(void)
{
    float retard = 0, q;
    for (int i = 0; i < 100; i++, retard += q)
        __asm__ volatile("vdiv $Q, $vf0w, $vf0w\nvwaitq\nvdiv $Q, $vf0x, $vf0w\nvaddq.x $vf1, $vf0, $Q\nvwaitq\nqmfc2 %0, $vf1" : "=r"(q));
    return retard > 0;
}

// Drivers of a USB stick or of an SD card (FAT32, exFAT). The device is then called mass0:
// The one of the adapter shares the bus of the controllers: with SIO2MAN of the kit, manette_init takes the other modules of the kit too.
static int pilotes(void)
{
    // usbd first, for the card too: it resets the USB controller, which the reset of the IOP leaves running, still writing for the
    // drivers of the launcher in a memory that is no longer theirs
    return PILOTE(usbd) && PILOTE(bdm) && PILOTE(bdmfs_fatfs) && (!sd || PILOTE(sio2man)) &&
           (sd && console() ? PILOTE(mx4sio_bd) : PILOTE(usbmass_bd));  // tests: in PCSX2, a stick stands in for the card
}

int fichiers_init(const char *programme)
{
    if (!strncmp(programme, "host", 4))
        return presents();
    if (!strncmp(programme, "cdrom", 5) || !strncmp(programme, "cdfs", 4)) {
        lieu = DISQUE;
        for (int i = 0; i < 100; i++, patienter(100))  // the drive restarts after the IOP reset
            if (presents())
                return 1;
        return 0;
    }
    lieu = CLE;
    char dossier[128] = "";  // the program's own, without the device
    const char *d = strchr(programme, ':');
    d = d ? d + 1 : programme;
    d += strspn(d, "/");
    if (strrchr(d, '/') && strrchr(d, '/') - d < (int)sizeof dossier - 1)
        sprintf(dossier, "%.*s", (int)(strrchr(d, '/') + 1 - d), d);
    const char *essais[] = {dossier, NOM "/", ""};
    // USB stick, SD card, slow USB stick. Most launchers call them all mass:, and the driver of the adapter disturbs the controller:
    // it only stays if the files are on the card
    static const int SECONDES[] = {5, 6, 15};
    const int premier = !strncmp(programme, "mx4sio", 6);
    for (int t = premier; t < 3; t++) {
        const char *quoi = (sd = t == 1) ? "SD card" : "USB stick";
        if (t > premier) {
            iop_neuf();
            pret = 0;
        }
        secours_note("looking for the %s (%s)", quoi, programme);
        if (!pilotes())
            secours_note("%s drivers: failed", quoi);
        for (int i = 0; i < SECONDES[t] * 10; i++, patienter(100))
            for (int k = 0; k < 4 * 3; k++) {
                sprintf(base, "mass%d:/%s", k / 3, essais[k % 3]);
                if (presents()) {
                    secours_note("files found on the %s, %s", quoi, base);
                    return 1;
                }
            }
    }
    lieu = DISQUE;  // a launcher that does not say where it starts from
    return presents();
}

void fichiers_relancer(void)
{
    pret = 0;
    if (lieu == CLE && !pilotes())
        printf("ERROR: drivers of the %s\n", sd ? "SD card" : "USB stick");
}

int fichiers_revenus(void)
{
    secours_note("waiting for the files");
    for (int i = 0; i < 250; i++, patienter(100))    // a hard disk takes its time
        if (presents())
            return 1;
    return 0;
}

void fichiers_ailleurs(void)
{
    if (lieu == CLE)
        base[4] = '0' + (base[4] - '0' + 1) % 4;
}

void fichier_chemin(char *dest, const char *nom)
{
    if (lieu == HOTE) {
        sprintf(dest, "host:%s", nom);
        return;
    }
    // the disc drive only sees about forty files per folder (same rules in outils/disque.py)
    char perso[8] = "PERSO";     // sixteen songs in each: PERSO, PERSO1...
    if (!strncmp(nom, "per", 3) && atoi(nom + 3) > 16)
        perso[5] = '0' + (atoi(nom + 3) - 1) / 16;
    const char *dossier = !strncmp(nom, "att", 3) ? nom[3] < '3' ? "ATT0" : "ATT1" : !strncmp(nom, "bgm", 3) ? nom[3] < '4' ? "BGM" : "BGM1" :
                          !strncmp(nom, "cost", 4) ? nom[4] < '3' ? "COST0" : "COST1" : !strncmp(nom, "ch", 2) && nom[4] == '.' ? "CH" :
                          !strncmp(nom, "obj", 3) ? nom[3] > '0' || nom[4] > '7' ? "OBJ2" : nom[4] > '3' ? "OBJ1" : "OBJ0" :
                          !strncmp(nom, "gal", 3) && nom[6] == '.' ? nom[3] > '0' ? nom[4] > '1' ? "GAL3" : "GAL2" : nom[4] > '7' ? "GAL2" : nom[4] > '3' ? "GAL1" : "GAL0" :
                          !strncmp(nom, "acte", 4) || !strncmp(nom, "piece", 5) || !strncmp(nom, "titre", 5) ? "ROOM" :
                          !strncmp(nom, "per", 3) ? perso : !strncmp(nom, "dec", 3) || !strncmp(nom, "danses", 6) ? "EDIT" :
                          !strncmp(nom, "c1_", 3) ? "C1" : !strncmp(nom, "c2_", 3) ? "C2" : "";
    char *d = dest + sprintf(dest, "%s%s%s", lieu == DISQUE ? "cdrom0:\\" : base, dossier, !*dossier ? "" : lieu == DISQUE ? "\\" : "/");
    for (; *nom; nom++)
        *d++ = toupper((unsigned char)*nom);
    strcpy(d, lieu == DISQUE ? ";1" : "");
}

// ---- the sums: outils/disque.py writes them ----
typedef struct { u32 nom, taille, premiere; } Compte;
static struct { char magie[4]; u32 fichiers, sommes, controle; Compte f[]; } *comptes;

u32 fichier_somme(const void *d, int n)      // of its 32-bit words, the last one completed by zeros
{
    const u32 *p = d;
    u32 s = 0;
    for (; n >= 16; n -= 16, p += 4)
        s += p[0] + p[1] + p[2] + p[3];
    for (; n >= 4; n -= 4)
        s += *p++;
    for (int i = 0; i < n; i++)
        s += (u32)((const u8 *)p)[i] << 8 * i;
    return s;
}

int fichier_juste(const void *d, int n, u32 sommes)
{
    const u32 *s = (const u32 *)sommes;
    for (const u8 *p = d; n > 0; n -= UNITE, p += UNITE)
        if (fichier_somme(p, n < UNITE ? n : UNITE) != *s++)
            return 0;
    return 1;
}

const u32 *fichier_sommes(const char *nom, u32 taille)
{
    u32 h = 0;
    for (; *nom; nom++)
        h = h * 31 + (u8)*nom;
    for (u32 i = 0; comptes && i < comptes->fichiers; i++)
        if (comptes->f[i].nom == h && comptes->f[i].taille == taille)
            return (const u32 *)&comptes->f[comptes->fichiers] + comptes->f[i].premiere;
    return NULL;
}

static void *lire(const char *nom, u32 *taille, void (*pendant)(void));

void sommes_charger(void)
{
    u32 n;
    if (lieu == HOTE)      // the files of the tests come and go
        return;
    comptes = lire("sommes.dat", &n, NULL);
    if (comptes && (n < sizeof *comptes || memcmp(comptes->magie, "SOM1", 4) ||
                    n != sizeof *comptes + comptes->fichiers * sizeof *comptes->f + comptes->sommes * 4 ||
                    comptes->controle != fichier_somme(comptes->f, n - sizeof *comptes))) {
        printf("ERROR: sommes.dat\n");
        free(comptes);
        comptes = NULL;
    }
    if (comptes)
        disque_temoin("sommes.dat", comptes, n);
}

static void *lire(const char *nom, u32 *taille, void (*pendant)(void))
{
    char chemin[CHEMIN_MAX];
    fichier_chemin(chemin, nom);
    u32 depart = cycles();
    secours_note("reading %s", chemin);
    int f = disque_ouvrir(nom);
    if (f < 0) {
        printf("ERROR: %s not found\n", chemin);
        return NULL;
    }
    int n = disque_taille(f);
    u8 *d = memalign(64, (n + 63) & ~63);
    if (!d) {
        printf("ERROR: %s, out of memory for %d bytes\n", chemin, n);
        disque_fermer(f);
        return NULL;
    }
    const u32 *sommes = fichier_sommes(nom, n);
    int lu = 0;
    while (lu < n) {
        int k = disque_lire(f, d + lu, MORCEAU, sommes ? fichier_juste : NULL, (u32)(sommes + lu / UNITE));
        if (k <= 0)
            break;
        lu += k;
        if (pendant && n > MORCEAU)
            pendant();
    }
    disque_fermer(f);
    if (lu != n) {
        printf("ERROR: %s: %d bytes read out of %d\n", chemin, lu, n);
        free(d);
        return NULL;
    }
    u32 ms = (cycles() - depart) / 294912;
    if (n > MORCEAU)
        printf("PORTAGE: %s, %d KB in %u ms\n", nom, n / 1024, (unsigned)ms);
    if (taille)
        *taille = n;
    return d;
}

void paquet_liberer(int place)
{
    free(paquets[place]);
    paquets[place] = NULL;
}

void paquet_poser(int place, void *f)
{
    paquet_liberer(place);
    if (f && memcmp(f, "PAK1", 4)) {
        free(f);
        f = NULL;
    }
    paquets[place] = f;
}

int paquet_charger(int place, const char *nom)
{
    paquet_liberer(place);
    paquet_poser(place, lire(nom, NULL, fichiers_pendant));
    return paquets[place] != NULL;
}

void *fichier_present(const char *nom, u32 *taille)
{
    for (int i = 0; i < N_PAQUETS; i++) {
        const PaquetEntree *e = (const PaquetEntree *)(paquets[i] + 1);
        for (u32 k = 0; paquets[i] && k < paquets[i]->n; k++)
            if (!strcmp(e[k].nom, nom)) {
                if (taille)
                    *taille = e[k].taille;
                return DANS(paquets[i], e[k].adresse, void);
            }
    }
    return NULL;
}

void *fichier_charger(const char *nom, u32 *taille)
{
    void *f = fichier_present(nom, taille);
    return f ? f : lire(nom, taille, fichiers_pendant);
}

void fichier_liberer(void *f)
{
    for (int i = 0; i < N_PAQUETS; i++)
        if (paquets[i] && (u8 *)f >= (u8 *)paquets[i] && (u8 *)f < (u8 *)paquets[i] + paquets[i]->taille)
            return;
    free(f);
}

int fil_lancer(void (*f)(void *), int priorite)
{
    ee_thread_t t = {0};
    t.func = f;
    t.stack_size = 16384;
    t.stack = memalign(16, t.stack_size);
    t.gp_reg = &_gp;
    t.initial_priority = priorite;
    int fil = CreateThread(&t);
    StartThread(fil, NULL);
    return fil;
}

// ---- background reading ----
static int s_demande = -1;
static char demande[20];
static void *volatile recu;
static volatile int attendu;

static void fil_fichiers(void *a)
{
    (void)a;
    for (;;) {
        WaitSema(s_demande);
        recu = lire(demande, NULL, NULL);
        attendu = 0;
    }
}

void fichier_demander(const char *nom)
{
    if (s_demande < 0) {
        ee_sema_t s = {0};
        s.max_count = 1;
        s_demande = CreateSema(&s);
        fil_lancer(fil_fichiers, 55);
    }
    strcpy(demande, nom);
    recu = NULL;
    attendu = 1;
    SignalSema(s_demande);
}

int fichier_attendu(void) { return attendu; }

void *fichier_recu(void)
{
    void *f = recu;
    recu = NULL;
    return f;
}
