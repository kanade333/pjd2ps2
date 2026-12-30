// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "pv.h"
#include "camera.h"
#include "fichiers.h"
#include "miku.h"
#include "planche.h"
#include "scene.h"
#include "tables.h"
#include <stdio.h>
#include <string.h>

#define EFFETS_MAX 20
#define IMAGES_MAX 25
#define POIGNEES 8

static DanseFichier *danse_corps, *danse_tete;
static Scene decor, effets, micro, cameras[2], decor_fin;
static Planche images[IMAGES_MAX];  // illustrated songs: one stage = one image
static const EffetFichier *regles;
static int n_effets, main_micro, cadre, n_plans;
static const PlanFichier *plans;
static const ClipFichier *clip;     // NULL: a song of the game
static int edite;                   // it is that of a level of the PSP's editor: nothing of what we added to the others, everything as on the PSP
static Scene places[CLIP_DECORS];   // its 3D stages; the others are images
enum { DECORS_3D = 32, DECORS_ATTENTE = 91, NOS_DECORS = 1000 };  // those we draw ourselves are in the song's pack
// What Miku wears, in the added songs: one group per state. DOS: the same thing sorted for a camera behind her
static Scene ailes;
enum { A_OUVRE, A_REPOS, A_VOL, A_GENRES, AUREOLE_VIENT = 2 * A_GENRES, AUREOLE, LUEUR_OUVRE, LUEUR };

typedef struct { int numero; s32 debut; } Depuis;

static struct {
    Depuis decor, origine, mouvement;
    struct { int fichier, numero; s32 debut; } film;  // camera from a file, number 0 = none
    int film_commence;
    s32 film_debut;
    float oeil[3], cible[3];
    int miku, ombre, micro;
    float place[3], angle, hauteur;                   // of Miku; height of her shadow
    int rang;                                         // order of appearance
    struct { int actif, rang; s32 debut; float place[3]; } effets[EFFETS_MAX];
    int poignees[POIGNEES];                           // effect started under this number, -1: none yet, or start refused
    struct { int visible, rang; s32 debut; float duree; int vers; } images[IMAGES_MAX];
    // added songs: slot of the dance, its speed, its progress at the last speed change; path of the camera
    int place_danse;
    int cache;                                        // she is not shown to a camera too close to her
    float vitesse, avance;
    struct { int actif; s32 debut; float duree, de[9], vers[9]; } trajet;
    struct { int genre, suivant; s32 debut; float s; int ferme; } ailes;  // genre 0 = absent, otherwise 1 + A_OUVRE...
    struct { int visible; s32 debut; float s; } aureole;
    struct { s32 debut; float duree, de, vers; int suivre; } envol;
} etat;

int pv_uni;

int pv_init(void)
{
    return miku_init() && scene_charger(&decor_fin, "fin.scn");
}

// The costume, with a dance for the body and the one for the hair (its name depends on the hairstyle)
static int habiller(const char *danse, const char *cheveux, int numero)
{
    char nom[20];
    if (!miku_habiller() || !(danse_corps = danse_charger(danse)))
        return 0;
    danse_tete = NULL;
    if (miku_tete.f->coiffure != COURTS) {
        sprintf(nom, cheveux, (int)miku_tete.f->coiffure, numero);
        if (!(danse_tete = danse_charger(numero && !miku_tete.f->coiffure ? "tete.dan" : nom)))
            return 0;
    }
    return 1;
}

static void deshabiller(void)
{
    miku_deshabiller();
    fichier_liberer(danse_tete);
    fichier_liberer(danse_corps);  // those of the added songs are outside the pack
    danse_corps = danse_tete = NULL;
}

int pv_charger(const ChansonFichier *chanson, int numero)
{
    if (!habiller("corps.dan", "c%d_%02d.dan", numero))
        return 0;
    if (fichier_present("decor.scn", NULL))
        scene_charger(&decor, "decor.scn");
    for (int i = 0; i < IMAGES_MAX; i++) {
        char nom[20];
        sprintf(nom, "fond%02d.pln", i + 1);
        if (fichier_present(nom, NULL))
            planche_charger(&images[i], nom);
    }
    for (int i = 0; i < 2; i++)
        if (fichier_present(i ? "camera1.scn" : "camera0.scn", NULL))
            scene_charger(&cameras[i], i ? "camera1.scn" : "camera0.scn");
    if (fichier_present("effets.scn", NULL))
        scene_charger(&effets, "effets.scn");
    if (fichier_present("micro.scn", NULL))
        scene_charger(&micro, "micro.scn");
    regles = DANS(chanson, chanson->effets, EffetFichier);
    n_effets = chanson->n_effets < EFFETS_MAX ? chanson->n_effets : EFFETS_MAX;
    main_micro = chanson->micro < 0 ? -1 : chanson->micro ? danse_corps->main_g : danse_corps->main_d;
    cadre = chanson->cadre;
    n_plans = chanson->n_plans;
    plans = DANS(chanson, chanson->plans, const PlanFichier);
    pv_debut();
    return 1;
}

