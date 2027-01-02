// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Module of the I/O processor, started just before the sound library, which does not stay in memory. The sound chip is not touched by a new start
// of the I/O processor: what the launcher was playing is still there, a transfer cut in the middle, or the signal of a finished one that nobody has
// read. The library of the console then waits: for ever, or for a quarter of a minute with its interrupts off. This stops everything, clears the
// old signals, then makes the same transfer as the library, with a limit.
// Argument: address of a Releve (son.c has the same) in the memory of the I/O processor, in hexadecimal; 0: none.
#include <intrman.h>
#include <irx.h>
#include <loadcore.h>
#include <thbase.h>

IRX_ID("silence", 1, 0);

typedef struct {                                 // as it was found, then after: for the log
    unsigned int essais, bon, canaux[2], signaux[2];
    unsigned short reglage[2], etat[2], automatique[2], reglage_apres[2], etat_apres[2], reste[2];
    unsigned int autour[4];                      // interrupts that ask, that are allowed; which channels may reach the memory
} Releve;

#define R(a) (*(volatile unsigned int *)(0xBF800000 + (a)))
#define SON(a) (*(volatile unsigned short *)(0xBF900000 + (a)))
#define MOITIE(c, a) SON((c) * 0x400 + (a))      // two halves, the same registers
enum { REGLAGE = 0x19A, ARRET_VOIX = 0x1A4, ADRESSE = 0x1A8, DONNEE = 0x1AC, AUTOMATIQUE = 0x1B0, ETAT = 0x344, VOLUME = 0x760, SORTIE = 0x7C0 };
enum { CANAL_4 = 0x10C8, CANAL_7 = 0x1508, SIGNAUX = 0x10F4, SIGNAUX_2 = 0x1574, INTERRUPTIONS = 0x1070, PORTES = 0x10F0, PORTES_2 = 0x1570 };

static int calme(int c, int bits, int ms)        // 1: these bits of its status are off, before the end of the time given
{
    for (; ms >= 0; ms--) {
        if (!(MOITIE(c, ETAT) & bits))
            return 1;
        DelayThread(1000);
    }
    return 0;
}

static void oublier(void)                        // its two transfer channels stop, and the signals they left are cleared: these only, by writing 1 to them
{
    int avant;
    CpuSuspendIntr(&avant);
    R(CANAL_4) &= ~(1 << 24);
    R(CANAL_7) &= ~(1 << 24);
    R(SIGNAUX) = (R(SIGNAUX) & 0x00FFFFFF) | 1 << 28;
    R(SIGNAUX_2) = (R(SIGNAUX_2) & 0x00FFFFFF) | 1 << 24;
    R(INTERRUPTIONS) = ~(1 << 9);
    CpuResumeIntr(avant);
}

static int remettre(void)
{
    oublier();
    for (int c = 0; c < 2; c++) {
        MOITIE(c, AUTOMATIQUE) = 0;
        MOITIE(c, REGLAGE) = 0;
    }
    SON(SORTIE) = 0;
    DelayThread(1000);
    SON(SORTIE) = 0x8000;
    DelayThread(1000);
    for (int c = 0; c < 2; c++) {
        MOITIE(c, REGLAGE) = 0;
        DelayThread(1000);
        MOITIE(c, REGLAGE) = 0x8000;             // on, silent
        SON(VOLUME + c * 0x28) = 0;
        SON(VOLUME + 2 + c * 0x28) = 0;
        calme(c, 0x7FF, 20);
        MOITIE(c, ARRET_VOIX) = 0xFFFF;
        MOITIE(c, ARRET_VOIX + 2) = 0xFF;
    }
    if (MOITIE(0, REGLAGE) != 0x8000 || MOITIE(1, REGLAGE) != 0x8000)
        return 0;
    // the transfer that the library waits for: sixteen words, written by the processor
    MOITIE(0, ADRESSE) = 0;
    MOITIE(0, ADRESSE + 2) = 0x2800;
    for (int i = 0; i < 16; i++)
        MOITIE(0, DONNEE) = i < 8 ? 0x0707 : 0;
    MOITIE(0, REGLAGE) = 0x8010;
    const int bon = calme(0, 0x400, 20);
    MOITIE(0, REGLAGE) = 0x8000;
    return bon;
}

int _start(int argc, char *argv[])
{
    static Releve sans;
    Releve *r = &sans;
    unsigned int a = 0;
    for (const char *s = argc > 1 ? argv[1] : ""; *s; s++)
        a = a << 4 | ((*s & 15) + (*s > '9' ? 9 : 0));
    if (a >= 0x1000 && a < 0x200000 && !(a & 3))
        r = (Releve *)a;
    R(0x1404) = 0xBF900000;                      // the bus, as the library sets it
    R(0x140C) = 0xBF900800;
    R(0x1014) = 0x200B31E1;
    R(0x1414) = 0x200B31E1;
    r->autour[0] = R(INTERRUPTIONS), r->autour[1] = R(INTERRUPTIONS + 4), r->autour[2] = R(PORTES), r->autour[3] = R(PORTES_2);
    r->canaux[0] = R(CANAL_4), r->canaux[1] = R(CANAL_7);
    r->signaux[0] = R(SIGNAUX), r->signaux[1] = R(SIGNAUX_2);
    for (int c = 0; c < 2; c++) {
        r->reglage[c] = MOITIE(c, REGLAGE);
        r->etat[c] = MOITIE(c, ETAT);
        r->automatique[c] = MOITIE(c, AUTOMATIQUE);
    }
    int bon = 0;
    unsigned int n = 0;
    while (!bon && n < 5) {
        bon = remettre();
        n++;
    }
    oublier();
    for (int c = 0; c < 2; c++) {
        r->reglage_apres[c] = MOITIE(c, REGLAGE);
        r->etat_apres[c] = MOITIE(c, ETAT);
    }
    r->essais = n;
    r->bon = bon;
    return MODULE_NO_RESIDENT_END;
}

intrman_IMPORTS_start
I_CpuSuspendIntr
I_CpuResumeIntr
intrman_IMPORTS_end

thbase_IMPORTS_start
I_DelayThread
thbase_IMPORTS_end
