// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The files of the game in the memory of the console: see garde.h. What the machines do, which decides everything here (WiiBrew, libogc, and the sources of d2x-cios: plugin.c, fat_wrapper.c, ff.c):
// - a loader that puts the saves on a card or on a disk needs several steps to move or to replace a file. If the power is cut or if a call fails between two of them, the same place of the card is shown under
//   two names, or it is free although a file is there, and something else takes it one day. Nothing like this can happen to a file that is written over itself and keeps its size: only its own sectors change;
// - for every file that it cannot open it answers that there is none, for the other troubles -101, and a full card only takes a part of what it is given;
// - a file can go to another folder, but it keeps its name: a file and its copy, which have two names, go aside under two names.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "garde.h"
enum { REFUSEE = -102, PLUS_DE_NOMS = -107, PLEINE = -108, BLOC = 4096, INCONNUE = -1, CESSIONS = 128 };      // what the console answers; how much is read at a time; a file is there, and its size is not known; how many others may give their room, never for ever
static char dossier[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); static volatile int lasse;      // lasse: one of them did not answer, in spite of all the tries. The next ones get a single one, until something answers
int garde_ouvrir(void)
{
    if (dossier[0]) return 0; u64 id; s32 r = ISFS_Initialize(); if (r >= 0) r = ES_GetTitleID(&id); if (r >= 0) r = ES_GetDataDir(id, dossier);
    if (r < 0) dossier[0] = 0; return r < 0 ? r : 0;
}
int garde_refusee(s32 r) { return r == REFUSEE; }
int garde_muette(s32 r) { return r < 0 && r != G_RIEN && r != G_ABIMEE && r != REFUSEE; }
int garde_pleine(s32 r) { return r == PLEINE || r == PLUS_DE_NOMS || r == G_COURTE; }
static void chemin(char *p, int ou, const char *nom)
{
    char cote[8] = "", fin[16]; snprintf(fin, sizeof fin, "%s", nom); const int sorte = ou % N_SORTES, loin = ou / N_SORTES; if (sorte && strrchr(fin, '.')) strcpy(strrchr(fin, '.'), sorte == G_DOUBLE ? ".bak" : ".old");
    if (loin > 1) snprintf(cote, sizeof cote, "old%d/", loin); else if (loin) strcpy(cote, "old/");
    snprintf(p, ISFS_MAXPATH, "%s/%s%s", dossier, cote, fin);
}
static s32 etat(const char *p) { u32 q; u16 g; u8 a, b, c, e; const s32 r = ISFS_GetAttr(p, &q, &g, &a, &b, &c, &e); return r < 0 ? r : 0; }      // 0: it is there; G_RIEN: it is not, for sure; else nobody can say
static s32 present(const char *p) { s32 r = etat(p); for (int i = 1; i < 4 && r && r != G_RIEN && !lasse; i++) { usleep(20000 << i); r = etat(p); } return r; }      // the same, asked again to a card that hesitates
s32 garde_copie(int ou, const char *nom, void *d, u32 n, Bonne bonne, int fois)
{
    char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); s32 r = garde_ouvrir(), f; if (r < 0) return r; chemin(p, ou, nom); const int patient = fois > 1 && !lasse, trois = fois > 1; if (!patient) fois = 1;
    for (int i = 0; i < fois; i++) {                               // one bad reading is not a damaged file: a card hesitates, a disk wakes up
        if (i) usleep(20000 << i);
        if ((f = ISFS_Open(p, ISFS_OPEN_READ)) < 0) { if (garde_refusee(f) || (f == G_RIEN && etat(p) == G_RIEN)) { lasse = 0; return f; } r = f == G_RIEN ? G_MUETTE : f; continue; }
        r = ISFS_Read(f, d, n); ISFS_Close(f); if (r == G_RIEN) r = G_MUETTE; if (r >= 0 && bonne && !bonne(d, r)) { r = G_ABIMEE; if (trois && fois < 3) fois = 3; }
        if (r >= 0 || (r == G_ABIMEE && i > 1)) break;             // three times the same thing: it is the file
    }
    if (!garde_muette(r)) lasse = 0; else if (patient) lasse = 1; return r;
}