static int clip_decor(int place)
{
    char nom[20];
    int n = clip->decors[place];
    scene_liberer(&places[place]);
    planche_liberer(&images[place]);
    if (n < 0)
        return 1;
    if (n >= NOS_DECORS) {
        sprintf(nom, "mag%02d.scn", n - NOS_DECORS);
        return scene_charger(&places[place], nom);
    }
    if (n < DECORS_3D) {
        sprintf(nom, "dec%02d.scn", n);
        return scene_charger(&places[place], nom);
    }
    sprintf(nom, n < DECORS_ATTENTE ? "att%02d.pln" : "gal%03d.pln", n < DECORS_ATTENTE ? n - DECORS_3D : n - DECORS_ATTENTE);
    return planche_charger(&images[place], nom);
}

int pv_clip(const ClipFichier *c, const ChansonFichier *chanson, int psp)
{
    int ok = 1;
    if (!habiller("danses.dan", "danses%d.dan", 0))
        return 0;
    clip = c;
    edite = psp;
    scene_garder = !edite;      // our own sets were drawn without this limit of the PSP
    cadre = n_plans = 0;
    main_micro = -1;
    regles = DANS(chanson, chanson->effets, EffetFichier);
    n_effets = chanson->n_effets < EFFETS_MAX ? chanson->n_effets : EFFETS_MAX;
    if (n_effets)
        ok &= scene_charger(&effets, "effets.scn");
    if (fichier_present("ailes.scn", NULL))
        ok &= scene_charger(&ailes, "ailes.scn");
    for (int i = 0; i < CLIP_DECORS; i++)
        ok &= clip_decor(i);
    pv_debut();
    return ok;
}

void pv_liberer(void)
{
    scene_garder = edite = 0;
    clip = NULL;
    for (int i = 0; i < CLIP_DECORS; i++)
        scene_liberer(&places[i]);
    Scene *scenes[] = {&decor, &effets, &micro, &cameras[0], &cameras[1], &ailes};
    for (int i = 0; i < 6; i++)
        scene_liberer(scenes[i]);
    for (int i = 0; i < IMAGES_MAX; i++)
        planche_liberer(&images[i]);
    deshabiller();
}

void pv_debut(void)
{
    memset(&etat, 0, sizeof etat);
    memset(etat.poignees, -1, sizeof etat.poignees);  // as in the game: ending a number never used ends every effect (song 3)
    visage_debut(&miku_visage);
    etat.oeil[1] = 4;
    etat.oeil[2] = 14;
    etat.cible[1] = 4;
    etat.miku = etat.micro = 1;
    etat.vitesse = 1;
    etat.place_danse = edite ? -1 : 0;
    etat.cache = edite;
    etat.ombre = clip != NULL;
    etat.hauteur = tables->clip.ombre;
}

static float depuis(s32 date, s32 t) { return (t - date) / (float)SECONDE; }

static int effet_actif(int i, s32 t)
{
    return etat.effets[i].actif && !(regles[i].mode == EFFET_UNE_FOIS && depuis(etat.effets[i].debut, t) > regles[i].duree);
}

static void effet(const s32 *p, s32 date)
{
    int i = p[0] - 1, ok = i >= 0 && i < n_effets && !effet_actif(i, date);
    if (ok) {
        etat.effets[i].actif = 1;
        etat.effets[i].rang = ++etat.rang;
        etat.effets[i].debut = date;
        for (int k = 0; k < 3; k++)
            etat.effets[i].place[k] = p[1 + k] * 0.001f;
    }
    if (p[4] > 0 && p[4] <= POIGNEES)
        etat.poignees[p[4] - 1] = ok ? i + 1 : -1;
}

static void fondu(int i, float duree, int vers, s32 date)
{
    if ((u32)i >= IMAGES_MAX || !images[i].f)
        return;
    if (vers && !etat.images[i].visible) {
        etat.images[i].visible = 1;
        etat.images[i].rang = ++etat.rang;
    }
    etat.images[i].debut = date;
    etat.images[i].duree = duree;
    etat.images[i].vers = vers;
}

