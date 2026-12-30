// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "planche.h"
#include "camera.h"
#include "fichiers.h"
#include <gif_tags.h>
#include <gs_gp.h>
#include <malloc.h>
#include <string.h>

#define MARGE 10  // lines between the edge of the screen and the banners

int planche_charger(Planche *p, const char *nom) { return planche_ouvrir(p, fichier_charger(nom, NULL)); }

int planche_ouvrir(Planche *p, void *fichier)
{
    PlancheFichier *f = fichier;
    memset(p, 0, sizeof *p);
    if (!f || memcmp(f->magie, "DPL1", 4)) {
        fichier_liberer(f);
        return 0;
    }
    p->f = f;
    p->m = DANS(f, f->morceaux, MorceauFichier);
    aff_textures(&f->texture, 1, f);
    return 1;
}

void planche_liberer(Planche *p)
{
    aff_textures_vider();
    fichier_liberer(p->f);
    memset(p, 0, sizeof *p);
}

static Chaine *ch;
static TextureFichier *liee;
static int ouvert;
static float ex, ey, marge;

void plan_debut(Chaine *c)
{
    ch = c;
    liee = NULL;
    ouvert = 0;
    ex = LARGEUR / 480.0f;
    ey = HAUTEUR * ecran_aspect / 480;
    marge = 1;
    aff_test(c, TEST_2D);
}

void plan_marge(float part) { marge = part; }

float plan_x(float x) { return x * ex; }

float plan_y(float y, int zone)
{
    float reste = HAUTEUR - 272 * ey;
    if (reste < 1)
        return y * ey;
    return y * ey + (zone & EN_HAUT ? MARGE * marge : zone & EN_BAS ? reste - MARGE * marge : reste / 2);
}

static void ouvrir(TextureFichier *t)
{
    if (ouvert && t == liee)
        return;
    if (ouvert)
        ch_fermer(ch);
    if (t && t != liee)
        aff_lier_texture(ch, t);
    ch_ouvrir(ch);
    ch_reg(ch, GS_REG_PRIM, GS_SET_PRIM(6, 0, t != NULL, 0, 1, 0, 1, 0, 0));
    ouvert = 1;
    liee = t;
}

static u64 point(float x, float y)
{
    int a = (int)(((x - LARGEUR / 2) * aff_taille + 2048) * 16), b = (int)(((y - HAUTEUR / 2) * aff_taille + 2048) * 16);
    if (aff_taille < 1)  // the reduced picture starts between two points: what touches its edge goes a little past it, the frame cuts
        a -= x <= 0 ? 16 : 0, b -= y <= 0 ? 16 : 0;
    a = a < 0 ? 0 : a > 65535 ? 65535 : a;
    b = b < 0 ? 0 : b > 65535 ? 65535 : b;
    return GS_SET_XYZ(a, b, 0);
}

// Rectangle (x0, y0)-(x1, y1) of the screen, with the piece (u, v, l, h) of the bound texture
static void rectangle(float x0, float y0, float x1, float y1, u32 couleur, const MorceauFichier *m, int retourne)
{
    ch_reg(ch, GS_REG_RGBAQ, (u64)couleur | (u64)0x3f800000 << 32);
    if (m) {
        // the GS reads the texture at the corner of the pixel: aim at its center, without spilling onto the neighboring piece
        float du = m->l * 0.5f / ((x1 - x0) * aff_taille), dv = m->h * 0.5f / ((y1 - y0) * aff_taille);
        float u0 = m->x, u1 = m->x + m->l, v0 = m->y, v1 = m->y + m->h;
        if (retourne) {
            float a = u0, b = v0;
            u0 = u1, u1 = a, v0 = v1, v1 = b;
            du = -du, dv = -dv;
        }
        ch_reg(ch, GS_REG_CLAMP_1, GS_SET_CLAMP(2, 2, m->x, m->x + m->l - 1, m->y, m->y + m->h - 1));
        ch_reg(ch, GS_REG_UV, GS_SET_UV((int)((u0 + du) * 16), (int)((v0 + dv) * 16)));
        ch_reg(ch, GS_REG_XYZ2, point(x0, y0));
        ch_reg(ch, GS_REG_UV, GS_SET_UV((int)((u1 + du) * 16), (int)((v1 + dv) * 16)));
    } else
        ch_reg(ch, GS_REG_XYZ2, point(x0, y0));
    ch_reg(ch, GS_REG_XYZ2, point(x1, y1));
}

