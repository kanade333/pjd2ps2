// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "notes.h"
#include "camera.h"
#include "manette.h"
#include "planche.h"
#include "pv.h"
#include "scene.h"
#include "tables.h"
#include <gs_gp.h>
#include <gif_tags.h>
#include <string.h>

#define NOTES_MAX 48
#define GROUPE_MAX 6
#define TENUES_MAX 8
#define EFFETS_MAX 32
#define RECUL 20                   // from the eye to the plane of the notes: it sets the size on screen of the models of the disc
#define TARD tables->notes.fenetres[3]  // beyond that, the note is lost
#define DUREE_EFFET 1.0f           // at most: the end of the longest ones has already faded out
#define DUREE_GLISSE 0.3f
#define PAIRES 20                  // vertices of the trail, in twos: one every thirtieth of a second
#define RELACHE (SECONDE / 8)      // a held note can be released a little before its end

typedef struct {
    int active, type, chance;
    s32 debut, coup;               // appearance and time to press
    s32 tenue;                     // to hold afterwards, 0: simple press
    int frappe;                    // already good (judgement + 1), waits for the rest of its chord
    float vol;                     // seconds
    float x, y;                    // target, in pixels
    float dx, dy, distance;        // flight direction and length, in units
    float amplitude, frequence, phase;
} Note;

static Scene cibles, effets_scenes[6];
static Planche ligne, ajouts;     // ajouts: slide notes, links and rings (outils/ajouts.py)
enum { A_VOL, A_CIBLE, A_AIGUILLE, A_RAYON, A_PERLE };
static Note notes[NOTES_MAX];
static int limite;
static struct { int active, type; u16 touches; float x, y; s32 debut, fin; int points; } tenues[TENUES_MAX];
static struct { int type; float x, y; s32 debut; } effets[EFFETS_MAX];
static int n_effets;
static float pixels;              // per unit, in the plane of the notes
static float eclat, frappes[6];   // duration of the appearance of a target, and of each effect
// Buttons of each note. The directions stand for the button on the same side; with a slide in the chord, Left and Right are only for it.
static u16 boutons[6] = {NOTES_TOUCHES};

void notes_touches(const u16 *t) { memcpy(boutons, t, sizeof boutons); }
u16 notes_toutes(void) { return boutons[0] | boutons[1] | boutons[2] | boutons[3]; }

static float duree(const Scene *s)  // of the first group: that of its longest animation
{
    const GroupeFichier *g = &s->groupes[0];
    float d = 0;
    for (u32 i = g->noeud; i < g->noeud + g->n_noeuds; i++)
        if (s->noeuds[i].sequence)
            d = fmaxf(d, DANS(s->f, s->noeuds[i].sequence, SequenceFichier)->duree);
    return d;
}

int notes_charger(void)
{
    static const char *noms[6] = {"effet0.scn", "effet1.scn", "effet2.scn", "effet3.scn", "effet4.scn", "effet5.scn"};
    for (int i = 0; i < 6; i++)
        if (!scene_charger(&effets_scenes[i], noms[i]))
            return 0;
    if (!scene_charger(&cibles, "cibles.scn"))
        return 0;
    pixels = 240 / (RECUL * tanf(FOV_JEU / 2));
    eclat = duree(&cibles);
    for (int i = 0; i < 6; i++)
        frappes[i] = fminf(duree(&effets_scenes[i]), DUREE_EFFET);
    return planche_charger(&ligne, "ligne.pln") && planche_charger(&ajouts, "ajouts.pln");
}

void notes_debut(int libre)
{
    memset(notes, 0, sizeof notes);
    memset(tenues, 0, sizeof tenues);
    limite = libre ? NOTES_MAX : tables->notes.en_vol;
    n_effets = 0;
}