static float hauteur(s32 t)  // of Miku above the ground, when flying
{
    float d = etat.envol.duree, x = d > 0 ? depuis(etat.envol.debut, t) / d : 1;
    x = x < 0 ? 0 : x > 1 ? 1 : x * x * (3 - 2 * x);
    float h = etat.envol.de + (etat.envol.vers - etat.envol.de) * x;
    return h > 0 ? h + sinf(t * (6.2831853f / (5.2f * SECONDE))) * (h < 1 ? h : 1) * 0.12f : h;  // she floats
}

static float duree_ailes(int genre) { return (u32)genre < (ailes.f ? ailes.f->n_groupes : 0) ? ailes.groupes[genre].duree : 0; }

// Advances the wings up to t: once open they flap, and only change to another flapping motion at the end of a cycle
static void suivre_ailes(s32 t)
{
    float s = depuis(etat.ailes.debut, t), d;
    while (etat.ailes.genre && (d = duree_ailes(etat.ailes.genre - 1)) > 0 && s >= d) {
        if (etat.ailes.ferme) {
            etat.ailes.genre = 0;
            return;
        }
        s -= d;
        etat.ailes.debut += (s32)(d * SECONDE);
        etat.ailes.genre = etat.ailes.suivant;
    }
    etat.ailes.s = etat.ailes.ferme ? duree_ailes(A_OUVRE) - s : s;
}

static void commander_ailes(const s32 *p, s32 date)
{
    suivre_ailes(date);
    if (!p[0] || (p[0] == 1 && !etat.ailes.genre)) {
        etat.ailes.genre = p[0];
        etat.ailes.suivant = 1 + A_REPOS;
        etat.ailes.debut = date;
        etat.ailes.ferme = 0;
    } else if (p[0] == 1 || p[0] == 2)
        etat.ailes.suivant = p[0] == 1 ? 1 + A_REPOS : 1 + A_VOL;
    else if (p[0] == 3 && etat.ailes.genre && !etat.ailes.ferme) {
        etat.ailes.debut = etat.ailes.genre == 1 ? date - (s32)((duree_ailes(A_OUVRE) - etat.ailes.s) * SECONDE) : date;
        etat.ailes.genre = 1 + A_OUVRE;
        etat.ailes.ferme = 1;
    }
    if (p[1] >= 0 && p[1] != etat.aureole.visible) {
        etat.aureole.visible = p[1];
        etat.aureole.debut = date;
    }
}

