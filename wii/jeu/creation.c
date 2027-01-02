// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The creations of the level editor: time, elements, undo, files, and their show at any moment of the song.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "temps.h"
#include "creation.h"
#include "disque.h"
#include "dlc.h"
#include "menus.h"
#include "musique.h"
#include "scene.h"
Creation *cr; Catalogue *catalogue; Air *airs; int airs_dlc; const int maxis[N_RES] = {30, 10, 20, 10}; static char (*noms_)[24], (*sons_)[24]; int n_ordre[N_RES], n_sons; const u8 *ordre_[N_RES], *ordre_sons; static const u16 *couts_, *modules_; static int n_modules_;
enum { ENTETE = offsetof(Creation, e), PHOTOS = 16 };
int creation_preparer(void)
{
    if (cr) return 0;
    u32 l; u8 *d = charger("edition.bin", &l); if (!d) return -1; static Air tous[2 * DU_JEU]; u32 t; u64 ou;
    catalogue = (Catalogue *)d; if (catalogue->airs > DU_JEU) catalogue->airs = DU_JEU; airs = tous; memcpy(airs, d + sizeof *catalogue, catalogue->airs * sizeof *airs); noms_ = (void *)(d + sizeof *catalogue + catalogue->airs * sizeof *airs);
    const char (*titres_)[28] = (void *)(noms_ + catalogue->n[0] + catalogue->n[1] + catalogue->n[2] + catalogue->n[3]);
    const u32 *z = (void *)(titres_ + DU_JEU); if ((u8 *)(z + 2 + N_RES) > d + l || z[0] != 0x4F524452) { free(d); return -3; }   // "ORDR": how many lines each list has, what each thing takes, the lists, the names of the sounds
    couts_ = (void *)(z + 2 + N_RES); const u8 *o = (void *)(couts_ + catalogue->n[0] + catalogue->n[1] + catalogue->n[2] + catalogue->n[3]); for (int g = 0; g < N_RES; g++) { ordre_[g] = o; o += n_ordre[g] = z[1 + g]; } ordre_sons = o; n_sons = z[1 + N_RES]; sons_ = (void *)(o + n_sons); u32 fin_ = ((u8 *)(sons_ + n_sons) - d + 3) & ~3u; if (fin_ + 4 <= l) { n_modules_ = *(u32 *)(d + fin_); modules_ = (void *)(d + fin_ + 4); if ((u8 *)(modules_ + 2 * n_modules_) > d + l) n_modules_ = 0; }
    for (int i = 0; i <= n_chansons; i++) {                       // the songs of the game, and the one of the lesson after them: their bars begin with the music
        const Chanson *s = &chansons[i]; if (s->numero >= DU_JEU) continue; Air *a = &airs[DU_JEU + s->numero]; snprintf(a->fichier, sizeof a->fichier, "%02u.adx", (unsigned)s->numero); if (disque_trouver(a->fichier, &ou, &t)) continue;
        a->bpm = (s->etoiles & 65535) * 10; a->duree = t / 36 * 32 / 44.1f; if ((u8 *)(titres_ + DU_JEU) <= d + l) memcpy(a->nom, titres_[s->numero], sizeof a->nom); if (!a->nom[0]) snprintf(a->nom, sizeof a->nom, "Song %u", (unsigned)s->numero);
    }
    airs_dlc = catalogue->airs; for (int k = 0; k < n_dlc && catalogue->airs < DU_JEU; k++) airs[catalogue->airs++] = dlc[k].air;
    cr = memalign(32, sizeof *cr); if (!cr) { free(d); return -2; } creation_vider(0); return 0;
}
static int rang_de(int g, int i) { for (int k = 0; k < g; k++) i += catalogue->n[k]; return i; }
const char *catalogue_nom(int g, int i) { return noms_[rang_de(g, i)]; }
const char *nom_son(int i) { return sons_[i]; }

// --- time ---------------------------------------------------------------------------------------------------------
static struct { int tic, mesure, temps; f32 date, bpm; } seg[256]; static int n_seg;
void creation_regler(void)
{
    n_seg = 0; const int premier = cr->libre & DU_NIVEAU;          // the first game goes from 1 to 999, and has bars of one beat
    for (u32 i = 0; i < cr->combien && n_seg < N_ELEMENTS(seg); i++) {
        const Element *e = &cr->e[i]; if (e->piste != E_TEMPO) continue; int k = n_seg; seg[k].tic = e->t; seg[k].bpm = e->v[0] < (premier ? 10 : 300) ? 30 : e->v[0] * .1f; seg[k].temps = e->v[1] < 2 - (premier > 0) || e->v[1] > 4 ? 4 : e->v[1];
        if (!k) seg[k].tic = seg[k].mesure = 0, seg[k].date = cr->decalage * .001f;
        else { int d = seg[k].tic - seg[k - 1].tic; seg[k].mesure = seg[k - 1].mesure + (d + seg[k - 1].temps * TIC - 1) / (seg[k - 1].temps * TIC); seg[k].date = seg[k - 1].date + d * 60 / (TIC * seg[k - 1].bpm); }
        n_seg++;
    }
    if (!n_seg) { n_seg = 1; seg[0].tic = seg[0].mesure = 0; seg[0].temps = 4; seg[0].bpm = 120; seg[0].date = cr->decalage * .001f; }
}
f32 creation_date(f32 t) { int k = n_seg - 1; while (k && seg[k].tic > t) k--; return seg[k].date + (t - seg[k].tic) * 60 / (TIC * seg[k].bpm); }
f32 creation_tic(f32 s) { int k = n_seg - 1; while (k && seg[k].date > s) k--; return seg[k].tic + (s - seg[k].date) * TIC * seg[k].bpm / 60; }
int mesure_de(int t) { int k = n_seg - 1; while (k && seg[k].tic > t) k--; return seg[k].mesure + (t - seg[k].tic) / (seg[k].temps * TIC); }
static int seg_de(int m) { int k = n_seg - 1; while (k && seg[k].mesure > m) k--; return k; }
int mesure_debut(int m) { int k = seg_de(m); return seg[k].tic + (m - seg[k].mesure) * seg[k].temps * TIC; }
int creation_debut(int t) { int m = mesure_de(t < 0 ? 0 : t); return mesure_debut(m < 1 ? 1 : m > MESURES - 1 ? MESURES - 1 : m); }
int mesure_temps(int m) { return seg[seg_de(m)].temps; }
f32 mesure_bpm(int m) { return seg[seg_de(m)].bpm; }

