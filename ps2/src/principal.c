// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The start of the program.
#include "nom.h"
#include "affichage.h"
#include "disque.h"
#include "fichiers.h"
#include "jeu.h"
#include "manette.h"
#include "options.h"
#include "panne.h"
#include "partie.h"
#include "secours.h"
#include "son.h"
#include <iopcontrol.h>
#include <kernel.h>
#include <sifrpc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int essais(int argc, char **argv);

// No POSIX threads here: without these two empty functions, meant to be replaced, the PS2SDK pulls in pthread-embedded (LGPL)
void __libpthreadglue_init(void) {}
void __libpthreadglue_deinit(void) {}
// The same for the time zone and the clock: before main, the PS2SDK would read them through the I/O processor as the launcher left it
void _libcglue_timezone_update(void) {}
void _libcglue_rtc_update(void) {}
// And for the current folder: our paths are complete
void _libcglue_args_parse(int argc, char **argv) { (void)argc, (void)argv; }
// First instructions of the program. When there are no arguments, the PS2SDK looks for others where $4 points: a launcher that gives
// none leaves anything there, and the program would crash before main
__asm__(".text\n.set push\n.set noreorder\n.globl entree\nentree:\nj __start\nmove $4, $0\n.set pop\n");

// The launcher (uLaunchELF, OPL...) leaves its modules on the IOP, including its own controller modules: start again from a fresh IOP.
void iop_neuf(void)
{
    SifInitRpc(0);
    while (!SifIopReset("", 0))
        ;
    while (!SifIopSync())
        ;
    SifInitRpc(0);
}

// Tests: PCSX2 starts with zeroed memory, a console with the leftovers of the previous program
static void salir(void)
{
    static const u32 ZONES[][2] = {{0x70000000, 0x4000}, {0x11000000, 0x1000}, {0x11004000, 0x1000}, {0x11008000, 0x4000}, {0x1100C000, 0x4000}};
    printf("PORTAGE: dirty memory\n");  // first: this is when printf takes its buffer from the heap, which must not be overwritten
    u32 debut = ((u32)sbrk(0) + 63) & ~63, fin = (u32)EndOfHeap() & ~63, x = 0x5A17C3E9;
    printf("PORTAGE: memory dirtied from %08x to %08x\n", (unsigned)debut, (unsigned)fin);
    for (int z = -1; z < 5; z++) {
        u32 a = z < 0 ? debut : ZONES[z][0], b = z < 0 ? fin : a + ZONES[z][1];
        for (; a < b; a += 16) {
            union { u32 mots[4]; u128 q; } v;
            for (int i = 0; i < 4; i++)
                v.mots[i] = x = x * 1664525 + 1013904223;
            *(volatile u128 *)a = v.q;
        }
    }
    FlushCache(0);
    aff_sale = 1;
    printf("PORTAGE: leftovers, for example %08x %08x %08x\n", *(vu32 *)debut, *(vu32 *)(fin - 4), *(vu32 *)0x70000010);
}

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "sale"))
            salir();
    secours_init();
    aff_reset();
    secours_veiller();
    secours_note("I/O processor reset");
    iop_neuf();
    const char *programme = argc && argv[0] ? argv[0] : "";
    printf("PORTAGE: start (%s), version %s\n", programme, version);
    for (int i = 1; i < argc; i++)
        if (!strncmp(argv[i], "depuis=", 7))  // tests: as if the program came from there
            programme = argv[i] + 7;
    if (!fichiers_init(programme))
        secours_arret("Game files not found (started from %s).\n\n   USB stick, or SD card in an MX4SIO adapter (second memory card slot):\n"
                      "   copy everything from the ISO into a " NOM " folder (FAT32 or exFAT),\n   then start " NOM ".ELF from there.", programme);
    secours_note("controller modules");
    manette_init();
    secours_note("sound modules");
    if (!son_init())
        secours_arret("The sound modules did not start.");
    int bon = paquet_charger(PAQUET_COMMUN, "commun.pak");
    aff_init();  // from here on the screen belongs to the game
    if (!bon || !jeu_charger())
        secours_arret("Game files damaged. Please copy them again.");
    sommes_charger();
    disque_principal();
    if (essais(argc, argv))
        SleepThread();
    int chanson = 0, niveau = 1;
    for (int i = 1; i < argc; i++) {
        if (!strncmp(argv[i], "chanson=", 8))
            chanson = atoi(argv[i] + 8);
        else if (!strncmp(argv[i], "niveau=", 7))
            niveau = atoi(argv[i] + 7);
        else if (!strncmp(argv[i], "auto", 4))
            partie.demonstration = argv[i][4] ? 2 : 1;
        else if (!strncmp(argv[i], "saut=", 5))
            jeu_essai.saut = strtof(argv[i] + 5, NULL);
        else if (!strncmp(argv[i], "costume=", 8))
            jeu_essai.costume = atoi(argv[i] + 8) + 1;
        else if (!strncmp(argv[i], "ecran=", 6))  // 0 4:3, 1 16:9, 2 bars
            jeu_essai.ecran = atoi(argv[i] + 6) + 1;
    }
    jeu_debut(chanson, niveau);
    static Manette m;
    for (u32 n = 0;; n++) {
        if (panne_en_jeu())
            jeu_reprendre();
        manette_lire(&m);
        jeu_avancer(&m);
        jeu_image();
        if (n % 300 == 299)
            printf("PORTAGE: frame %u, screen %d, t %d ms, compute %u us, drawing %u us, score %d, sound underruns %u\n", (unsigned)n, jeu_etat(),
                   (int)(musique_temps() / 100), (unsigned)(aff_mesures.ee / 295), (unsigned)(aff_mesures.dessin / 295), partie.score,
                   (unsigned)son_mesures.ruptures);
    }
}