void pv_commande(int code, const s32 *p, s32 date)
{
    if (visage_commande(&miku_visage, code, p, date))
        return;
    switch (code) {
    case CMD_AILES:
        commander_ailes(p, date);
        break;
    case CMD_ENVOL: {
        float h = hauteur(date);
        etat.envol.de = p[1] > 0 ? h : p[0] * 0.001f;
        etat.envol.vers = p[0] * 0.001f;
        etat.envol.duree = p[1] * 0.001f;
        etat.envol.suivre = p[2];
        etat.envol.debut = date;
        break;
    }
    case CMD_DECOR:
        if (pv_uni || p[0] == etat.decor.numero)
            break;
        etat.decor = (Depuis){p[0], date};
        for (int i = 0; edite && i < IMAGES_MAX; i++)  // a hard cut
            etat.images[i].visible = 0;
        if (p[0] > 0 && p[0] <= IMAGES_MAX && images[p[0] - 1].f) {
            etat.images[p[0] - 1].visible = 0;
            fondu(p[0] - 1, 0, 1, date);
        }
        break;
    case CMD_DECOR_FONDU_ENTREE:
        fondu(p[0] - 1, p[1] * 0.001f, 1, date);
        break;
    case CMD_DECOR_FONDU_SORTIE:
        fondu(p[0] - 1, p[1] * 0.001f, 0, date);
        break;
    case CMD_DECOR_CACHE:
        if (edite)  // the stage comes right after: if it is the same one, it goes on
            break;
        for (int i = 0; i < IMAGES_MAX; i++)
            if (p[0] <= 0 || i == p[0] - 1)
                etat.images[i].visible = 0;
        if (p[0] <= 0 || p[0] == etat.decor.numero)
            etat.decor.numero = 0;
        break;
    case CMD_MOUVEMENT_EDIT: {  // dance of an added song: playing the same one again only changes its speed
        int n = (u32)p[0] < CLIP_DANSES && clip ? clip->danses[p[0]] : -1;
        etat.avance += depuis(etat.mouvement.debut, date) * etat.vitesse;
        etat.mouvement.debut = date;
        if (n >= 0 && p[0] != etat.place_danse) {
            etat.place_danse = p[0];
            etat.mouvement.numero = n;
            etat.avance = 0;
        }
        etat.vitesse = p[1] * 0.001f;
        break;
    }
    case CMD_CAMERA_MOBILE:
        etat.trajet.actif = 1;
        etat.trajet.debut = date;
        etat.trajet.duree = p[0] * 0.001f;
        for (int i = 0; i < 9; i++) {
            etat.trajet.de[i] = p[1 + i] * 0.001f;
            etat.trajet.vers[i] = p[10 + i] * 0.001f;
        }
        break;
    case CMD_MIKU_VISIBLE:
        etat.miku = p[0] == 1;
        if (!clip || edite)
            etat.ombre = etat.miku;  // the shadow goes and comes back with her
        break;
    case CMD_MIKU_OMBRE:
        etat.ombre = p[0] == 1;
        break;
    case CMD_HAUTEUR_OMBRE:
        etat.hauteur = p[0] * 0.001f;
        break;
    case CMD_MIKU_POSITION:
        for (int i = 0; i < 3; i++)
            etat.place[i] = p[i] * 0.001f;
        break;
    case CMD_MIKU_ROTATION:
        etat.angle = p[0] * 0.001f * 0.017453293f;
        break;
    case CMD_DONNEES_JEU:  // motion p[0] counts its time from here, even if it only shows up later
        etat.origine = (Depuis){p[0], date};
        break;
    case CMD_MOUVEMENT:
        if (p[0] != etat.mouvement.numero)  // asking for the dance under way changes nothing
            etat.mouvement = (Depuis){p[0], etat.origine.numero == p[0] ? etat.origine.debut : date};
        break;
    case CMD_EFFET:
        if (!pv_uni)
            effet(p, date);
        break;
    case CMD_EFFET_FIN: {
        int n = p[0] > 0 && p[0] <= POIGNEES ? etat.poignees[p[0] - 1] : 0;
        for (int i = 0; i < EFFETS_MAX; i++)
            if (n < 0 || i == n - 1)
                etat.effets[i].actif = 0;
        break;
    }
    case CMD_CAMERA:
        for (int i = 0; i < 3; i++) {
            etat.oeil[i] = p[i] * 0.001f;
            etat.cible[i] = p[3 + i] * 0.001f;
        }
        etat.film.numero = 0;
        break;
    case CMD_CAMERA_DONNEES:
        etat.film.fichier = p[0] & 1;
        etat.film.numero = p[1];
        etat.film.debut = date;
        if (!p[0]) {  // file 0 keeps the clock of its first call
            if (!etat.film_commence)
                etat.film_commence = 1, etat.film_debut = date;
            etat.film.debut = etat.film_debut;
        }
        break;
    }
}

// r: from a turned toward b, along the shortest path; a half turn is done flat
static void tourner(float *r, const float *a, const float *b, float part)
{
    float c = scal(a, b), w = acosf(c > 1 ? 1 : c < -1 ? -1 : c), s = sinf(w), x = 1 - part, y = part, cote[3];
    if (s < 1e-3f && c < 0) {
        croix(cote, fabsf(a[1]) < 0.9f ? (const float[]){0, 1, 0} : (const float[]){1, 0, 0}, a);
        normer(cote);
        b = cote;
        x = cosf(part * w);
        y = sinf(part * w);
    } else if (s >= 1e-3f) {
        x = sinf((1 - part) * w) / s;
        y = sinf(part * w) / s;
    }
    for (int i = 0; i < 3; i++)
        r[i] = a[i] * x + b[i] * y;
}

static float ecart(float *r, const float *a, const float *b)
{
    for (int i = 0; i < 3; i++)
        r[i] = a[i] - b[i];
    float n = sqrtf(scal(r, r));
    normer(r);
    return n;
}

// Camera of an added song: target and distance vary steadily, the direction and the up vector rotate
void pv_trajet(Mat4 m, const float de[9], const float vers[9], float part)
{
    float a[3], b[3], h[3], g[3], sens[3], haut[3], oeil[3], cible[3];
    float d = ecart(a, de, de + 3), e = ecart(b, vers, vers + 3);
    memcpy(h, de + 6, sizeof h);
    memcpy(g, vers + 6, sizeof g);
    normer(h);
    normer(g);
    part = part < 0 ? 0 : part > 1 ? 1 : part;
    tourner(sens, a, b, part);
    tourner(haut, h, g, part);
    for (int i = 0; i < 3; i++) {
        cible[i] = de[3 + i] + (vers[3 + i] - de[3 + i]) * part;
        oeil[i] = cible[i] + sens[i] * (d + (e - d) * part);
    }
    camera_droite(m, oeil, cible, haut);
}