// --- elements, sorted by time then track ----------------------------------------------------------------------------
static int avant(const Element *a, const Element *b) { return a->t != b->t ? a->t < b->t : a->piste < b->piste; }
static int place_de(const Element *e) { int a = 0, b = cr->combien; while (a < b) { int m = (a + b) / 2; if (avant(&cr->e[m], e)) a = m + 1; else b = m; } return a; }
int element_ici(int p, int t) { Element e = {.t = t, .piste = p}; int i = place_de(&e); return i < (int)cr->combien && cr->e[i].t == t && cr->e[i].piste == p ? i : -1; }
int element_dernier(int p, int t) { if (t < 0) return -1; Element e = {.t = t > 65534 ? 65535 : t + 1, .piste = 0}; int i = place_de(&e); while (i--) if (cr->e[i].piste == p) return i; return -1; }
Element *element_poser(const Element *e)
{
    int i = element_ici(e->piste, e->t);
    if (i < 0) { if (cr->combien >= MAX_E) return NULL; i = place_de(e); memmove(&cr->e[i + 1], &cr->e[i], (cr->combien - i) * sizeof *e); cr->combien++; }
    cr->e[i] = *e; if (e->piste == E_TEMPO) creation_regler(); clip_change(); return &cr->e[i];
}
void element_oter(int i)
{
    if (i < 0 || i >= (int)cr->combien) return;
    int p = cr->e[i].piste; if (p == E_TEMPO && !cr->e[i].t) return;            // the first tempo stays
    cr->combien--; memmove(&cr->e[i], &cr->e[i + 1], (cr->combien - i) * sizeof *cr->e);
    if (p == E_TEMPO) creation_regler(); clip_change();
}
int effacer(int p, int de, int a) { int n = 0; for (int i = cr->combien; i--;) { const Element *e = &cr->e[i]; if (e->t >= de && e->t < a && (p < 0 ? e->piste != E_TEMPO : e->piste == p)) { element_oter(i); n++; } } return n; }
int element_cout(int p)
{
    static const u8 c[N_PISTES] = {[E_TEMPO] = 0, [E_CHANCE] = 0, [E_NOTE] = 8, [E_CAMERA] = 24, [E_DECOR] = 6, [E_EFFET] = 5, [E_PAROLES] = 5, [E_PLACE] = 12, [E_DANSE] = 9, [E_OBJET] = 6, [E_VISAGE] = 6, [E_BOUCHE] = 6, [E_REGARD] = 7, [E_CLIGNE] = 6, [E_VISIBLE] = 6, [E_OMBRE] = 6, [E_JOUES] = 6};
    return c[GENRE(p)];
}
int creation_cout(void) { int s = 0; for (u32 i = 0; i < cr->combien; i++) if (cr->e[i].t) s += element_cout(cr->e[i].piste); return s; }
void creation_lier(void) { LIEN(cr) = cr->musique >= airs_dlc && cr->musique < catalogue->airs ? dlc[cr->musique - airs_dlc].empreinte : 0; }
void creation_vider(int air)
{
    creation_photos_vider(); memset(cr, 0, sizeof *cr); memcpy(cr->magie, "CRE1", 4); cr->libre = 5; cr->musique = air; cr->etoiles = 5; cr->decalage = airs[air].decalage; snprintf(cr->titre, sizeof cr->titre, "%s", airs[air].nom); strcpy(cr->module[0], "00_000"); creation_lier();
    Element e = {.piste = E_TEMPO, .v = {airs[air].bpm ? airs[air].bpm : 1200, 4}}; element_poser(&e); cr->fin = 65535; cr->fin = creation_debut(creation_tic(airs[air].duree * .001f - 1.5f));
}
// undo: whole copies
static struct { Creation *c; } photo[PHOTOS]; static int n_photos;
static u32 taille(const Creation *c) { return ENTETE + c->combien * sizeof(Element); }
void creation_photos_vider(void) { while (n_photos) free(photo[--n_photos].c); }
void creation_photo(void)
{
    if (n_photos == PHOTOS) { free(photo[0].c); memmove(photo, photo + 1, sizeof *photo * --n_photos); }
    Creation *c = malloc(taille(cr)); if (c) { memcpy(c, cr, taille(cr)); photo[n_photos++].c = c; }
}
int creation_annuler(void)
{
    if (!n_photos) return 0;
    Creation *c = photo[--n_photos].c; u32 o = cr->ordre; memcpy(cr, c, taille(c)); cr->ordre = o; free(c); creation_regler(); clip_change(); return 1;
}

