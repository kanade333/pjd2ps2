// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Files of the disc, read like a commercial game does: /dev/di, partition already opened by whoever started us. USB Loader GX answers from the hard disk.
// Every reading is only asked for, and comes while the picture and the music go on: a hard disk that sleeps may need several seconds.
#include <string.h>
#include <unistd.h>
#include <gccore.h>
#include "temps.h"
#include "disque.h"
#include "ecran.h"
static int di = -1; static const Demande *partie_;          // the last one asked for
int disque_ouvrir(void) { return di >= 0 ? di : (di = IOS_Open("/dev/di", 0)); }
void disque_fermer(void) { if (disque_occupe()) disque_attendre(partie_); if (di >= 0) IOS_Close(di); di = -1; }
static s32 venu(s32 r, void *p) { ((Demande *)p)->etat = r == 1 ? 1 : -1; return 0; }     // 1 = done; known from an interrupt
int disque_venu(const Demande *d) { return d->etat; }
int disque_occupe(void) { return partie_ && !partie_->etat; }
void disque_attendre(const Demande *d) { while (!d->etat) { usleep(200); attente_points(); } }
void disque_demander(Demande *d, void *ou, u32 taille, u64 depuis)
{
    if (disque_occupe()) disque_attendre(partie_);           // one at a time
    memset(d->ordre, 0, sizeof d->ordre); d->ordre[0] = 0x71000000; d->ordre[1] = taille; d->ordre[2] = (u32)(depuis >> 2); DCInvalidateRange(ou, taille); d->etat = 0; partie_ = d;
    if (IOS_IoctlAsync(di, 0x71, d->ordre, 32, ou, taille, venu, d) < 0) d->etat = -1;
}
int disque_tenir(const Demande *d) { while (!d->etat) { usleep(250); attente_tour(); } return d->etat; }
int disque_lire(void *ou, u32 taille, u64 depuis)           // five tries, one second in all: a hard disk that wakes up may refuse the first ones
{
    static Demande file[4] ATTRIBUTE_ALIGN(32); static int n; if (n == 4) return -1; Demande *d = &file[n++]; int essai = 0;   // what is drawn meanwhile may have something to read itself
    do {
        if (essai) for (u64 t = gettime(); ticks_to_millisecs(gettime() - t) < 100 * essai; attente_tour()) usleep(1000);
        disque_demander(d, ou, taille, depuis);
    } while (disque_tenir(d) < 0 && ++essai < 5);
    n--; attente_tour(); return d->etat == 1 ? 0 : -1;
}
int disque_trouver(const char *nom, u64 *depuis, u32 *taille)
{
    u32 *t = *(u32 **)0x80000038;
    if (!t || t[0] >> 24 != 1) return -1;
    const char *noms = (const char *)(t + 3 * t[2]);
    for (u32 i = 1; i < t[2]; i++)
        if (!(t[3 * i] >> 24) && !strcmp(noms + (t[3 * i] & 0xFFFFFF), nom)) { *depuis = (u64)t[3 * i + 1] << 2; *taille = t[3 * i + 2]; return 0; }
    return -2;
}