// The same in a level of the PSP's editor, r: from a turned toward b: the two rotations are mixed, then brought back to length 1. It is a little
// slower at both ends, and a half turn goes by the side of +X
static void tourner_psp(float *r, const float *a, const float *b, float part)
{
    const float c = scal(a, b), PRES = 3e-6f;  // our cosines are that far off
    float cote[3], demi_s = 1, demi_c = 0;      // of half the angle
    memcpy(r, a, sizeof cote);
    if (fabsf(c - 1) <= PRES)
        return;
    if (fabsf(c + 1) <= PRES) {
        const float *x = fabsf(a[0]) < 1 - PRES ? (const float[]){1, 0, 0} : (const float[]){0, 1, 0};
        for (int i = 0; i < 3; i++)
            cote[i] = x[i] - a[i] * scal(a, x);
    } else {
        for (int i = 0; i < 3; i++)
            cote[i] = b[i] - a[i] * c;
        demi_s = sqrtf((1 - c) / 2);
        demi_c = sqrtf((1 + c) / 2);
    }
    normer(cote);
    const float s = part * demi_s, k = 1 - part + part * demi_c, n = k * k + s * s;
    for (int i = 0; i < 3; i++)
        r[i] = (a[i] * (k * k - s * s) + cote[i] * (2 * s * k)) / n;
}

static void trajet_psp(Mat4 m, const float de[9], const float vers[9], float part)
{
    float a[3], b[3], h[3], g[3], sens[3], v[9];
    float d = ecart(a, de, de + 3), e = ecart(b, vers, vers + 3);
    memcpy(v, part <= 0 ? de : vers, sizeof v);  // exactly there
    if (part > 0 && part < 1) {
        memcpy(h, de + 6, sizeof h);
        memcpy(g, vers + 6, sizeof g);
        normer(h);
        normer(g);
        tourner_psp(sens, a, b, part);
        tourner_psp(v + 6, h, g, part);
        for (int i = 0; i < 3; i++) {
            v[3 + i] = de[3 + i] + (vers[3 + i] - de[3 + i]) * part;
            v[i] = v[3 + i] + sens[i] * (d + (e - d) * part);
        }
    }
    camera_droite(m, v, v + 3, v + 6);
}

// 4:3 without bars shows more than the original above and below
static int deborder(void) { return ecran_aspect < 1.5f && !cadre && !ecran_cadre; }

// Where the stage stops there, the camera moves in just enough: the lines that remain fill the picture
static void serrer(Mat4 vp, s32 t)
{
    for (int i = 0; i < n_plans; i++) {
        const PlanFichier *p = &plans[i];
        if (t < p->debut || t >= p->fin || !deborder())
            continue;
        float g = HAUTEUR / (float)(HAUTEUR - p->haut - p->bas), d = g * (p->bas - p->haut) / 2 / 2047;
        for (int j = 0; j < 4; j++) {
            vp[j][0] *= g;
            vp[j][1] = vp[j][1] * g + vp[j][3] * d;
        }
        scene_portee(g);
    }
}

static void regarder(Mat4 vp, s32 t)
{
    Mat4 m;
    scene_portee(1);
    const CameraFichier *c = !etat.film.numero ? NULL :
        scene_camera(&cameras[etat.film.fichier], etat.film.numero, depuis(etat.film.debut, t), m);
    if (c)
        camera_matrice(vp, m, c->fov * 0.017453293f, c->pres, c->loin);
    else {
        if (etat.trajet.actif) {
            (edite ? trajet_psp : pv_trajet)(m, etat.trajet.de, etat.trajet.vers,
                                             etat.trajet.duree > 0 ? depuis(etat.trajet.debut, t) / etat.trajet.duree : 1);
            m[3][1] += etat.envol.suivre ? hauteur(t) : 0;
        } else
            camera_regard(m, etat.oeil, etat.cible, 0);
        camera_matrice(vp, m, FOV_JEU, PRES_JEU, LOIN_JEU);
    }
    serrer(vp, t);
    scene_oeil(m);
}