void notes_ajouter(const s32 *p, s32 date, float vol, int chance)
{
    int i = 0;
    while (i < limite && notes[i].active)
        i++;
    if (i == limite)
        return;
    Note *n = &notes[i];
    float angle = p[3] * 0.001f * 0.017453293f;
    n->active = 1;
    n->type = p[0] & 4 ? GLISSE_G + (p[0] & 1) : p[0] & 3;
    n->tenue = (p[0] >> 8) * (SECONDE / 1000);
    n->frappe = 0;
    n->chance = chance;
    n->debut = date;
    n->vol = vol;
    n->coup = date + (s32)(vol * SECONDE);
    n->x = p[1] * 0.001f;
    n->y = p[2] * 0.001f;
    // the note starts at `distance` from the target, in the direction of the angle (0 = above)
    n->dx = -sinf(angle);
    n->dy = -cosf(angle);
    n->distance = p[4] * 0.001f / pixels;
    n->amplitude = p[5] * 0.001f;
    n->frequence = p[6] < 0 ? -p[6] : p[6];
    n->phase = p[6] < 0 ? 3.14159265f : 0;
}

static Note *plus_ancienne(void)
{
    Note *r = NULL;
    for (int i = 0; i < NOTES_MAX; i++)
        if (notes[i].active && (!r || notes[i].coup < r->coup))
            r = &notes[i];
    return r;
}

static int groupe(Note **g)  // the oldest one and those that fall at the same time
{
    Note *n = plus_ancienne();
    int nb = 0;
    for (int i = 0; n && i < NOTES_MAX && nb < GROUPE_MAX; i++)
        if (notes[i].active && notes[i].coup == n->coup)
            g[nb++] = &notes[i];
    return nb;
}

static void tenir(const Note *n, u16 b)
{
    for (int i = 0; n->tenue > 0 && i < TENUES_MAX; i++)
        if (!tenues[i].active) {
            tenues[i].active = 1;
            tenues[i].type = n->type;
            tenues[i].touches = b;
            tenues[i].x = n->x;
            tenues[i].y = n->y;
            tenues[i].debut = n->coup;
            tenues[i].fin = n->coup + n->tenue;
            tenues[i].points = 0;
            break;
        }
}

static int points_tenue(s32 duree) { return duree / (SECONDE / 30) * 10; }  // 300 per second

static u16 touches(int type, Note *const *g, int nb)
{
    u16 b = boutons[type];
    for (int i = 0; i < nb && type < GLISSE_G; i++)
        if (g[i]->type >= GLISSE_G)
            b &= ~boutons[g[i]->type];
    return b;
}

Jugement notes_juger(s32 t, u16 appuis)
{
    float glissades[4];  // a slide is less precise than a button: a little more time, but the note is not lost any later
    for (int k = 0; k < 4; k++)
        glissades[k] = fminf(tables->notes.fenetres[k] + 0.02f, TARD);
    Jugement j = {AUCUN};
    Note *g[GROUPE_MAX];
    int nb = groupe(g), restent = 0, touchees = 0, pire = 0;
    if (!nb)
        return j;
    float reste = (g[0]->coup - t) / (float)SECONDE;
    u16 utiles = notes_toutes(), deja = 0;
    for (int i = 0; i < nb; i++) {
        Note *n = g[i];
        const float *f = n->type >= GLISSE_G ? glissades : tables->notes.fenetres;
        const u16 b = touches(n->type, g, nb);
        j.x += n->x / nb;
        j.y += n->y / nb;
        if (n->type >= GLISSE_G) {
            j.glisse = 1;
            utiles |= boutons[GLISSE_G] | boutons[GLISSE_D];
        }
        if (n->frappe)
            deja |= b;
        for (int k = 0; k < 4 && !n->frappe && appuis & b; k++)
            if (reste <= f[k] && reste >= -f[k]) {
                n->frappe = k + 1;
                touchees++;
                notes_effet(k, n->x, n->y, t);
                if (n->type >= GLISSE_G)
                    notes_effet(EFFET_GLISSE_G + n->type - GLISSE_G, n->x, n->y, t);
            }
        restent += !n->frappe;
        if (n->frappe > pire)
            pire = n->frappe;
    }
    if (!restent)
        j.code = pire - 1;  // a chord is worth its worst press
    else if (!touchees && appuis & utiles & ~deja) {
        const float *f = j.glisse ? glissades : tables->notes.fenetres;
        for (int k = 0; k < 4 && j.code == AUCUN; k++)
            if (reste <= f[k] && reste >= -f[k])
                j.code = k + COOL_FAUX;
    }
    if (j.code == AUCUN && reste < -TARD)
        j.code = WORST;
    for (int i = 0; i < nb && j.code != AUCUN; i++) {
        g[i]->active = 0;
        if (g[i]->tenue > 0)
            j.maximum += points_tenue(g[i]->tenue) + 200;
        if (j.code < COOL_FAUX)
            tenir(g[i], touches(g[i]->type, g, nb));
        else if (j.code < WORST && !g[i]->frappe)
            notes_effet(4, g[i]->x, g[i]->y, t);
    }
    return j;
}

