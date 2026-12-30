// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "tables.h"
#include "fichiers.h"
#include <string.h>

const TablesFichier *tables;

int tables_charger(void)
{
    u32 taille = 0;
    const TablesFichier *f = fichier_charger("tables.dat", &taille);
    if (!f || taille < sizeof *f || memcmp(f->magie, "TAB1", 4) || f->taille != sizeof *f)
        return 0;
    tables = f;
    return 1;
}