// The still images: the most recent one behind, the previous ones fade out on top
static void illustrations(Chaine *c, s32 t)
{
    int ouvert = 0;
    for (int r = etat.rang; r > 0; r--)
        for (int i = 0; i < IMAGES_MAX; i++) {
            if (!etat.images[i].visible || etat.images[i].rang != r)
                continue;
            float s = depuis(etat.images[i].debut, t), d = etat.images[i].duree;
            float a = d <= 0 || s >= d ? 1 : s / d;
            if (!etat.images[i].vers)
                a = 1 - a;
            if (a <= 0)
                continue;
            if (!ouvert) {
                plan_debut(c);
                ouvert = 1;
            }
            plan_image(&images[i], 0, 0, 0, 1, opacite(a), COIN);
        }
    if (ouvert)
        plan_fin();
}

// Time of the colors of a stage or an effect, `s` seconds after its start: on the PSP only the colors obey the duration of the whole, the
// nodes go on and each loops, or stops, by itself. Never 0, which means the same time as the nodes
static float couleurs(float s, float duree, int mode)
{
    if (mode == EFFET_BOUCLE)
        s = duree > 0 ? fmodf(s, duree) : s;
    else if (mode != EFFET_UNE_FOIS && s > duree)
        s = mode == EFFET_LIBRE ? duree : 0;
    return s > 1e-6f ? s : 1e-6f;
}

static void dessiner_effets(Chaine *c, const Mat4 vp, int couche, s32 t)
{
    int ordre[EFFETS_MAX], n = 0;
    for (int i = 0; i < n_effets; i++) {
        const EffetFichier *r = &regles[i];
        if (r->couche != couche || !effet_actif(i, t))
            continue;
        int k = n++;
        for (; k > 0 && etat.effets[ordre[k - 1]].rang > etat.effets[i].rang; k--)
            ordre[k] = ordre[k - 1];
        ordre[k] = i;
    }
    if (!n)
        return;
    aff_test(c, couche == ECRAN ? TEST_PLAT : TEST_SANS_ALPHA);
    for (int k = 0; k < n; k++) {
        int i = ordre[k];
        const float *p = etat.effets[i].place;
        float s = depuis(etat.effets[i].debut, t);
        float teintes = clip ? 0 : couleurs(s, regles[i].duree, regles[i].mode);
        if (clip && regles[i].mode == EFFET_BOUCLE && regles[i].duree > 0)
            s = fmodf(s, regles[i].duree);
        Mat4 m = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {p[0], p[1], p[2], 1}}, v;
        memcpy(v, vp, sizeof v);
        if (couche == ECRAN && deborder())  // the fades barely extend past 16:9: 4:3 has to be covered
            for (int j = 0; j < 4; j++)
                v[j][1] = v[j][1] * (1.08f + regles[i].rallonge / 100.0f) - v[j][3] * regles[i].montee / 100 * (HAUTEUR / 2) / 2047;
        scene_dessiner(&effets, c, v, &(Dessin){i, s, m, NULL, couche != ECRAN, 0, teintes});
    }
}

// The wings are drawn before Miku when seen from the front, after her when seen from behind; feather by feather, in file order
static void accroches(Chaine *c, const Mat4 vp, int apres)
{
    const float *z = miku_os[OS_DOS][2], *o = miku_os[OS_DOS][3], *oeil = scene_place_oeil();
    int dos = z[0] * (oeil[0] - o[0]) + z[1] * (oeil[1] - o[1]) + z[2] * (oeil[2] - o[2]) < 0;
    const float (*m)[4] = (const float (*)[4])miku_os[OS_DOS];
    if (etat.ailes.genre && dos == apres) {
        float blanc[4] = {1, 1, 1, 1}, s = etat.ailes.s;
        aff_test(c, TEST_NET);
        scene_dessiner(&ailes, c, vp, &(Dessin){etat.ailes.genre - 1 + (dos ? A_GENRES : 0), s, m, blanc});
    }
    if (!apres)
        return;
    aff_test(c, TEST_SANS_ALPHA);
    if (etat.ailes.genre)
        scene_dessiner(&ailes, c, vp, &(Dessin){etat.ailes.genre == 1 + A_OUVRE ? LUEUR_OUVRE : LUEUR, etat.ailes.s, m, NULL, 1});
    if (etat.aureole.visible) {
        float s = etat.aureole.s, d = duree_ailes(AUREOLE_VIENT);
        scene_dessiner(&ailes, c, vp, &(Dessin){s < d ? AUREOLE_VIENT : AUREOLE, s < d ? s : s - d, (const float (*)[4])miku_os[OS_TETE], NULL, 1});
    }
}