void plan_image(const Planche *p, int n, float x, float y, float echelle, u32 couleur, int options)
{
    if (!p->f || (u32)n >= p->f->n_morceaux || !(couleur >> 24))
        return;
    const MorceauFichier *m = &p->m[n];
    int noir = m->x == 0xFFFF;
    float l = m->l * echelle, h = m->h * echelle;
    if (!(options & COIN))
        x -= l / 2, y -= h / 2;
    ouvrir(noir ? NULL : &p->f->texture);
    rectangle(plan_x(x), plan_y(y, options), plan_x(x + l), plan_y(y + h, options), noir ? couleur & 0xff000000 : couleur, noir ? NULL : m,
              options & RETOURNE);
}

void plan_etendre(const Planche *p, int n, float y, u32 couleur, int zone)
{
    if (!p->f)
        return;
    MorceauFichier m = p->m[n];
    float bord = plan_y(zone & EN_HAUT ? y : y + m.h, zone);
    if (zone & EN_BAS)
        m.y += m.h - 1;
    m.h = 1;
    if (zone & EN_HAUT ? bord <= 0 : bord >= HAUTEUR)
        return;
    ouvrir(&p->f->texture);
    if (zone & EN_HAUT)
        rectangle(0, 0, LARGEUR, bord, couleur, &m, 0);
    else
        rectangle(0, bord, LARGEUR, HAUTEUR, couleur, &m, 0);
}

void plan_rectangle(float x, float y, float l, float h, u32 couleur, int zone)
{
    ouvrir(NULL);
    rectangle(plan_x(x), plan_y(y, zone), plan_x(x + l), plan_y(y + h, zone), couleur, NULL, 0);
}

void plan_boite_vide(float x, float y, float l, float h, u32 couleur, int zone)
{
    plan_rectangle(x, y, l, 2, couleur, zone);
    plan_rectangle(x, y + h - 2, l, 2, couleur, zone);
    plan_rectangle(x, y + 2, 2, h - 4, couleur, zone);
    plan_rectangle(x + l - 2, y + 2, 2, h - 4, couleur, zone);
}

void plan_boite(const Planche *p, int n, float x, float y, float l, float h, u32 couleur, int zone)
{
    if (!p->f || (u32)n >= p->f->n_morceaux || !(couleur >> 24) || l <= 0 || h <= 0)
        return;
    ouvrir(&p->f->texture);
    rectangle(plan_x(x), plan_y(y, zone), plan_x(x + l), plan_y(y + h, zone), couleur, &p->m[n], 0);
}

void plan_tranche(const Planche *p, int n, float x, float y, float l, float v0, float v1, u32 couleur, int zone)
{
    if (!p->f || (u32)n >= p->f->n_morceaux || l <= 0)
        return;
    MorceauFichier m = p->m[n];
    const int a = (int)(v0 * m.h + 0.5f), b = (int)(v1 * m.h + 0.5f);
    m.y += a;
    m.h = b - a;
    if (b <= a)
        return;
    ouvrir(&p->f->texture);
    rectangle(plan_x(x), plan_y(y, zone), plan_x(x + l), plan_y(y + m.h, zone), couleur, &m, 0);
}

void plan_degrade(float x, float l, u32 gauche, u32 droite)
{
    ouvrir(NULL);
    ch_reg(ch, GS_REG_PRIM, GS_SET_PRIM(4, 1, 0, 0, 1, 0, 0, 0, 0));
    for (int i = 0; i < 4; i++) {
        ch_reg(ch, GS_REG_RGBAQ, (u64)(i & 1 ? droite : gauche) | (u64)0x3f800000 << 32);
        ch_reg(ch, GS_REG_XYZ2, point(plan_x(x + (i & 1 ? l : 0)), i & 2 ? HAUTEUR : 0));
    }
    ch_fermer(ch);
    ouvert = 0;
}

void plan_fond(const Planche *p, int n, u32 couleur)
{
    plan_image(p, n, 0, 0, 1, couleur, COIN);
    float haut = plan_y(0, AU_MILIEU), bas = plan_y(272, AU_MILIEU);
    if (!p->f || haut < 1)
        return;
    MorceauFichier m = p->m[n];
    m.h = 1;
    rectangle(0, 0, LARGEUR, haut, couleur, &m, 0);
    m.y += p->m[n].h - 1;
    rectangle(0, bas, LARGEUR, HAUTEUR, couleur, &m, 0);
}