GainTenue notes_tenir(s32 t, u16 tenus)
{
    GainTenue g = {0};
    for (int i = 0; i < TENUES_MAX; i++) {
        if (!tenues[i].active)
            continue;
        s32 duree = tenues[i].fin - tenues[i].debut, s = t - tenues[i].debut;
        int lachee = !(tenus & tenues[i].touches), menee = s >= duree || (lachee && s >= duree - RELACHE);
        int p = menee ? points_tenue(duree) + 200 : points_tenue(s < 0 ? 0 : s);
        g.points += p - tenues[i].points;
        tenues[i].points = p;
        if (!menee && !lachee)
            continue;
        tenues[i].active = 0;
        g.finies++;
        g.menees += menee;
        g.total += p;
        g.x += tenues[i].x;
        g.y += tenues[i].y;
        if (menee)
            notes_effet(FINE, tenues[i].x, tenues[i].y, t);
    }
    if (g.finies) {
        g.x /= g.finies;
        g.y /= g.finies;
    }
    return g;
}

u16 notes_demonstration(s32 t, int maladroite)
{
    Note *g[GROUPE_MAX], *n;
    int nb = groupe(g);
    if (!nb)
        return 0;
    n = g[0];
    if (!maladroite) {
        u16 tous = 0;
        for (int i = 0; i < nb; i++)
            tous |= touches(g[i]->type, g, nb);
        return t >= n->coup ? tous : 0;
    }
    // tests: delays and errors derived from the date of the note, so always the same
    u32 h = (u32)n->coup * 2654435761u >> 16;
    if (t < n->coup + ((s32)(h % 29) - 13) * (SECONDE / 100))
        return 0;
    return boutons[(n->type + (h % 7 == 0)) & 3];
}

u16 notes_a_tenir(void)
{
    u16 b = 0;
    for (int i = 0; i < TENUES_MAX; i++)
        if (tenues[i].active)
            b |= tenues[i].touches;
    return b;
}

void notes_effet(int type, float x, float y, s32 date)
{
    if (n_effets == EFFETS_MAX)
        memmove(effets, effets + 1, sizeof effets[0] * --n_effets);
    effets[n_effets].type = type;
    effets[n_effets].x = x;
    effets[n_effets].y = y;
    effets[n_effets++].debut = date;
}

// Position of the note, in units, `s` seconds after its appearance
static void place(const Note *n, float s, float *x, float *y)
{
    float p = s / n->vol;
    float d = n->distance * (p - 1), o = n->amplitude * sinf(n->frequence * 3.14159265f * p + n->phase);
    *x = (n->x - 240) / pixels + n->dx * d + n->dy * o;
    *y = (136 - n->y) / pixels + n->dy * d - n->dx * o;
}

