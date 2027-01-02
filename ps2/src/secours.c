// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "secours.h"
#include "nom.h"
#include "disque.h"
#include "affichage.h"
#include "fichiers.h"
#include "manette.h"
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

#define N_NOTES 20
static char notes[N_NOTES][88];
static int n_notes, veilleur, programme;      // programme: the thread of the game
static volatile int demarre, montre, attente;  // log on screen; vertical blanks since the last sign of life
static volatile int dit, immobile;             // the place where it is stuck has been said; vertical blanks since the last line of the log
char secours_lieu[88], secours_console[48];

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

static void entete(const char *titre)
{
    scr_printf("\n\n   " NOM " - %s%s%s\n\n   %s\n\n", version, *secours_console ? ", console " : "", secours_console, titre);
}

static void ouvrir(const char *titre)
{
    init_scr();
    scr_setCursor(0);
    entete(titre);
}

static void journal(int lignes)          // the last ones: the screen holds 28 lines
{
    for (int i = n_notes < lignes ? 0 : n_notes - lignes; i < n_notes; i++)
        scr_printf("   %s\n", notes[i % N_NOTES]);
}

static void page(const char *titre, int lignes)    // written again from the top: the kit goes on to its 40th line, which nobody sees
{
    scr_clear();
    entete(titre);
    journal(lignes);
}

__attribute__((used)) void secours_plantage(void)
{
    static const char *causes[16] = {"interrupt", "TLB modified", "TLB load", "TLB store", "address load", "address store", "bus code", "bus data",
                                     "syscall", "break", "bad instruction", "coprocessor", "overflow", "trap", "?", "?"};
    static const char *noms = "zratv0v1a0a1a2a3t0t1t2t3t4t5t6t7s0s1s2s3s4s5s6s7t8t9k0k1gpspfpra";
    u32 cause = secours_releve.cause >> 2 & 15, epc = secours_releve.epc + (secours_releve.cause >> 31) * 4, sp = secours_releve.r[29][0];
    DisableIntc(INTC_VBLANK_E);
    aff_liberer();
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
    journal(6);
    printf("ERROR: crash, %s at %08x, address %08x, ra %08x\n", causes[cause], (unsigned)epc, (unsigned)secours_releve.adresse,
           (unsigned)secours_releve.r[31][0]);
    for (;;)
        ;
}

static int retour_image(int cause)
{
    (void)cause;
    if (++attente == 60 * (demarre ? FIGE : discret() ? DISCRETE : PATIENCE) || (++immobile == 60 * FIGE && !dit && !demarre))
        iWakeupThread(veilleur);
    ExitHandler();
    return 0;
}

// Where the game itself is waiting. The kernel puts the registers of a thread that does not run under its stack: 640 bytes, $sp at 464, $ra at 496
static void ou_est_il(void)
{
    ee_thread_status_t s;
    u32 de[3] = {0}, n = 0;
    if (ReferThreadStatus(programme, &s) < 0)
        return;
    for (u32 p = ((u32)s.stack + s.stack_size - 640) & ~15; p >= (u32)s.stack && p < 0x2000000 && n < 3; p -= 16)
        if (*(u32 *)(p + 464) == p + 640)
            de[n++] = *(u32 *)(p + 496);
    secours_note("program at %08x, state %x, waits %x %x, from %08x %08x %08x", (unsigned)s.func, s.status, (unsigned)s.waitType, (unsigned)s.waitId, (unsigned)de[0],
                 (unsigned)de[1], (unsigned)de[2]);
}