void plan_couvrir(const Planche *p, int n, float part, u32 couleur)
{
    if (!p->f)
        return;
    MorceauFichier m = p->m[n];
    int l = (int)(m.h * ecran_aspect + 0.5f);  // visible width once the height is filled
    if (l < m.l) {
        m.x += (int)((m.l - l) * part);
        m.l = l;
    }
    ouvrir(&p->f->texture);
    rectangle(0, 0, LARGEUR, HAUTEUR, couleur, &m, 0);
}

void plan_voile(u32 couleur)
{
    if (!(couleur >> 24))
        return;
    ouvrir(NULL);
    rectangle(0, 0, LARGEUR, HAUTEUR, couleur, NULL, 0);
}

void plan_bords(u32 couleur)
{
    ouvrir(NULL);
    rectangle(0, 0, LARGEUR, 4, couleur, NULL, 0);
    rectangle(0, HAUTEUR - 4, LARGEUR, HAUTEUR, couleur, NULL, 0);
    rectangle(0, 4, 4, HAUTEUR - 4, couleur, NULL, 0);
    rectangle(LARGEUR - 4, 4, LARGEUR, HAUTEUR - 4, couleur, NULL, 0);
}

void plan_video(const u8 *image)
{
    static const MorceauFichier entiere = {.l = VIDEO_L, .h = VIDEO_H};
    if (ouvert)
        ch_fermer(ch);
    aff_lier_video(ch, image);
    ch_ouvrir(ch);
    ch_reg(ch, GS_REG_PRIM, GS_SET_PRIM(6, 0, 1, 0, 0, 0, 1, 0, 0));
    rectangle(0, plan_y(0, AU_MILIEU), LARGEUR, plan_y(VIDEO_H, AU_MILIEU), BLANC, &entiere, 0);
    ch_fermer(ch);
    ouvert = 0;
    liee = NULL;
}

// The next character: its index in the font, or -1. One byte, or two from 130 up (see outils/interface.py)
static int caractere(const Planche *police, const char **texte)
{
    int n = (u8)*(*texte)++ - 32;
    if (n >= 98) {
        int suite = (u8)**texte;
        if (!suite)
            return -1;  // truncated text
        (*texte)++;
        n = 98 + (n - 98) * 255 + suite - 1;
    }
    return (u32)n < police->f->n_morceaux ? n : -1;
}

// A title stored as an image is taller than the letters: it is drawn at their height
static float ajuster(const Planche *police, int n)
{
    return police->m[n].h > police->m[0].h ? police->m[0].h / (float)police->m[n].h : 1;
}

float plan_largeur(const Planche *police, const char *texte)
{
    float l = 0;
    while (*texte) {
        int n = caractere(police, &texte);
        if (n >= 0)
            l += police->m[n].l * ajuster(police, n);
    }
    return l;
}

const char *plan_couper(const Planche *police, const char *texte, float large, int mots, char *ligne)
{
    const char *p = texte, *fin = NULL, *suite = NULL;     // the end of the last whole word, and the start of the next one
    float l = 0;
    while (*p) {
        const char *ici = p;
        int n = caractere(police, &p);
        l += n < 0 ? 0 : police->m[n].l * ajuster(police, n);
        if (mots && *ici == ' ' && ici > texte)
            fin = ici, suite = p;
        if (l > large && ici > texte) {
            p = fin ? suite : ici;
            fin = fin ? fin : ici;
            break;
        }
    }
    const int n = (*p ? fin : p) - texte;
    memcpy(ligne, texte, n);
    ligne[n] = 0;
    return p;
}

void plan_texte(const Planche *police, float x, float y, float echelle, u32 couleur, int zone, const char *texte)
{
    while (*texte) {
        int n = caractere(police, &texte);
        if (n < 0)
            continue;
        float e = echelle * ajuster(police, n);
        if (n)
            plan_image(police, n, x, y, e, couleur, zone | COIN);
        x += police->m[n].l * e;
    }
}

void plan_fin(void)
{
    if (ouvert)
        ch_fermer(ch);
    ouvert = 0;
    ch_ouvrir(ch);
    ch_reg(ch, GS_REG_CLAMP_1, 0);
    ch_fermer(ch);
    aff_test(ch, TEST_NET);
}
