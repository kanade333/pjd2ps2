// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "sauvegarde.h"
#include "affichage.h"
#include "fichiers.h"
#include "manette.h"
#include "niveau.h"
#include "nom.h"
#include "options.h"
#include "progres.h"
#include "records.h"
#include "secours.h"
#include <graph.h>
#include <kernel.h>
#include <libmc.h>
#include <loadfile.h>
#include <stdio.h>
#include <string.h>

#define PLACE 48   // KB taken by the save, at most
#define ANNULE -100

typedef struct {
    char magie[8];
    u32 version, taille, ordre;
    s32 chanson, niveau;
    Options options;
    Record records[N_CHANSONS][3];  // there were 32 of them in version 1: the missing end is set to zero
    Progres progres;                // since version 3
    Record perso[N_PERSO][3];       // since version 4
    u32 controle;                   // sum of the preceding words
} Contenu;

enum { LIRE = 1, ECRIRE = 2, FORMATER = 4, NIVEAU_LIRE = 8, NIVEAU_ECRIRE = 16, NIVEAU_EFFACER = 32, REGARDER = 64 };
#define ECRITURES (ECRIRE | FORMATER | NIVEAU_ECRIRE | NIVEAU_EFFACER)
#define NUMEROS (PERSO + N_PERSO + 1)
typedef union { Niveau n; u8 place[sizeof(Niveau) + 64]; } TamponNiveau;

int sauvegarde_chanson = 1, sauvegarde_niveau = 1;
static Contenu tampon __attribute__((aligned(64)));
static int port, ordre, s_demande, fil;
static volatile int demandes, occupee, etat;  // occupee: the requests in progress
static int nouvelle;                 // a card was inserted or changed since the last read
static volatile int reglages_lus;    // the options have just changed: to be applied
static TamponNiveau tampon_niveau __attribute__((aligned(64)));  // the last one saved
static TamponNiveau relu __attribute__((aligned(64)));
enum { COPIE_A = 1, COPIE_B = 2, GARDE = 4, CONNU = 8 };  // copies present on the card; kept in memory; their order is known
static u8 niveaux[NUMEROS];
static int voulu, a_effacer, illisible;
static int lue;                      // the reading of the start is over: no more notes about it
static const char *dossier = "/" NOM;

static const char *dedans(const char *nom)  // path of a file of the save
{
    static char s[64];
    sprintf(s, "%s/%s", dossier, nom);
    return s;
}

static const char *records_nom(int i) { return dedans(i ? "scores1" : "scores0"); }  // written in turn: a power cut damages only one of them

static int attendre(void)
{
    int r = ANNULE, s;
    while ((s = mcSync(MC_NOWAIT, NULL, &r)) == 0)
        SleepThread();  // woken up at the next frame
    return s == 1 ? r : ANNULE;
}

static u32 *controle(Contenu *c) { return (u32 *)((u8 *)c + c->taille) - 1; }

static u32 somme(Contenu *c)
{
    u32 s = 0x05472;
    for (const u32 *p = (const u32 *)c; p < controle(c); p++)
        s = (s << 5 | s >> 27) + *p;
    return s;
}

static int examiner(int p)
{
    int type = 0, libre = 0, format = 0;
    if (!lue)
        secours_note("memory card, slot %d", p + 1);
    if ((p && manette_adaptateur()) || mcGetInfo(p, 0, &type, &libre, &format) != 0)  // the SD card adapter is there
        return CARTE_ABSENTE;
    int r = attendre();
    nouvelle |= r != sceMcResSucceed;
    if (type != MC_TYPE_PS2 || r < sceMcResNoFormat)
        return CARTE_ABSENTE;
    if (r == sceMcResNoFormat)
        return CARTE_VIERGE;
    return libre >= PLACE ? CARTE_PRETE : CARTE_PLEINE;
}

