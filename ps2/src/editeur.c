// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "editeur.h"
#include "camera.h"
#include "fenetre.h"
#include "jeu.h"
#include "niveau.h"
#include "notes.h"
#include "options.h"
#include "partie.h"
#include "pv.h"
#include "sauvegarde.h"
#include "son.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// ---- screen measurements, in the 480 x 272 frame (the HAUT and BAS areas touch the edges) ----
#define X_VOIES 24
#define X_TETE 110           // the playhead does not move: the chart scrolls
#define PAS_X 4.75f          // per twelfth of a beat
#define AIDE 17
#define CARTE 9
#define NUMEROS 11
enum { S_BARRE = 6, S_MARQUE, S_HALO, S_POINT };  // after the six buttons

// text colors: the font is white, 0x80 leaves it as is
#define JAUNE 0x80307880u
#define ROUGE 0x80383880u
#define GRIS 0x80606060u

enum { F_RIEN, F_MENU, F_MESURE, F_NIVEAU, F_NOUVEAU, F_QUITTER };
enum { M_ICI, M_TOUT, M_MESURE, M_NIVEAU, M_GRILLE, M_ANNULER, M_SAUVER, M_QUITTER, N_MENU };
enum { B_COPIER, B_COLLER, B_REPETER, B_MIROIR, B_EFFACER, B_CHEMIN, N_BARRE };

static const u16 BOUTON[6] = {PAD_TRIANGLE, PAD_CIRCLE, PAD_CROSS, PAD_SQUARE, PAD_L2, PAD_R2};
static const u32 TEINTES[6] = {0x60B030, 0x5030D8, 0xD88830, 0xB850D0, 0x20A8F0, 0x20A8F0};  // blue, green, red
static const struct { u8 pas; char nom[6]; } GRILLES[5] = {{12, "1/4"}, {6, "1/8"}, {4, "1/12"}, {3, "1/16"}, {2, "1/24"}};
static const char *const DEPARTS[4] = {"Empty level", "Copy of Easy", "Copy of Normal", "Copy of Hard"};
static const char *const MESURE[N_BARRE] = {"Copy", "Paste here", "Repeat the previous bar", "Mirror", "Clear", "Automatic path"};
static const char *const QUITTER[3] = {"Save and quit", "Quit without saving", "Stay"};

int editeur_recalage;                  // tests: duration of the last one, in ms
static Planche signes;
static int curseur, finesse;           // chosen time, in twelfths of a beat; line of GRILLES
static float affiche, elan;            // time under the playhead; scrolling with the stick
static int ecoute, session;            // the music is playing; notes have been added since
static int change;                     // since the last save
static u32 notees;                     // checksum of the notes of the last save, and their best score
static Record record;
static int recalage;                   // frames before the clip catches up with the cursor, 0: it is there
static int tenue_x, tenue_y, tenue_m, stick, images;
static struct { int temps, neuve, touchee; s32 depuis; } doigts[6];  // temps -1: this button does nothing
static int fenetre;
static Choix choix;
static const char *lignes[N_MENU];
static char texte_grille[24], texte_etoiles[32];
static const char *niveau_lignes[5] = {texte_etoiles, "Start again: Easy", "Start again: Normal", "Start again: Hard", "Erase everything"};
static float depart;
static const char *message;            // at the top right, for a few seconds
static int message_fin;
static int figure_en_cours;            // bar whose paths are being cycled through, -1: none; a single snapshot for the whole series
static int sauve;                      // 1: the memory card is being written; 2: and we quit afterwards

int editeur_charger(void) { return planche_charger(&signes, "editeur.pln"); }
float editeur_depart(void) { return depart; }

static int fin_chanson(void) { return grille.fin; }
static int mesures(void) { return (grille.fin - 1) / grille.divisions + 1; }
static int pas(void) { return GRILLES[finesse].pas; }
static void dire(const char *t) { message = t, message_fin = images + 150; }

static u32 somme(void)  // the notes, without their position: a best score stays valid as long as they do not change
{
    u32 s = niveau_joueur.n;
    for (u32 i = 0; i < niveau_joueur.n; i++)
        s = (s << 5 | s >> 27) + (niveau_joueur.notes[i].temps | niveau_joueur.notes[i].type << 16 | niveau_joueur.notes[i].tenue << 24);
    return s;
}