static void trainee(Chaine *c, const Note *n, float s, float fondu)
{
    static const float BLANCHE[3] = {1, 1, 1}, DOREE[3] = {1, 0.78f, 0.25f};  // white, hence rainbow, during Chance Time
    const float *k = n->chance ? BLANCHE : n->type >= GLISSE_G ? DOREE : tables->notes.trainees[n->type];
    float ex = pixels * LARGEUR / 480 * aff_taille, ey = pixels * HAUTEUR * ecran_aspect / 480 * aff_taille, large = n->tenue ? 0.65f : 0.4f;
    float v0 = n->chance ? 1 : 0.5f, v1 = v0 - 0.5f, u0 = s - (int)s;
    ch_tag(c, DMA_CNT, 1 + 6 * PAIRES, 0, VIF_FLUSH, VIF_DIRECT(1 + 6 * PAIRES));
    u64 prim = GS_SET_PRIM(4, 1, 1, 0, 1, 0, 0, 0, 0);
    c->p->dw[0] = (u64)(2 * PAIRES | 1 << 15) | (u64)1 << 46 | prim << 47 | (u64)3 << 60;
    c->p->dw[1] = 0x512;
    c->p++;
    for (int i = 0; i < PAIRES; i++) {
        float x, y, k2 = i / (float)PAIRES, a = !i ? 0 : i < PAIRES / 2 ? 1 : (PAIRES - 1 - i) / 10.0f;  // solid near the note, then fades out
        float avant = s - i / 30.0f;
        place(n, avant > 0 ? avant : 0, &x, &y);
        a *= 1 - fondu;
        for (int j = 0; j < 2; j++) {
            float cote = j ? -large : large;
            float *f = (float *)c->p;
            u32 *e = (u32 *)c->p;
            f[0] = u0 + 1 - k2;
            f[1] = j ? v1 : v0;
            f[2] = 1;
            f[3] = 0;
            for (int l = 0; l < 3; l++)
                e[4 + l] = (u32)(s32)(k[l] * 128);
            e[7] = (u32)(s32)((a > 0 ? a : 0) * 128);
            e[8] = (u32)(s32)((2048 + (x - n->dy * cote) * ex) * 16);
            e[9] = (u32)(s32)((2048 - (y + n->dx * cote) * ey) * 16);
            e[10] = e[11] = 0;
            c->p += 3;
        }
    }
}

// ---- what the port adds ----
typedef struct { float x, y, u, v; u32 rvb; float a; } Sommet;  // 480 x 272 coordinates; u, v in texels of the sheet

static u32 teinte(int type)
{
    static const u32 TEINTES[6] = {0x78FFBE, 0xFF5A6E, 0x6EBEFF, 0xFF8CE6, 0xFFC83C, 0xFFC83C};
    return TEINTES[type];
}

static void tracer(Chaine *c, const Sommet *s, int n)  // triangle strip, with the "ajouts" sheet in place
{
    float ex = LARGEUR / 480.0f * aff_taille, ey = HAUTEUR * ecran_aspect / 480 * aff_taille;
    if (c->p + 2 + 3 * n > c->fin - 12288)
        return;  // a level covered with held notes: keep room for the notes and the display
    ch_tag(c, DMA_CNT, 1 + 3 * n, 0, VIF_FLUSH, VIF_DIRECT(1 + 3 * n));
    u64 prim = GS_SET_PRIM(4, 1, 1, 0, 1, 0, 0, 0, 0);
    c->p->dw[0] = (u64)(n | 1 << 15) | (u64)1 << 46 | prim << 47 | (u64)3 << 60;
    c->p->dw[1] = 0x512;
    c->p++;
    for (; n--; s++, c->p += 3) {
        float *f = (float *)c->p;
        u32 *e = (u32 *)c->p;
        f[0] = s->u / ajouts.f->texture.largeur;
        f[1] = s->v / ajouts.f->texture.hauteur;
        f[2] = 1;
        f[3] = 0;
        for (int i = 0; i < 3; i++)
            e[4 + i] = ((s->rvb >> (16 - 8 * i) & 255) + 1) >> 1;
        e[7] = (u32)(s32)((s->a < 0 ? 0 : s->a > 1 ? 1 : s->a) * 128);
        e[8] = (u32)(s32)((2048 + (s->x - 240) * ex) * 16);
        e[9] = (u32)(s32)((2048 + (s->y - 136) * ey) * 16);
        e[10] = e[11] = 0;
    }
}

// A piece placed at (x, y), rotating around the point (px, py) of the piece; negative scale: mirror
static void poser(Chaine *c, int morceau, float x, float y, float px, float py, float echelle, float angle, u32 rvb, float a)
{
    const MorceauFichier *m = &ajouts.m[morceau];
    float k = cosf(angle), l = sinf(angle), haut = echelle < 0 ? -echelle : echelle;
    Sommet s[4];
    for (int i = 0; i < 4; i++) {
        float u = i & 1 ? m->l : 0, v = i & 2 ? m->h : 0, dx = (u - px) * echelle, dy = (v - py) * haut;
        s[i] = (Sommet){x + dx * k - dy * l, y + dx * l + dy * k, m->x + u, m->y + v, rvb, a};
    }
    tracer(c, s, 4);
}