#ifdef ANCIEN_DOSSIER  // defined at compile time (ps2/local.mk): a card from before a name change keeps its folder
static void choisir_dossier(int p)
{
    static sceMcTblGetDir l __attribute__((aligned(64)));
    int vu = mcGetDir(p, 0, "/" ANCIEN_DOSSIER "/scores*", 0, 1, &l) == 0 && attendre() > 0;
    dossier = vu ? "/" ANCIEN_DOSSIER : "/" NOM;
}
#else
#define choisir_dossier(p) (void)(p)
#endif

static int lire(int p, int i)
{
    if (mcOpen(p, 0, records_nom(i), sceMcFileAttrReadable) != 0)
        return 0;
    int f = attendre();
    if (f < 0)
        return 0;
    SyncDCache(&tampon, &tampon + 1);
    mcRead(f, &tampon, sizeof tampon);
    int n = attendre();
    mcClose(f);
    attendre();
    if (n < (int)offsetof(Contenu, records) || (u32)n != tampon.taille || *controle(&tampon) != somme(&tampon))
        return 0;
    memset(controle(&tampon), 0, sizeof tampon - n + 4);
    return 1;
}

static int ecrire(const char *nom, const void *d, int taille)
{
    if (mcOpen(port, 0, nom, sceMcFileAttrWriteable | sceMcFileCreateFile) != 0)
        return 0;
    int f = attendre();
    if (f < 0)
        return 0;
    mcWrite(f, d, taille);
    int n = attendre();
    mcClose(f);
    return attendre() == 0 && n == taille;
}

// ---- the player's levels: two copies written in turn ----
static u32 *controle_niveau(Niveau *n) { return (u32 *)&n->notes[n->n]; }

static u32 somme_niveau(Niveau *n)
{
    u32 s = 0x4E495631;
    for (const u32 *p = (const u32 *)n; p < controle_niveau(n); p++)
        s = (s << 5 | s >> 27) + *p;
    return s;
}

static void nommer(char *nom, int chanson, int copie) { sprintf(nom, "%s/level%03d%c", dossier, chanson, 'a' + copie); }

static void niveaux_chercher(void)
{
    static sceMcTblGetDir l[2 * NUMEROS] __attribute__((aligned(64)));
    for (int i = 0; i < NUMEROS; i++)
        niveaux[i] &= GARDE;
    if (mcGetDir(port, 0, dedans("level*"), 0, 2 * NUMEROS, l) != 0)
        return;
    int n = attendre();
    for (int i = 0; i < n; i++) {
        const char *nom = (const char *)l[i].EntryName;
        int k = 0;
        char c = 0;
        if (sscanf(nom, "level%3d%c", &k, &c) == 2 && k > 0 && k < NUMEROS && (c == 'a' || c == 'b'))
            niveaux[k] |= 1 << (c - 'a');
    }
}

static int niveau_lire_copie(int chanson, int copie)  // into relu
{
    char nom[40];
    nommer(nom, chanson, copie);
    if (mcOpen(port, 0, nom, sceMcFileAttrReadable) != 0)
        return 0;
    int f = attendre();
    if (f < 0)
        return 0;
    SyncDCache(&relu, &relu + 1);
    mcRead(f, &relu, sizeof relu);
    int n = attendre();
    mcClose(f);
    attendre();
    Niveau *v = &relu.n;
    return n >= (int)offsetof(Niveau, notes) + 4 && !memcmp(v->magie, "NIV1", 4) && v->n <= NIVEAU_NOTES && v->chanson == chanson &&
           n == (u8 *)controle_niveau(v) + 4 - (u8 *)v && *controle_niveau(v) == somme_niveau(v);
}

static void reunir(void *vers, const void *de, int n, int maxi)
{
    u8 *a = vers;
    for (const u8 *b = de; n--; a++, b++)
        *a = !maxi ? *a | *b : *b > *a ? *b : *a;
}