static void retenir(void)
{
    notees = somme();
    record = niveau_joueur.record;
}

static void aller(int t)
{
    t = t < 0 ? 0 : t >= fin_chanson() ? (fin_chanson() - 1) / pas() * pas() : t;
    if (t != curseur)
        recalage = 10;
    curseur = t;
}

static void ouvrir(int f, const char *const *l, int n, int largeur)
{
    fenetre = f;
    choix_debut(&choix, l, n, largeur);
}

static void importer(int k)  // 0 empty, otherwise easy, normal, hard
{
    char nom[24];
    Script s;
    int etoiles = niveau_joueur.etoiles;
    niveau_photo();
    niveau_joueur.n = 0;
    memset(niveau_joueur.figures, 0, sizeof niveau_joueur.figures);
    niveau_joueur.etoiles = etoiles;
    niveau_joueur.vol = 0;
    if (!k)
        return;
    sprintf(nom, "script%d.dsc", k - 1);
    if (script_charger(&s, nom))
        niveau_importer(&s);
}

static void recaler(void)  // the clip catches up with the cursor
{
    u32 c = cycles();
    partie_aller(grille_date(curseur), 0x7FFFFFFF);
    editeur_recalage = (cycles() - c) / 294912;
    recalage = 0;
}

void editeur_retour(void)  // the clip follows the cursor, and the robot hits the notes with their sound
{
    partie.edition = 2;
    partie.demonstration = 1;
    partie.muette = partie.spectacle = 0;
    ecoute = 0;
    recalage = 1;
}

void editeur_debut(int nouveau)
{
    curseur = grille.divisions;
    affiche = curseur;
    finesse = finesse ? finesse : 3;
    change = session = stick = sauve = 0;
    fenetre = F_RIEN;
    message = NULL;
    figure_en_cours = -1;
    for (int i = 0; i < 6; i++)
        doigts[i].temps = -1;
    editeur_retour();
    recaler();
    retenir();
    if (nouveau) {
        ouvrir(F_NOUVEAU, DEPARTS, 4, 200);
        choix_message(&choix, "Your own level!", "What do you want to start from?");
    }
}

// ---- listening, and recording what is pressed ----
static void lancer(void)
{
    s32 t = grille_date(curseur);
    partie.avance = jeu_essai.muet ? 0 : RETARD(options.retard_image);
    partie_aller(t > SECONDE / 2 ? t - SECONDE / 2 : 0, t);
    jeu_horloge(t - SECONDE / 2);
    if (!jeu_essai.muet) {
        partie_ouvrir_musique(t / (float)SECONDE);
        musique_depart(0.5f);
    }
    ecoute = 1;
    session = recalage = 0;
    figure_en_cours = -1;
    for (int i = 0; i < 6; i++)
        doigts[i].temps = -1;
}

static void arreter(void)
{
    if (!jeu_essai.muet)
        musique_fermer();
    ecoute = 0;
    for (int i = 0; i < 6; i++)
        doigts[i].temps = -1;
    curseur = -1;
    aller((int)(affiche / pas() + 0.5f) * pas());
}

// Longest duration of this note: it ends before the next one of the same button
static int tenue_max(int k)
{
    const NoteNiveau *n = &niveau_joueur.notes[k];
    int fin = fin_chanson();
    for (u32 j = k + 1; j < niveau_joueur.n; j++)
        if (niveau_joueur.notes[j].type == n->type) {
            fin = niveau_joueur.notes[j].temps;
            break;
        }
    fin -= n->temps + 1;
    return fin > 240 ? 240 : fin;
}

static int arrondi(float t) { return t < 0 ? 0 : (int)(t / pas() + 0.5f) * pas(); }

