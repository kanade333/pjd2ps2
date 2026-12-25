// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "manette.h"
#include <loadfile.h>
#include <stdio.h>
#include <string.h>

static char zone[256] __attribute__((aligned(64)));
static int analogique;

void manette_init(void)
{
    if (SifLoadModule("rom0:SIO2MAN", 0, NULL) < 0 || SifLoadModule("rom0:PADMAN", 0, NULL) < 0)
        printf("ERROR: controller modules\n");
    padInit(0);
    padPortOpen(0, 0, zone);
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
    return *tenue && (*tenue < 20 || *tenue % 5) ? 0 : sens;
}
