// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
#include "partie.h"
#include "costume.h"
#include "fichiers.h"
#include "interface.h"
#include "niveau.h"
#include "notes.h"
#include "pv.h"
#include "records.h"
#include "scene.h"
#include "son.h"
#include "tables.h"
#include <stdio.h>
#include <string.h>

Partie partie;

static Script script;
static ChansonFichier *chanson;
static s32 maintenant;
static float vol;        // flight time of the notes, in seconds
static char musique[20];
static int ajoutee;      // a song from the perso folder

int partie_charger(int numero, int niveau, int costume)
{
    char nom[20];
    int perso = ajoutee = numero > PERSO;
    if (perso)
        numero -= PERSO;
    sprintf(nom, perso ? "per%02d.pak" : "ch%02d.pak", numero);
    if (!costume_installer(costume) || !paquet_charger(PAQUET_CHANSON, nom))
        return 0;
    sprintf(nom, "script%d.dsc", niveau);
    chanson = fichier_charger("chanson.dat", NULL);
    if (!chanson || memcmp(chanson->magie, "CHA1", 4) || !script_charger(&script, nom))
        return 0;
    if (perso) {
        const ClipFichier *clip = fichier_charger("clip.dat", NULL);
        if (!clip || memcmp(clip->magie, "CLP1", 4) || !pv_clip(clip, chanson))
            return 0;
    } else if (!pv_charger(chanson, numero))
        return 0;
    sprintf(musique, perso ? "per%02d.mus" : "bgm%02d.mus", numero);
    partie_debut();
    return 1;
}

void partie_liberer(void)
{
    aff_attendre();  // the frame in progress is still reading these files
    musique_fermer();
    pv_liberer();
    paquet_liberer(PAQUET_CHANSON);
}

void partie_ouvrir_musique(float debut)
{
    if (!musique_ouvrir(musique, debut))
        printf("ERROR: music %s missing\n", musique);
}

void partie_debut(void)
{
    Partie avant = partie;
    memset(&partie, 0, sizeof partie);
    partie.demonstration = avant.demonstration;
    partie.muette = avant.muette;
    partie.spectacle = avant.spectacle;
    partie.avance = avant.avance;
    partie.edition = avant.edition;
    partie.vie = tables->notes.vie_debut;
    maintenant = 0;
    vol = 60 / 120.0f * 4;
    script_debut(&script);
    pv_debut();
    notes_debut(ajoutee || partie.edition);
    niveau_lecture(0);
    interface_debut(DANS(chanson, chanson->titre, char), partie.spectacle);
    interface_vie(partie.vie, 0);
    if (partie.spectacle)
        interface_glisser(-SECONDE, 0, 0);
    else
        interface_glisser(0, tables->rythme.bandeaux[0], 1);
}

static void commande(int code, const s32 *p, s32 date)
{
    switch (code) {
    case CMD_MESURE:  // tempo, flight time (in quarter notes, minus one)
        if (p[0] > 0)
            vol = 60.0f / p[0] * (p[1] + 1);
        break;
    case CMD_NOTE:
        if (!partie.spectacle && !partie.edition)
            notes_ajouter(p, date, vol, partie.chance);
        break;
    case CMD_PAROLES:
        interface_paroles(p[0] > 0 && (u32)p[0] <= chanson->n_paroles ?
                          DANS(chanson, DANS(chanson, chanson->paroles, u32)[p[0] - 1], char) : NULL);
        break;
    case CMD_MODE:
        if (partie.spectacle)
            break;
        if (p[0] == 1 && !partie.chance) {
            partie.chance = 1;
            partie.chance_serie = partie.chance_points = partie.maxi_serie = 0;
            interface_chance(1, 0, date);
        } else if (p[0] == 3 && partie.chance) {
            partie.chance = 0;
            interface_chance(0, partie.chance_points, date);
        }
        break;
    case CMD_FIN_PV:
    case CMD_FIN:
        partie.finie = 1;
        break;
    default:
        pv_commande(code, p, date);
    }
}

