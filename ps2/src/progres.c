// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "progres.h"
#include "menu.h"
#include "options.h"
#include "records.h"
#include "tables.h"
#include <stdlib.h>
#include <string.h>

#define TABLE (&tables->gains)
#define COSTUMES 53
enum { CHEAP = 1, STANDARD, GREAT };
enum { RANG, REUSSITES, SCORE = 3, COMBO };                        // Condition.genre

Progres progres;
Gain gains[N_GAINS];
int n_gains;
static int famille;                // GAIN_ of the prizes being given

int progres_ouvert(int genre, int n) { return progres.ouverts[genre][n >> 3] >> (n & 7) & 1; }
int progres_costume(void) { return progres_ouvert(G_COSTUME, options.costume) ? options.costume : 0; }

static u8 *neufs(int genre) { return genre == G_OBJET ? supplement.lots : supplement.neufs[genre == G_COSTUME]; }

int progres_ouvrir(int genre, int n)
{
    if (progres_ouvert(genre, n))
        return 0;
    progres.ouverts[genre][n >> 3] |= 1 << (n & 7);
    if (genre == G_IMAGE)
        progres.nouvelles[n >> 3] |= 1 << (n & 7);
    if (genre == G_CHANSON || genre == G_COSTUME || genre == G_OBJET)
        neufs(genre)[n >> 3] |= 1 << (n & 7);
    return 1;
}

int progres_nouvelle(int n) { return progres.nouvelles[n >> 3] >> (n & 7) & 1; }
void progres_vue(int n) { progres.nouvelles[n >> 3] &= ~(1 << (n & 7)); }

int progres_neuf(int genre, int n) { return neufs(genre)[n >> 3] >> (n & 7) & 1; }
void progres_connu(int genre, int n) { neufs(genre)[n >> 3] &= ~(1 << (n & 7)); }

static void gagner(int genre, int n)
{
    if (!progres_ouvrir(genre, n))
        return;
    if (n_gains < N_GAINS)
        gains[n_gains++] = (Gain){genre, n, famille};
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
    memset(supplement.neufs, 0, sizeof supplement.neufs);
    memset(supplement.lots, 0, sizeof supplement.lots);
}

void progres_tout(void)
{
    static const u8 NOMBRES[N_GENRES] = {N_CHANSONS, N_CHANSONS, N_CHANSONS, COSTUMES, N_LOTS, N_IMAGES};
    for (int g = 0; g < N_GENRES; g++)
        for (int i = 0; i < NOMBRES[g]; i++)
            progres.ouverts[g][i >> 3] |= 1 << (i & 7);
    memset(progres.nouvelles, 0, sizeof progres.nouvelles);
    memset(supplement.neufs, 0, sizeof supplement.neufs);
    memset(supplement.lots, 0, sizeof supplement.lots);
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
    famille = GAIN_DIFFICILE;
    if (rang(s, 1) >= GREAT || rang(s, 2) >= GREAT)
        gagner(G_DIFFICILE, s);
    famille = GAIN_CHANSON;
    if (records_rang(s + 1, -1) >= STANDARD) {
        for (int i = 0; i < TABLE->n_suites; i++) {
            const s32 *l = TABLE->suites[i];
            if (l[0] == s && records[s][1].reussites >= l[1])
                gagner(G_CHANSON, l[2]);
        }
        famille = GAIN_CLIP;
        if (records_rang(s + 1, -1) >= GREAT)
            gagner(G_CLIP, s);
        for (int i = 0; i < 5; i++)
            for (int k = TABLE->images[i][1]; TABLE->images[i][0] == s && k < TABLE->images[i][2]; k++)
                progres_ouvrir(G_IMAGE, k);
    }
    // one costume per song color, one when they are all done on NORMAL, another on HARD
    int manquent[8] = {0}, finies = 1;
    famille = GAIN_GROUPE;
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
}

