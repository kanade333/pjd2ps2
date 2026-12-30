// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "records.h"
#include "menu.h"
#include <string.h>

Record records[N_CHANSONS][3], records_perso[N_PERSO][3];
RecordDlc records_dlc[N_RECORDS_DLC];

static int chercher(u32 empreinte)      // its place in records_dlc, or the first free one, or N_RECORDS_DLC
{
    int i = 0;
    while (i < N_RECORDS_DLC && records_dlc[i].empreinte && records_dlc[i].empreinte != empreinte)
        i++;
    return i;
}

const Record *records_de(int numero)
{
    static const Record AUCUN[3];
    if (numero <= DLC)
        return numero > PERSO ? records_perso[numero - PERSO - 1] : records[numero - 1];
    int i = chercher(menu_dlc(numero)->empreinte);
    return i < N_RECORDS_DLC && records_dlc[i].empreinte ? &records_dlc[i].record : AUCUN;
}

Record *records_place(int numero, int niveau)
{
    if (numero <= DLC)
        return (Record *)&records_de(numero)[niveau];
    RecordDlc r = {menu_dlc(numero)->empreinte, records_de(numero)[0]};
    int i = chercher(r.empreinte);
    i = i < N_RECORDS_DLC ? i : N_RECORDS_DLC - 1;      // full: the one that was not played for the longest time leaves
    memmove(&records_dlc[1], records_dlc, i * sizeof *records_dlc);
    records_dlc[0] = r;
    return &records_dlc[0].record;
}

void records_joindre(Record *a, const Record *b)
{
    a->score = b->score > a->score ? b->score : a->score;
    a->combo = b->combo > a->combo ? b->combo : a->combo;
    a->reussites = b->reussites > a->reussites ? b->reussites : a->reussites;
    a->rang = b->rang > a->rang ? b->rang : a->rang;
}

void records_dlc_joindre(const RecordDlc *autres)
{
    for (int k = 0, i; k < N_RECORDS_DLC && autres[k].empreinte; k++)
        if ((i = chercher(autres[k].empreinte)) < N_RECORDS_DLC) {
            records_dlc[i].empreinte = autres[k].empreinte;
            records_joindre(&records_dlc[i].record, &autres[k].record);
        }
}

void records_vider(void)
{
    memset(records, 0, sizeof records);
    memset(records_perso, 0, sizeof records_perso);
    memset(records_dlc, 0, sizeof records_dlc);
}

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
    for (int i = 0; i < (numero > DLC ? 1 : 3); i++)
        if ((niveau < 0 || i == niveau) && r[i].rang > m)
            m = r[i].rang;
    return m - 1;
}
