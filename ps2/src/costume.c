// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "costume.h"
#include "affichage.h"
#include "fichiers.h"
#include "panne.h"
#include <stdio.h>

typedef struct {
    char magie[4];  // COS2
    u32 n;
    char noms[N_COSTUMES][48];
} NomsFichier;

static const NomsFichier *noms;
static int present = -1, lu = -1;  // in the pack; being read

const char *costume_nom(int n)
{
    if (!noms)
        noms = fichier_charger("costumes.dat", NULL);
    return noms->noms[n];
}

static const char *fichier(int n)
{
    static char s[16];
    sprintf(s, "cost%02d.pak", n);
    return s;
}

static void recevoir(void)
{
    paquet_poser(PAQUET_COSTUME, fichier_recu());
    present = fichier_present("corps.mdl", NULL) ? lu : -1;
    lu = -1;
}

int costume_installer(int n)
{
    if (lu >= 0) {
        while (fichier_attendu())
            panne_guetter();
        aff_attendre();
        recevoir();
    }
    if (present != n)
        present = paquet_charger(PAQUET_COSTUME, fichier(n)) ? n : -1;
    return present == n;
}

void costume_demander(int n)
{
    if (lu >= 0 || present == n)
        return;
    lu = n;
    fichier_demander(fichier(n));
}

int costume_arrive(void)
{
    if (lu >= 0 && !fichier_attendu())
        recevoir();
    return lu < 0;
}

int costume_present(void) { return present; }