// --- writing: a file is known by its size and by the sum of what it holds ---------------------------------------------------
static u32 hache(u32 h, const u8 *d, u32 n) { while (n--) h = (h ^ *d++) * 16777619u; return h; }
enum { DEBUT = 2166136261u };
static Etat lue(const char *p)                                     // all of it. n: G_RIEN: it is not there, for sure; < 0: it does not answer
{
    u8 place[BLOC + 32], *m = (u8 *)(((uintptr_t)place + 31) & ~(uintptr_t)31); Etat e = {0}; s32 f, k = 0;
    for (int i = 0; i < 3; i++) {
        if (i) usleep(20000 << i); e = (Etat){0, DEBUT};
        if ((f = ISFS_Open(p, ISFS_OPEN_READ)) < 0) { if (garde_refusee(f) || (f == G_RIEN && etat(p) == G_RIEN)) { e.n = f; return e; } k = f; continue; }
        while ((k = ISFS_Read(f, m, BLOC)) > 0 && e.n < 1 << 20) { e.h = hache(e.h, m, k); e.n += k; } ISFS_Close(f); if (!k) return e;
    }
    e.n = k >= 0 || k == G_RIEN ? G_MUETTE : k; return e;
}
static int pareils(Etat a, Etat b) { return a.n >= 0 && a.n == b.n && a.h == b.h; }
static s32 verser(s32 f, const void *d, u32 n, const char *p)      // into an open file: d, or what the file p holds
{
    if (d) { const s32 r = ISFS_Write(f, d, n); return r < 0 || r == (s32)n ? r : G_COURTE; }
    u8 place[BLOC + 32], *m = (u8 *)(((uintptr_t)place + 31) & ~(uintptr_t)31); const s32 g = ISFS_Open(p, ISFS_OPEN_READ); if (g < 0) return G_MUETTE; s32 k = 0, r = 0;
    for (u32 i = 0; i <= n && (k = ISFS_Read(g, m, BLOC)) > 0; i += k) if ((r = ISFS_Write(f, m, k)) != k) { if (r >= 0) r = G_COURTE; break; } ISFS_Close(g); return r < 0 ? r : k < 0 ? G_MUETTE : 0;
}
static s32 poser(const char *q, s32 l, Etat bon, const void *d, const char *p)      // q holds d, or what p holds, and bon is what it has to be. l: its size until now, or G_RIEN. Over itself if it keeps its size, else it is a new file. 0 = read again, and right
{
    s32 r = G_MUETTE; for (int i = 0; i < 3; i++) {
        if (i) usleep(50000 << i);
        if (l != bon.n) { if (l != G_RIEN && (r = ISFS_Delete(q)) < 0 && r != G_RIEN) continue; l = INCONNUE; if ((r = ISFS_CreateFile(q, 0, 3, 3, 0)) < 0) { if (garde_pleine(r)) break; continue; } }
        const s32 f = ISFS_Open(q, ISFS_OPEN_WRITE); if (f < 0) { r = f; continue; } r = verser(f, d, bon.n, p); const s32 c = ISFS_Close(f);
        if (r >= 0) r = c < 0 ? c : pareils(lue(q), bon) ? 0 : G_FAUSSE;
        if (r >= 0 || garde_pleine(r)) break;
    }
    return r == G_RIEN ? G_MUETTE : r;
}
static s32 mettre(const char *nom, int ou, s32 l, Etat bon, const void *d, const char *p, int ceder)   // the same, and everything is tried. ceder: 1 = the copies of other files may give their room, 2 = its own G_HIER too, because another one is whole
{
    char q[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), x[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); chemin(q, ou, nom); s32 r = poser(q, l, bon, d, p); for (int i = 0; i < CESSIONS && garde_pleine(r) && ceder && garde_ceder(nom); i++) r = poser(q, INCONNUE, bon, d, p);
    if (garde_pleine(r) && ceder > 1) { chemin(x, G_HIER, nom); if (ISFS_Delete(x) >= 0) r = poser(q, INCONNUE, bon, d, p); }
    if (r < 0 && !garde_pleine(r)) {                               // its place on the card does not keep what it is given: it stays taken, if it can, and the file gets another one
        const int a = garde_ecarter(nom, ou); r = poser(q, a >= 0 ? G_RIEN : INCONNUE, bon, d, p);
        if (r < 0 && a >= 0) { chemin(x, a, nom); ISFS_Delete(q); ISFS_Rename(x, q); return r; }      // it was not its place: nothing can be written now. What was put aside comes back, or a bad evening would fill all the places
    }
    if (garde_pleine(r)) ISFS_Delete(q); return r;                 // what was begun gives its room back
}
static s32 egaler(const char *nom, int ou, const char *p, Etat a, Etat *b, int ceder)      // this one, which is b, becomes the same as the file, which is p and a
{
    if (pareils(a, *b)) return 0; if (b->n < 0 && b->n != G_RIEN) { const int r = garde_ecarter(nom, ou); if (r < 0) return r; b->n = G_RIEN; }
    const s32 r = mettre(nom, ou, b->n, a, NULL, p, ceder); if (r >= 0) *b = a; return r;
}
void garde_vue(Suivi *s, const void *d, s32 n) { s->su = (Etat){n, hache(DEBUT, d, n)}; }
int garde_doubler(const char *nom, int de, int ou, Suivi *s)
{
    char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), q[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); const s32 r = garde_ouvrir(); if (r < 0) return r; chemin(p, de, nom); chemin(q, ou, nom);
    const Etat a = lue(p); Etat b = lue(q); if (a.n < 0) return a.n;
    if (s->su.n > 0 && (a.n < s->su.n || (a.n == s->su.n && a.h != s->su.h))) return G_FAUSSE;      // it has changed since it was read: it is not copied over a good one. Longer: the file of a later version
    s->su = a; return egaler(nom, ou, p, a, &b, 0);
}

