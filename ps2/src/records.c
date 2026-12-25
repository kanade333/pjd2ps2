// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "records.h"

Record records[N_CHANSONS][3], records_perso[N_PERSO][3];

Record *records_de(int numero) { return numero > PERSO ? records_perso[numero - PERSO - 1] : records[numero - 1]; }

int records_noter(Record *r, int score, int combo, int rang)
{
    int battu = (u32)score > r->score;
    if (battu)
        r->score = score;
    if (combo > r->combo)
        r->combo = combo;
    if (rang > 1 && r->reussites < 999)
        r->reussites++;
    if (rang + 1 > r->rang)
        r->rang = rang + 1;
    return battu;
}

int records_rang(int numero, int niveau)
{
    const Record *r = records_de(numero);
    int m = 0;
    for (int i = 0; i < 3; i++)
        if ((niveau < 0 || i == niveau) && r[i].rang > m)
            m = r[i].rang;
    return m - 1;
}