static void veiller(void *a)
{
    (void)a;
    for (;;) {
        SleepThread();
        if (!demarre && montre) {
            dit = 1;
            ou_est_il();
            secours_constat("30 s");
            secours_puce();
            page(strstr(version, "beta") ? "The start is stuck. Please take a photo of this screen, switch off,\n   then start again holding L1 (no sound)."
                                         : "The start is stuck. Please take a photo of this screen.", N_NOTES - 1);
            continue;
        }
        if (demarre) {
            aff_liberer();
            ouvrir("The game is stuck. Please take a photo of this screen.");
        } else if (discret())
            ouvrir("Starting...");
        if (demarre)
            ou_est_il();
        journal(demarre ? 12 : N_NOTES);
        if (demarre) {                           // written after the rest: these readings could wait for ever too
            const int avant = n_notes;
            secours_constat("30 s");
            journal(n_notes - avant);
        }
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
    programme = GetThreadId();
    ChangeThreadPriority(programme, 64);      // the program starts with the highest one
    veilleur = fil_lancer(veiller, 6);         // above all the others; from 0 to 4, Open PS2 Loader searches the whole memory first, for five seconds
    AddIntcHandler(INTC_VBLANK_E, retour_image, 0);
    EnableIntc(INTC_VBLANK_E);
}

void secours_note(const char *format, ...)
{
    va_list l;
    va_start(l, format);
    vsnprintf(notes[n_notes % N_NOTES], sizeof notes[0], format, l);
    va_end(l);
    n_notes++;
    immobile = 0;
    if (!demarre && discret() && !montre)
        attente = 0;             // it moves on
    if (montre && !demarre) {
        if (scr_getY() > 24)
            page("Starting...", 12);
        else
            scr_printf("   %s\n", notes[(n_notes - 1) % N_NOTES]);
    }
}

// ---- the I/O processor no longer answers ----
// Its memory, then the registers of the sound chip, are read directly, without asking it anything. Never done while all is well.
static u32 loin(u32 adresse, int demi)
{
    DIntr();
    ee_kmode_enter();
    const u32 v = demi ? *(vu16 *)adresse : *(vu32 *)adresse;
    ee_kmode_exit();
    EIntr();
    return v;
}

static u32 iop(u32 a) { return a < 0x200000 && !(a & 3) ? loin(0xBC000000 + a, 0) : 0; }

// Its list of modules: next, name, version, number, entry, gp, start of the code, size of the code...
static char *module_nom(u32 m, char *s)
{
    for (u32 i = 0, a = iop(m + 4); i < 10; i++) {
        const char c = iop((a + i) & ~3) >> 8 * ((a + i) & 3);
        *s = c > ' ' && c < 127 ? c : 0;
        if (!*s++)
            return s - 1;
    }
    *s = 0;
    return s;
}

static void lieu(u32 a, char *s)                // address -> module + offset
{
    for (u32 n = 0, m = 0x800; n < 80 && m; n++, m = iop(m))
        if (a - iop(m + 24) < iop(m + 28)) {
            sprintf(module_nom(m, s), "+%x", (unsigned)(a - iop(m + 24)));
            return;
        }
    sprintf(s, "%x", (unsigned)a);
}

void secours_constat(const char *quoi)
{
    // where it was at its last interrupts: the kernel of the console writes it at 404 (address), 408 (status) and 40c (cause)
    static struct { char nom[24]; int n; } vus[4];
    char t[88];
    int n = 0;
    u32 sourd = ~0;             // interrupts allowed that stay there all this time: it no longer serves any. Never read 1078: that turns them off
    for (int i = 0; i < 24; i++) {
        sourd &= loin(0xBF801070, 0) & loin(0xBF801074, 0);
        lieu(iop(0x404) & 0x1FFFFFFF, t);
        int k = 0;
        while (k < n && strcmp(vus[k].nom, t))
            k++;
        if (k < 4) {
            if (k == n) {
                snprintf(vus[n].nom, sizeof vus[n].nom, "%.23s", t);
                vus[n++].n = 0;
            }
            vus[k].n++;
        }
        for (u32 debut = cycles(); cycles() - debut < 7 * 294912;)
            ;
    }
    int l = sourd ? snprintf(t, sizeof t, "DEAF %x, ", (unsigned)sourd) : 0;      // which ones: 200 sound chip, 8 transfers, 2000 network adapter, 400000 USB
    for (int k = 0; k < n; k++)
        l += snprintf(t + l, sizeof t - l, "%s x%d ", vus[k].nom, vus[k].n);
    memcpy(secours_lieu, t, sizeof secours_lieu);
    secours_note("no answer (%s): %.50s", quoi, t);
    u32 liste[80], total = 0;
    for (u32 m = 0x800; total < 80 && m; m = iop(m))
        liste[total++] = m;
    l = snprintf(t, sizeof t, "cause %x, status %x, modules:", (unsigned)iop(0x40C), (unsigned)iop(0x408));
    for (u32 k = total < 5 ? 0 : total - 5; k < total; k++) {
        char nom[12];
        module_nom(liste[k], nom);
        l += snprintf(t + l, sizeof t - l, " %s", nom);
    }
    secours_note("%.76s", t);
    if (sourd) {                // its interrupts are off: turned on again from here, a new start can reach it
        DIntr();
        ee_kmode_enter();
        *(vu32 *)0xBF801078 = 1;
        ee_kmode_exit();
        EIntr();
    }
}

void secours_puce(void)
{
#define SON(a) (unsigned)loin(0xBF900000 + (a), 1)
#define REG(a) (unsigned)loin(0xBF800000 + (a), 0)
    secours_note("sound chip now: %04x %04x, %04x %04x, %x %x, %04x", SON(0x19A), SON(0x59A), SON(0x344), SON(0x744), SON(0x1B0), SON(0x5B0), SON(0x7C0));
    secours_note("its transfers: %08x %08x, %08x %08x", REG(0x10C8), REG(0x1508), REG(0x10F4), REG(0x1574));
}

void secours_avance(void)
{
    if (demarre)
        attente = 0;
}

void secours_vivant(void)
{
    demarre = 1;
    attente = 0;
}

void secours_pause(const char *texte)
{
    ouvrir(texte);
    journal(N_NOTES - 2);
    Manette m = {0};
    for (int i = 0; i < 60 * 120 && (i < 90 || !m.appuis); i++) {
        attente = immobile = 0;
        while (!attente)          // the next vertical blank
            ;
        manette_lire(&m);
    }
}

void secours_arret(const char *format, ...)
{
    char t[512];
    va_list l;
    va_start(l, format);
    vsnprintf(t, sizeof t, format, l);
    va_end(l);
    DisableIntc(INTC_VBLANK_E);
    aff_liberer();
    ouvrir(t);
    journal(N_NOTES - 1);
    printf("ERROR: %s\n", t);
    for (;;)
        SleepThread();
}
