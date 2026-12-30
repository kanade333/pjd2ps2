// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Settings and records. Written in /tmp first; the old file is only replaced, by a move, once the new one is whole (a file can be moved, not renamed).
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <gccore.h>
#include "temps.h"
#include "sauvegarde.h"
#include "boutique.h"
#include "ecran.h"
#define MAGIQUE 0x50445832                                  // PDX2
Sauvegarde s_ ATTRIBUTE_ALIGN(32); int sauvegarde_erreur = 1, sauvegarde_la, sauvegarde_abimee;
static Sauvegarde t_ ATTRIBUTE_ALIGN(32), e_ ATTRIBUTE_ALIGN(32); static char dossier[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); static u32 ecrite;   // e_: the one that is being written, while the game goes on
enum { ANCIENNE = offsetof(Sauvegarde, accueil) };          // size of the saves made before Home

static u32 fnv(const void *d, u32 n) { u32 h = 2166136261u; const u8 *p = d; for (u32 i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
static u32 somme(const Sauvegarde *s) { return fnv(&s->calage, ANCIENNE - 8); }
static u32 somme3(const Sauvegarde *s) { return fnv(&s->boutique.points, sizeof s->boutique - 4); }
static u32 somme2(const Sauvegarde *s) { return fnv(&s->accueil.perso, sizeof s->accueil - 4); }
static u32 somme4(const Sauvegarde *s) { return fnv(&s->suite.secondes, sizeof s->suite - 4); }
static u32 somme5(const Sauvegarde *s) { return fnv(s->biblio.vues, sizeof s->biblio - 4); }
static u32 somme6(const Sauvegarde *s) { return fnv(s->ds3.touches, sizeof s->ds3 - 4); }
static u32 tout(void) { return ((((somme(&s_) ^ somme2(&s_) * 31) * 31 ^ somme3(&s_)) * 31 ^ somme4(&s_)) * 31 ^ somme5(&s_)) * 31 ^ somme6(&s_); }
static u64 depuis; static u32 passees(void) { return depuis ? ticks_to_secs(gettime() - depuis) : 0; }
u32 sauvegarde_secondes(void) { return s_.suite.secondes + passees(); }
static void chemin(char *p, const char *nom) { snprintf(p, ISFS_MAXPATH, "%s/%s", dossier, nom); }
static int lire(const char *nom)
{
    char p[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); chemin(p, nom); s32 f = ISFS_Open(p, ISFS_OPEN_READ); if (f < 0) return f;
    memset(&t_, 0, sizeof t_); s32 n = ISFS_Read(f, &t_, sizeof t_); ISFS_Close(f); if (n < ANCIENNE || t_.magique != MAGIQUE || t_.somme != somme(&t_)) return -1000;
    if (n < (s32)offsetof(Sauvegarde, boutique) || t_.accueil.somme != somme2(&t_)) memset(&t_.accueil, 0, sizeof t_.accueil);   // each part added later stands or falls alone
    if (n < (s32)offsetof(Sauvegarde, suite) || t_.boutique.somme != somme3(&t_)) memset(&t_.boutique, 0, sizeof t_.boutique);
    if (n < (s32)offsetof(Sauvegarde, ds3) || t_.biblio.somme != somme5(&t_)) memset(&t_.biblio, 0, sizeof t_.biblio);
    if (n != sizeof t_ || t_.ds3.somme != somme6(&t_)) memset(&t_.ds3, 0, sizeof t_.ds3);
    if (n < (s32)offsetof(Sauvegarde, biblio) || t_.suite.somme != somme4(&t_)) {                                    // what the older records tell
        memset(&t_.suite, 0, sizeof t_.suite); for (int i = 0; i < TOUT; i++) for (int k = 0; k < 4; k++) { const Marque *q = &t_.marques[i][k]; t_.suite.reussites[i][k] = q->rang > 0; t_.suite.jouees[i][k] = q->rang > 0 || q->score > 0; }
    }
    SYS_Report("SAVE read, %d bytes\n", (int)n); return 0;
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
void sauvegarde_neuve(void)
{
    memcpy(&t_, &s_, sizeof t_); memset(&s_, 0, sizeof s_); depuis = gettime(); s_.calage = t_.calage; s_.voulue = t_.voulue; s_.formes = t_.formes; s_.son_musique = t_.son_musique; s_.son_bruits = t_.son_bruits; s_.sans_film = t_.sans_film; s_.libre = t_.libre; s_.niveau = 1;
    touches_garder(); s_.ds3.allumee = t_.ds3.allumee; s_.accueil.sur_dix = 1; s_.accueil.moins_large = t_.accueil.moins_large; s_.accueil.moins_haut = t_.accueil.moins_haut; s_.boutique.verrou = t_.boutique.verrou; s_.boutique.ouverte = 1; boutique_cadeau();
    SYS_Report("SAVE new game\n");
}
void sauvegarde_lire(void)
{
    depuis = gettime(); memset(&s_, 0, sizeof s_); s_.voulue = -1; s_.son_musique = s_.son_bruits = 7; s_.accueil.sur_dix = 1; s_.niveau = 1; touches_garder();
    u64 id; s32 r = ISFS_Initialize(); if (r >= 0) r = ES_GetTitleID(&id); if (r >= 0) r = ES_GetDataDir(id, dossier);
    if (r < 0) { sauvegarde_erreur = r; dossier[0] = 0; return; }
    sauvegarde_erreur = 0; r = lire("save.bin"); if (r == -1000) { char v[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), b[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); chemin(b, "old"); ISFS_CreateDir(b, 0, 3, 3, 0); chemin(v, "save.bin"); chemin(b, "old/save.bin"); ISFS_Delete(b); s32 k = ISFS_Rename(v, b); sauvegarde_abimee = 1; SYS_Report("SAVE damaged, put in old: %d\n", (int)k); }
    if (!r) { sauvegarde_la = 1; memcpy(&s_, &t_, sizeof s_); touches_reprendre(); } ecrite = tout();
    if (!s_.accueil.sur_dix) { s_.accueil.sur_dix = 1; u8 *v[2] = {&s_.son_musique, &s_.son_bruits}; for (int i = 0; i < 2; i++) *v[i] = (*v[i] * 7 + 4) / 8; }   // 8 out of 9 was the usual one, 7 out of 10 is the one of the game
    if (s_.son_musique > 10) s_.son_musique = 10;
    if (s_.son_bruits > 10) s_.son_bruits = 10;
    if (s_.libre > 11) s_.libre = 0;
    if (s_.voulue < -1 || s_.voulue >= N_MANETTES) s_.voulue = -1;
    if (s_.niveau > 3) s_.niveau = 1;
    if (s_.accueil.moins_large > 30) s_.accueil.moins_large = 0;
    if (s_.accueil.moins_haut > 30) s_.accueil.moins_haut = 0;
    ecran_taille();
#ifdef CHOIX                                              // for the tests: the song under the cursor
    s_.choix = CHOIX;
#endif
}
static lwp_t fil; static int en_cours; static volatile int finie; static u8 pile[16 * 1024] ATTRIBUTE_ALIGN(32); static u32 a_ecrire;
static void *ecriture(void *rien)                           // about 0.15 s, on its own
{
    char n[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32), v[ISFS_MAXPATH] ATTRIBUTE_ALIGN(32); strcpy(n, "/tmp/save.bin"); chemin(v, "save.bin");
    ISFS_Delete(n); s32 r = ISFS_CreateFile(n, 0, 3, 3, 0), f; if (r >= 0) r = f = ISFS_Open(n, ISFS_OPEN_WRITE);
    if (r >= 0) { r = ISFS_Write(f, &e_, sizeof e_); ISFS_Close(f); if (r == sizeof e_) r = ISFS_Rename(n, v); else if (r >= 0) r = -1001; }
    if (r >= 0) { ecrite = a_ecrire; sauvegarde_la = 1; } sauvegarde_erreur = r < 0 ? r : 0;
    SYS_Report("SAVE %d\n", (int)r); finie = 1; return NULL;
}
void sauvegarde_attendre(void) { if (en_cours) LWP_JoinThread(fil, NULL); en_cours = 0; }
void sauvegarde_ecrire(void)
{
    touches_garder(); u32 h = tout(); if (!dossier[0] || ((h == ecrite || (en_cours && !finie && h == a_ecrire)) && passees() < 600)) return;   // after a failure, the next page tries again
    sauvegarde_attendre();    s_.suite.secondes += passees(); depuis = gettime(); h = tout();
    s_.magique = MAGIQUE; s_.somme = somme(&s_); s_.accueil.somme = somme2(&s_); s_.boutique.somme = somme3(&s_); s_.suite.somme = somme4(&s_); s_.biblio.somme = somme5(&s_); s_.ds3.somme = somme6(&s_);
    memcpy(&e_, &s_, sizeof e_); a_ecrire = h; finie = 0; if (LWP_CreateThread(&fil, ecriture, NULL, pile, sizeof pile, 40) < 0) ecriture(NULL); else en_cours = 1;   // it works while the page waits for its next image
}
