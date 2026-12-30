// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Test of the "player's level" layer (essai=niveau): copies of the game's levels, random operations, saving.
#include "fichiers.h"
#include "jeu.h"
#include "menu.h"
#include "niveau.h"
#include "notes.h"
#include "pv.h"
#include "sauvegarde.h"
#include "secours.h"
#include <graph.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fautes;
static u32 graine = 12345;
static int hasard(int n) { return (graine = graine * 1103515245 + 12345) / 65536 % n; }

static int faute(const char *quoi, int a, int b)
{
    if (fautes++ < 12)
        printf("ERROR: level, %s (%d, %d)\n", quoi, a, b);
    return 0;
}

// Notes in order, no duplicates, none inside a held note of the same button
static int verifier(void)
{
    for (int i = 0; i < (int)niveau_joueur.n; i++) {
        const NoteNiveau *n = &niveau_joueur.notes[i];
        if (n->temps >= grille.mesures * grille.divisions || n->type > GLISSE_D)
            return faute("note outside the song", i, n->temps);
        if (i && (n[-1].temps > n->temps || (n[-1].temps == n->temps && n[-1].type >= n->type)))
            return faute("notes out of order", i, n->temps);
        for (int k = i + 1; n->tenue && k < (int)niveau_joueur.n && niveau_joueur.notes[k].temps <= n->temps + n->tenue; k++)
            if (niveau_joueur.notes[k].type == n->type)
                return faute("note inside a held note", n->temps, niveau_joueur.notes[k].temps);
    }
    return 1;
}

static void copies(int k, int *total, int *pire)
{
    for (int n = 0; n < 3; n++) {
        char nom[20];
        const s32 *p;
        int code, notes = 0;
        float vol = 2;
        Script s;
        sprintf(nom, "script%d.dsc", n);
        if (!script_charger(&s, nom)) {
            faute("script missing", k, n);
            return;
        }
        niveau_vider(k);
        niveau_importer(&s);
        verifier();
        script_debut(&s);
        while ((code = script_suivante(&s, 0x7FFFFFFF, &p)) >= 0) {
            if (code == CMD_MESURE && p[0] > 0)
                vol = 60.0f / p[0] * (p[1] + 1);
            if (code != CMD_NOTE)
                continue;
            notes++;
            s32 coup = s.temps + (s32)(vol * SECONDE);
            int i = niveau_trouver((int)(grille_temps(coup) + 0.5f), p[0] & 7);
            if (i < 0) {
                faute("note lost in the copy", k * 10 + n, coup / 100);
                continue;
            }
            float x, y, a;
            int o;
            int e = abs(grille_date(niveau_joueur.notes[i].temps) - coup);
            if (e > *pire)
                *pire = e;
            if (k > PERSO && fabsf(grille_vol(niveau_joueur.notes[i].temps) - vol) > vol * .01f)  // Easy and Normal leave more time than Hard
                faute("flight changed in the copy", k * 10 + n, (int)(grille_vol(niveau_joueur.notes[i].temps) * 1000));
            niveau_place(i, &x, &y, &a, &o);
            if (abs((int)(x * 1000) - p[1]) > 60 || abs((int)(y * 1000) - p[2]) > 60 || abs((int)(a * 1000) - p[3]) > 110 || o != p[6])
                faute("note moved in the copy", k * 10 + n, coup / 100);
        }
        if (notes != (int)niveau_joueur.n)
            faute("number of notes", notes, niveau_joueur.n);
        *total += notes;
    }
}

static u32 somme(void)
{
    u32 s = 0;
    for (const u32 *p = (const u32 *)&niveau_joueur; p < (const u32 *)&niveau_joueur.notes[niveau_joueur.n]; p++)
        s = (s << 5 | s >> 27) + *p;
    return s;
}

static void operations(void)  // 4000 edits, the last of which are undone from time to time
{
    static u32 avant[4001];
    int n = 0, posees = 0;
    niveau_vider(5);
    for (int tour = 0; tour < 4000; tour++) {
        int m = hasard(grille.mesures < 12 ? grille.mesures : 12), t = m * grille.divisions + hasard(grille.divisions);
        avant[n++] = somme();
        niveau_photo();
        switch (hasard(8)) {
        case 0: niveau_enlever(niveau_chercher(t)); break;
        case 1: niveau_effacer(m * grille.divisions, (m + 1) * grille.divisions); break;
        case 2: niveau_miroir(m); break;
        case 3: niveau_copier(m); niveau_coller(hasard(12)); break;
        case 4: niveau_joueur.figures[m] = hasard(N_FIGURES) + 1; break;
        default:
            for (int k = 0; k < 6; k++) {
                int type = hasard(6), quand = m * grille.divisions + hasard(16) * 3;
                if (quand >= grille.mesures * grille.divisions || niveau_trouver(quand, type) >= 0 || !niveau_date_libre(quand, type))
                    continue;
                int i = niveau_poser(quand, type);
                posees += i >= 0;
                if (i >= 0 && !hasard(4)) {
                    niveau_joueur.notes[i].tenue = 3 * hasard(20);
                    niveau_ranger();
                }
                if (i >= 0 && !hasard(5))
                    niveau_fixer(i);
            }
        }
        if (!verifier())
            return;
        for (int i = 0; i < (int)niveau_joueur.n; i++) {
            float x, y, a;
            int o;
            niveau_place(i, &x, &y, &a, &o);
            if (x < 20 || x > 460 || y < 20 || y > 236)
                faute("note off the screen", (int)x, (int)y);
        }
        for (int k = hasard(10) ? 0 : hasard(20); k > 0 && n > 0; k--)
            if (niveau_annuler() && somme() != avant[--n])
                faute("undo not exact", tour, k);
        if (n > 3900)
            n = 0;
    }
    printf("PORTAGE: level, 4000 edits, %d notes placed, %d at the end\n", posees, (int)niveau_joueur.n);
}