static void enregistrer(const Manette *m, s32 t)
{
    float ici = grille_temps(t);
    for (int i = 0; i < 6; i++) {
        if (m->appuis & BOUTON[i]) {
            int q = arrondi(ici), k, serre = !niveau_date_libre(q, i);  // this button has just been released: its held note ends right there
            doigts[i].temps = -1;
            if (q >= fin_chanson() || niveau_trouver(q, i) >= 0 || !niveau_date_libre(q + 1, i))
                continue;
            if (!session++)
                niveau_photo();
            k = niveau_poser(q, i);
            if (k < 0)
                continue;
            if (serre)
                niveau_ranger();
            float x, y, a;
            int o;
            niveau_place(k, &x, &y, &a, &o);
            notes_effet(COOL, x, y, t);
            bruit_jouer(i >= GLISSE_G ? BRUIT_GLISSE : BRUIT_CLIC);
            doigts[i].temps = q;
            doigts[i].depuis = t;
            change = 1;
        } else if (doigts[i].temps >= 0) {
            int k = niveau_trouver(doigts[i].temps, i), d = arrondi(ici) - doigts[i].temps;
            if (k >= 0 && t - doigts[i].depuis > SECONDE * 3 / 10 && d > 0) {  // kept pressed: a held note
                int max = tenue_max(k);
                niveau_joueur.notes[k].tenue = d > max ? max / pas() * pas() : d;
            }
            if (!(m->boutons & BOUTON[i]))
                doigts[i].temps = -1;
        }
    }
}

// ---- writing step by step ----
static int presses(void)
{
    int n = 0;
    for (int i = 0; i < 6; i++)
        n += doigts[i].temps >= 0;
    return n;
}

static void allonger(int sens)
{
    for (int i = 0; i < 6; i++) {
        int k = doigts[i].temps < 0 ? -1 : niveau_trouver(doigts[i].temps, i);
        if (k < 0)
            continue;
        if (!doigts[i].touchee && !doigts[i].neuve)
            niveau_photo();
        doigts[i].touchee = 1;
        int t = niveau_joueur.notes[k].tenue + sens * pas();
        if (t >= 0 && t <= tenue_max(k))
            niveau_joueur.notes[k].tenue = t;
        change = 1;
    }
}

static void ecrire(const Manette *m)
{
    for (int i = 0; i < 6; i++) {
        if (m->appuis & BOUTON[i]) {
            doigts[i].temps = curseur;
            doigts[i].touchee = 0;
            doigts[i].neuve = niveau_trouver(curseur, i) < 0;
            if (!doigts[i].neuve)
                continue;
            if (!niveau_date_libre(curseur, i)) {
                doigts[i].temps = -1;
                bruit_jouer(BRUIT_RETOUR);
                continue;
            }
            niveau_photo();
            if (niveau_poser(curseur, i) < 0) {
                doigts[i].temps = -1;
                dire("The level is full");
            }
            bruit_jouer(i >= GLISSE_G ? BRUIT_GLISSE : BRUIT_CLIC);
            change = 1;
        } else if (doigts[i].temps >= 0 && !(m->boutons & BOUTON[i])) {
            if (!doigts[i].neuve && !doigts[i].touchee) {  // simple press on a note: it is removed
                niveau_photo();
                niveau_enlever(niveau_trouver(doigts[i].temps, i));
                bruit_jouer(BRUIT_RETOUR);
                change = 1;
            }
            doigts[i].temps = -1;
        }
    }
    int x = manette_repete(m, &tenue_x, PAD_LEFT, PAD_RIGHT), y = manette_repete(m, &tenue_y, PAD_UP, PAD_DOWN), b = manette_repete(m, &tenue_m, PAD_L1, PAD_R1);
    int mesure = curseur / grille.divisions;
    if (x && presses())
        allonger(x);
    else if (x)
        aller((x > 0 ? curseur / pas() + 1 : (curseur + pas() - 1) / pas() - 1) * pas());
    if (b)
        aller((b > 0 ? mesure + 1 : curseur % grille.divisions ? mesure : mesure - 1) * grille.divisions);
    if (m->appuis & ~(PAD_UP | PAD_DOWN) || m->gx || m->gy)
        figure_en_cours = -1;
    if (y) {
        if (figure_en_cours != mesure)
            niveau_photo();
        figure_en_cours = mesure;
        niveau_joueur.figures[mesure] = (niveau_figure(mesure) + y + N_FIGURES) % N_FIGURES + 1;
        for (u32 i = niveau_chercher(mesure * grille.divisions); i < niveau_joueur.n && niveau_joueur.notes[i].temps < (mesure + 1) * grille.divisions; i++)
            niveau_joueur.notes[i].x = 0;
        change = 1;
    }
    elan = m->dx ? elan + m->dx * m->dx * m->dx * 5 : 0;  // the right stick scrolls
    if (elan >= pas() || elan <= -pas()) {
        int n = (int)(elan / pas()) * pas();
        aller(curseur + n);
        elan -= n;
    }
    int i = niveau_chercher(curseur);
    if ((m->gx || m->gy) && i < (int)niveau_joueur.n && niveau_joueur.notes[i].temps == curseur) {  // the left stick moves the note
        if (!stick)
            niveau_photo();
        int dx = (int)(m->gx * 30), dy = (int)(m->gy * 30);
        for (int k = i; k < (int)niveau_joueur.n && niveau_joueur.notes[k].temps == curseur; k++) {
            niveau_fixer(k);
            const NoteNiveau *n = &niveau_joueur.notes[k];  // a chord stops as a whole at the edge of the screen
            dx = n->x + dx < 240 ? 240 - n->x : n->x + dx > 4560 ? 4560 - n->x : dx;
            dy = n->y + dy < 280 ? 280 - n->y : n->y + dy > 2280 ? 2280 - n->y : dy;
        }
        for (; i < (int)niveau_joueur.n && niveau_joueur.notes[i].temps == curseur; i++) {
            niveau_joueur.notes[i].x += dx;
            niveau_joueur.notes[i].y += dy;
        }
        change = 1;
    }
    stick = m->gx || m->gy;
}