// Before using the card. If it was inserted or changed along the way, we keep the best of what it contains and of what is in
// memory, instead of writing over it.
static int accueillir(void)
{
    static Contenu bon;
    int la = 0, e = examiner(port);
    if (e == CARTE_ABSENTE && (e = examiner(1 - port)) != CARTE_ABSENTE)
        port = 1 - port;
    if (!nouvelle || e == CARTE_ABSENTE || e == CARTE_VIERGE)
        return e;
    nouvelle = 0;
    choisir_dossier(port);
    niveaux_chercher();
    for (int i = 0; i < 2; i++)
        if (lire(port, i) && (int)tampon.ordre > la) {
            bon = tampon;
            la = tampon.ordre;
        }
    if (!la)
        return e;
    if (!ordre) {  // nothing had been read or written yet: take its settings too
        options = bon.options;
        reglages_lus = 1;
    }
    ordre = la > ordre ? la : ordre;
    for (int i = 0; i < (N_CHANSONS + N_PERSO) * 3; i++) {
        Record *a = i < N_CHANSONS * 3 ? &records[0][i] : &records_perso[0][i - N_CHANSONS * 3];
        const Record *b = i < N_CHANSONS * 3 ? &bon.records[0][i] : &bon.perso[0][i - N_CHANSONS * 3];
        a->score = b->score > a->score ? b->score : a->score;
        a->combo = b->combo > a->combo ? b->combo : a->combo;
        a->reussites = b->reussites > a->reussites ? b->reussites : a->reussites;
        a->rang = b->rang > a->rang ? b->rang : a->rang;
    }
    if (bon.version >= 3) {
        reunir(&progres.ouverts, &bon.progres.ouverts, sizeof progres.ouverts, 0);
        reunir(&progres.avec, &bon.progres.avec, sizeof progres.avec, 1);
        reunir(&progres.duo, &bon.progres.duo, sizeof progres.duo + sizeof progres.nouvelles, 0);
    } else
        progres_rattraper();
    return e;
}

static void niveau_lire_carte(void)
{
    niveau_joueur.n = niveau_joueur.chanson = 0;
    if (niveaux[voulu] & GARDE && tampon_niveau.n.chanson == voulu) {
        niveau_joueur = tampon_niveau.n;
        return;
    }
    accueillir();
    u32 mieux = 0;
    for (int i = 0; i < 2; i++)
        if (niveaux[voulu] >> i & 1 && niveau_lire_copie(voulu, i) && relu.n.ordre >= mieux) {
            mieux = relu.n.ordre + 1;
            niveau_joueur = relu.n;
            niveaux[voulu] |= CONNU;
        }
}

static int dossier_pret(void);

static void niveau_ecrire_carte(void)
{
    Niveau *v = &tampon_niveau.n;
    char nom[40];
    u32 avant = v->ordre;
    int e = accueillir(), taille = (u8 *)controle_niveau(v) + 4 - (u8 *)v;
    if (e == CARTE_ABSENTE || e == CARTE_VIERGE || !dossier_pret()) {
        etat = e;
        return;
    }
    for (int i = 0; i < 2; i++)  // this card already had one, never read: it stays in the other copy
        if (niveaux[v->chanson] >> i & 1 && !(niveaux[v->chanson] & CONNU) && niveau_lire_copie(v->chanson, i) && relu.n.ordre > v->ordre)
            v->ordre = relu.n.ordre;
    int copie = ++v->ordre & 1;
    *controle_niveau(v) = somme_niveau(v);
    nommer(nom, v->chanson, copie);
    if (ecrire(nom, v, taille)) {
        niveaux[v->chanson] |= 1 << copie | CONNU;
        etat = CARTE_PRETE;
        if (niveau_joueur.chanson == v->chanson)
            niveau_joueur.ordre = v->ordre;
    } else {
        mcDelete(port, 0, nom);  // half written: the other copy is still good, and a new try will aim at this one again
        attendre();
        niveaux[v->chanson] &= ~(1 << copie);
        v->ordre = avant;
        etat = e == CARTE_PLEINE ? e : CARTE_ERREUR;
    }
}