// Notes added during playback: the others appear once each, those never
static void ecoute(void)
{
    s32 p[7], date;
    float vol;
    int vues = 0, ajoutees = 0, prevues = niveau_joueur.n;
    niveau_lecture(0);
    for (s32 t = 0; t < grille.debuts[grille.mesures]; t += SECONDE / 60) {
        while (niveau_suivante(t, p, &date, &vol))
            vues++;
        if (hasard(20))
            continue;
        int q = (int)(grille_temps(t) / 3 + 0.5f) * 3, type = hasard(6);
        if (q < grille.mesures * grille.divisions && niveau_trouver(q, type) < 0 && niveau_date_libre(q, type))
            ajoutees += niveau_poser(q, type) >= 0;
    }
    if (vues != prevues || prevues + ajoutees != (int)niveau_joueur.n)
        faute("reading during playback", vues, prevues);
    printf("PORTAGE: level, playback of %d notes, %d added meanwhile\n", vues, ajoutees);
}

// Buttons added to the notes of a copied level, their position being chosen for them: none covers another
static void accords(void)
{
    int ajoutees = 0;
    for (int i = 0; i < (int)niveau_joueur.n && niveau_joueur.n < NIVEAU_NOTES - 3; i++) {
        int t = niveau_joueur.notes[i].temps, fin = i;
        for (int k = 0, type; k < 2; k++)
            if (niveau_trouver(t, type = hasard(6)) < 0)
                ajoutees += niveau_poser(t, type) >= 0;
        while (fin + 1 < (int)niveau_joueur.n && niveau_joueur.notes[fin + 1].temps == t)
            fin++;
        for (int a = i; a < fin; a++)
            for (int b = a + 1; b <= fin; b++)
                if (abs(niveau_joueur.notes[a].x - niveau_joueur.notes[b].x) < 400 && abs(niveau_joueur.notes[a].y - niveau_joueur.notes[b].y) < 400)
                    faute("two notes of a chord at the same place", t, fin - i + 1);
        i = fin;
    }
    printf("PORTAGE: level, chords: %d buttons added\n", ajoutees);
}

static void attendre_carte(void)
{
    while (sauvegarde_occupee()) {
        graph_wait_vsync();
        sauvegarde_image();
    }
}

static void carte(void)
{
    sauvegarde_init();
    if (sauvegarde_carte() != CARTE_PRETE) {
        printf("PORTAGE: level, card not ready (state %d): card test not done\n", sauvegarde_carte());
        return;
    }
    niveau_vider(5);
    for (int i = 0; i < 1300; i++)
        niveau_poser(hasard(grille.mesures * grille.divisions / 3) * 3, hasard(6));
    for (int tour = 0; tour < 3; tour++) {  // one copy, then the other, then the first
        niveau_joueur.etoiles = tour + 1;
        sauvegarde_niveau_ecrire();
        attendre_carte();  // its sequence number changes once written
        u32 s = somme();
        niveau_vider(7);
        niveau_poser(12 + tour, 0);
        sauvegarde_niveau_ecrire();  // another level takes the place kept in memory: the first one is read back from the card
        memset(&niveau_joueur, 0x55, sizeof niveau_joueur);
        if (!sauvegarde_niveau_lire(5) || somme() != s)
            faute("read back different", tour, niveau_joueur.n);
        if (!sauvegarde_niveau_lire(7) || niveau_joueur.n != 1 || niveau_joueur.notes[0].temps != 12 + tour)
            faute("other level read back different", tour, niveau_joueur.n);
        sauvegarde_niveau_lire(5);
    }
    int notes = niveau_joueur.n;
    sauvegarde_niveau_effacer(5);
    sauvegarde_niveau_effacer(7);
    attendre_carte();
    if (sauvegarde_niveau_existe(5) || sauvegarde_niveau_existe(7) || sauvegarde_niveau_lire(5))
        faute("deleted level still there", 0, 0);
    printf("PORTAGE: level, card %d, %d notes written and read back three times, then deleted\n", sauvegarde_carte(), notes);
}

void essai_niveau(int avec_carte)
{
    for (int k = 1; k <= PERSO + N_PERSO; k = k == N_CHANSONS ? PERSO + 1 : k + 1) {
        char nom[20];
        int total = 0, pire = 0;
        secours_vivant();  // no picture during this check, which is long from the disc
        sprintf(nom, k > PERSO ? "per%02d.pak" : "ch%02d.pak", k > PERSO ? k - PERSO : k);
        if (k > PERSO && menu_chanson(k)->numero != k)
            continue;       // no such song on this disc
        if (!paquet_charger(PAQUET_CHANSON, nom) || !grille_charger()) {
            faute("song or grid missing", k, 0);
            continue;
        }
        copies(k, &total, &pire);
        printf("PORTAGE: level, song %d, %d bars of %d beats at %d, flight %d ms, %d notes copied, largest gap %d us\n", k, grille.mesures, grille.temps, grille.tempo,
               (int)(grille.vol * 1000), total, pire * 10);
        if (k == 5) {
            accords();
            operations();
            ecoute();
            if (avec_carte)
                carte();
        }
        paquet_liberer(PAQUET_CHANSON);
    }
    printf("PORTAGE: level, %d failures\n", fautes);
}