// ---- menus ----
static void ouvrir_menu(void)
{
    static const char *const FIXES[N_MENU] = {"Test from here", "Test the whole song", "This bar...", "The level...", texte_grille, "Undo", "Save", "Quit"};
    memcpy(lignes, FIXES, sizeof lignes);
    sprintf(texte_grille, "Grid: %s", GRILLES[finesse].nom);
    figure_en_cours = -1;
    ouvrir(F_MENU, lignes, N_MENU, 210);
}

static int sauver(int quitter)
{
    niveau_joueur.record = somme() == notees ? record : (Record){0};
    sauvegarde_niveau_ecrire();
    sauve = 1 + quitter;
    return EDITEUR_RIEN;
}

static int sauver_suite(void)
{
    static const char *const ETATS[] = {[CARTE_PRETE] = "Saved!", [CARTE_ABSENTE] = "No memory card!", [CARTE_VIERGE] = "Card not formatted!", [CARTE_PLEINE] = "Memory card full!",
                                        [CARTE_ERREUR] = "Saving failed!"};
    if (sauvegarde_occupee())
        return EDITEUR_RIEN;
    int e = sauvegarde_carte(), quitter = sauve == 2;       // once it is over: before, it is still the state left by another save
    sauve = 0;
    dire(ETATS[e]);
    bruit_jouer(e == CARTE_PRETE ? BRUIT_BON_RANG : BRUIT_RETOUR);
    if (e == CARTE_PRETE) {
        change = 0;
        retenir();
    }
    return quitter && e == CARTE_PRETE ? EDITEUR_QUITTER : EDITEUR_RIEN;
}

