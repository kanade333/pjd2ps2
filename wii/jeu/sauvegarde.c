// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Settings and records. How the file is written, kept twice and found again: garde.c
#include <malloc.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <gccore.h>
#include "temps.h"
#include "sauvegarde.h"
#include "garde.h"
#include "boutique.h"
#include "ecran.h"
#define MAGIQUE 0x50445832                                  // PDX2
#define NOM "save.bin"
Sauvegarde s_ ATTRIBUTE_ALIGN(32); int sauvegarde_erreur = 1, sauvegarde_la, sauvegarde_muette, sauvegarde_abimee; u32 sauvegarde_autre, sauvegarde_autre_temps;
enum { LIGNES = (sizeof(Sauvegarde) + 31) & ~31 };          // whole lines of 32 bytes: reading the memory of the console drops them from the cache
static union { Sauvegarde s; u8 lignes[LIGNES]; } tampon_t ATTRIBUTE_ALIGN(32), tampon_e ATTRIBUTE_ALIGN(32);
#define t_ tampon_t.s
#define e_ tampon_e.s                                       // the one that is being written, while the game goes on
static u32 ecrite; enum { ANCIENNE = offsetof(Sauvegarde, accueil) };          // size of the saves made before Home
#define PART(p) {offsetof(Sauvegarde, p), sizeof ((Sauvegarde *)0)->p}
static const struct { u16 de, t; } parts[] = {PART(accueil), PART(boutique), PART(suite), PART(biblio), PART(ds3)}; enum { N_PARTS = N_ELEMENTS(parts), SUITE = 2 };   // what came later, one after the other, each with its own sum first: a part stands or falls alone

