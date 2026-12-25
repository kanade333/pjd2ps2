// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "progres.h"
#include "menu.h"
#include "options.h"
#include "records.h"
#include "tables.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TABLE (&tables->gains)
#define COSTUMES 53
enum { STANDARD = 2, GREAT };
enum { UNE_COULEUR = -1, CES_DEUX = -2, AVEC_TOUTES = -3 };        // Condition.chanson: otherwise a song, or nothing to do
enum { RANG, REUSSITES, SCORE = 3, COMBO };                        // Condition.genre

Progres progres;
Gain gains[N_GAINS];
int n_gains;

int progres_acquis(int genre, int n) { return progres.ouverts[genre][n >> 3] >> (n & 7) & 1; }
int progres_ouvert(int genre, int n) { return !options.deblocage || progres_acquis(genre, n); }
int progres_costume(void) { return progres_ouvert(G_COSTUME, options.costume) ? options.costume : 0; }

int progres_ouvrir(int genre, int n)
{
    if (progres_acquis(genre, n))
        return 0;
    progres.ouverts[genre][n >> 3] |= 1 << (n & 7);
    if (genre == G_IMAGE)
        progres.nouvelles[n >> 3] |= 1 << (n & 7);
    return 1;
}

int progres_nouvelle(int n) { return options.deblocage && progres.nouvelles[n >> 3] >> (n & 7) & 1; }
void progres_vue(int n) { progres.nouvelles[n >> 3] &= ~(1 << (n & 7)); }

static void gagner(int genre, int n)
{
    if (!progres_ouvrir(genre, n))
        return;
    if (n_gains < N_GAINS)
        gains[n_gains++] = (Gain){genre, n};
    if (genre == G_OBJET && n >= TABLE->poster && n < TABLE->poster_fin)  // a poster: its image too
        progres_ouvrir(G_IMAGE, n + TABLE->poster_image);
}

static void offrir(int genre, const u8 *liste, int n)
{
    for (int i = 0; i < n; i++)
        if (liste[i])
            progres_ouvrir(genre, i);
}

void progres_debut(void)
{
    memset(&progres, 0, sizeof progres);
    offrir(G_CHANSON, TABLE->chansons, sizeof TABLE->chansons);
    offrir(G_OBJET, TABLE->objets, sizeof TABLE->objets);
    offrir(G_COSTUME, TABLE->tenues, sizeof TABLE->tenues);
    offrir(G_IMAGE, TABLE->vues, sizeof TABLE->vues);
    memset(progres.nouvelles, 0, sizeof progres.nouvelles);
}

static int rang(int s, int niveau) { return records[s][niveau].rang - 1; }

static int remplie(const Condition *c)  // according to the records; level -99: any
{
    for (int i = 0; i < 3; i++) {
        const Record *r = &records[c->chanson][i];
        int v = c->genre == RANG ? r->rang - 1 : c->genre == REUSSITES ? r->reussites : c->genre == SCORE ? (int)r->score : r->combo;
        if ((c->niveau < 0 || c->niveau == i) && v >= c->valeur)
            return 1;
    }
    return 0;
}

