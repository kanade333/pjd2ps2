// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "secours.h"
#include "nom.h"
#include "disque.h"
#include "fichiers.h"
#include <debug.h>
#include <kernel.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <tamtypes.h>

#define PATIENCE 8   // seconds of startup before showing the log
#define DISCRETE 20  // seconds without anything new in the log, when nothing has been shown yet
#define FIGE 30      // seconds without a frame before saying that the game is frozen

// Filled in by secours_entree at the time of the crash
struct {
    u32 r[32][4];
    u32 etat, cause, epc, adresse;
} secours_releve __attribute__((aligned(64), used));
u8 secours_pile[8192] __attribute__((aligned(64), used));

extern void secours_entree(void);
extern u8 _ftext[], _etext[];

// outils/disque.py writes 1 there when it makes a disc that starts without any text: the text is then only for what goes wrong
static const volatile char marque[] __attribute__((used)) = "start-up text hidden: 0";
static int discret(void) { return marque[sizeof marque - 2] == '1'; }

static char notes[10][88];
static int n_notes, veilleur;
static volatile int demarre, montre, attente;  // log on screen; vertical blanks since the last sign of life

// The kernel calls us with the program's registers: we note them, then resume in plantage() with another stack.
__asm__(".text\n.set push\n.set noat\n.set noreorder\n.align 3\n.globl secours_entree\n"
        "secours_entree:\n"
        "lui $26, %hi(secours_releve)\naddiu $26, $26, %lo(secours_releve)\n"
        ".irp x, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,27,28,29,30,31\n"
        "sq $\\x, 16*\\x($26)\n"
        ".endr\n"
        "mfc0 $8, $12\nmfc0 $9, $13\nmfc0 $10, $14\nmfc0 $11, $8\n"
        "sw $8, 512($26)\nsw $9, 516($26)\nsw $10, 520($26)\nsw $11, 524($26)\n"
        "lui $29, %hi(secours_pile + 8160)\naddiu $29, $29, %lo(secours_pile + 8160)\n"
        "lui $28, %hi(_gp)\naddiu $28, $28, %lo(_gp)\n"
        "lui $8, %hi(secours_plantage)\naddiu $8, $8, %lo(secours_plantage)\n"
        "mtc0 $8, $14\nsync.p\neret\nnop\n"
        ".set pop\n");

// init_scr (PS2SDK) wants the version of the BIOS, to choose between PAL and NTSC, and asks the I/O processor for it: when that one is
// stuck, the text would never appear. This function takes the place of the kit's. Always NTSC, like the game: reading the ROM from here
// crashes some slim consoles (SCPH-77004, noted in the history of PS2SDK).
char *GetRomName(char *nom)
{
    return memcpy(nom, "0100JC20000101", 14);    // no room for a zero at the end
}

static void ouvrir(const char *titre)
{
    init_scr();
    scr_setCursor(0);
    scr_printf("\n\n   " NOM " - %s\n\n   %s\n\n", version, titre);
}

static void journal(void)
{
    for (int i = n_notes < 10 ? 0 : n_notes - 10; i < n_notes; i++)
        scr_printf("   %s\n", notes[i % 10]);
}

__attribute__((used)) void secours_plantage(void)
{
    static const char *causes[16] = {"interrupt", "TLB modified", "TLB load", "TLB store", "address load", "address store", "bus code", "bus data",
                                     "syscall", "break", "bad instruction", "coprocessor", "overflow", "trap", "?", "?"};
    static const char *noms = "zratv0v1a0a1a2a3t0t1t2t3t4t5t6t7s0s1s2s3s4s5s6s7t8t9k0k1gpspfpra";
    u32 cause = secours_releve.cause >> 2 & 15, epc = secours_releve.epc + (secours_releve.cause >> 31) * 4, sp = secours_releve.r[29][0];
    DisableIntc(INTC_VBLANK_E);
    ouvrir("The game has crashed. Please take a photo of this screen.");
    scr_printf("   %s at %08x, address %08x, status %08x\n\n", causes[cause], (unsigned)epc, (unsigned)secours_releve.adresse,
               (unsigned)secours_releve.etat);
    for (int i = 1; i < 32; i++)
        scr_printf("   %c%c %08x%s", noms[2 * i], noms[2 * i + 1], (unsigned)secours_releve.r[i][0], i % 4 == 0 ? "\n" : "");
    // probable return addresses: everything on the stack that points to code
    scr_printf("\n\n   calls:");
    for (u32 p = sp & ~3, n = 0; p >= 0x100000 && p < sp + 2048 && p < 0x2000000 && n < 14; p += 4) {
        u32 x = *(u32 *)p;
        if (x > (u32)_ftext && x < (u32)_etext && !(x & 3))
            scr_printf(" %08x%s", (unsigned)x, ++n % 7 ? "" : "\n          ");
    }
    scr_printf("\n\n");
    journal();
    printf("ERROR: crash, %s at %08x, address %08x, ra %08x\n", causes[cause], (unsigned)epc, (unsigned)secours_releve.adresse,
           (unsigned)secours_releve.r[31][0]);
    for (;;)
        ;
}

static int retour_image(int cause)
{
    (void)cause;
    if (++attente == 60 * (demarre ? FIGE : discret() ? DISCRETE : PATIENCE))
        iWakeupThread(veilleur);
    ExitHandler();
    return 0;
}

static void veiller(void *a)
{
    (void)a;
    for (;;) {
        SleepThread();
        if (demarre)
            ouvrir("The game is stuck. Please take a photo of this screen.");
        else if (discret())
            ouvrir("Starting...");
        journal();
        if (demarre && disque_silence())
            scr_printf("\n   no answer for %d s: %s\n", disque_silence() / 60, disque_attendu());
        montre = 1;
        if (demarre)
            printf("ERROR: game frozen\n");
    }
}

void secours_init(void)
{
    for (int i = 1; i < 4; i++)
        SetVTLBRefillHandler(i, secours_entree);
    for (int i = 4; i < 14; i++)
        if (i != 8 && i != 9)  // system calls, breakpoints
            SetVCommonHandler(i, secours_entree);
    FlushCache(0);
    FlushCache(2);
}

void secours_veiller(void)
{
    if (discret())
        init_scr();              // the same picture, empty
    else
        ouvrir("Starting...");
    ChangeThreadPriority(GetThreadId(), 64);  // the program starts with the highest one
    veilleur = fil_lancer(veiller, 2);
    AddIntcHandler(INTC_VBLANK_E, retour_image, 0);
    EnableIntc(INTC_VBLANK_E);
}

void secours_note(const char *format, ...)
{
    va_list l;
    va_start(l, format);
    vsnprintf(notes[n_notes % 10], sizeof notes[0], format, l);
    va_end(l);
    n_notes++;
    if (!demarre && discret() && !montre)
        attente = 0;             // it moves on
    if (montre && !demarre)
        scr_printf("   %s\n", notes[(n_notes - 1) % 10]);
}

void secours_vivant(void)
{
    demarre = 1;
    attente = 0;
}

void secours_arret(const char *format, ...)
{
    char t[512];
    va_list l;
    va_start(l, format);
    vsnprintf(t, sizeof t, format, l);
    va_end(l);
    DisableIntc(INTC_VBLANK_E);
    ouvrir(t);
    journal();
    printf("ERROR: %s\n", t);
    for (;;)
        SleepThread();
}