static int choisir(int r)
{
    int mesure = curseur / grille.divisions, f = fenetre;
    fenetre = F_RIEN;
    if (f == F_NOUVEAU) {
        importer(r > 0 ? r : 0);
        change = r > 0;
    } else if (r < 0)
        return EDITEUR_RIEN;
    else if (f == F_MENU) {
        if (r == M_ICI || r == M_TOUT) {
            depart = r == M_TOUT ? 0 : grille_date(curseur) / (float)SECONDE;
            return EDITEUR_ESSAI;
        } else if (r == M_MESURE)
            ouvrir(F_MESURE, MESURE, N_BARRE, 250);
        else if (r == M_NIVEAU) {
            sprintf(texte_etoiles, "Stars: %d", niveau_joueur.etoiles);
            ouvrir(F_NIVEAU, niveau_lignes, 5, 210);
        } else if (r == M_GRILLE) {
            finesse = (finesse + 1) % 5;
            ouvrir_menu();
            choix.choix = M_GRILLE;
            choix.ouverture = 1;
            aller(curseur / pas() * pas());
        } else if (r == M_ANNULER) {
            if (niveau_annuler())
                change = 1;
            else
                dire("Nothing to undo");
        } else if (r == M_SAUVER)
            return sauver(0);
        else if (r == M_QUITTER) {
            if (!change)
                return EDITEUR_QUITTER;
            ouvrir(F_QUITTER, QUITTER, 3, 210);
        }
    } else if (f == F_MESURE) {
        if (r == B_COPIER) {
            niveau_copier(mesure);
            dire("Bar copied");
            return EDITEUR_RIEN;
        }
        if (r == B_COLLER && !niveau_copiee()) {
            dire("Copy a bar first");
            return EDITEUR_RIEN;
        }
        niveau_photo();
        if (r == B_REPETER && mesure) {
            niveau_copier(mesure - 1);
            niveau_coller(mesure);
        } else if (r == B_COLLER)
            niveau_coller(mesure);
        else if (r == B_MIROIR)
            niveau_miroir(mesure);
        else if (r == B_EFFACER)
            niveau_effacer(mesure * grille.divisions, (mesure + 1) * grille.divisions);
        else if (r == B_CHEMIN) {
            niveau_joueur.figures[mesure] = 0;
            for (u32 i = niveau_chercher(mesure * grille.divisions); i < niveau_joueur.n && niveau_joueur.notes[i].temps < (mesure + 1) * grille.divisions; i++)
                niveau_joueur.notes[i].x = 0;
        }
        change = 1;
    } else if (f == F_NIVEAU) {
        if (!r) {
            niveau_joueur.etoiles = niveau_joueur.etoiles % 7 + 1;
            sprintf(texte_etoiles, "Stars: %d", niveau_joueur.etoiles);
            ouvrir(F_NIVEAU, niveau_lignes, 5, 210);
            choix.ouverture = 1;
        } else
            importer(r % 4);
        change = 1;
    } else if (f == F_QUITTER) {
        if (r == 0)
            return sauver(1);
        if (r == 1)
            return EDITEUR_QUITTER;
    }
    return EDITEUR_RIEN;
}

int editeur_avancer(const Manette *m)
{
    images++;
    if (sauve)
        return sauver_suite();
    if (fenetre) {
        int r = choix_avancer(&choix, m);
        return r != -1 ? choisir(r) : EDITEUR_RIEN;
    }
    if (ecoute) {
        s32 t = jeu_temps();
        partie_avancer(t, 0, 0);
        enregistrer(m, t - partie.avance);  // the time being heard
        affiche = grille_temps(t);
        if (partie.finie || affiche >= fin_chanson() || m->appuis & (PAD_START | PAD_SELECT))
            arreter();
        return EDITEUR_RIEN;
    }
    if (m->appuis & PAD_START && !presses())
        lancer();
    else if (m->appuis & PAD_SELECT && !presses())
        ouvrir_menu();
    else
        ecrire(m);
    affiche += (curseur - affiche) * 0.35f;
    if (fabsf(curseur - affiche) < 0.05f)
        affiche = curseur;
    if (recalage && !--recalage)  // once it stops
        recaler();
    return EDITEUR_RIEN;
}

// ---- drawing ----
static float voie(void) { return ecran_aspect < 1.5f ? 16 : 11.5f; }
static float y_voies(void) { return 272 - AIDE - 3 - 6 * voie(); }

static void ecrit(float x, float y, float echelle, u32 couleur, int zone, const char *texte)
{
    plan_texte(&fen_police, x + 1, y + 1, echelle, 0x80000000, zone, texte);
    plan_texte(&fen_police, x, y, echelle, couleur, zone, texte);
}