static void rayon(Sommet *s, float x, float y, float nx, float ny, u32 rvb, float a)  // two vertices on either side of the line
{
    const MorceauFichier *m = &ajouts.m[A_RAYON];
    for (int i = 0; i < 2; i++)
        s[i] = (Sommet){x + (i ? -nx : nx), y + (i ? -ny : ny), m->x + m->l / 2.0f, m->y + (i ? m->h : 0), rvb, a};
}

static void anneau(Chaine *c, float x, float y, float r, float demi, float de, u32 rvb, float a)  // from turn "de" (0 to 1) up to the top
{
    Sommet s[2 * 33];
    for (int i = 0; i <= 32; i++) {
        float b = (de + (1 - de) * i / 32) * 6.2831853f, sx = sinf(b), sy = -cosf(b);
        rayon(&s[2 * i], x + sx * r, y + sy * r, sx * demi, sy * demi, rvb, a);
    }
    tracer(c, s, 2 * 33);
}

static void lien(Chaine *c, const float *p, const float *q, int de, int vers, float a, float t)  // between two notes of a chord
{
    float dx = q[0] - p[0], dy = q[1] - p[1], d = sqrtf(dx * dx + dy * dy);
    if (d < 26)
        return;
    dx /= d, dy /= d;
    Sommet s[4];
    rayon(&s[0], p[0] + dx * 11, p[1] + dy * 11, -dy * 8, dx * 8, teinte(de), a);
    rayon(&s[2], q[0] - dx * 11, q[1] - dy * 11, -dy * 8, dx * 8, teinte(vers), a);
    tracer(c, s, 4);
    float k = t * 1.6f - (int)(t * 1.6f);  // a bead goes back and forth
    k = 12 + (d - 24) * (k < 0.5f ? 2 * k : 2 - 2 * k);
    poser(c, A_PERLE, p[0] + dx * k, p[1] + dy * k, 16, 16, 0.5f, 0, 0xFFFFFF, a);
}

static void ajouts_debut(Chaine *c)
{
    aff_test(c, TEST_PLAT);
    aff_melange(c, 0);
    aff_lier_texture(c, &ajouts.f->texture);
}

static void objet(Chaine *c, Scene *s, const Mat4 vp, int groupe, float t, float x, float y, float echelle)
{
    // these models have relief: as on the PSP they stay upright and turn around their point to face the eye
    float d = echelle / sqrtf(x * x + y * y + RECUL * RECUL), h = 1 / sqrtf(x * x + RECUL * RECUL), dx = -x * d, dy = -y * d, dz = RECUL * d;
    Mat4 m = {{echelle * RECUL * h, 0, echelle * x * h, 0}, {dy * x * h, (dz * RECUL - dx * x) * h, -dy * RECUL * h, 0}, {dx, dy, dz, 0}, {x, y, 0, 1}};
    scene_dessiner(s, c, vp, &(Dessin){groupe, t, m, NULL});
}

static float arrivee(float age) { return age > 0.06f && age < 0.26f ? 1.3f : 1; }  // a target is larger for a fifth of a second

static int n_faits;  // effects already drawn in this frame, or over

static void dessiner_effets(Chaine *c, const Mat4 vp, s32 t, s32 avant)  // those that started before this date
{
    for (; n_faits < n_effets && effets[n_faits].debut < avant; n_faits++) {
        const int type = effets[n_faits].type;
        const float x = effets[n_faits].x, y = effets[n_faits].y, s = (t - effets[n_faits].debut) / (float)SECONDE;
        if (s < 0)
            continue;
        if (type < EFFET_GLISSE_G)  // the burst of the combo is right in front of the eye, hence very large
            objet(c, &effets_scenes[type], vp, 0, s, (x - 240) / pixels, (136 - y) / pixels, type == EFFET_COMBO ? RECUL : 1);
        else {  // the arrow shoots off in its direction while fading out
            float sens = type == EFFET_GLISSE_D ? -1 : 1, a = 1 - s / DUREE_GLISSE, d = 90 * (1 - a * a);
            ajouts_debut(c);
            aff_melange(c, 1);
            for (int k = 0; k < 3; k++)
                poser(c, A_VOL, x - sens * d * (1 - 0.25f * k), y, 32, 32, (0.5f + 0.2f * s) * sens, 0, 0xFFE0A0, a * (1 - 0.3f * k));
            aff_melange(c, 0);
        }
    }
}