// Everything that can be deduced from the records, this song having just been played
static void regles(int s)
{
    if (rang(s, 1) >= GREAT || rang(s, 2) >= GREAT)
        gagner(G_DIFFICILE, s);
    if (records_rang(s + 1, -1) >= STANDARD) {
        progres_ouvrir(G_CHANSON, s);  // cleared while everything was unlocked
        for (int i = 0; i < TABLE->n_suites; i++) {
            const s32 *l = TABLE->suites[i];
            if (l[0] == s && records[s][1].reussites >= l[1])
                gagner(G_CHANSON, l[2]);
        }
        gagner(G_CLIP, s);
        for (int i = 0; i < 5; i++)
            for (int k = TABLE->images[i][1]; TABLE->images[i][0] == s && k < TABLE->images[i][2]; k++)
                progres_ouvrir(G_IMAGE, k);
    }
    // one costume per song color, one when they are all done on NORMAL, another on HARD
    int manquent[8] = {0}, finies = 1;
    for (int i = 0; i < N_CHANSONS; i++) {
        manquent[TABLE->couleurs[i] - 1] += rang(i, 1) < GREAT;
        manquent[6] += rang(i, 1) < GREAT;
        manquent[7] += rang(i, 2) < GREAT;
        finies &= records_rang(i + 1, -1) >= STANDARD;
    }
    for (int i = 0; i < 8; i++)
        if (!manquent[i])
            gagner(G_COSTUME, i < 6 ? TABLE->par_couleur[i] : i == 6 ? TABLE->tout_normal : TABLE->tout_hard);
    if (finies)
        progres_ouvrir(G_IMAGE, 1);  // the credits
    for (int i = 0; i < COSTUMES; i++) {
        const Condition *c = TABLE->costumes[i];
        if (c[0].chanson >= 0 && c[0].costume < 0 && (c[0].chanson == s || c[1].chanson == s) && remplie(&c[0]) && remplie(&c[1]))
            gagner(G_COSTUME, i);
    }
}

void progres_rattraper(void)
{
    progres_debut();
    for (int s = 0; s < N_CHANSONS; s++)
        regles(s);
    n_gains = 0;
    memset(progres.nouvelles, 0, sizeof progres.nouvelles);
}

static void tirer(int lot)  // an item from this list
{
    gagner(G_OBJET, TABLE->lots[lot].objets[rand() % TABLE->lots[lot].n]);
}

// The costumes that require wearing another one during the play
static void regles_tenue(int s, int niveau, int costume, int r)
{
    for (int i = 0, tenue = 0; i < COSTUMES; i++) {
        const Condition *c = TABLE->costumes[i];
        if (c->costume < 0)
            continue;
        if (c->chanson == AVEC_TOUTES) {
            u8 *n = progres.avec[tenue++];
            if (costume == c->costume && niveau >= c->niveau && s < c->genre && r >= STANDARD)
                n[s] = r >= GREAT || n[s] + 1 >= c->valeur ? c->valeur : n[s] + 1;
            int faites = 0;
            for (int k = 0; k < c->genre; k++)
                faites += n[k] >= c->valeur;
            if (faites == c->genre)
                gagner(G_COSTUME, i);
            if (tenue == N_TENUES)
                break;
            continue;
        }
        int reussie = costume == c->costume && niveau == c->niveau && r >= c->valeur;
        if (c->chanson == CES_DEUX) {
            for (int k = 0; k < 2; k++)
                progres.duo |= (reussie && s == TABLE->duo[k]) << k;
            reussie = progres.duo == 3;
        } else
            reussie = reussie && s == c->chanson;
        if (reussie)
            gagner(G_COSTUME, i);
    }
}

void progres_noter(int s, int niveau, int costume, int r)
{
    const s32 *seuils = TABLE->chances;
    n_gains = 0;
    regles(s);
    regles_tenue(s, niveau, costume, r);
    int avant = n_gains, d = rand() % 100;
    if (r >= GREAT && d >= seuils[0])  // the rarest at the top
        tirer(d >= seuils[2] ? 0 : d >= seuils[1] ? 1 : 2);
    if (n_gains == avant && r >= STANDARD)
        tirer(rand() % 100 >= seuils[3] ? 3 : 4);
}

int progres_condition(int costume, char *a, char *b)
{
    const Condition *c = TABLE->costumes[costume];
    if (c->chanson < 0 || c->costume >= 0 || c[1].chanson != c->chanson)
        return 0;
    strcpy(a, progres_ouvert(G_CHANSON, c->chanson) ? menu_chanson(c->chanson + 1)->titre : "A song you don't have yet");
    b += sprintf(b, "%s %s, ", NIVEAUX[c->niveau], c->valeur == GREAT ? "GREAT" : "STANDARD");
    sprintf(b, c[1].genre == REUSSITES ? "%d clears" : c[1].genre == COMBO ? "combo %d" : "%d points", (int)c[1].valeur);
    return 1;
}