static void niveau_effacer_carte(void)
{
    char nom[40];
    accueillir();
    for (int i = 0; i < 2; i++)
        if (niveaux[a_effacer] >> i & 1) {
            nommer(nom, a_effacer, i);
            mcDelete(port, 0, nom);
            int r = attendre();
            if (r == sceMcResSucceed || r == sceMcResNoEntry)
                niveaux[a_effacer] &= ~(1 << i);
        }
    niveaux[a_effacer] &= COPIE_A | COPIE_B;
}

static void tout_lire(void)
{
    static Contenu bon;
    int ici = -1, e = CARTE_ABSENTE, r;
    ordre = 0;
    for (int p = 0; p < 2; p++) {
        r = examiner(p);
        if (r == CARTE_ABSENTE)
            continue;
        if (e == CARTE_ABSENTE || (ici < 0 && e == CARTE_VIERGE && r != CARTE_VIERGE))
            port = p, e = r;  // the first one, or the first usable one
        choisir_dossier(p);
        for (int i = 0; i < 2 && r != CARTE_VIERGE; i++)
            if (lire(p, i) && (int)tampon.ordre > ordre) {
                bon = tampon;
                ordre = tampon.ordre;
                ici = port = p;
                e = CARTE_PRETE;  // the space is already taken
            }
    }
    etat = e;
    nouvelle = e == CARTE_ABSENTE;
    if (e != CARTE_ABSENTE && e != CARTE_VIERGE) {
        choisir_dossier(port);
        niveaux_chercher();
    }
    if (ici < 0)
        return;
    options = bon.options;
    memcpy(records, bon.records, sizeof records);
    memcpy(records_perso, bon.perso, sizeof records_perso);
    if (bon.version >= 3)
        progres = bon.progres;
    else
        progres_rattraper();
    sauvegarde_chanson = bon.chanson;
    sauvegarde_niveau = bon.niveau;
}

static int dossier_pret(void)  // creates it if needed, with its icon
{
    u32 n;
    mcMkDir(port, 0, dossier);
    if (attendre() != 0)
        return 1;
    void *sys = fichier_charger("icone.sys", &n);
    int bon = sys && ecrire(dedans("icon.sys"), sys, n);
    void *icn = fichier_charger("icone.icn", &n);
    if (!bon || !icn || !ecrire(dedans("icone.icn"), icn, n))
        printf("ERROR: save icon\n");
    return 1;
}

static void tout_ecrire(void)
{
    int e = accueillir();
    if (e == CARTE_ABSENTE || e == CARTE_VIERGE) {
        etat = e;
        return;
    }
    memset(&tampon, 0, sizeof tampon);
    memcpy(tampon.magie, NOM, sizeof NOM);
    tampon.version = 4;
    tampon.taille = sizeof tampon;
    tampon.ordre = ordre + 1;
    tampon.chanson = sauvegarde_chanson;
    tampon.niveau = sauvegarde_niveau;
    tampon.options = options;
    memcpy(tampon.records, records, sizeof records);
    tampon.progres = progres;
    memcpy(tampon.perso, records_perso, sizeof records_perso);
    tampon.controle = somme(&tampon);
    if (e == CARTE_PLEINE) {  // no room for a new folder; if it already exists, the save has its own room there
        mcMkDir(port, 0, dossier);
        if (attendre() == 0) {
            mcDelete(port, 0, dossier);
            attendre();
            etat = e;
            return;
        }
    }
    dossier_pret();
    etat = ecrire(records_nom(tampon.ordre & 1), &tampon, sizeof tampon) ? CARTE_PRETE : CARTE_ERREUR;
    ordre += etat == CARTE_PRETE;  // otherwise, a new try will aim at the same copy
}