// --- notes --------------------------------------------------------------------------------------------------------
void note_place(const Element *e, f32 *x, f32 *y, f32 *angle)
{
    if (e->v[1]) { *x = e->v[1]; *y = e->v[2]; *angle = e->v[3] * .1f; return; }
    int m = mesure_de(e->t); *x = 240 + ((e->t - mesure_debut(m)) / 6.f - mesure_temps(m) + .5f) * 24; *y = 48; *angle = 190;   // in a row at the top, along the bar; from below, a little to the left (extend)
}
int note_libre(int t, int duree, int sauf)
{
    for (u32 i = 0; i < cr->combien; i++) { const Element *e = &cr->e[i]; if (e->piste != E_NOTE || (int)i == sauf) continue; if (e->t <= t + duree && t <= e->t + e->duree) return 0; }
    return 1;
}
u32 creation_somme_notes(void) { u32 s = 5381; for (u32 i = 0; i < cr->combien; i++) if (cr->e[i].piste == E_NOTE || cr->e[i].piste == E_TEMPO) s = s * 33 ^ (cr->e[i].t << 8 | (u8)cr->e[i].v[0]) ^ (u32)cr->e[i].duree << 20; return s ? s : 1; }
static int jouee(const Element *e) { return e->piste == E_NOTE && e->t + e->duree < cr->fin; }   // a held target that is cut by the end does not count
void *creation_niveaux(void)
{
    typedef struct { f32 coup, vol; s32 type; f32 tenue; s32 lache; f32 x, y, angle, dist, amp, freq; } Note;
    u32 n = 0, *t; for (u32 i = 0; i < cr->combien; i++) if (jouee(&cr->e[i])) n += 1 + (cr->e[i].v[0] >= 8);
    if (!(t = memalign(32, 80 + n * sizeof(Note)))) return NULL; memset(t, 0, 80); Note *q = (Note *)((u8 *)t + 80); f32 *c = (f32 *)(t + 12), fin = creation_date(cr->fin) + (cr->libre & DU_NIVEAU ? .125f : 0);
    for (int k = 0; k < 4; k++) { t[3 * k] = 80; t[3 * k + 1] = n; ((f32 *)t)[3 * k + 2] = fin; }
    for (u32 i = 0; i < cr->combien; i++) {
        const Element *e = &cr->e[i]; if (e->t >= cr->fin) break;
        if (e->piste == E_CHANCE) for (int k = 0; k < 4; k++) { c[2 * k] = creation_date(e->t); c[2 * k + 1] = creation_date(e->t + e->duree); }
        if (!jouee(e)) continue;
        f32 vol = cr->libre & DU_NIVEAU ? creation_date(mesure_debut(1)) - creation_date(0) : 240 / mesure_bpm(mesure_de(e->t)); memset(q, 0, sizeof *q);     // four beats, as in the songs of the game
        q->coup = creation_date(e->t); q->vol = vol; q->type = e->v[0]; note_place(e, &q->x, &q->y, &q->angle); q->dist = 303; q->amp = 11.665f; q->freq = i & 1 ? 2 : -2; Note *a = q++;
        if (a->type >= 8) { *q = *a; q->coup = creation_date(e->t + (e->duree < TIC ? TIC : e->duree)); a->tenue = q->coup - a->coup; q->lache = 1; q++; }
    }
    return t;
}