static u32 fnv(const void *d, u32 n) { u32 h = 2166136261u; const u8 *p = d; for (u32 i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
static u32 somme(const Sauvegarde *s) { return fnv(&s->calage, ANCIENNE - 8); }
static void *part(const Sauvegarde *s, int k) { return (u8 *)s + parts[k].de; }
static u32 somme_de(const Sauvegarde *s, int k) { return fnv((u8 *)part(s, k) + 4, parts[k].t - 4); }
static void signer(Sauvegarde *s) { s->magique = MAGIQUE; s->somme = somme(s); for (int k = 0; k < N_PARTS; k++) *(u32 *)part(s, k) = somme_de(s, k); }
static u32 tout(void) { u32 h = somme(&s_); for (int k = 0; k < N_PARTS; k++) h = h * 31 ^ somme_de(&s_, k); return h; }
static u64 depuis; static u32 passees(void) { return depuis ? ticks_to_secs(gettime() - depuis) : 0; }
u32 sauvegarde_secondes(void) { return s_.suite.secondes + passees(); }

// --- reading it: the file, and what else there is when it is not whole ---------------------------------------------------
static int bonne(const void *d, s32 n) { const Sauvegarde *s = d; return n >= ANCIENNE && s->magique == MAGIQUE && s->somme == somme(s); }   // the records are there: it can be used
static u32 manquent(const Sauvegarde *s, s32 n) { u32 m = 0; for (int k = 0; k < N_PARTS; k++) if (n < parts[k].de + parts[k].t || *(u32 *)part(s, k) != somme_de(s, k)) m |= 1 << k; return m; }   // which parts it does not have
static u32 abimees(const Sauvegarde *s, s32 n)            // the same, without those that the version which wrote it did not know yet: such a file ends where a part ends
{
    u32 v = 0; int fin = n == ANCIENNE || n == 4996; for (int k = 0; k < N_PARTS; k++) { const int f = parts[k].de + parts[k].t; if (n < f) v |= 1 << k; if (n == f) fin = 1; }
    return manquent(s, n) & (fin ? ~v : ~0u);
}
static int entiere(const void *d, s32 n) { return bonne(d, n) && !abimees(d, n); }
static void vider(u32 m)                                  // the parts that t_ does not have begin again
{
    for (int k = 0; k < N_PARTS; k++) if (m >> k & 1) memset(part(&t_, k), 0, parts[k].t);
    if (m >> SUITE & 1) for (int i = 0; i < TOUT; i++) for (int k = 0; k < 4; k++) { const Marque *q = &t_.marques[i][k]; t_.suite.reussites[i][k] = q->rang > 0; t_.suite.jouees[i][k] = q->rang > 0 || q->score > 0; }   // what the older records tell
}
// s_.ds3.reserve: each game has a number of its own, PARTIE: two files with the same one are the same game, and the one with the longer time goes on from the other. Version 3.0 keeps it, and gives none to a new game
enum { N_AVIS = 5, PARTIE = 5 * N_AVIS, ASSEZ = 30, DS3 = 4 };
static u32 numero(const Sauvegarde *s) { u32 q; memcpy(&q, s->ds3.reserve + PARTIE, 4); return q; }
static void nommer(Sauvegarde *s, u32 sel) { const u64 h = gettime(); const u32 q = (fnv(&h, sizeof h) ^ sel) | 1; memcpy(s->ds3.reserve + PARTIE, &q, 4); }
// The saves that were put aside. In reserve too: what the player thinks of five of them at most, the last one first: the answer, then the sum of that save
enum { AUTRE_NON = 1, AUTRE_FINI, AUTRE_ECHANGE }; static u32 autre_somme; static int autre_ou;     // said no to it once; it is not spoken of any more; they have just changed places, and that can still be undone. reserve[ASSEZ]: 1 = there were more than five, nothing is asked any more
static int avis(const Sauvegarde *s, u32 q) { for (const u8 *c = s->ds3.reserve; c < s->ds3.reserve + PARTIE; c += 5) if (*c && !memcmp(c + 1, &q, 4)) return *c; return 0; }
static void noter(Sauvegarde *s, int v, u32 q)
{
    u8 *const c = s->ds3.reserve; int i = 0; while (i < N_AVIS && c[5 * i] && memcmp(c + 5 * i + 1, &q, 4)) i++; if (i == N_AVIS) { i--; c[ASSEZ] = 1; } memmove(c + 5, c, 5 * i); c[0] = v; memcpy(c + 1, &q, 4);
}
static s32 lire(int ou, Sauvegarde *d, Bonne b, int fois) { const s32 n = garde_copie(ou, NOM, d, sizeof *d, b, fois); if (n >= 0 && n < (s32)sizeof *d) memset((u8 *)d + n, 0, sizeof *d - n); return n; }      // what an older version did not write is 0
static s32 lire_mieux(int ou, Sauvegarde *d, int fois) { const s32 n = lire(ou, d, entiere, fois); return n == G_ABIMEE ? lire(ou, d, bonne, G_FOIS) : n; }     // all of it, or at least its first part: a part is not lost because it was badly read once
typedef struct { u32 temps, notes; } Poids;
static Poids poids(const Sauvegarde *s, s32 n) { return (Poids){manquent(s, n) >> SUITE & 1 ? 0 : s->suite.secondes, s->notes}; }
static int plus(Poids a, Poids b) { return a.notes > b.notes || (a.temps && b.temps && a.temps > b.temps + 1800); }      // has more been played with a? Half an hour more counts too: « Erase the records » begins the notes again. The first versions did not count the time
static u32 valeur(Poids a) { return a.notes + 3 * a.temps; }      // about three notes in a second: which one of several is the best
static int mises_de_cote(const Sauvegarde *s)             // those that are whole, one after the other in e_. s: the save of now: does the player have to choose between it and one of them? NULL: there is none. -> where the best one is, -1: there is none
{
    int mieux = -1, echange = -1; const Poids ici = s ? poids(s, sizeof *s) : (Poids){0}; u32 n = 0;
    for (int sorte = 0; sorte < N_SORTES; sorte++) for (int ou = G_COTE + sorte, vides = 0; ou < G_FIN; ou += N_SORTES) {
        const s32 r = lire(ou, &e_, entiere, s ? 1 : G_FOIS); if (r == G_RIEN && ++vides > 1) break; if (r < 0) continue; const int v = s ? avis(s, e_.somme) : 0; const Poids p = poids(&e_, r);
        if (v == AUTRE_ECHANGE) { if (p.notes != ici.notes || p.temps != ici.temps) echange = ou; } else if (v != AUTRE_FINI && (!s || (plus(p, ici) && !s->ds3.reserve[ASSEZ])) && (mieux < 0 || valeur(p) > n)) { mieux = ou; n = valeur(p); }
    }
    return echange >= 0 ? echange : mieux;
}
static void proposer(const Sauvegarde *s)
{
    sauvegarde_autre = 0; const int ou = mises_de_cote(s); if (ou < 0 || lire(ou, &e_, entiere, G_FOIS) < 0) return;
    autre_ou = ou; autre_somme = e_.somme; sauvegarde_autre = e_.parties ? e_.parties : 1; sauvegarde_autre_temps = e_.suite.secondes; SYS_Report("SAVE another one is whole, in %d: %u songs, %u s\n", ou, (unsigned)e_.parties, (unsigned)e_.suite.secondes);
}
static u32 completer(u32 m, s32 n)                        // the parts m that t_ does not have are taken from e_, which has n bytes: each one has its own sum. -> those that are still missing
{
    const u32 w = m & ~manquent(&e_, n); for (int k = 0; k < N_PARTS; k++) if (w >> k & 1) memcpy(part(&t_, k), part(&e_, k), parts[k].t); return m & ~w;
}
static Suivi suivi, copie; static int regarde, commencee; static volatile int hier, sans_hier;      // what has to be known when the next one is written, see garde.h; the save has been looked for; a new game was asked for; nothing answered, and the player goes on without it: save.old goes aside too; save.old has to stay as it is for now
static void epargner_hier(const Sauvegarde *s, s32 n) { const s32 h = lire(G_HIER, &e_, bonne, G_FOIS); if (h >= 0 && plus(poids(&e_, h), poids(s, n)) && garde_mettre(NOM, &e_, h, -1) < 0) sans_hier = 1; }      // the third one may be all that is left of another game: it goes aside before it is written over
static int chercher(void), encore;
static int redemander(void) { if (encore) return -2; encore = 1; const int r = chercher(); encore = 0; return r; }      // one of them was silent, and another one answers by now: all of them are asked again, once. -2: it was already done
static int chercher(void)                                 // the last one that is whole goes into t_. -1 = there is none; 1 = the file and its copy have to be written at once, 2 = the file is whole, and its copy has to be the same; 3 = its copy does not answer, 4 = the file does not: the third one holds what the other one holds, and there are two of them again
{
    suivi = (Suivi){0}; sans_hier = 0; s32 a = lire_mieux(G_ICI, &t_, encore ? G_FOIS : G_LONGTEMPS); if (garde_refusee(a)) { sauvegarde_erreur = a; return -1; }      // the first question: a disk may have to wake up
    if (a >= 0) garde_vue(&suivi, &t_, a); const u32 abime = a >= 0 ? abimees(&t_, a) : 0; u32 m = a >= 0 ? manquent(&t_, a) : 0;
    const s32 b = lire_mieux(G_DOUBLE, a >= 0 ? &e_ : &t_, a >= 0 && !abime ? G_FOIS : G_LONGTEMPS); const int muette = garde_muette(a), mal = a == G_ABIMEE, double_muet = garde_muette(b);
    if (a < 0 || b < 0) SYS_Report("SAVE file: %d, copy: %d\n", (int)a, (int)b);
    if (a < 0 && b < 0) {
        const s32 h = lire_mieux(G_HIER, &t_, G_FOIS); if (h >= 0) {      // as it was when the game was started the last time. The two others go aside before anything is written
            if (muette || double_muet) { const int r = redemander(); if (r > -2) return r; }
            vider(manquent(&t_, h)); sauvegarde_abimee = muette || double_muet ? 7 : 6; suivi.va = (muette ? G_SAUVE : 0) | (double_muet ? G_SAUVE_DOUBLE : 0) | (mal ? G_ABIME : 0) | (b == G_ABIMEE ? G_ABIME_DOUBLE : 0); SYS_Report("SAVE read as it was at the last start\n"); proposer(&t_); return !muette && !double_muet;
        }
        if (muette || double_muet) { suivi.va = G_SAUVE | G_SAUVE_DOUBLE | (mal ? G_ABIME : 0); sauvegarde_muette = 1; sauvegarde_abimee = 5; proposer(NULL); return -1; }      // one of the two may be whole. Nothing is written over them, and one that was put aside long ago is not taken for them: the player chooses
        suivi.va = (mal ? G_ABIME : 0) | (b == G_ABIMEE ? G_ABIME_DOUBLE : 0); const int abimes = mal || b == G_ABIMEE, ou = mises_de_cote(NULL); const s32 n = ou < 0 ? G_RIEN : lire(ou, &t_, entiere, G_FOIS); if (n < 0) { sauvegarde_abimee = abimes; return -1; }
        vider(manquent(&t_, n)); noter(&t_, AUTRE_FINI, t_.somme); sauvegarde_abimee = abimes ? 6 : 4; SYS_Report("SAVE read from %d, where it was put aside\n", ou); return 1;      // whole after all: in the first versions a single bad reading was enough to put a save aside
    }
    if (a < 0) {
        if (muette) { const int r = redemander(); if (r > -2) return r; garde_vue(&copie, &t_, b); }
        const u32 v = abimees(&t_, b); m = manquent(&t_, b); if (v && mal) { const s32 n = lire(G_ICI, &e_, NULL, G_FOIS); if (n > 0) m = completer(m, n); }      // what is right in the file, although it is damaged
        vider(m); sauvegarde_abimee = v & m ? 3 : 2; SYS_Report("SAVE read from its copy, %d bytes, parts damaged: %x, lost: %x\n", (int)b, (unsigned)v, (unsigned)(v & m));
        if (muette) epargner_hier(&t_, b); proposer(&t_); suivi.va = muette ? G_SAUVE : mal ? G_ABIME : 0; return muette ? 4 : 1;      // if it did not answer, it may be there again next time: neither of the two is written before the player has something to keep
    }
    const int ds = 1 << DS3, su = 1 << SUITE; const int meme = b >= 0 && !(manquent(&t_, a) & ds) && !(manquent(&e_, b) & ds) && numero(&t_) && numero(&t_) == numero(&e_); SYS_Report("SAVE read, %d bytes\n", (int)a);
    if (meme && entiere(&e_, b) && (manquent(&t_, a) & su ? e_.notes > t_.notes : e_.suite.secondes > t_.suite.secondes)) {      // the same game, and the copy goes on from the file, which could not be written the last time: it did not answer, or there was no room
        memcpy(&tampon_t, &tampon_e, sizeof tampon_t); vider(manquent(&t_, b)); suivi = (Suivi){.va = abime ? G_ABIME : G_RATE}; SYS_Report("SAVE its copy goes on from it\n"); proposer(&t_); return 1;
    }
    const int autre = b >= 0 && !meme && plus(poids(&e_, b), poids(&t_, a));
    if (m && b >= 0 && !autre) m = completer(m, b);
    vider(m); if (abime) { SYS_Report("SAVE parts damaged: %x, lost: %x\n", (unsigned)abime, (unsigned)(abime & m)); suivi.va = G_ABIME; if (abime & m) sauvegarde_abimee = 3; }
    if (double_muet) { epargner_hier(&t_, a); suivi.va |= G_SAUVE_DOUBLE; proposer(&t_); return abime ? 0 : 3; }
    if (autre && garde_ecarter(NOM, G_DOUBLE) < 0) { suivi.va |= G_AUTRE; proposer(&t_); return 0; }      // more was played with the copy: a version that does not know about copies has begun again, or the file could not be written. It is not thrown away: it goes aside, and the title asks. If it cannot leave, it stays there, and the file is written alone
    if (b < 0) epargner_hier(&t_, a);
    proposer(&t_); return abime ? 1 : 2;
}
static void touches_garder(void)                          // the buttons that the player has chosen, in the save
{
    memcpy(s_.touches, touches_choisies, sizeof s_.touches); memcpy(s_.chambre.secondes, touches_secondes, sizeof s_.chambre.secondes); memcpy(s_.ds3.touches, touches_choisies[M_DUALSHOCK], sizeof s_.ds3.touches); memcpy(s_.ds3.secondes, touches_secondes[M_DUALSHOCK - M_CLASSIQUE], 4);
}
static void touches_reprendre(void)                       // and back. A save made before the DualShock 3 has nothing for it: its usual buttons stay
{
    memcpy(touches_choisies, s_.touches, sizeof s_.touches); memcpy(touches_secondes, s_.chambre.secondes, sizeof s_.chambre.secondes); const u32 *t = s_.ds3.touches;
    if (t[0] && t[1] && t[2] && t[3]) { memcpy(touches_choisies[M_DUALSHOCK], t, sizeof s_.ds3.touches); memcpy(touches_secondes[M_DUALSHOCK - M_CLASSIQUE], s_.ds3.secondes, 4); }
}
static void prendre(int la)                               // t_ becomes the save of the game; 0: there is none yet
{
    if (la) { sauvegarde_la = 1; memcpy(&s_, &t_, sizeof s_); if (!numero(&s_)) nommer(&s_, s_.somme); touches_reprendre(); } ecrite = tout();
    if (!s_.accueil.sur_dix) { s_.accueil.sur_dix = 1; u8 *v[2] = {&s_.son_musique, &s_.son_bruits}; for (int i = 0; i < 2; i++) *v[i] = (*v[i] * 7 + 4) / 8; }   // 8 out of 9 was the usual one, 7 out of 10 is the one of the game
    if (s_.son_musique > 10) s_.son_musique = 10;
    if (s_.son_bruits > 10) s_.son_bruits = 10;
    if (s_.libre > 11) s_.libre = 0;
    if (s_.voulue < -1 || s_.voulue >= N_MANETTES) s_.voulue = -1;
    if (s_.niveau > 3) s_.niveau = 1;
    if (s_.accueil.moins_large > 30) s_.accueil.moins_large = 0;
    if (s_.accueil.moins_haut > 30) s_.accueil.moins_haut = 0;
    ecran_taille();
}
void sauvegarde_neuve(void)
{
    memcpy(&t_, &s_, sizeof t_); memset(&s_, 0, sizeof s_); depuis = gettime(); s_.calage = t_.calage; s_.voulue = t_.voulue; s_.formes = t_.formes; s_.son_musique = t_.son_musique; s_.son_bruits = t_.son_bruits; s_.sans_film = t_.sans_film; s_.libre = t_.libre; s_.niveau = 1;
    touches_garder(); s_.ds3.allumee = t_.ds3.allumee; memcpy(s_.ds3.reserve, t_.ds3.reserve, sizeof s_.ds3.reserve); nommer(&s_, ~numero(&t_)); s_.accueil.sur_dix = 1; s_.accueil.moins_large = t_.accueil.moins_large; s_.accueil.moins_haut = t_.accueil.moins_haut; s_.boutique.verrou = t_.boutique.verrou; s_.boutique.ouverte = 1; boutique_cadeau();
    commencee = 1; if (sauvegarde_muette) hier = 1; SYS_Report("SAVE new game\n");
}

// --- writing it ----------------------------------------------------------------------------------------------------------
static lwp_t fil; static int en_cours, doubler; static volatile int finie; static u8 pile[16 * 1024] ATTRIBUTE_ALIGN(32); static u32 a_ecrire;
static void *ecriture(void *rien)                           // about 0.2 s, on its own. doubler: the file has just been read, and nothing has changed
{
    if (doubler) {
        const int q = doubler, r = q == 2 ? garde_doubler(NOM, G_ICI, G_DOUBLE, &suivi) : 1, h = sans_hier ? 1 : q == 4 ? garde_doubler(NOM, G_DOUBLE, G_HIER, &copie) : garde_doubler(NOM, G_ICI, G_HIER, &suivi);
        doubler = 0; SYS_Report("SAVE copies %d %d\n", r, h); finie = 1; return NULL;
    }
    if (hier) { const int q = garde_ecarter(NOM, G_HIER); if (q >= 0 || q == G_RIEN) hier = 0; }
    const s32 r = garde_ecrire(NOM, &e_, sizeof e_, &suivi); if (r >= 0) { ecrite = a_ecrire; sauvegarde_la = 1; sauvegarde_muette = 0; } sauvegarde_erreur = r < 0 ? r : 0;
    SYS_Report("SAVE %d\n", (int)r); finie = 1; return NULL;
}
#ifdef GEKKO                                              // one thread for the whole game, never ended: the library gives back the memory of a thread that has ended, then writes its floating-point registers there once more
static sem_t demandee, faite;
static void *toujours(void *rien) { for (;;) { LWP_SemWait(demandee); ecriture(rien); LWP_SemPost(faite); } return NULL; }
static void lancer(void)                                  // it works while the page waits for its next image
{
    static int la; if (!la) la = LWP_SemInit(&demandee, 0, 1) < 0 || LWP_SemInit(&faite, 0, 1) < 0 || LWP_CreateThread(&fil, toujours, NULL, pile, sizeof pile, 40) < 0 ? -1 : 1;
    finie = 0; if (la < 0) { ecriture(NULL); return; } en_cours = 1; LWP_SemPost(demandee);
}
void sauvegarde_attendre(void) { if (en_cours) LWP_SemWait(faite); en_cours = 0; }
#else
static void lancer(void) { finie = 0; if (LWP_CreateThread(&fil, ecriture, NULL, pile, sizeof pile, 40) < 0) ecriture(NULL); else en_cours = 1; }
void sauvegarde_attendre(void) { if (en_cours) LWP_JoinThread(fil, NULL); en_cours = 0; }
#endif
void sauvegarde_ecrire(void)
{
    touches_garder(); u32 h = tout(); if (!regarde || (!sauvegarde_la && !commencee)) return;      // without a game, leaving the title writes nothing
    if (((h == ecrite || (en_cours && !finie && h == a_ecrire)) && passees() < 600)) return;     // after a failure, the next page tries again
    sauvegarde_attendre();    s_.suite.secondes += passees(); depuis = gettime(); h = tout();
    signer(&s_); memcpy(&e_, &s_, sizeof e_); a_ecrire = h; lancer();
}

void sauvegarde_lire(void)                                  // again, if nothing answered the first time
{
    sauvegarde_attendre(); depuis = gettime(); memset(&s_, 0, sizeof s_); s_.voulue = -1; s_.son_musique = s_.son_bruits = 7; s_.accueil.sur_dix = 1; s_.niveau = 1; touches_garder();
    sauvegarde_muette = sauvegarde_abimee = regarde = 0; sauvegarde_autre = 0; const s32 r = garde_ouvrir(); if (r < 0) { sauvegarde_erreur = r; return; }
    sauvegarde_erreur = 0; const int f = chercher(); prendre(f >= 0); regarde = !sauvegarde_erreur; garde_proteger(f >= 0);      // before anything else: the Wii Menu would delete the save of an older version
    if (f == 1) { ecrite = ~tout(); sauvegarde_ecrire(); sauvegarde_attendre(); }
    if (f > 1) { doubler = f; a_ecrire = ecrite; lancer(); }
#ifdef CHOIX                                              // for the tests: the song under the cursor
    s_.choix = CHOIX;
#endif
}
int sauvegarde_reprendre(void)
{
    sauvegarde_autre = 0; const int seule = !sauvegarde_la; if (seule) hier = 1; u32 q = 0; int ou = 0; if (!seule) { sauvegarde_ecrire(); sauvegarde_attendre(); } const s32 n = lire(autre_ou, &t_, entiere, G_FOIS); if (n < 0) return 0;
    if (!seule) {                                         // this one goes aside first, in a new file, and the other one stays where it is: whatever happens, both are whole somewhere
        Sauvegarde *celle_ci = memalign(32, LIGNES); if (!celle_ci) return 0; signer(&s_); memcpy(celle_ci, &s_, sizeof s_); q = celle_ci->somme; ou = garde_mettre(NOM, celle_ci, sizeof *celle_ci, autre_ou); free(celle_ci);
    }
    SYS_Report("SAVE the other one: %d, this one put aside: %d\n", (int)n, ou); if (ou < 0) return 0;
    vider(manquent(&t_, n)); const u32 w = numero(&t_); if (!seule) { memcpy(t_.ds3.reserve, s_.ds3.reserve, sizeof t_.ds3.reserve); memcpy(t_.ds3.reserve + PARTIE, &w, 4); } noter(&t_, AUTRE_FINI, t_.somme); if (!seule) noter(&t_, AUTRE_ECHANGE, q); depuis = gettime(); prendre(1); ecrite = ~tout(); sauvegarde_ecrire(); sauvegarde_attendre();
    if (!sauvegarde_erreur) garde_rendre(NOM, autre_ou); return 1;      // it is there twice now: its place aside is free again
}
void sauvegarde_refuser(void) { sauvegarde_autre = 0; noter(&s_, avis(&s_, autre_somme) ? AUTRE_FINI : AUTRE_NON, autre_somme); }
