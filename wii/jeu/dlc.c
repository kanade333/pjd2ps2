// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The levels of the editor of the first game: see dlc.h
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include "disque.h"
#include "dlc.h"
int n_dlc; const Dlc *dlc; Image dlc_fond; static Image mots;
void dlc_lire(void)
{
    u64 ou; u32 t; if (n_dlc || disque_trouver("dlc.bin", &ou, &t)) return; u8 *d = charger("dlc.bin", &t); if (!d) return; const u32 *e = (u32 *)d;
    if (t < 16 || memcmp(d, "DLW1", 4) || e[1] > N_DLC || 16 + e[1] * sizeof(Dlc) > t || image(&mots, "dlc.tex") || image(&dlc_fond, "dlcv.tex")) { DIRE("dlc.bin fails\n"); free(d); return; }
    dlc = (const Dlc *)(d + 16); n_dlc = e[1]; DIRE("%d levels of the first game\n", n_dlc);
}
int dlc_de(u32 empreinte) { if (empreinte) for (int k = 0; k < n_dlc; k++) if (dlc[k].empreinte == empreinte) return k; return -1; }
void dlc_ecrit(const Ecrit *t, f32 x, f32 y, f32 large, int cale, u32 c, f32 z) { if (t->l) mots_image(&mots, t->x, t->y, t->l, 13, x, y, large, cale, c, z); }
void creation_nom(const char *titre, u32 lien, int court, f32 x, f32 y, f32 large, int cale, u32 c, f32 z)
{
    int k; if (titre[0]) ecrire(0, x, y, 12 * z, cale, c, "%s", titre); else if ((k = dlc_de(lien)) >= 0) dlc_ecrit(court ? &dlc[k].court : &dlc[k].titre, x, y, large, cale, c, z);
}

// --- their records: a file of their own, the last one played first. When it is full, the one that was not played for the longest time leaves ----------
enum { N_MARQUES = 127 };
typedef struct { char magie[4]; u32 somme; struct { u32 empreinte, notees; Marque m; } r[N_MARQUES]; u32 libre[2]; } Table;   // whole lines of 32 bytes
_Static_assert(sizeof(Table) % 32 == 0 && sizeof(Dlc) == 88, "dlc.h"); static Table marques ATTRIBUTE_ALIGN(32); static int lues; static const char *const F_MARQUES = "dlc.sav";
static u32 somme(void) { u32 h = 2166136261u; const u8 *p = (const u8 *)marques.r; for (u32 i = 0; i < sizeof marques.r; i++) h = (h ^ p[i]) * 16777619u; return h; }
static int place(int k)                                             // of this level in the table, N_MARQUES = it has no record
{
    if (!lues) { lues = 1; if (garde_lire(F_MARQUES, &marques, sizeof marques) != sizeof marques || memcmp(marques.magie, "RDL1", 4) || marques.somme != somme()) memset(&marques, 0, sizeof marques); }
    int i = 0; while (i < N_MARQUES && marques.r[i].empreinte != dlc[k].empreinte) i++; return i;
}
Marque dlc_marque(int k) { int i = place(k); return i < N_MARQUES ? marques.r[i].m : (Marque){0}; }
u32 dlc_notees(int k) { int i = place(k); return i < N_MARQUES ? marques.r[i].notees : 0; }
int dlc_garder(int k, const Marque *m, u32 notees)
{
    int i = place(k); if (i == N_MARQUES) i--; memmove(&marques.r[1], &marques.r[0], i * sizeof marques.r[0]); marques.r[0].empreinte = dlc[k].empreinte; marques.r[0].notees = notees; marques.r[0].m = *m;
    memcpy(marques.magie, "RDL1", 4); marques.somme = somme(); int r = garde_ecrire(F_MARQUES, &marques, sizeof marques); SYS_Report("LEVEL %08x written: %d\n", (unsigned)dlc[k].empreinte, r); return r;
}
void dlc_oublier(void) { memset(&marques, 0, sizeof marques); lues = 1; garde_effacer(F_MARQUES); }