static void partition(void)
{
    float haut = y_voies(), v = voie(), bas = haut + 6 * v, gauche = affiche - (X_TETE - X_VOIES) / PAS_X, droite = affiche + (480 - X_TETE) / PAS_X;
    char s[32];
    plan_rectangle(0, haut - NUMEROS - CARTE - 4, 480, 400, 0x78180C08, EN_BAS);
    for (int i = 0; i < 6; i++)
        plan_rectangle(X_VOIES, haut + v * i, 480 - X_VOIES, v - 1, i & 1 ? 0x50402818 : 0x50301C10, EN_BAS);
    // the music: bass in purple, the rest in light blue
    int de = gauche < 0 ? 0 : (int)(gauche / 3), fin = fin_chanson() / 3;
    for (int p = de; p < fin && p * 3 < droite; p++) {
        float x = X_TETE + (p * 3 - affiche) * PAS_X, l = 3 * PAS_X;
        float b = (grille.forces[p] >> 4) * v * 6 / 16, h = (grille.forces[p] & 15) * v * 6 / 16;
        if (x + l < X_VOIES)
            continue;
        float x0 = x < X_VOIES ? X_VOIES : x;
        plan_rectangle(x0, bas - b, x + l * 0.5f - x0, b, 0x30E04890, EN_BAS);
        plan_rectangle(x + l * 0.5f < X_VOIES ? X_VOIES : x + l * 0.5f, bas - h, l * 0.5f - 1, h, 0x28E0B040, EN_BAS);
    }
    // the beats and the bars
    for (int d = (gauche < 0 ? 0 : (int)(gauche / 3) + 1) * 3; d <= fin_chanson() && d < droite; d += 3) {
        float x = X_TETE + (d - affiche) * PAS_X;
        int mesure = d % grille.divisions == 0, temps = d % DIVISIONS == 0;
        plan_rectangle(x - 0.5f, haut - (mesure ? 9 : 0), mesure ? 1.5f : 0.75f, 6 * v + (mesure ? 8 : -1), mesure ? 0x60FFFFFF : temps ? 0x40FFFFFF : 0x18FFFFFF, EN_BAS);
        if (mesure && d < fin_chanson()) {
            sprintf(s, "%d", d / grille.divisions + 1);
            ecrit(x + 4, haut - NUMEROS, 0.75f, GRIS, EN_BAS, s);
        }
    }
    if (!ecoute)
        plan_rectangle(X_TETE, haut, pas() * PAS_X, 6 * v - 1, 0x1CFFFFFF, EN_BAS);
    // the notes
    float taille = v / 22;
    for (u32 i = niveau_chercher((int)gauche - 260 < 0 ? 0 : (int)gauche - 260); i < niveau_joueur.n && niveau_joueur.notes[i].temps < droite + 4; i++) {
        const NoteNiveau *n = &niveau_joueur.notes[i];
        float x = X_TETE + (n->temps - affiche) * PAS_X, y = haut + v * (n->type + 0.5f), fin_x = x + n->tenue * PAS_X;
        if (n->tenue && fin_x > X_VOIES)
            plan_boite(&signes, S_BARRE, x < X_VOIES ? X_VOIES : x, y - 0.27f * v, (fin_x > 480 ? 480 : fin_x) - (x < X_VOIES ? X_VOIES : x), 0.54f * v,
                       0x80000000 | (TEINTES[n->type] >> 1 & 0x7F7F7F), EN_BAS);
        if (x > X_VOIES - 4)
            plan_image(&signes, n->type, x, y, taille * (ecoute && fabsf(n->temps - affiche) < 1.5f ? 1.35f : 1), BLANC, EN_BAS);
    }
    plan_rectangle(0, haut, X_VOIES, 6 * v - 1, 0x80281408, EN_BAS);
    for (int i = 0; i < 6; i++)
        plan_image(&signes, i, X_VOIES / 2, haut + v * (i + 0.5f), taille, BLANC, EN_BAS);
    u32 tete = ecoute ? 0x805050FF : 0x80F0FF78;
    plan_rectangle(X_TETE - 0.75f, haut - 2, 1.5f, 6 * v + 2, tete, EN_BAS);
    plan_image(&signes, S_MARQUE, X_TETE, haut - 5, 0.8f, ecoute ? 0x804040A0 : BLANC, EN_BAS);
}