// --- banner.bin --------------------------------------------------------------------------------------------------------------
// The Wii Menu deletes all that a game has saved if there is no file banner.bin with it, as soon as its list of saves is opened. It does not look at what the file holds: an empty one is enough, and takes no room.
// So it is made before the first file, and as soon as the save of an older version has been read; it is never deleted, not even to be written again; the picture comes after the save, if there is room for it.
// The folder named noerase, that the menu knows too, is no help: alone, it makes the menu write past the end of its list of saves.
#ifdef PC
void garde_proteger(int la) { (void)la; }                          // no menu there
void garde_enseigne(const void *d) { (void)d; }
static int enseigne_la(const char *pour) { (void)pour; return 1; }
static void peindre(void) {}
#else
static const char E_NOM[] = "banner.bin"; static u8 enseigne[ENSEIGNE] ATTRIBUTE_ALIGN(32); static int protegee, peinte, belle;      // protegee: it is there; peinte: nothing more to do for its picture; belle: the picture is the one of the disc
static int enseigne_la(const char *pour)                           // pour: what is going to be saved, and keeps its copy. 1 = it is there
{
    if (protegee) return 1; char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); chemin(p, G_ICI, E_NOM);
    for (int i = 0, n = lasse ? 2 : G_FOIS; i < n && !protegee; i++) {
        if (i) usleep(20000 << i); s32 r = etat(p); if (r == G_RIEN || garde_muette(r)) r = ISFS_CreateFile(p, 0, 3, 3, 0); protegee = r >= 0 || r == -105 || garde_refusee(r);      // -105: it is there already
        for (int k = 0; k < CESSIONS && !protegee && r == PLUS_DE_NOMS && garde_ceder(pour); k++) protegee = (r = ISFS_CreateFile(p, 0, 3, 3, 0)) >= 0;
    }
    if (!protegee) SYS_Report("SAVE no banner\n"); return protegee;
}
static void peindre(void)                                          // over itself, whatever it held
{
    if (peinte || !protegee || memcmp(enseigne, "WIBN", 4)) return; char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); chemin(p, G_ICI, E_NOM); const Etat bon = {ENSEIGNE, hache(DEBUT, enseigne, ENSEIGNE)}, e = lue(p);
    if (garde_muette(e.n)) return; if (garde_refusee(e.n) || e.n > ENSEIGNE || pareils(e, bon)) { peinte = 1; return; }      // another one, or the same
    static u8 tete[32] ATTRIBUTE_ALIGN(32); if (!belle && e.n == ENSEIGNE && garde_copie(G_ICI, E_NOM, tete, 32, NULL, 1) == 32 && !memcmp(tete, "WIBN", 4)) { peinte = 1; return; }      // a disc without the picture does not take it away
    static const char essai[] = "/tmp/banner.bin"; ISFS_Delete(essai); s32 r = poser(essai, G_RIEN, bon, enseigne, NULL); ISFS_Delete(essai); if (r >= 0) r = poser(p, ENSEIGNE, bon, enseigne, NULL);      // is there room? A banner that stops half-way would keep the last of it
    peinte = 1; SYS_Report("SAVE banner: %d\n", (int)r);           // if it did not work: the next time that the game is started
}
void garde_proteger(int la)
{
    if (protegee || garde_ouvrir() < 0) return; u32 n = 0; if (!la && (ISFS_ReadDir(dossier, NULL, &n) < 0 || !n)) return; enseigne_la(E_NOM);      // nothing was saved yet: nothing is written
}
void garde_enseigne(const void *d)
{
    belle = d && !memcmp(d, "WIBN", 4); if (belle) memcpy(enseigne, d, ENSEIGNE); else {
        static const char t[2][32] = {"Project DIVA 2nd & Extend", "PrimaPort"}; u16 *m = (u16 *)enseigne; memset(enseigne, 0, sizeof enseigne); m[4] = 3; for (int k = 0; k < 2; k++) for (int i = 0; i < 31 && t[k][i]; i++) m[16 + 32 * k + i] = t[k][i];      // one icon, that stays
        for (int i = 0xA0 / 2; i < ENSEIGNE / 2; i++) m[i] = 0x9F18; memcpy(enseigne, "WIBN", 4);       // RGB5A3: the turquoise of the menus
    }
    peinte = 0; if (!garde_ouvrir()) peindre();
}
#endif
static int seul(const char *p, s32 l, const void *d, u32 n, Suivi *s)      // the file, and not its copy, which is another game, whole, and cannot leave. Only when the copy answers: else a card that is silent for a moment would leave none of the two whole
{
    const Etat bon = {n, hache(DEBUT, d, n)}; const s32 r = poser(p, l, bon, d, NULL); if (r >= 0) { s->su = bon; s->va = G_AUTRE; return 1; }
    const Etat x = lue(p); if (!garde_muette(x.n) && !pareils(x, s->su)) { s->su.n = 0; if (x.n >= 0) s->va |= G_RATE; } return r;
}
static int ecrire(const char *nom, const void *d, u32 n, Suivi *s, int parti[2])      // whatever is cut, one of the two is whole, or both are still where they were. parti: where they were put aside
{
    char p[2][ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); s32 r = garde_ouvrir(); if (r < 0) return r; Etat e[2]; for (int i = 0; i < 2; i++) { chemin(p[i], i, nom); e[i] = lue(p[i]); }
    if (garde_refusee(e[0].n)) return e[0].n;                      // the file of somebody else: nothing is written, or it could take its place another day
    for (int i = 0; i < 2; i++) if (!e[i].n || (garde_muette(e[i].n) && ISFS_CreateFile(p[i], 0, 3, 3, 0) >= 0)) { ISFS_Delete(p[i]); e[i].n = G_RIEN; }      // an empty one is nothing. It could be made: there was none, and this loader does not know how to say it
    const int memes = pareils(e[0], e[1]); if (memes) s->va &= s->va & G_SAUVE_DOUBLE ? ~G_SAUVE_DOUBLE : ~G_SAUVE;      // both answer by now. The one that was read holds all that the other one does; if neither was, one of them is enough
    if (e[0].n >= 0 && s->su.n > 0 && !pareils(e[0], s->su)) s->va |= G_ABIME;      // it was whole, and something else has been written in its place since
    const int garder = s->va & G_SAUVE || garde_muette(e[0].n), part = garder || s->va & (G_ABIME | G_RATE), doute = e[0].n >= 0 && e[1].n >= 0 && !s->su.n && !s->va;      // it may be whole; it leaves its place; they are not the same, and nobody knows which one is right: both stay
    if (!memes && e[1].n != G_RIEN && (s->va & (G_SAUVE_DOUBLE | G_AUTRE) || garde_muette(e[1].n) || doute)) { r = parti[1] = garde_ecarter(nom, G_DOUBLE); if (r >= 0 || r == G_RIEN) e[1].n = G_RIEN; else if (s->va & G_AUTRE && e[1].n >= 0 && !(s->va & G_SAUVE) && !garde_muette(e[0].n)) return seul(p[0], e[0].n, d, n, s); else if (!doute) return r; }
    else if (s->va & G_ABIME_DOUBLE && (part || e[0].n == G_RIEN) && e[1].n >= 0 && ((parti[1] = garde_ecarter(nom, G_DOUBLE)) >= 0 || ISFS_Delete(p[1]) >= 0)) e[1].n = G_RIEN;
    const Etat bon = {n, hache(DEBUT, d, n)}; s->va &= ~(G_SAUVE_DOUBLE | G_ABIME_DOUBLE | G_AUTRE); const int vieille = garder && e[0].n != G_RIEN && s->su.n > 0 && !pareils(e[1], s->su); const Etat connu = s->su; s->su.n = 0; int faite = 0;      // vieille: the copy was not written the last time
    if (part || e[0].n == G_RIEN) {
        r = 0; if (e[1].n == G_RIEN || vieille) { r = mettre(nom, G_DOUBLE, e[1].n, bon, d, NULL, 1); faite = r >= 0; if (r < 0 && garder && e[0].n != G_RIEN) return r; }      // the new one is in the copy before the file leaves, or begins
        if (e[0].n != G_RIEN) {
            const int ote = garder || (s->va & G_ABIME && !garde_pleine(r)); if (ote) r = parti[0] = garde_ecarter(nom, G_ICI); const int reste = !ote || (r < 0 && r != G_RIEN); if (reste && garder) { if (!faite) mettre(nom, G_DOUBLE, e[1].n, bon, d, NULL, 1); return r; }      // it cannot leave. Its copy is written all the same, but it is the file that is read first: nobody says that it is saved
            e[0].n = reste ? INCONNUE : G_RIEN; s->va &= ~(G_SAUVE | G_ABIME | G_RATE);      // INCONNUE: damaged, and it could not be put aside, or its own room is the only one that is left, or it is only what a failure has left: it is deleted
        }
    } else if ((r = egaler(nom, G_DOUBLE, p[0], e[0], &e[1], 2)) < 0) return r;      // while the file is written over itself, its copy is the only one that is whole
    r = mettre(nom, G_ICI, e[0].n, bon, d, NULL, faite || e[1].n >= 0 ? 2 : 1); if (faite && garde_pleine(r)) {      // there is only room for one. If there was something before, what is whole stays where it is: nothing is deleted to write it once more under the other name
        if (parti[0] >= G_COTE || parti[1] >= G_COTE) return 1;
        ISFS_Delete(p[1]); faite = -1; r = mettre(nom, G_ICI, G_RIEN, bon, d, NULL, 1);
    }
    if (r < 0) {
        if (!faite && garde_pleine(r) && e[1].n >= 0 && mettre(nom, G_ICI, G_RIEN, e[1], NULL, p[1], 0) >= 0) { s->su = e[1]; return r; }
        const Etat x = lue(p[0]); if (pareils(x, connu) || pareils(x, e[1])) s->su = x; else if (x.n >= 0) s->va |= G_RATE; else if (x.n != G_RIEN) s->su = connu; return r;      // nothing was written, or it is half done. If it does not answer: what it held is remembered, and the next time it is compared with that
    }      // a bigger one, and no room: the one of before comes back
    s->su = bon; s->va = 0; if (faite) return faite < 0;
    if (e[1].n != G_RIEN && !pareils(lue(p[1]), e[1])) {           // its copy has changed too, and nobody wrote it: the same place on the card under two names, an old accident. It goes aside, without being deleted, and gets a place of its own
        if (garde_ecarter(nom, G_DOUBLE) < 0) return 1; e[1].n = G_RIEN;
    }
    return mettre(nom, G_DOUBLE, e[1].n, bon, d, NULL, 2) < 0;
}