static void regles_chanson(int s)    // the costumes that only ask for this song
{
    famille = GAIN_COSTUME;
    for (int i = 0; i < COSTUMES; i++) {
        const Condition *c = TABLE->costumes[i];
        if (c[0].chanson >= 0 && c[0].costume < 0 && (c[0].chanson == s || c[1].chanson == s) && remplie(&c[0]) && remplie(&c[1]))
            gagner(G_COSTUME, i);
    }
}

void progres_rattraper(void)
{
    progres_debut();
    for (int s = 0; s < N_CHANSONS; s++) {
        regles(s);
        regles_chanson(s);
    }
    n_gains = 0;
    memset(progres.nouvelles, 0, sizeof progres.nouvelles);
    memset(supplement.neufs, 0, sizeof supplement.neufs);
    memset(supplement.lots, 0, sizeof supplement.lots);
}

static void tirer(int lot)  // an item from this list
{
    gagner(G_OBJET, TABLE->lots[lot].objets[rand() % TABLE->lots[lot].n]);
}

// The costumes that require wearing another one during the play
static void regles_tenue(int s, int niveau, int costume, int r)
{
    for (int i = COSTUMES - 1; i >= 0; i--) {   // announced in this order
        const Condition *c = TABLE->costumes[i];
        if (c->costume < 0 || c->chanson == AVEC_TOUTES)
            continue;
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
    for (int i = 0, tenue = 0; i < COSTUMES && tenue < N_TENUES; i++) {
        const Condition *c = TABLE->costumes[i];
        if (c->costume < 0 || c->chanson != AVEC_TOUTES)
            continue;
        u8 *n = progres.avec[tenue++];
        if (costume == c->costume && niveau >= c->niveau && s < c->genre && r >= STANDARD)
            n[s] = r >= GREAT || n[s] + 1 >= c->valeur ? c->valeur : n[s] + 1;
        int faites = 0;
        for (int k = 0; k < c->genre; k++)
            faites += n[k] >= c->valeur;
        if (faites == c->genre)
            gagner(G_COSTUME, i);
    }
}

void progres_noter(int s, int niveau, int costume, int r)
{
    const s32 *seuils = TABLE->chances;
    n_gains = 0;
    regles(s);
    regles_tenue(s, niveau, costume, r);
    regles_chanson(s);
    int avant = n_gains, d = rand() % 100;
    famille = GAIN_LOT;
    if (r >= GREAT && d >= seuils[0])  // the rarest at the top
        tirer(d >= seuils[2] ? 0 : d >= seuils[1] ? 1 : 2);
    famille = GAIN_LOT_2;
    if (n_gains == avant && r >= STANDARD)
        tirer(rand() % 100 >= seuils[3] ? 3 : 4);
}

static int finie(int s, int r) { return records_rang(s + 1, -1) >= r; }

// The panel of a costume says what it asks for as soon as the player has come near it, not once it is done:
// its song has been finished, however badly; then its second half, when either of them is met
int progres_montree(int costume, int bloc)
{
    const Condition *c = TABLE->costumes[costume];
    if (progres_ouvert(G_COSTUME, costume))
        return 1;
    if (c->chanson >= 0 && c->costume >= 0)
        return finie(c->chanson, CHEAP);
    if (c->chanson >= 0)
        return (finie(c[0].chanson, CHEAP) || finie(c[1].chanson, CHEAP)) &&
               (!bloc || c[0].chanson != c[1].chanson || remplie(&c[0]) || remplie(&c[1]));
    if (c->chanson == CES_DEUX)
        return rang(TABLE->duo[0], 1) >= GREAT || rang(TABLE->duo[1], 1) >= GREAT;
    int couleur = 0, toutes = 1;
    for (int i = 0; i < 6; i++)
        couleur = TABLE->par_couleur[i] == costume ? i + 1 : couleur;
    for (int s = 0; s < N_CHANSONS; s++) {
        if (TABLE->couleurs[s] == couleur && TABLE->chansons[s])   // the song of this color that a new game starts with
            return finie(s, CHEAP);
        toutes &= finie(s, STANDARD);
    }
    return toutes;
}