// --- files: how they are written, kept twice and found again, see garde.h ---------------------------------------------
static const char *nom_de(int n) { static char t[16]; snprintf(t, sizeof t, "cr%02d.bin", n); return t; }   // one for each creation
static u32 somme(const Creation *c) { u32 h = 2166136261u; const u8 *p = (const u8 *)&c->ordre; for (u32 i = 0; i < taille(c) - 8; i++) h = (h ^ p[i]) * 16777619u; return h; }
enum { LUE = (sizeof(Creation) + 31) & ~31 };                      // reading the memory of the console drops whole lines of 32 bytes from the cache: the buffer has to fill them, or its neighbour is lost
int creation_perdus, creation_double; static u8 vue[N_FICHIERS + DU_DISQUE], double_[N_FICHIERS + DU_DISQUE]; static Suivi suivi[N_FICHIERS + DU_DISQUE];      // vue: nothing is there, or the file itself; double_: this is its copy, and nobody has been told; suivi: what has to be known to write it again, see garde.h
static int debut_bon(const void *d, s32 l) { return l >= ENTETE && !memcmp(d, "CRE1", 4) && ((const Creation *)d)->combien <= MAX_E; }
static int entiere(const void *d, s32 l) { const Creation *c = d; return debut_bon(d, l) && l == (s32)taille(c) && c->somme == somme(c); }
static u32 ancienne_de(const void *d) { return ((const Creation *)d)->ordre; }      // the last one that was saved
static int intruse(int n, const void *q)                          // q: the beginning of this file. If a version of before was cut in the middle of a move, a loader may have given its place to another creation: the file then shows that one, and it looks whole
{
    static u8 a[32] ATTRIBUTE_ALIGN(32); for (int i = 0; i < N_FICHIERS + 8; i++) if (i != n && garde_copie(G_ICI, nom_de(i), a, 32, NULL, 1) == 32 && !memcmp(a, q, 12)) return 1; return 0;
}
static s32 fichier_lire(int n, Creation *t, int debut)            // debut: its first part is enough for a list. Most of the places are free: a copy is only looked for once there
{
    static int lentes, relues; static u32 tour; if (!n) { lentes = 2; relues = 1; tour = tour ? tour + 1 : gettime() | 1; } const int neuve = !vue[n]; if (!debut) creation_double = double_[n];      // lentes, relues: how many copies are made, and read again, for one list: it takes time
    const s32 l = garde_copie(G_ICI, nom_de(n), t, debut ? (ENTETE + 31) & ~31 : LUE, debut ? debut_bon : entiere, G_FOIS); suivi[n].va = garde_muette(l) ? G_SAUVE : l == G_ABIMEE ? G_ABIME : l == G_RIEN ? suivi[n].va & G_ABIME_DOUBLE : 0; if (garde_refusee(l) || (l == G_RIEN && vue[n])) return l;
    if (l < 0) {
        s32 k = garde_copie(G_DOUBLE, nom_de(n), t, LUE, entiere, G_FOIS);
        if (l == G_ABIMEE && k == G_RIEN && !garde_copie(G_ICI, nom_de(n), t, 32, NULL, G_FOIS)) { garde_effacer(nom_de(n)); suivi[n].va = 0; vue[n] = 1; return G_RIEN; }      // an empty file: what is left of a first time that was cut
        if (k < 0 && !garde_muette(k) && !garde_muette(l) && (l == G_ABIMEE || (k == G_ABIMEE && garde_copie(G_DOUBLE, nom_de(n), t, 32, NULL, G_FOIS) > 0))) { suivi[n].va |= k == G_ABIMEE ? G_ABIME_DOUBLE : 0; const s32 c = garde_de_cote(nom_de(n), t, LUE, entiere, ancienne_de); if (c >= 0) k = c; }
        if (k < 0) { suivi[n].va |= garde_muette(k) ? G_SAUVE_DOUBLE : k == G_ABIMEE ? G_ABIME_DOUBLE : 0; vue[n] = l == G_RIEN && !garde_muette(k); return garde_muette(k) ? k : l; }
        vue[n] = !garde_muette(l) && garde_ecrire(nom_de(n), t, k, &suivi[n]) >= 0; double_[n] = debut; if (!debut) creation_double = 1; return k;
    }
    vue[n] = 1; if (!debut) double_[n] = 0; const int relire = debut && !((n + tour) & 7); if (debut && !neuve && (!relire || relues <= 0)) return l;      // relire: one in eight each time, a cut may have left a copy that only begins well
    static u8 tete[32] ATTRIBUTE_ALIGN(32); const s32 h = garde_copie(G_DOUBLE, nom_de(n), tete, 32, NULL, 1); const int meme = h >= 12 && !memcmp(tete, t, 12); if (debut && h < 0 && h != G_RIEN) return l;
    if (h >= 12 && !meme && intruse(n, t)) { const s32 k = garde_copie(G_DOUBLE, nom_de(n), t, LUE, entiere, G_FOIS); if (k >= 0) { suivi[n].va = G_ABIME; garde_ecrire(nom_de(n), t, k, &suivi[n]); double_[n] = debut; creation_double = !debut; return k; } }
    if (debut && meme && (!relire || relues-- <= 0 || garde_copie(G_DOUBLE, nom_de(n), t, LUE, entiere, 1) >= 0)) return l;
    if (debut && !meme && lentes-- <= 0) { vue[n] = 0; return l; }      // no copy, because a version of before made it, or an old one, because of a cut. Its turn comes with the next list
    const s32 f = debut ? garde_copie(G_ICI, nom_de(n), t, LUE, entiere, 1) : l; if (f < 0) return garde_copie(G_ICI, nom_de(n), t, (ENTETE + 31) & ~31, debut_bon, G_FOIS);      // it only begins well itself: its copy stays as it is
    garde_vue(&suivi[n], t, f); garde_doubler(nom_de(n), G_ICI, G_DOUBLE, &suivi[n]);
    return l;
}
int creation_lire(int n, Creation *c, int entete)                 // entete: only its first part, for the list
{
    if (!entete) creation_double = 0; static Creation *t; if (!t && !(t = memalign(32, LUE))) return -2; s32 l; u32 k = 0, notees = 0; Marque m = {0};
    if (n >= N_FICHIERS) {                                         // the console only keeps its record
        const int k_ = n - N_FICHIERS - DLC_PREMIER; if (k_ >= n_dlc) return -3; if (k_ >= 0) { notees = dlc_notees(k_); m = dlc_marque(k_); }
        else if (fichier_lire(n, t, 1) >= 0) { notees = t->notees; m = t->record; }
        char nom[16]; u64 ou; snprintf(nom, sizeof nom, "u_c%02d.bin", n - N_FICHIERS); if (disque_ouvrir() < 0 || disque_trouver(nom, &ou, &k)) return -3; u8 *d = charger(nom, &k); if (!d) return -3; l = k > sizeof *t ? 0 : k; memcpy(t, d, l); free(d);
    } else if ((l = fichier_lire(n, t, entete)) < 0) return l;
    if (l < ENTETE || memcmp(t->magie, "CRE1", 4) || t->combien > MAX_E || (!entete && (l != (s32)taille(t) || t->somme != somme(t)))) return -1000;
    t->titre[31] = t->auteur[23] = t->module[0][7] = t->module[1][7] = 0; k = LIEN(t) ? airs_dlc + dlc_de(LIEN(t)) : t->musique < airs_dlc || t->musique >= DU_JEU ? t->musique : 0xFF; if (LIEN(t) && dlc_de(LIEN(t)) < 0) k = 0xFF; t->musique = k;   // the music of a level goes with it, whatever its place on this disc
    if (!t->module[0][0] && t->libre & DU_NIVEAU) module_joueur(t->module[0]);
    if (k >= 2 * DU_JEU || !airs[k].fichier[0]) { t->musique = 0; k = 1; } else k = 0; creation_perdus = k;
    for (int g = 0; g < N_RES; g++) { if (t->n[g] > maxis[g]) t->n[g] = maxis[g]; for (int i = 0; i < t->n[g]; i++) if (t->liste[g][i] >= catalogue->n[g]) { t->liste[g][i] = 0; creation_perdus++; } }
    if (n >= N_FICHIERS) { t->notees = notees; t->record = m; } memcpy(c, t, entete ? ENTETE : taille(t)); if (c == cr && !entete) { creation_photos_vider(); creation_regler(); clip_change(); } return 0;
}
static void meilleure(Marque *m, const Marque *v) { if (v->score > m->score) m->score = v->score; if (v->combo > m->combo) m->combo = v->combo; if (v->rang > m->rang) m->rang = v->rang; if (v->pour_cent > m->pour_cent) m->pour_cent = v->pour_cent; }
int creation_ecrire(int n)
{
    sauvegarde_attendre();                                // when there is no room left, it may take the one of a copy: not of this creation, while it is being written
    if (n >= N_FICHIERS && suivi[n].va & (G_SAUVE | G_SAUVE_DOUBLE)) {      // one of the disc: only its record is here, and it did not answer when it was opened
        static u8 d[(ENTETE + 31) & ~31] ATTRIBUTE_ALIGN(32); u32 v; Marque m; if (garde_copie(G_ICI, nom_de(n), d, sizeof d, debut_bon, G_FOIS) >= 0) { memcpy(&v, d + offsetof(Creation, notees), sizeof v); memcpy(&m, d + offsetof(Creation, record), sizeof m); if (v == cr->notees) meilleure(&cr->record, &m); }
    }
    if (cr->musique || !LIEN(cr) || dlc_de(LIEN(cr)) >= 0) creation_lier(); cr->ordre++; cr->somme = somme(cr); int r = garde_ecrire(nom_de(n), cr, taille(cr), &suivi[n]);      // if its level is not on this disc, the link stays for the disc that has it
    if ((vue[n] = r >= 0)) r = double_[n] = 0; SYS_Report("CREATION %d written: %d, %u bytes\n", n, r, (unsigned)taille(cr)); return r;
}
int creation_effacer(int n) { double_[n] = vue[n] = 0; suivi[n] = (Suivi){0}; return garde_effacer(nom_de(n)); }
int creation_prise(int n) { return !garde_libre(nom_de(n)); }     // 1 = something is there, or it does not answer: it is not a free place
int garde_ceder(const char *pour)                                 // the save calls it too, from its own thread: nothing is shared here
{
    static const char *const autres[] = {"playclip.bin", "playlist.bin", "dlc.sav"}; char nom[16];
    for (int i = 0; i < N_FICHIERS + DU_DISQUE + 3; i++) { if (i < N_FICHIERS + DU_DISQUE) snprintf(nom, sizeof nom, "cr%02d.bin", i); else strcpy(nom, autres[i - N_FICHIERS - DU_DISQUE]); if (strcmp(nom, pour) && garde_rendre(nom, G_DOUBLE)) return 1; }
    return garde_rendre("save.bin", G_HIER);                       // never the copy of the save: with it, the save needs no more room
}