static void carte(void)  // the whole song: one column per bar
{
    float y = y_voies() - NUMEROS - CARTE - 1, l = 464.0f / mesures();
    static u8 combien[MESURES_MAX];
    memset(combien, 0, sizeof combien);
    for (u32 i = 0; i < niveau_joueur.n; i++)
        combien[niveau_joueur.notes[i].temps / grille.divisions % MESURES_MAX]++;
    plan_rectangle(8, y, 464, CARTE, 0x60302010, EN_BAS);
    for (int i = 0; i < mesures(); i++) {
        float h = combien[i] > 12 ? 1 : combien[i] / 12.0f;
        if (combien[i])
            plan_rectangle(8 + l * i, y + CARTE * (1 - h) * 0.8f, l > 2 ? l - 0.75f : l, CARTE * (0.2f + 0.8f * h), h > 0.7f ? 0x806040E0 : h > 0.35f ? 0x8080B040 : 0x80B09030, EN_BAS);
    }
    plan_rectangle(8 + l * affiche / grille.divisions - 0.75f, y - 2, 1.5f, CARTE + 4, 0x80FFFFFF, EN_BAS);
}

static void aide(void)
{
    static const struct { const char *touches, *effet; u8 signes; } AIDES[2][6] = {
        {{NULL, "Note", 15}, {"L2 R2", "Slide", 0}, {"L1 R1", "Bar", 0}, {"Up Down", "Path", 0}, {"START", "Play + record", 0}, {"SELECT", "Menu", 0}},
        {{NULL, "Add notes with the music", 15}, {"L2 R2", "Slides", 0}, {"START", "Stop", 0}}};
    float x = 8, y = 272 - AIDE + 2;
    for (int i = 0; i < 6 && AIDES[ecoute][i].effet; i++) {
        for (int k = 0; k < 4; k++)
            if (AIDES[ecoute][i].signes >> k & 1) {
                plan_image(&signes, k, x + 5, y + 6, 0.5f, BLANC, EN_BAS);
                x += 11;
            }
        if (AIDES[ecoute][i].touches) {
            ecrit(x, y, 0.75f, JAUNE, EN_BAS, AIDES[ecoute][i].touches);
            x += plan_largeur(&fen_police, AIDES[ecoute][i].touches) * 0.75f;
        }
        ecrit(x + 4, y, 0.75f, BLANC, EN_BAS, AIDES[ecoute][i].effet);
        x += 4 + plan_largeur(&fen_police, AIDES[ecoute][i].effet) * 0.75f + 11;
    }
}

static void infos(float x)
{
    enum { N_CONSEILS = 6 };
    static const char *const CONSEILS[N_CONSEILS] = {"Press again to remove a note.", "Hold a button + Right: long note.", "Left stick: moves the note.",
                                                     "Right stick: scrolls fast.", "While it plays, tap to add notes.", "SELECT: copy, mirror, undo..."};
    float ou = affiche < 0 ? 0 : affiche, t = grille_date(ou) / (float)SECONDE, total = grille_date(fin_chanson()) / (float)SECONDE;
    int mesure = (int)(ou + 0.01f) / grille.divisions, temps = ((int)(ou + 0.01f) - mesure * grille.divisions) / DIVISIONS, ici = 0;
    float pas_y = ecran_aspect < 1.5f ? 19 : 16, y = 7;
    const char *titre = partie_titre();
    char s[64];
    for (u32 i = niveau_chercher(mesure * grille.divisions); i < niveau_joueur.n && niveau_joueur.notes[i].temps < (mesure + 1) * grille.divisions; i++)
        ici++;
    float l = plan_largeur(&fen_police, titre), place = 472 - x;
    ecrit(x, y, l > place ? place / l : 1, BLANC, EN_HAUT, titre);
    y += pas_y;
    int n = sprintf(s, "BPM %d  ", grille.tempo);
    for (int i = 0; i < 5 || i < niveau_joueur.etoiles; i++)
        s[n++] = i < niveau_joueur.etoiles ? (char)129 : (char)128;
    s[n] = 0;
    ecrit(x, y, 0.85f, JAUNE, EN_HAUT, s);
    y += pas_y * 1.2f;
    sprintf(s, "Bar %d/%d  beat %d", mesure + 1, mesures(), temps + 1);
    ecrit(x, y, 1, BLANC, EN_HAUT, s);
    y += pas_y;
    sprintf(s, "%d:%02d.%d / %d:%02d", (int)t / 60, (int)t % 60, (int)(t * 10) % 10, (int)total / 60, (int)total % 60);
    ecrit(x, y, 0.85f, BLANC, EN_HAUT, s);
    y += pas_y;
    sprintf(s, "%u notes, %d in this bar", (unsigned)niveau_joueur.n, ici);
    ecrit(x, y, 0.85f, BLANC, EN_HAUT, s);
    y += pas_y;
    n = sprintf(s, "Path: ");
    niveau_figure_nom(s + n, niveau_figure(mesure));
    ecrit(x, y, 0.85f, niveau_joueur.figures[mesure] ? BLANC : GRIS, EN_HAUT, s);
    y += pas_y;
    sprintf(s, "Grid: %s", GRILLES[finesse].nom);
    ecrit(x, y, 0.85f, BLANC, EN_HAUT, s);
    y += pas_y * 1.2f;
    if (ecoute) {
        if (images / 20 & 1)
            plan_image(&signes, S_POINT, x + 5, y + 7, 1.6f, 0x802020FF, EN_HAUT);
        ecrit(x + 14, y, 1, ROUGE, EN_HAUT, "REC");
    } else if (message && images < message_fin)
        ecrit(x, y, 1, JAUNE, EN_HAUT, message);
    else
        ecrit(x, y, 0.75f, GRIS, EN_HAUT, CONSEILS[images / 300 % N_CONSEILS]);
}

