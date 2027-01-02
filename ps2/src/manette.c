// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "manette.h"
#include "affichage.h"
#include "fichiers.h"
#include "secours.h"
#include <loadfile.h>
#include <smod.h>
#include <stdio.h>
#include <string.h>

static char zone[256] __attribute__((aligned(64)));
static int analogique;

static int partagee, adaptateur, prudente;
void manette_prudente(void) { prudente = 1; }
int manette_partagee(void) { return partagee; }
int manette_adaptateur(void) { return adaptateur; }

int manette_init(void)
{
    // the SD card driver, ours or the one of Open PS2 Loader when it reads the ISO from the adapter: its slot is left alone from here on
    smod_mod_info_t m;
    adaptateur = fichiers_sd() || smod_get_mod_by_name("mx4sio", &m) > 0;
    // SIO2MAN of the console refuses to start when there is already one: the one Open PS2 Loader puts there to read an SD card (MX4SIO)
    // or a virtual memory card. PADMAN and MCMAN of the console would then keep the bus forever, those of the kit give it back.
    // With an adapter, never the SIO2MAN of the console: the SD card driver cannot make it wait. Before October 2026, Open PS2 Loader left
    // none at all: then XSIO2MAN of the console, because the one of the kit has two libraries, and the driver, already there, would only
    // hold the one that our modules do not use (the first consoles have no XSIO2MAN)
    // The virtual memory card of a loader (its module, mcemu, changes the calls to SIO2MAN) also wants the modules of the kit: with the one of PSBBN
    // Nexus, the modules of the console stop the I/O processor for good at the first look at the card.
    int r = 0, n = 0, la = smod_get_mod_by_name("sio2man", &m) > 0;
    // the same for its imitation of a controller (pademu), which answers instead of SIO2MAN and never gives the bus back
    const int virtuelle = smod_get_mod_by_name("mcemu", &m) > 0 || smod_get_mod_by_name("pademu", &m) > 0;
    if (!adaptateur && !virtuelle && !prudente)
        n = SifLoadStartModule("rom0:SIO2MAN", 0, NULL, &r);
    else if (!la && (!adaptateur || SifLoadModule("rom0:XSIO2MAN", 0, NULL) < 0))
        PILOTE(sio2man);
    partagee = adaptateur || virtuelle || prudente || (n >= 0 && r == 1);
    int bon = partagee ? PILOTE(padman) : n >= 0 && SifLoadModule("rom0:PADMAN", 0, NULL) >= 0;
    const char *bus = partagee ? "shared, modules of the kit" : "of the console";
    secours_note("controller bus %s%s%s%s", bus, !adaptateur ? "" : la ? ", SD card" : ", SD card, X", virtuelle ? ", virtual card" : "", bon ? "" : ": failed");
    printf("PORTAGE: controller bus %s, adapter %d, virtual card %d\n", bus, adaptateur, virtuelle);
    if (!bon)
        printf("ERROR: controller modules\n");
    analogique = 0;
    if (bon) {                   // without its module, padInit waits for ever
        padInit(0);
        padPortOpen(0, 0, zone);
    }
    return bon;
}

int manette_tenus(void)
{
    for (int i = 0, vues = 0; i < 60; i++) {
        struct padButtonStatus b;
        for (u32 t = cycles(); cycles() - t < 17 * 294912;)
            ;
        const int etat = padGetState(0, 0);      // the last one: a controller without settings
        if ((etat == PAD_STATE_STABLE || etat == PAD_STATE_FINDCTP1) && padRead(0, 0, &b) && b.btns && ++vues >= 4)      // 0, sixteen buttons at once: nothing has been read yet
            return 0xffff ^ b.btns;
    }
    return 0;
}

static float axe(u8 v)
{
    float x = (v - 127.5f) / 127.5f;
    return x > -0.25f && x < 0.25f ? 0 : x;
}

void manette_lire(Manette *m)
{
    struct padButtonStatus b;
    int etat = padGetState(0, 0);
    u16 avant = m->boutons;
    memset(m, 0, sizeof *m);
    if (etat != PAD_STATE_STABLE && etat != PAD_STATE_FINDCTP1) {
        if (etat == PAD_STATE_DISCONN)
            analogique = 0;
        return;
    }
    if (!analogique && etat == PAD_STATE_STABLE) {
        padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
        analogique = 1;
    }
    if (!padRead(0, 0, &b))
        return;
    m->branchee = 1;
    m->boutons = 0xffff ^ b.btns;
    m->appuis = m->boutons & ~avant;
    if (b.mode >> 4 == PAD_TYPE_DUALSHOCK || b.mode >> 4 == PAD_TYPE_ANALOG) {
        m->gx = axe(b.ljoy_h); m->gy = axe(b.ljoy_v);
        m->dx = axe(b.rjoy_h); m->dy = axe(b.rjoy_v);
    }
}

int manette_repete(const Manette *m, int *tenue, int moins, int plus)
{
    int sens = m->boutons & moins ? -1 : m->boutons & plus ? 1 : 0;
    *tenue = !sens || m->appuis & (moins | plus) ? 0 : *tenue + 1;
    return *tenue && (*tenue < 12 || *tenue % 3)  // 0.2 s, then every 0.05 s, as on the PSP
           ? 0 : sens;
}