// --- what the show needs, kept from one moment to the next ------------------------------------------------------------
static struct { u8 pris, genre, id; u8 *f; Scene *s; Image im; } res[72]; static Perso *perso[2]; static char mis[2][8]; static u8 *fin_danse, *joues;
static int peinte(int g, int id) { return g == G_DECOR && id >= ILLUS; }   // no scene there: a picture, or one colour
void res_nom(char *f, int g, int id) { if (peinte(g, id)) { snprintf(f, 16, "image_%03d.tex", id - ILLUS); return; } if (g == G_OBJET) id ^= 1; snprintf(f, 16, g == G_DANSE ? "e_d%03d.dan" : g == G_DECOR ? "e_f%03d.dcw" : g == G_OBJET ? "e_o%02d.dcw" : "e_e%02d.dcw", id); }   // of the two files of an item the first one is made for the right hand (extend: EDI_..._00), and here the odd numbers are the right hands
static int res_trouver(int g, int id) { for (int i = 0; i < 72; i++) if (res[i].pris && res[i].genre == g && res[i].id == id) return i; return -1; }
int ressource_cout(int g, int id) { return couts_[rang_de(g, id)] << (g == G_DANSE && cr->module[1][0]); }      // what the game counts for it: a motion counts for each of the two
int ressource_poids(int g, int id)                                // what it takes here, 4 KB each: 6000 of them always fit with the longest music
{
    if (g == G_OBJET && id == DEUX_MAINS) return ressource_poids(g, 2) + ressource_poids(g, 3); if (g == G_DECOR && id >= FOND_BLANC) return 0; char f[16]; u64 ou; u32 t; res_nom(f, g, id); return disque_ouvrir() < 0 || disque_trouver(f, &ou, &t) ? 0 : (t + 4095) / 4096;
}
static int somme_de(int (*combien)(int, int)) { int s = 0; for (int g = 0; g < N_RES; g++) for (int i = 0; i < cr->n[g]; i++) s += combien(g, cr->liste[g][i]); return s; }
int module_cout(const char *c) { int k = c[0] ? atoi(c) * 1000 + atoi(c + 3) : -1; for (int i = 0; i < n_modules_; i++) if (modules_[2 * i] == k) return modules_[2 * i + 1]; return 0; }   // the second character counts, the first one does not
int creation_chargement(void) { return somme_de(ressource_cout) + module_cout(cr->module[1]); }
int creation_poids(void) { return somme_de(ressource_poids); }
static void res_oter(int i) { if (res[i].s) scene_fermer(res[i].s); image_rendre(&res[i].im); free(res[i].f); memset(&res[i], 0, sizeof res[i]); }
static int vouloir(int g, u8 *l) { int n = 0; for (int k = 0; k < cr->n[g]; k++) { int v = cr->liste[g][k]; if (g == G_OBJET && v == DEUX_MAINS) { l[n++] = 2; l[n++] = 3; } else if (g != G_DECOR || v < FOND_BLANC) l[n++] = v; } return n; }   // what has to be read for one kind
void clip_liberer(void) { GX_DrawDone(); for (int i = 0; i < 72; i++) if (res[i].pris) res_oter(i); for (int c = 0; c < 2; c++) { perso_liberer(perso[c]); perso[c] = NULL; mis[c][0] = 0; } free(fin_danse); fin_danse = NULL; }
int clip_charger(void)                                            // brings the memory in line with the lists; what is already there stays
{
    int manque = 0; GX_DrawDone();
    u8 l[64]; for (int i = 0; i < 72; i++) if (res[i].pris) { int g = res[i].genre, v = 0, n = vouloir(g, l); for (int k = 0; k < n; k++) v |= l[k] == res[i].id; if (!v) res_oter(i); }
    for (int c = 0; c < 2; c++) if (strcmp(mis[c], cr->module[c]) || (cr->module[c][0] && !perso[c])) { perso_liberer(perso[c]); perso[c] = NULL; strcpy(mis[c], cr->module[c]); if (mis[c][0] && !(perso[c] = perso_charger(mis[c], charger))) manque++; }
    for (int g = 0; g < N_RES; g++) for (int k = 0, n = vouloir(g, l); k < n; k++) {
        int id = l[k], i = 0; if (res_trouver(g, id) >= 0) continue; if (g == G_DECOR) { int p = ressource_poids(g, id); for (int j = 0; j < 72; j++) if (res[j].pris) p += ressource_poids(res[j].genre, res[j].id); if (p > CAPACITE) { manque++; DIRE("creation: no room for the stage %d\n", id); continue; } }   // a level that the PSP itself could not hold: the music needs its place, this stage stays black
        while (i < 72 && res[i].pris) i++; if (i == 72) { manque++; continue; }
        char f[16]; res_nom(f, g, id); if (peinte(g, id)) { if (image(&res[i].im, f)) { manque++; DIRE("creation: %s fails\n", f); continue; } res[i].pris = 1; res[i].genre = g; res[i].id = id; continue; } u8 *d = charger(f, NULL); Scene *s = d && g != G_DANSE ? scene_ouvrir(d) : NULL; if (!d || (g != G_DANSE && !s)) { free(d); manque++; DIRE("creation: %s fails\n", f); continue; }
        res[i].pris = 1; res[i].genre = g; res[i].id = id; res[i].f = d; res[i].s = s;
    }
    if (!fin_danse && !(fin_danse = charger("e_fin.dan", NULL))) manque++;
    if (!joues) joues = charger("e_joues.dat", NULL);
    clip_change(); DIRE("clip loaded: memory %d, free %u + %u + %u KB\n", creation_chargement(), (unsigned)SYS_GetArena1Size() >> 10, (unsigned)SYS_GetArena2Size() >> 10, (unsigned)mallinfo().fordblks >> 10); return manque;
}
int clip_pret(void) { return fin_danse && perso[0] && !strcmp(mis[0], cr->module[0]) && !strcmp(mis[1], cr->module[1]); }
Perso *clip_perso(int c) { return perso[c]; }
int clip_qui(int c) { return atoi(mis[c]); }
u8 *clip_fin_danse(void) { return fin_danse; }

