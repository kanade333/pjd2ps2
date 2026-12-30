// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "script.h"
#include "fichiers.h"
#include "tables.h"
#include <stdio.h>

static int parametres(u32 code)
{
    static const u8 LES_NOTRES[CMD_NOMBRE - CMD_AILES] = {2, 3};
    return code < CMD_AILES ? tables->clip.parametres[code] : LES_NOTRES[code - CMD_AILES];
}

int script_charger(Script *s, const char *nom)
{
    u32 taille = 0;
    s->mots = fichier_charger(nom, &taille);
    s->n = taille / 4;
    script_debut(s);
    return s->mots != NULL;
}

void script_debut(Script *s)
{
    s->pos = 0;
    s->temps = 0;
}

int script_suivante(Script *s, s32 limite, const s32 **p)
{
    while (s->pos < s->n) {
        u32 code = s->mots[s->pos];
        if (code >= CMD_NOMBRE) {
            printf("ERROR: script, code %u at word %u\n", (unsigned)code, (unsigned)s->pos);
            s->pos = s->n;
            return -1;
        }
        if (code == CMD_TEMPS) {
            if (s->mots[s->pos + 1] > limite)
                return -1;
            s->temps = s->mots[s->pos + 1];
            s->pos += 2;
            continue;
        }
        *p = &s->mots[s->pos + 1];
        s->pos += 1 + parametres(code);
        if (code == CMD_FIN)
            s->pos = s->n;
        return code;
    }
    return -1;
}
