// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Our own apploader: the console, Dolphin and USB Loader GX run it to load the program of the disc.
// They call main() in a loop: each time it answers "read this many bytes, from there on the disc, to there in memory" (disc offsets / 4).
typedef unsigned int u32;
#define MEM(a) (*(volatile u32 *)(a))
#define MOT(x) (((x) + 31) & ~31u)

static u32 tete[8] __attribute__((aligned(32)));    // 0x420: places of the program and of the file table
static u32 dol[64] __attribute__((aligned(32)));    // header of the program: offsets, addresses, sizes of 18 sections
static u32 etape, fst;

static void debut(void (*note)(const char *, ...)) { (void)note; etape = 0; }

static int suite(void **ou, int *taille, int *depuis)
{
    if (etape == 0) { *ou = tete; *taille = 32; *depuis = 0x420 >> 2; etape++; return 1; }
    if (etape == 1) { *ou = dol; *taille = 256; *depuis = tete[0]; etape++; return 1; }
    while (etape < 20) {
        u32 i = etape++ - 2;
        if (!dol[36 + i]) continue;
        *ou = (void *)dol[18 + i]; *taille = MOT(dol[36 + i]); *depuis = tete[0] + (dol[i] >> 2);
        return 1;
    }
    if (etape == 20) {                              // the file table goes at the top of the first memory, the heap stops below
        u32 n = MOT(tete[2] << 2);
        fst = 0x81800000u - n;
        MEM(0x80000038) = fst; MEM(0x8000003C) = tete[3] << 2; MEM(0x80000034) = fst; MEM(0x80003110) = fst;
        *ou = (void *)fst; *taille = n; *depuis = tete[1]; etape++;
        return 1;
    }
    return 0;
}

static void *fin(void) { return (void *)dol[56]; }

__attribute__((section(".entree"))) void entree(void **a, void **b, void **c) { *a = debut; *b = suite; *c = fin; }