// --- the show: everything comes from the time alone --------------------------------------------------------------------
static f32 vu_s = -1e9f; static int vus[2][9]; f32 clip_camera[6]; int clip_libre, clip_haut; void (*clip_sol)(void);
void clip_change(void) { vu_s = -1e9f; }
f32 clip_arret = -1; int clip_debout; const char *clip_exemple; static f32 vie_s;             // clip_arret, clip_debout: see creation.h; vie_s: the time of the faces
static f32 anime(int k, const Element *e, f32 s)                  // how far an animation is, in seconds: 0 and 1 the motions, 2 the stage, 3 the effect. It follows the music; when the show is stopped it goes on by itself, and neither another beat nor a paste starts it again (extend)
{
    static struct { int cle; f32 a; } v[4]; int cle = e ? e->t << 8 | (u8)e->v[0] : -1; f32 a = clip_arret >= 0 && v[k].cle == cle ? v[k].a + clip_arret : s - creation_date(e ? e->t : 0); v[k].cle = cle; return v[k].a = a;
}
void camera_base(s16 *v) { static const s16 b[6] = {0, 600, 0, 0, 0, 1500}; for (int i = 0; i < 12; i++) v[i] = b[i % 6]; v[12] = 50; v[13] = 0; }
f32 clip_danse_duree(int id) { int i = id < 0 ? -1 : res_trouver(G_DANSE, id); const u32 *e = (const u32 *)(i < 0 ? fin_danse : res[i].f); return e && e[3] > 1 ? (e[3] - 1) / 30.f : 1; }
static f32 penche;                                               // how much the camera of now is tilted, in degrees
void camera_voir(const f32 *v)
{
    f32 a = v[3] * .017453293f, p = v[4] * .017453293f, z[3] = {sinf(a) * cosf(p), sinf(p), cosf(a) * cosf(p)}, x[3] = {cosf(a), 0, -sinf(a)};
    M44 m = {{x[0], 0, x[2], 0}, {z[1] * x[2], z[2] * x[0] - z[0] * x[2], -z[1] * x[0], 0}, {z[0], z[1], z[2], 0}, {v[0] + z[0] * v[5], v[1] + z[1] * v[5], v[2] + z[2] * v[5], 1}};
    if (penche != 0) { f32 b = penche * .017453293f, c = cosf(b), s = sinf(b); for (int i = 0; i < 3; i++) { f32 d = m[0][i], h = m[1][i]; m[0][i] = d * c - h * s; m[1][i] = h * c + d * s; } } scene_regarder(m, 54.43f, .2f, 500);
}
static f32 scal(const f32 *a, const f32 *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void normer(f32 *a) { f32 n = sqrtf(scal(a, a)); if (n > 0) for (int i = 0; i < 3; i++) a[i] /= n; }
static void axes(const s16 *v, f32 roulis, f32 *sens, f32 *haut)   // of one end of a camera: from the point to the eye, and what is upwards
{
    f32 a = v[3] * .0017453293f, p = v[4] * .0017453293f, b = roulis * .0017453293f, x[3] = {cosf(a), 0, -sinf(a)}, y[3] = {-sinf(a) * sinf(p), cosf(p), -cosf(a) * sinf(p)}; sens[0] = sinf(a) * cosf(p); sens[1] = sinf(p); sens[2] = cosf(a) * cosf(p); for (int i = 0; i < 3; i++) haut[i] = y[i] * cosf(b) + x[i] * sinf(b);
}
static void tourner(f32 *r, const f32 *a, const f32 *b, f32 part)  // a turned towards b as in the first game: the two rotations are mixed, then brought back to the length 1. A little slower at both ends; a half turn goes by the side of +X
{
    const f32 c = scal(a, b), PRES = 3e-6f; f32 cote[3], demi_s = 1, demi_c = 0; memcpy(r, a, sizeof cote); if (fabsf(c - 1) <= PRES) return;
    if (fabsf(c + 1) <= PRES) { int k = fabsf(a[0]) >= 1 - PRES; for (int i = 0; i < 3; i++) cote[i] = (i == k) - a[i] * a[k]; } else { for (int i = 0; i < 3; i++) cote[i] = b[i] - a[i] * c; demi_s = sqrtf((1 - c) / 2); demi_c = sqrtf((1 + c) / 2); }
    normer(cote); const f32 s = part * demi_s, k = 1 - part + part * demi_c, n = k * k + s * s; for (int i = 0; i < 3; i++) r[i] = (a[i] * (k * k - s * s) + cote[i] * (2 * s * k)) / n;
}
static void trajet(const s16 *v, f32 u, f32 *q)                   // a camera of the first game: the point and the distance move steadily, the direction and the up vector turn. -> the six values of now, and penche
{
    for (int i = 0; i < 6; i++) q[i] = v[i + (u > 0 ? 6 : 0)] * (i == 3 || i == 4 ? .1f : .01f); penche = v[u > 0 ? 13 : 12] * .1f; if (u <= 0 || u >= 1) return;
    f32 a[3], b[3], g[3], h[3], s[3], y[3]; axes(v, v[12], a, g); axes(v + 6, v[13], b, h); tourner(s, a, b, u); tourner(y, g, h, u); for (int i = 0; i < 3; i++) q[i] = (v[i] + (v[i + 6] - v[i]) * u) * .01f; q[5] = (v[5] + (v[11] - v[5]) * u) * .01f;
    f32 l = sqrtf(s[0] * s[0] + s[2] * s[2]), t = l > 1e-5f ? atan2f(s[0], s[2]) : atan2f(-y[0] * s[1], -y[2] * s[1]), x[3] = {cosf(t), 0, -sinf(t)}, w[3] = {-sinf(t) * s[1], l, -cosf(t) * s[1]}; q[3] = t * 57.29578f; q[4] = atan2f(s[1], l) * 57.29578f; penche = atan2f(scal(y, x), scal(y, w)) * 57.29578f;
}
static f32 elan(f32 u, int ou, int fort)                          // a curve pulled at one point; from 1000 on it is the acceleration of extend
{
    if (!fort || u >= 1) return u;
    if (ou >= 1000) { f32 p = (ou - 1000) / 59.f, a = fort * .01f / M_PI; return u + (u < p ? -a * p * sinf(M_PI * u / p) : a * (1 - p) * sinf(M_PI * (u - p) / (1 - p))); }   // its speed is 1 + fort % at the point, 1 - fort % at both ends, with a cosine between: the point itself is reached at the same moment
    f32 p = ou * .01f, q = p + fort * .01f; q = q < 0 ? 0 : q > 1 ? 1 : q; f32 a = 1 - 2 * p, t = fabsf(a) < 1e-4f ? u : (sqrtf(p * p + a * u) - p) / a; return 2 * t * (1 - t) * q + t * t;
}
static f32 part_de(const Element *e, f32 T) { return !e->duree || T >= e->t + e->duree ? 1 : (T - e->t) / e->duree; }
static const Element *en_cours(int p, f32 T) { int i = element_dernier(p, (int)floorf(T + .001f)); return i < 0 ? NULL : &cr->e[i]; }
static Scene *scene_de(int g, int id) { int i = id < 0 ? -1 : res_trouver(g, id); return i < 0 ? NULL : res[i].s; }
int clip_vue_decor(f32 t, f32 *v)                                 // the camera that comes with the stage of that time (extend shows its page from there: the one of the classroom was found again on a picture, to .5 of a degree); 0 = it has none
{
    const Element *e = en_cours(E_DECOR, creation_tic(t)); Scene *s = e ? scene_de(G_DECOR, e->v[0]) : NULL; M44 m; f32 a, b, c; if (!s || !scene_camera(s, 1, 0, m, &a, &b, &c)) return 0;
    v[3] = atan2f(m[2][0], m[2][2]) * 57.29578f; v[4] = asinf(m[2][1]) * 57.29578f; v[5] = 26; for (int i = 0; i < 3; i++) v[i] = m[3][i] - 26 * m[2][i]; return 1;
}
void fond_peint(int id, Image *im) { if (id < ILLUS) return; a_plat(); if (id < FOND_BLANC) { if (im && im->l) poser(im, 0, 0, 480, 272, 240, 136, 480, 272, 0xFFFFFFFF); } else rectangle(0, 0, 480, 272, id == FOND_BLANC ? 0xFFFFFFFF : 0x000000FF); }   // behind everything
void clip_place(int c, f32 T, f32 *q)
{
    const Element *e = en_cours(PISTE(c, E_PLACE), T); memset(q, 0, 16); if (!e && c) q[0] = 4; if (e) { f32 u = part_de(e, T); for (int i = 0; i < 4; i++) q[i] = (e->v[i] + (e->v[i + 4] - e->v[i]) * u) * (i == 3 ? .1f : .01f); }
}
static f32 oeil_[3];                                              // where the camera is
static int trop_pres(const f32 *hanches, const f32 *tete)         // the first game hides her and her shadow from a camera that is too near, or so low that it would see under her
{
    if (!hanches || !tete) return 0; f32 x = oeil_[0] - hanches[12], z = oeil_[2] - hanches[14], d = x * x + z * z; return oeil_[1] - hanches[13] < 2.4f && (d <= 4 || d <= 14.4f * (tete[13] - oeil_[1]));
}
static const f32 *geste(int c, f32 s, f32 h, f32 T, int saut)     // one character at this time, its face at the time h; -> its place, NULL if it is hidden
{
    static f32 place[2][4]; Perso *p = perso[c]; if (!p) return NULL;
    if (saut) { perso_visage_debut(p); s32 z[5] = {0}; perso_ordre(p, 101, z, 0); for (int k = 0; k < 9; k++) vus[c][k] = -2; }
    const Element *e; f32 *q = place[c]; clip_place(c, T, q); perso_placer(p, q, q[3]); if (!(cr->libre & 2)) perso_grandir(p, GRANDEURS[perso_carrure(atoi(mis[c]))]);   // the three sizes of the game
    for (int k = E_DANSE; k <= E_CLIGNE; k++) {
        e = en_cours(PISTE(c, k), T); int cle = k == E_DANSE && clip_debout == c + 1 ? -3 : e ? e->t : -1; if (vus[c][k - E_PLACE] == cle) continue; int neuf = !saut && vus[c][k - E_PLACE] != -2; vus[c][k - E_PLACE] = cle; f32 d = e ? creation_date(e->t) : 0; s32 a[5] = {0};
        switch (k) {
        case E_DANSE: { int i = e && cle >= 0 ? res_trouver(G_DANSE, e->v[0]) : -1; if (neuf) perso_fondre(p, e ? e->v[3] * 5 / mesure_bpm(mesure_de(e->t)) : .3f); perso_danser(p, i < 0 ? fin_danse : res[i].f, 0, 1); break; }
        case E_VISAGE: a[1] = e ? e->v[0] : 19; perso_ordre(p, 22, a, d); break;
        case E_BOUCHE: a[2] = e ? e->v[0] : 8; a[3] = saut ? 0 : 100; perso_ordre(p, 19, a, d); break;
        case E_REGARD: a[1] = e && e->v[0] < 9 ? e->v[0] : 8; a[2] = saut ? 0 : 150; a[3] = e ? e->v[1] * 10 : 0; if (e && e->v[2] && e->duree) { s32 b[5] = {0, e->v[2] - 1, 0, e->v[1] * 10}; perso_ordre(p, 21, b, d); a[2] = (creation_date(e->t + e->duree) - d) * 1000; } perso_ordre(p, 21, a, d); break;
        case E_CLIGNE: a[1] = 1; a[2] = 100; if (e && e->v[0] == 2) perso_ordre(p, 18, a, d); else { a[1] = !e || !e->v[0]; perso_ordre(p, 100, a, d); } break;
        }
    }
    e = en_cours(PISTE(c, E_REGARD), T); { int i = e && e->t ? element_dernier(PISTE(c, E_REGARD), e->t - 1) : -1; f32 u = e ? (h - creation_date(e->t)) / .15f : 1; u = u > 1 || i < 0 ? 1 : u < 0 ? 0 : u; perso_viser(p, oeil_, (e && e->v[0] == 9 ? u : 0) + (i >= 0 && cr->e[i].v[0] == 9 ? 1 - u : 0)); }   // 9: she looks at the camera
    const Element *mains = clip_debout == c + 1 ? NULL : en_cours(PISTE(c, E_DANSE), T); e = en_cours(PISTE(c, E_OBJET), T); for (int m = 0; m < 2; m++) { s32 a[5] = {0, m, e && e->v[0] >= 0 && (e->v[0] == DEUX_MAINS || e->v[1] == m) ? TIENT : mains && mains->v[4 + m] ? mains->v[4 + m] - 1 : 2}; perso_ordre(p, 20, a, h); }   // the hand closes on what it holds
    e = clip_debout == c + 1 ? NULL : en_cours(PISTE(c, E_DANSE), T); perso_poser(p, e ? e->v[2] * .01f + anime(c, e, s) * e->v[1] * .01f : anime(c, NULL, s), h);
    e = en_cours(PISTE(c, E_JOUES), T); perso_joues(p, e && e->v[0] ? joues : NULL);
    if (cr->libre & DU_NIVEAU && trop_pres(perso_os(p, "hip"), perso_os(p, "head"))) return NULL;
    e = en_cours(PISTE(c, E_VISIBLE), T); return e && !e->v[0] ? NULL : q;
}
void clip_dessiner(f32 s)
{
    f32 T = creation_tic(s); if (T < 0) T = 0; f32 h = clip_arret >= 0 && vie_s + clip_arret > s ? vie_s + clip_arret : s; int saut = s < vu_s - .02f || s > vu_s + .5f || h < vie_s - .02f; vu_s = s; vie_s = h; const f32 *ou[2];
    penche = 0; const Element *premier = clip_libre ? NULL : en_cours(E_CAMERA, T); if (premier && premier->libre & 1) trajet(premier->v, part_de(premier, T), clip_camera); else if (!clip_libre) { const Element *k = premier; s16 b[14]; if (!k) camera_base(b); const s16 *v = k ? k->v : b; f32 u = k ? elan(part_de(k, T), v[12], v[13]) : 1; for (int i = 0; i < 6; i++) clip_camera[i] = (v[i] + (v[i + 6] - v[i]) * u) * (i == 3 || i == 4 ? .1f : .01f); }
    f32 ca = clip_camera[3] * .017453293f, cp = clip_camera[4] * .017453293f, cl = clip_camera[5]; oeil_[0] = clip_camera[0] + sinf(ca) * cosf(cp) * cl; oeil_[1] = clip_camera[1] + sinf(cp) * cl; oeil_[2] = clip_camera[2] + cosf(ca) * cosf(cp) * cl; for (int c = 0; c < 2; c++) ou[c] = geste(c, s, h, T, saut);
    const Element *e = en_cours(E_DECOR, T), *f = en_cours(E_EFFET, T); if (e && e->v[0] == -2) { a_plat(); rectangle(0, 0, 480, 272, 0xFFFFFFFF); } if (e && e->v[0] >= ILLUS) { int i = res_trouver(G_DECOR, e->v[0]); fond_peint(e->v[0], i < 0 ? NULL : &res[i].im); }
    camera_voir(clip_camera); scene_pieces = scene_sommets = 0;
    Scene *d = e ? scene_de(G_DECOR, e->v[0]) : NULL; if (d) scene_dessiner(d, 0, anime(2, e, s), 0, 1); if (clip_sol) { clip_sol(); camera_voir(clip_camera); }
    for (int c = 0; c < 2; c++) if (ou[c]) perso_dessiner(perso[c]);
    static M44 m[4]; for (int c = 0; c < 2; c++) {
        const Element *o = ou[c] ? en_cours(PISTE(c, E_OBJET), T) : NULL; int deux = o && o->v[0] == DEUX_MAINS;
        for (int h = 0; o && h <= deux; h++) {
            Scene *x = scene_de(G_OBJET, deux ? 2 + h : o->v[0]); const f32 *w = x ? perso_os(perso[c], (deux ? h : o->v[1]) ? "R_hand" : "L_hand") : NULL; if (!w) continue; M44 *mm = &m[2 * c + h];
            memcpy(*mm, w, sizeof *m); for (int i = 0; i < 3; i++) (*mm)[i][3] = 0; (*mm)[3][3] = 1; scene_placer(*mm); scene_dessiner(x, 0, h, 0, 1); scene_placer(NULL);
        }
    }
    Scene *x = f && (!f->duree || T < f->t + f->duree) ? scene_de(G_EFFET, f->v[0]) : NULL; const Groupe *g = x ? scene_groupe(x, 0) : NULL; f32 v = x ? anime(3, f, s) * f->v[1] * .01f : 0;
    if (g && g->couche == 2) scene_dessiner(x, 0, v, 0, 1);
    int grands = scene_en_attente(); if (g && !g->couche) scene_dessiner(x, 0, v, 0, 1);
    scene_transparents_premiers(1, grands); for (int c = 0; c < 2; c++) if (ou[c]) { const Element *o = en_cours(PISTE(c, E_OMBRE), T); if (!o || o->v[0]) perso_ombre(perso[c], ou[c][1] + .2f); }   // .2: seen on the shoes in the classroom, whose floor is at .044   // the same order as in pv.c
    penche = 0; scene_transparents(1); if (g && g->couche == 1) { GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE); scene_dessiner(x, 0, v, 1, 1); scene_transparents(0); }
}
const u32 couleurs_paroles[8] = {0xFFFFFFFF, 0x60E8FFFF, 0xFF70B8FF, 0xFFE060FF, 0x80F080FF, 0xFF9040FF, 0xC090FFFF, 0xFF6060FF};
void clip_paroles(f32 s)
{
    f32 T = creation_tic(s); const Element *e = en_cours(E_PAROLES, T); if (!e || (e->duree && T >= e->t + e->duree)) return;
    char t[27]; memcpy(t, &e->v[1], 26); t[26] = 0; if (!t[0]) { if (!clip_exemple) return; strcpy(t, clip_exemple); } f32 y = clip_haut ? 176 : 212; rectangle(0, y - 9, 480, 17, 0x00000070); ecrire(0, 30, y, 12, 0, couleurs_paroles[e->v[0] & 7], "%s", t);
}