static void miku(Chaine *c, const Mat4 vp, s32 t)
{
    float s = etat.avance + depuis(etat.mouvement.debut, t) * etat.vitesse;
    Attitude a = {danse_corps, danse_tete, etat.mouvement.numero, s, 0, 0, 1,
                  {etat.place[0], etat.place[1] + hauteur(t), etat.place[2]}, etat.angle, etat.ombre && !pv_uni, !etat.miku, etat.hauteur,
                  ailes.f ? accroches : NULL, etat.cache};
    suivre_ailes(t);
    etat.aureole.s = depuis(etat.aureole.debut, t);
    if (miku_dessiner(c, vp, &a, t) && micro.f && main_micro >= 0 && etat.micro)
        scene_dessiner(&micro, c, vp, &(Dessin){-1, a.s, (const float (*)[4])miku_os[main_micro], NULL});
}

// Without a stage: she, what is see-through in her costume, her shadow
static void miku_seule(Chaine *c, const Mat4 vp, s32 t)
{
    miku(c, vp, t);
    scene_transparents(c);
    miku_ombre(c, vp);
}

void pv_dessiner(Chaine *c, s32 t)
{
    Mat4 vp, plein, fixe;
    int bande = (HAUTEUR - HAUTEUR * ecran_aspect / ASPECT_JEU) / 2;
    const int image = edite && (u32)(etat.decor.numero - 1) < IMAGES_MAX && images[etat.decor.numero - 1].f;     // she does not go past its edges
    bande = bande > 0 && (cadre || ecran_cadre || image) ? bande : 0;
    regarder(vp, t);
    scene_ecran(c);
    if (bande)
        aff_cadre(c, bande, HAUTEUR - bande);
    illustrations(c, t);
    int n = etat.decor.numero - 1;
    const int perso = clip && !edite;
    Scene *lieu = !clip ? &decor : (u32)n < CLIP_DECORS ? &places[n] : &places[0];
    if (clip && n >= 0)
        n = 0;  // one scene per stage
    if (lieu->f && n >= 0 && (u32)n < lieu->f->n_groupes) {
        float s = depuis(etat.decor.debut, t), d = lieu->groupes[n].duree;
        aff_test(c, TEST_SANS_ALPHA);
        scene_dessiner(lieu, c, vp, &(Dessin){n, perso && d > 0 ? fmodf(s, d) : s, NULL, NULL, 1, 0, perso ? 0 : couleurs(s, d, EFFET_BOUCLE)});
    }
    dessiner_effets(c, vp, FOND, t);
    if (perso)  // our own stages were set with her over everything
        scene_transparents(c);
    miku(c, vp, t);
    scene_transparents(c);
    miku_ombre(c, vp);
    dessiner_effets(c, vp, DEVANT, t);
    scene_transparents(c);
    mat_identite(plein);  // the screen effects are placed in the camera's coordinates
    camera_matrice(fixe, plein, FOV_JEU, PRES_JEU, LOIN_JEU);
    dessiner_effets(c, fixe, ECRAN, t);
    if (bande)
        aff_cadre(c, 0, HAUTEUR);
}

// ---- the results scene: its camera and Miku's attitude depend on the rank (tables->clip) ----
static int rang_fin;

void pv_fin(int rang)
{
    const PoseFichier *p = &tables->clip.poses[rang];
    rang_fin = rang;
    pv_uni = 0;
    pv_debut();
    etat.ombre = 1;
    etat.micro = etat.cache = 0;
    etat.mouvement = (Depuis){rang ? 105 - rang : 100, 0};
    for (int i = 0; i < 2; i++)
        visage_commande(&miku_visage, CMD_MAIN, (s32[]){i, p->mains[i]}, 0);
    if (p->expression >= 0)
        visage_commande(&miku_visage, CMD_EXPRESSION, (s32[]){p->expression}, 0);
    if (p->bouche >= 0)
        visage_commande(&miku_visage, CMD_BOUCHE, (s32[]){p->bouche, p->bouche_duree * 1000}, 0);
    if (p->regard >= 0)
        visage_commande(&miku_visage, CMD_REGARD, (s32[]){p->regard, p->regard_duree * 1000, p->regard_force * 1000}, 0);
}