// The notes of the cursor's bar, where they appear during play
static int poses(NotePosee *l, int max)
{
    int d = curseur / grille.divisions * grille.divisions, n = 0;
    for (u32 i = niveau_chercher(d); i < niveau_joueur.n && niveau_joueur.notes[i].temps < d + grille.divisions && n < max; i++, n++) {
        float a;
        int o;
        niveau_place(i, &l[n].x, &l[n].y, &a, &o);
        l[n].type = niveau_joueur.notes[i].type;
        l[n].temps = niveau_joueur.notes[i].temps;
        l[n].tenue = niveau_joueur.notes[i].tenue;
    }
    return n;
}

static void dessiner_poses(const NotePosee *l, int n, float part)
{
    float bande = (480 / ecran_aspect - 272) / 2, bat = 0.5f + 0.5f * sinf(images / 60.0f * 7);
    for (int tour = 0; tour < 2; tour++)  // the first one of the bar on top of the next ones, and those of the cursor on top of everything
        for (int i = n - 1; i >= 0; i--) {
            int choisie = l[i].temps == curseur;
            float x = 8 + part * l[i].x, y = 4 + part * (l[i].y + bande);
            if (choisie != tour)
                continue;
            if (choisie || l[i].tenue)
                plan_image(&signes, S_HALO, x, y, choisie ? 0.68f + 0.06f * bat : 0.5f,
                           choisie ? opacite(0.6f + 0.4f * bat) : 0x60000000 | (TEINTES[l[i].type] >> 1 & 0x7F7F7F), EN_HAUT);
            plan_image(&signes, l[i].type, x, y, choisie ? 0.66f : 0.5f, choisie ? BLANC : opacite(0.85f), EN_HAUT);
        }
}

void editeur_dessiner(Chaine *c)
{
    plan_debut(c);
    // the clip window: the whole screen reduced, between the edge and the chart
    float haut = plan_y(4, EN_HAUT), part = (plan_y(y_voies() - NUMEROS - CARTE - 8, EN_BAS) - haut) / HAUTEUR, l = 480 * part, h = l / ecran_aspect;
    plan_degrade(0, 480, 0x80301008, 0x80503010);
    plan_rectangle(6.5f, 2.5f, l + 3, h + 3, 0x80B09040, EN_HAUT);
    plan_rectangle(8, 4, l, h, 0x80000000, EN_HAUT);
    plan_fin();
    aff_vue(c, part, plan_x(8) + part * LARGEUR / 2, haut + part * HAUTEUR / 2);
    partie_vue(c, ecoute);
    NotePosee posees[64];
    int n = ecoute ? 0 : poses(posees, 64);
    if (n)
        notes_chemin(c, posees, n);
    aff_vue(c, 1, LARGEUR / 2, HAUTEUR / 2);
    plan_debut(c);
    dessiner_poses(posees, n, part);
    infos(l + 18);
    partition();
    carte();
    aide();
    if (fenetre) {
        plan_voile(0x50000000);
        choix_dessiner(&choix);
    }
    plan_fin();
}