static void fil_carte(void *a)
{
    (void)a;
    for (;;) {
        WaitSema(s_demande);
        DI();
        int d = demandes;
        demandes = 0;
        EI();
        if (d & FORMATER && examiner(port) == CARTE_VIERGE) {
            mcFormat(port, 0);
            printf("PORTAGE: formatting %d\n", attendre());
        }
        if (d & LIRE)
            tout_lire();
        if (d & REGARDER)
            etat = accueillir();
        if (d & ECRIRE)
            tout_ecrire();
        if (d & NIVEAU_ECRIRE)
            niveau_ecrire_carte();
        if (d & NIVEAU_LIRE)
            niveau_lire_carte();
        if (d & NIVEAU_EFFACER)
            niveau_effacer_carte();
        DI();
        occupee = demandes;
        EI();
        if (d)
            printf("PORTAGE: memory card %d, state %d, save %d, version %d\n", port, etat, ordre, (int)tampon.version);
    }
}

static void demander(int d)
{
    if (!fil)
        return;
    DI();
    demandes |= d;
    occupee |= d;
    EI();
    SignalSema(s_demande);
}

static void patienter(void)
{
    if (occupee)
        aff_attendre();  // graph_wait_vsync also clears the end of the current frame: it must have been seen already
    while (occupee) {
        graph_wait_vsync();
        sauvegarde_image();
    }
}

int sauvegarde_init(void)
{
    secours_note("memory card modules");
    if ((manette_partagee() ? !PILOTE(mcman) || !PILOTE(mcserv) : SifLoadModule("rom0:MCMAN", 0, NULL) < 0 || SifLoadModule("rom0:MCSERV", 0, NULL) < 0) || mcInit(MC_TYPE_MC) < 0) {
        printf("ERROR: memory card modules\n");
        return etat;
    }
    ee_sema_t s = {0};
    s.max_count = 100;
    s_demande = CreateSema(&s);
    fil = fil_lancer(fil_carte, 50);
    demander(LIRE);
    patienter();
    lue = 1;
    secours_note("memory card: state %d", etat);
    return etat;
}

void sauvegarde_ecrire(void) { demander(ECRIRE); }
void sauvegarde_regarder(void) { demander(REGARDER); }
void sauvegarde_formater(void) { demander(FORMATER | ECRIRE); }
int sauvegarde_occupee(void) { return occupee & ECRITURES; }

int sauvegarde_niveau_existe(int chanson) { return chanson > 0 && chanson < NUMEROS && niveaux[chanson]; }

int sauvegarde_niveau_illisible(void) { return illisible; }

int sauvegarde_niveau_lire(int chanson)
{
    illisible = 0;
    if (!sauvegarde_niveau_existe(chanson))
        return 0;
    patienter();
    voulu = chanson;
    if (fil) {
        demander(NIVEAU_LIRE);
        patienter();
    } else
        niveau_lire_carte();
    if (niveau_joueur.chanson == chanson)
        return 1;
    illisible = sauvegarde_niveau_existe(chanson) ? chanson : 0;
    return illisible ? -1 : 0;
}

void sauvegarde_niveau_ecrire(void)
{
    patienter();
    for (int i = 0; i < NUMEROS; i++)
        niveaux[i] &= ~GARDE;
    niveaux[niveau_joueur.chanson] |= GARDE;
    tampon_niveau.n = niveau_joueur;
    demander(NIVEAU_ECRIRE);
}

void sauvegarde_niveau_effacer(int chanson)
{
    patienter();
    a_effacer = chanson;
    if (fil)
        demander(NIVEAU_EFFACER);
    else
        niveaux[chanson] = 0;
}
int sauvegarde_carte(void) { return etat; }

void sauvegarde_image(void)
{
    if (reglages_lus) {
        reglages_lus = 0;
        options_appliquer();
    }
    if (occupee)
        WakeupThread(fil);
}