// The backdrop of the end scene (group 0), stretched vertically, or its failure stage (1), seen by the camera m, vp
#define TOILE_PLEINE (1.52f * (4 / 3.0f) / ecran_aspect)  // otherwise a seam of the backdrop shows at the top of the screen
static void toile(Chaine *c, int groupe, float etirer, float s, const Mat4 vp, const Mat4 m)
{
    Mat4 f, n;
    if (!decor_fin.f || (u32)groupe >= decor_fin.f->n_groupes)
        return;
    float d = decor_fin.groupes[groupe].duree;
    if (!groupe) {  // simple image, with its own camera
        camera_regard(n, tables->clip.toile_oeil, tables->clip.toile_cible, 0);
        camera_matrice(f, n, FOV_JEU, PRES_JEU, LOIN_JEU);
        for (int i = 0; i < 4; i++)
            f[i][1] *= etirer;
    } else
        memcpy(f, vp, sizeof f), memcpy(n, m, sizeof n);
    scene_oeil(n);
    aff_test(c, groupe ? TEST_SANS_ALPHA : TEST_PLAT);
    scene_dessiner(&decor_fin, c, f, &(Dessin){groupe, d > 0 ? fmodf(s, d) : s, NULL, NULL, groupe != 0});  // the beam of light goes over her: miku_seule
}

void pv_fin_dessiner(Chaine *c, s32 t)
{
    const PoseFichier *p = &tables->clip.poses[rang_fin];
    float s = t / (float)SECONDE, chute = tables->rythme.chute, cible[3] = {p->cible[0], p->cible[1], p->cible[2]};
    Mat4 vp, m;
    if (!rang_fin && s < chute)
        cible[1] += (tables->clip.echec_haut - cible[1]) * (s < 0 ? 1 : 1 - s / chute);  // the camera looks down with her
    if (rang_fin == 4)
        visage_commande(&miku_visage, CMD_MAIN, (s32[]){1, s < tables->clip.autre_main ? p->mains[1] : 3}, t);
    camera_regard(m, p->oeil, cible, 0);
    camera_matrice(vp, m, FOV_JEU, PRES_JEU, LOIN_JEU);
    scene_ecran(c);
    toile(c, !rang_fin, ecran_aspect < 1.5f ? TOILE_PLEINE : 1, s, vp, m);
    scene_oeil(m);
    miku_seule(c, vp, t);
}

int pv_flotter(int montrer)
{
    deshabiller();
    if (!montrer)
        return 1;
    if (!habiller("flotte.dan", "flotte%d.dan", 0)) {
        deshabiller();
        return 0;
    }
    clip = NULL;
    pv_debut();
    etat.ombre = etat.micro = 0;
    etat.place[1] = 0.01f;
    visage_commande(&miku_visage, CMD_EXPRESSION, (s32[]){13}, 0);  // first: it opens the eyes again
    visage_commande(&miku_visage, CMD_YEUX, (s32[]){1, 0}, 0);
    visage_commande(&miku_visage, CMD_BOUCHE, (s32[]){6, 0}, 0);
    visage_commande(&miku_visage, CMD_REGARD, (s32[]){8, 0, 1000}, 0);
    for (int i = 0; i < 2; i++)
        visage_commande(&miku_visage, CMD_MAIN, (s32[]){i, 0}, 0);
    return 1;
}

void pv_flotter_dessiner(Chaine *c, const Mat4 vp, s32 t)
{
    if (danse_corps)
        miku_seule(c, vp, t);
}

void pv_portrait(Chaine *c, s32 t, const s32 v[5])
{
    Mat4 vp, m;
    const float *tete = miku_os[OS_TETE][3];  // known since the first drawing
    visage_debut(&miku_visage);
    visage_commande(&miku_visage, CMD_EXPRESSION, (s32[]){v[0]}, 0);
    if (v[1] >= 0)
        visage_commande(&miku_visage, CMD_BOUCHE, (s32[]){v[1], 0}, 0);
    if (v[2] >= 0)
        visage_commande(&miku_visage, CMD_REGARD, (s32[]){v[2], 0, 1000}, 0);
    for (int i = 0; i < 2; i++)
        visage_commande(&miku_visage, CMD_MAIN, (s32[]){i, v[3 + i]}, 0);
    camera_regard(m, (float[]){tete[0] + 0.6f, tete[1] + 0.5f, tete[2] + 3.4f}, (float[]){tete[0], tete[1] + 0.45f, tete[2]}, 0);
    camera_matrice(vp, m, FOV_JEU, PRES_JEU, LOIN_JEU);
    scene_ecran(c);
    scene_oeil(m);
    miku_seule(c, vp, t);
}