int garde_ecrire(const char *nom, const void *d, u32 n, Suivi *s)
{
    if (!garde_ouvrir()) enseigne_la(nom); int parti[2] = {-1, -1}; const int avant = s->va, r = ecrire(nom, d, n, s, parti); if (r >= 0) { if (enseigne_la(nom)) peindre(); return r; }
    for (int i = 0; i < 2; i++) if (parti[i] >= G_COTE) {          // nothing could be written: what had made room for it comes back, or it would only be found aside
        char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), q[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); chemin(p, i, nom); chemin(q, parti[i], nom);
        if (present(p) == G_RIEN && ISFS_Rename(q, p) >= 0) { if (!i) s->va &= ~G_RATE; s->va |= avant & (i ? G_SAUVE_DOUBLE | G_ABIME_DOUBLE | G_AUTRE : G_SAUVE | G_ABIME); }
    }
    return r;
}

// --- reading, putting aside, deleting ----------------------------------------------------------------------------------------
s32 garde_de_cote(const char *nom, void *d, u32 n, Bonne bonne, Valeur valeur)
{
    int mieux = -1; u32 v, m = 0;
    for (int ou = G_FIN - 1; ou >= G_COTE; ou--) { const s32 r = garde_copie(ou, nom, d, n, bonne, 1); if (r < 0) continue; if (!valeur) return r; if ((v = valeur(d)) > m || mieux < 0) { m = v; mieux = ou; } }
    return mieux < 0 ? G_RIEN : garde_copie(mieux, nom, d, n, bonne, G_FOIS);
}
s32 garde_lire(const char *nom, void *d, u32 n, Bonne bonne, Valeur valeur, Suivi *s)
{
    s->su.n = s->va = 0; const s32 l = garde_copie(G_ICI, nom, d, n, bonne, G_FOIS); if (garde_refusee(l)) return l; if (l >= 0) { garde_vue(s, d, l); garde_doubler(nom, G_ICI, G_DOUBLE, s); return l; }
    s32 k = garde_copie(G_DOUBLE, nom, d, n, bonne, G_FOIS); s->va = (garde_muette(l) ? G_SAUVE : l == G_ABIMEE ? G_ABIME : 0) | (garde_muette(k) ? G_SAUVE_DOUBLE : k == G_ABIMEE ? G_ABIME_DOUBLE : 0);
    if (l == G_ABIMEE && k < 0 && !garde_muette(k)) { const s32 c = garde_de_cote(nom, d, n, bonne, valeur); if (c >= 0) k = c; } if (l != G_RIEN || k >= 0) SYS_Report("FILE %s: %d, its copy: %d\n", nom, (int)l, (int)k);
    if (k >= 0 && !garde_muette(l)) garde_ecrire(nom, d, k, s);    // if it did not answer, nothing moves: it may be there again next time
    return k >= 0 || garde_muette(k) ? k : l;
}
static s32 cote_libre(const char *nom, int sorte, char *q, int sauf)      // the first place aside where there is nothing. Nothing is replaced there before the ninth accident, and then the last ones first, but not sauf
{
    for (int ou = G_COTE + sorte; ou < G_FIN; ou += N_SORTES) { chemin(q, ou, nom); const s32 r = present(q); if (!r) continue; if (r != G_RIEN) return r; *strrchr(q, '/') = 0; ISFS_CreateDir(q, 0, 3, 3, 0); chemin(q, ou, nom); return ou; }
    for (int ou = G_FIN - N_SORTES + sorte; ou >= G_COTE; ou -= N_SORTES) { chemin(q, ou, nom); if (ou != sauf && lue(q).n >= 0 && ISFS_Delete(q) >= 0) return ou; }      // not one that cannot be read: it holds a bad place of the card
    return PLUS_DE_NOMS;
}
int garde_ecarter(const char *nom, int ou)
{
    char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), q[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); s32 r = garde_ouvrir(); if (r < 0) return r; chemin(p, ou, nom); if ((r = present(p))) return r;
    for (int i = 0; i < 3; i++) { if (i) usleep(50000 << i); const s32 a = cote_libre(nom, ou, q, -1); if (a < 0) { r = a; continue; } if ((r = ISFS_Rename(p, q)) >= 0 || present(p) == G_RIEN) return a; }      // a loader may have written the new name and kept the old one: that place is not free any more, and the next one is tried
    return r == G_RIEN ? G_MUETTE : r;                             // it was there: what is missing is the place to go
}
int garde_mettre(const char *nom, const void *d, u32 n, int sauf)
{
    char q[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); s32 r = garde_ouvrir(); if (r < 0) return r; const s32 a = cote_libre(nom, 0, q, sauf); if (a < 0) return a;
    const Etat bon = {n, hache(DEBUT, d, n)}; r = poser(q, G_RIEN, bon, d, NULL); for (int i = 0; i < CESSIONS && garde_pleine(r) && garde_ceder(nom); i++) r = poser(q, INCONNUE, bon, d, NULL); if (r < 0) ISFS_Delete(q); return r < 0 ? r : a;
}
int garde_libre(const char *nom) { char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); if (garde_ouvrir() < 0) return 0; for (int i = 0; i < 2; i++) { chemin(p, i, nom); if (present(p) != G_RIEN) return 0; } return 1; }
int garde_rendre(const char *nom, int ou)
{
    char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), q[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), x[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); if (garde_ouvrir() < 0) return 0; chemin(x, ou, nom); if (etat(x)) return 0;
    chemin(p, G_ICI, nom); chemin(q, G_DOUBLE, nom); return pareils(lue(p), lue(q)) && ISFS_Delete(x) >= 0 && etat(x) == G_RIEN;      // really gone: else the one who asks for room would ask again and again
}
int garde_effacer(const char *nom)
{
    char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); s32 r = garde_ouvrir(), k; if (r < 0) return r; r = G_RIEN;
    for (int i = 0; i < 2; i++) { chemin(p, i, nom); k = ISFS_Delete(p); if (k >= 0) r = 0; else if (k != G_RIEN) return k; } return r;      // cut before the end, its copy is still there, and it is not deleted at all
}