static void compter(const Jugement *j, s32 t)
{
    const TablesNotes *k = &tables->notes;
    int bon = j->code <= FINE, n = ++partie.notes / 10;
    partie.compte[j->code]++;
    partie.maximum += k->points[COOL] + (n > k->dizaines ? k->dizaines : n) * k->par_dizaine + j->maximum;
    if (partie.chance) {
        partie.notes_chance++;
        partie.maxi_serie += partie.maxi_serie < k->chances;
        partie.maximum += partie.maxi_serie * k->par_chance;
    }
    partie.score += k->points[j->code];
    if (bon) {
        int palier = ++partie.combo / 10;
        if (partie.combo > partie.combo_max)
            partie.combo_max = partie.combo;
        partie.score += (palier > k->dizaines ? k->dizaines : palier) * k->par_dizaine;
    } else
        partie.combo = 0;
    if (partie.chance) {
        partie.chance_serie = bon ? partie.chance_serie + 1 : 0;
        if (partie.chance_serie > k->chances)
            partie.chance_serie = k->chances;
        int b = partie.chance_serie * k->par_chance;
        partie.score += b;
        partie.chance_points += b;
        interface_bonus(b, j->x, j->y, t);
    } else {
        partie.vie += k->vie[j->code];
        partie.vie = partie.vie > k->vie_max ? k->vie_max : partie.vie < 0 ? 0 : partie.vie;
        partie.perdue |= partie.vie < 1;
        interface_vie(partie.vie, t);
    }
    if (partie.combo >= k->combo_visible) {
        Lieu l = interface_combo(partie.combo, j->x, j->y, t);
        if (partie.combo % 10 == 0 || (tables->rythme.combo && partie.combo >= tables->rythme.combo))
            notes_effet(EFFET_COMBO, l.x - 16, l.y, t);
    }
    interface_jugement(j->code, t);
    interface_score(partie.score);
    if (j->code != WORST && (!partie.demonstration || partie.edition == 2) && !partie.muette)
        bruit_jouer(j->glisse && j->code < COOL_FAUX ? BRUIT_GLISSE : BRUIT_CLIC + chanson->clic);
    musique_voix(j->code == WORST ? 0 : 100);  // a lost note silences the voice
}

static void tenir(s32 t, u16 tenus)
{
    GainTenue g = notes_tenir(t, tenus);
    if (!g.points && !g.finies)
        return;
    partie.score += g.points;
    interface_score(partie.score);
    if (g.finies)
        interface_bonus(g.total, g.x, g.y, t);
    if (g.menees && (!partie.demonstration || partie.edition == 2) && !partie.muette)
        bruit_jouer(BRUIT_TENUE);
}

static void pas(s32 t, u16 appuis, u16 tenus)
{
    const s32 *p;
    int code;
    while ((code = script_suivante(&script, t, &p)) >= 0)
        commande(code, p, script.temps);
    s32 note[7], date;
    float v;
    while (partie.edition && niveau_suivante(t, note, &date, &v))
        notes_ajouter(note, date, v, partie.chance);
    t -= partie.avance;  // time being heard
    if (partie.demonstration) {
        appuis = notes_demonstration(t, partie.demonstration > 1);
        tenus = 0xFFFF;
    }
    Jugement j = notes_juger(t, appuis);
    if (j.code != AUCUN)
        compter(&j, t);
    tenir(t, tenus);
}

void partie_avancer(s32 t, u16 appuis, u16 tenus)
{
    const s32 PAS = SECONDE / 60, DEPART = SECONDE / 20;
    if (t < DEPART)
        t = DEPART;  // the first picture waits for the music; some scripts only set it up after 33 ms
    if (t < maintenant - SECONDE / 2)
        partie_debut();  // going back
    while (t - maintenant > PAS + PAS / 2)
        pas(maintenant += PAS, 0, tenus);
    if (t > maintenant)
        maintenant = t;
    pas(maintenant, appuis, tenus);
}

void partie_aller(s32 t, s32 notes)
{
    partie_debut();
    niveau_lecture(notes);
    partie_avancer(t, 0, 0);
}

int partie_rang(void)
{
    if (partie.vie < 1)
        return 0;
    if (partie.notes == partie.compte[COOL] + partie.compte[FINE])
        return 4;
    const TablesNotes *k = &tables->notes;
    float part = partie.maximum ? partie.score / (float)partie.maximum : 0;
    return part >= (partie.notes_chance >= k->notes_chance ? k->great_chance : k->great) ? 3 : part >= k->standard ? 2 : 1;
}

const char *partie_titre(void) { return DANS(chanson, chanson->titre, char); }

void partie_dessiner(Chaine *c)
{
    memset(&scene_mesures, 0, sizeof scene_mesures);
    pv_dessiner(c, maintenant);
    notes_dessiner(c, maintenant);
    interface_dessiner(c, maintenant);
}

void partie_vue(Chaine *c, int notes)
{
    memset(&scene_mesures, 0, sizeof scene_mesures);
    pv_dessiner(c, maintenant);
    if (notes)
        notes_dessiner(c, maintenant);
}

void partie_image(void)
{
    partie_dessiner(aff_debut(0, 0, 0));
    aff_fin();
}