void notes_dessiner(Chaine *c, s32 t, int effets_seuls)
{
    Mat4 vp;
    const float oeil[3] = {0, 0, RECUL}, centre[3] = {0, 0, 0};
    Note *ordre[NOTES_MAX];
    int nb = 0, neuf = 0;  // neuf: there is something other than the original notes
    int garde = 0;
    n_faits = 0;
    for (int i = 0; i < n_effets; i++)
        if ((t - effets[i].debut) / (float)SECONDE < (effets[i].type >= EFFET_GLISSE_G ? DUREE_GLISSE : frappes[effets[i].type]))
            effets[garde++] = effets[i];
    n_effets = garde;
    // from the oldest to the most recent
    for (int i = 0; i < NOTES_MAX && !effets_seuls; i++) {
        if (!notes[i].active || notes[i].frappe || t < notes[i].debut)
            continue;
        int k = nb++;
        for (; k > 0 && ordre[k - 1]->debut > notes[i].debut; k--)
            ordre[k] = ordre[k - 1];
        ordre[k] = &notes[i];
        neuf |= notes[i].type >= GLISSE_G || notes[i].tenue;
    }
    camera_vp(vp, oeil, centre, 0, FOV_JEU);
    aff_test(c, TEST_PLAT);
    aff_melange(c, 0);
    float age[NOTES_MAX], fondu[NOTES_MAX], ici[NOTES_MAX][2], but[NOTES_MAX][2], secondes = t / (float)SECONDE;
    for (int i = 0; i < nb; i++) {
        const Note *n = ordre[i];
        float apres = (t - n->coup) / (float)SECONDE / TARD, x, y;
        age[i] = (t - n->debut) / (float)SECONDE;
        fondu[i] = apres < 0 ? 0 : apres > 1 ? 1 : apres;
        place(n, age[i], &x, &y);
        ici[i][0] = 240 + x * pixels;
        ici[i][1] = 136 - y * pixels;
        but[i][0] = n->x;
        but[i][1] = n->y;
        neuf |= i && n->coup == ordre[i - 1]->coup;
    }
    // chords: from one note to the next, and from the last to the first when there are three or more
    if (neuf)
        ajouts_debut(c);
    for (int i = 0, k; neuf && i < nb; i = k) {
        for (k = i + 1; k < nb && ordre[k]->coup == ordre[i]->coup; k++)
            ;
        for (int m = i; k - i > 1 && m < (k - i > 2 ? k : k - 1); m++) {
            int suite = m + 1 < k ? m + 1 : i;
            float a = 1 - fondu[i], entree = age[i] < 0.2f ? age[i] / 0.2f : 1;
            lien(c, but[m], but[suite], ordre[m]->type, ordre[suite]->type, 0.65f * a * entree, secondes);
            lien(c, ici[m], ici[suite], ordre[m]->type, ordre[suite]->type, a, secondes);
        }
    }
    if (nb && ligne.f)
        aff_lier_texture(c, &ligne.f->texture);
    for (int i = 0; i < nb; i++)
        trainee(c, ordre[i], age[i], fondu[i]);
    for (int i = 0; i < nb; i++) {
        const Note *n = ordre[i];
        float x = (n->x - 240) / pixels, y = (136 - n->y) / pixels;
        float e = fondu[i] > 0 ? 1 - fondu[i] : arrivee(age[i]);
        if (e > 0 && n->type < GLISSE_G)
            objet(c, &cibles, vp, 1 + n->type, age[i] / n->vol, x, y, e);
    }
    for (int i = 0; i < nb; i++) {  // the notes fly in front of the targets; the most recent things are in front of the others
        const Note *n = ordre[i];
        float x, y;
        dessiner_effets(c, vp, t, n->debut);
        if (fondu[i] < 1 && n->type < GLISSE_G) {
            place(n, age[i], &x, &y);
            objet(c, &cibles, vp, 5 + n->type, age[i] * 2 / n->vol, x, y, 1 - fondu[i]);
        }
        if (age[i] < eclat)
            objet(c, &cibles, vp, 0, age[i], (n->x - 240) / pixels, (136 - n->y) / pixels, 1);
    }
    for (int i = 0; i < TENUES_MAX && !effets_seuls; i++)
        neuf |= tenues[i].active;
    if (neuf) {
        ajouts_debut(c);
        for (int i = 0; i < nb; i++) {
            const Note *n = ordre[i];
            float reste = 1 - fondu[i], sens = n->type == GLISSE_D ? -1 : 1;
            float e = reste * arrivee(age[i]);
            if (n->type >= GLISSE_G) {
                poser(c, A_CIBLE, n->x, n->y, 32, 32, 0.47f * e * sens, 0, 0xFFFFFF, 1);
                poser(c, A_AIGUILLE, n->x, n->y, 8, 48, 0.36f * e, 6.2831853f * age[i] / n->vol, 0xFFFFFF, 1);
            }
            if (n->tenue)
                anneau(c, n->x, n->y, 19 * e, 4, 0, teinte(n->type), 0.7f * reste * (age[i] < 0.2f ? age[i] / 0.2f : 1));
        }
        for (int i = 0; i < nb; i++) {
            const Note *n = ordre[i];
            float reste = 1 - fondu[i], sens = n->type == GLISSE_D ? -1 : 1;
            for (int k = n->type >= GLISSE_G ? 3 : -1; k >= 0; k--)  // the slide note leaves afterimages behind
                poser(c, A_VOL, ici[i][0] + sens * k * 9, ici[i][1], 32, 32, 0.47f * reste * sens, 0, 0xFFFFFF, k ? 0.34f - 0.09f * k : 1);
            if (n->tenue)
                anneau(c, ici[i][0], ici[i][1], 17 * reste, 5, 0, teinte(n->type), reste);
        }
        // held notes: the note stays on its target, its ring burns down like a fuse
        for (int i = 0; i < TENUES_MAX && !effets_seuls; i++) {
            if (!tenues[i].active)
                continue;
            float part = (t - tenues[i].debut) / (float)(tenues[i].fin - tenues[i].debut), x = tenues[i].x, y = tenues[i].y;
            part = part < 0 ? 0 : part > 1 ? 1 : part;
            float b = part * 6.2831853f, r = 21 + 1.2f * sinf(secondes * 25);
            ajouts_debut(c);
            anneau(c, x, y, r, 5, 0, 0x101020, 0.55f);
            aff_melange(c, 1);
            anneau(c, x, y, r, 8, part, teinte(tenues[i].type), 1);
            anneau(c, x, y, r, 2.5f, part, 0xFFFFFF, 0.6f);
            poser(c, A_PERLE, x + sinf(b) * r, y - cosf(b) * r, 16, 16, 0.75f + 0.15f * sinf(secondes * 40), 0, 0xFFF0C0, 1);
            aff_melange(c, 0);
            if (tenues[i].type < GLISSE_G)
                objet(c, &cibles, vp, 5 + tenues[i].type, secondes, (x - 240) / pixels, (136 - y) / pixels, 1.1f + 0.08f * sinf(secondes * 25));
            else
                poser(c, A_VOL, x, y, 32, 32, tenues[i].type == GLISSE_D ? -0.5f : 0.5f, 0, 0xFFFFFF, 1);
        }
    }
    dessiner_effets(c, vp, t, t + 1);
}

void notes_chemin(Chaine *c, const NotePosee *l, int n)
{
    ajouts_debut(c);
    for (int i = 0; i + 1 < n; i++) {
        float dx = l[i + 1].x - l[i].x, dy = l[i + 1].y - l[i].y, d = sqrtf(dx * dx + dy * dy);
        if (d < 1)
            continue;
        int accord = l[i].temps == l[i + 1].temps;
        float e = (accord ? 8 : 5) / d, a = accord ? 0.9f : 0.5f;
        Sommet s[4];
        rayon(&s[0], l[i].x, l[i].y, -dy * e, dx * e, accord ? teinte(l[i].type) : 0xFFFFFF, a);
        rayon(&s[2], l[i + 1].x, l[i + 1].y, -dy * e, dx * e, accord ? teinte(l[i + 1].type) : 0xFFFFFF, a);
        tracer(c, s, 4);
    }
}
