// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "interface.h"
#include "camera.h"
#include "fenetre.h"
#include "notes.h"
#include "planche.h"
#include "pv.h"
#include "tables.h"
#include <string.h>

// pieces of pv_sprite01
enum { B_HAUT, B_BAS, JAUGE = 1, ALERTE = 17, JAUGE_PLEINE = 16, JAUGE_LUEUR = 17, JUGEMENTS = 21, ALERTE_HAUT = 28, ALERTE_BAS,
       ICONE_TITRE, FLECHES, ICONE_NOTE = 37, ICONE_DANGER = 39, JAUGE_LUEUR_2 };
// pieces of pv_num
enum { N_COMBO = 0, N_SCORE = 10, N_CHANCE = 20, N_BONUS = 30, N_PLUS = 40, COMBO_LUEUR, CHANCE_DEBUT, CHANCE_FIN,
       BANDE_HAUT, BANDE_BAS, MOT_COMBO, ICONE_CHANCE };

static Planche hud, chiffres;
static float bande_haut, bande_bas;  // height of the banners; each element slides with its own
#define police fen_police
#define LIEUX (&tables->partie)

static struct {
    char titre[128];                // that of a level can be 40 signs of 3 bytes
    const char *paroles;
    int spectacle;
    s32 fin;                        // the song is over since then: everything stops; 0: not yet
    s32 glisse_date; float glisse_duree; int montre;
    int jugement; s32 jugement_date;
    int combo; float combo_x, combo_y; s32 combo_date;
    int bonus; float bonus_x, bonus_y; s32 bonus_date;
    int chance, chance_points; s32 chance_date, chance_debut;   // 0 never, 1 in progress, 2 over
    int niveau, sens; s32 niveau_date;
    int score, score_vise; s32 score_date;
} h;

int interface_charger(void)
{
    if (!planche_charger(&hud, "hud.pln") || !planche_charger(&chiffres, "chiffres.pln"))
        return 0;
    bande_haut = hud.m[B_HAUT].h;
    bande_bas = hud.m[B_BAS].h;
    return 1;
}

void interface_debut(const char *titre, int spectacle)
{
    memset(&h, 0, sizeof h);
    h.spectacle = spectacle;
    strncpy(h.titre, titre ? titre : "", sizeof h.titre - 1);
    h.jugement = -1;
    h.niveau = -1;
}

void interface_fin(s32 date) { h.fin = date > 0 ? date : 1; }

void interface_glisser(s32 date, float duree, int montrer)
{
    h.glisse_date = date;
    h.glisse_duree = duree;
    h.montre = montrer;
}

void interface_jugement(int code, s32 date)
{
    h.jugement = tables->notes.images[code];
    h.jugement_date = date;
}

void interface_score(int score) { h.score_vise = score; }
void interface_paroles(const char *texte) { h.paroles = texte; }

void interface_chance(int debut, int points, s32 date)
{
    if (!debut && h.chance != 1)
        return;
    h.chance = debut ? 1 : 2;
    h.chance_points = points;
    h.chance_date = date;
    if (debut) {
        h.chance_debut = date;
        h.jugement = -1;
        h.combo = h.bonus = 0;
    } else {
        h.score = 0;                // the counter climbs again from nothing
        h.score_date = date;
    }
    interface_glisser(date, tables->rythme.bandeaux[1], !debut);
}

void interface_vie(int vie, s32 date)
{
    int n = vie * 16 / (tables->notes.vie_max + 1);  // sixteen images of the gauge
    n = n < 0 ? 0 : n > 15 ? 15 : n;
    if (n == h.niveau)
        return;
    h.sens = h.niveau < 0 ? 0 : n > h.niveau ? 1 : -1;
    h.niveau = n;
    h.niveau_date = date;
}

static float depuis(s32 date, s32 t) { return (t - date) / (float)SECONDE; }

// 0 -> 1 -> 0 ..., one half-period in `duree`
static float va_et_vient(float s, float duree)
{
    s /= duree;
    int n = (int)s;
    s -= n;
    return n & 1 ? 1 - s : s;
}

static float palier(float s, float duree) { return s <= 0 ? 0 : s >= duree ? 1 : s / duree; }

static int nombre(int n, int *r)  // digits, units first
{
    int k = 0;
    do
        r[k++] = n % 10;
    while ((n /= 10) > 0 && k < 9);
    return k;
}

Lieu interface_combo(int n, float x, float y, s32 date)
{
    h.combo = n;
    h.combo_x = x;
    h.combo_y = y - 20;
    h.combo_date = date;
    return (Lieu){h.combo_x, h.combo_y};
}

void interface_bonus(int n, float x, float y, s32 date)
{
    h.bonus = n;
    h.bonus_x = x;
    h.bonus_y = y;
    h.bonus_date = date;
}

static void bandeaux(s32 t, float m)
{
    float haut = -bande_haut * (1 - m), bas = 272 - bande_bas * m;
    plan_image(&hud, B_HAUT, 0, haut, 1, BLANC, COIN | EN_HAUT);
    plan_etendre(&hud, B_HAUT, haut, BLANC, EN_HAUT);
    plan_image(&hud, B_BAS, 0, bas, 1, BLANC, COIN | EN_BAS);
    plan_etendre(&hud, B_BAS, bas, BLANC, EN_BAS);
    if (h.niveau >= 0 && h.niveau < 4 && !h.fin && !((int)(depuis(h.niveau_date, t) * 4) & 1)) {
        plan_image(&hud, ALERTE_HAUT, 0, haut, 1, BLANC, COIN | EN_HAUT);
        plan_etendre(&hud, ALERTE_HAUT, haut, BLANC, EN_HAUT);
        plan_image(&hud, ALERTE_BAS, 0, bas, 1, BLANC, COIN | EN_BAS);
        plan_etendre(&hud, ALERTE_BAS, bas, BLANC, EN_BAS);
    }
}

static void jauge(s32 t, float m)
{
    Lieu l = LIEUX->jauge;
    float s = depuis(h.niveau_date, t);
    int n = h.niveau;
    if (n < 0)
        return;
    l.y += bande_bas * (1 - m);
    if (n > 0)
        plan_poser(&hud, n == 15 ? JAUGE_PLEINE : n < 4 ? ALERTE + n : JAUGE + n, l, BLANC, EN_BAS);
    if (n == 15 && !h.fin) {
        float a = va_et_vient(s, 0.75f) * 0.5f;
        plan_poser(&hud, JAUGE_LUEUR, l, opacite(a), EN_BAS);
        plan_poser(&hud, JAUGE_LUEUR_2, l, opacite(0.5f - a), EN_BAS);
    }
    if (n < 4)
        plan_poser(&hud, ICONE_DANGER, l, BLANC, EN_BAS);
    else if (h.sens && s < 1)
        plan_poser(&hud, FLECHES + (int)(s * 10) % 5, l, BLANC, EN_BAS | (h.sens < 0 ? RETOURNE : 0));
    else if (n == 15)
        plan_poser(&hud, ICONE_NOTE, l, BLANC, EN_BAS);
}

static void score(s32 t, float m)
{
    // the counter catches up with the real score, thirty times per second
    if (t < h.score_date)
        h.score = h.score_vise, h.score_date = t;
    for (; t - h.score_date >= SECONDE / 30; h.score_date += SECONDE / 30) {
        int d = h.score_vise - h.score;
        h.score += d <= 20 ? d : d <= 140 ? 20 : d * 2 / 5;
    }
    int r[9] = {0};
    nombre(h.score > 9999999 ? 9999999 : h.score, r);
    for (int i = 0; i < 7; i++)
        plan_image(&chiffres, N_SCORE + r[i], LIEUX->score.x - LIEUX->score_pas * i, LIEUX->score.y - bande_haut * (1 - m), 1, BLANC, EN_HAUT);
}

static void combo(s32 t)
{
    // large for a tenth of a second, especially the tens, then at its size; it fades to a half and is gone
    float s = depuis(h.combo_date, t), a = 1 - 0.5f * palier(s - 0.2f, 0.2f);
    if (h.combo < 1 || s < 0 || s >= 13 / 30.0f)
        return;
    int rond = h.combo % 10 == 0, cent = h.combo >= 100, grand = s < 0.1f;
    float e = (!grand ? 1 : rond ? 2 : 1.4f) + (h.combo % 50 ? 0 : 0.2f), pousse = !grand ? 0 : cent ? 10 : rond ? 6 : 0;
    float x = h.combo_x + LIEUX->combo.x + pousse, y = h.combo_y + LIEUX->combo.y;
    if (!rond && !cent)
        plan_image(&chiffres, COMBO_LUEUR, x, y, 1, opacite(a), 0);
    plan_image(&chiffres, MOT_COMBO, x, y, 1, opacite(a), 0);
    int r[9] = {0}, n = nombre(h.combo, r);
    for (int i = 0; i < n && i < 4; i++)
        plan_image(&chiffres, N_COMBO + r[i], h.combo_x - 16 * i + (i == 0 ? pousse : i == 1 && cent ? pousse / 2 : 0), h.combo_y, e, opacite(a), 0);
}

static void bonus(s32 t)
{
    float s = depuis(h.bonus_date, t);
    if (h.bonus <= 0 || s < 0 || s >= 1)
        return;
    int r[9], n = nombre(h.bonus, r);
    float pas = LIEUX->bonus_pas, x = h.bonus_x + n * pas / 2, y = h.bonus_y + LIEUX->bonus_y - 30 * s;
    for (int i = 0; i < n; i++, x -= pas)
        plan_image(&chiffres, N_BONUS + r[i], x, y, 1, BLANC, 0);
    plan_image(&chiffres, N_PLUS, x, y, 1, BLANC, 0);
}

// The black bands go to the edge of the screen: what is drawn on them, at the bottom, only keeps half of the margin and stays in their middle
static float chance(s32 t)  // returns that margin
{
    if (!h.chance)
        return 1;
    float duree = tables->rythme.chance, s = depuis(h.chance_date, t), m = h.chance == 1 ? palier(s, duree) : 1 - palier(s, duree);
    if (m > 0) {
        const float *u = LIEUX->haut, *v = LIEUX->bas;
        float haut = u[0] + (u[1] - u[0]) * m, bas = v[0] + (v[1] - v[0]) * m;
        plan_rectangle(0, -200, 480, 200 + haut + 26, 0x80000000, EN_HAUT);
        plan_rectangle(0, bas - 26, 480, 200, 0x80000000, EN_BAS);
        float la = depuis(h.chance_debut, t) - duree, a = la > 0 ? 1 - 0.5f * va_et_vient(la, 1) : 1;
        plan_marge(1 - m / 2);
        plan_image(&chiffres, ICONE_CHANCE, LIEUX->chance.x, LIEUX->chance.y + bas - v[1], 1, opacite(a), EN_BAS);
        plan_marge(1);
    }
    return 1 - m / 2;
}

static void annonce(s32 t)  // CHANCE TIME, then its end with what it brought
{
    float s = depuis(h.chance_date, t), a = palier(s, 0.5f) - palier(s - 2.5f, 0.5f);
    if (!h.chance || a <= 0)
        return;
    plan_poser(&chiffres, h.chance == 1 ? CHANCE_DEBUT : CHANCE_FIN, LIEUX->annonce, opacite(a), 0);
    int r[9], n = h.chance == 2 && h.chance_points > 0 ? nombre(h.chance_points, r) : 0;
    for (int i = 0; i < n; i++)
        plan_image(&chiffres, N_CHANCE + r[i], LIEUX->gains.x + (n * 0.5f - 0.5f - i) * LIEUX->bonus_pas, LIEUX->gains.y, 1, opacite(a), 0);
}

void interface_dessiner(Chaine *c, s32 t)
{
    if (h.fin)
        t = h.fin;
    float m = palier(depuis(h.glisse_date, t), h.glisse_duree > 0 ? h.glisse_duree : 0.001f);
    if (!h.montre)
        m = 1 - m;
    plan_debut(c);
    plan_marge(m);
    if (m > 0) {
        bandeaux(t, m);
        jauge(t, m);
        float s = depuis(h.jugement_date, t);
        if (h.jugement >= 0 && s >= 0 && s < tables->rythme.mot)
            plan_image(&hud, JUGEMENTS + h.jugement, LIEUX->jugement.x, LIEUX->jugement.y + bande_bas * (1 - m), s < 1 / 30.0f ? 1.2f : 1, BLANC, EN_BAS);
        score(t, m);
    }
    plan_marge(1);
    float marge = chance(t);
    combo(t);
    annonce(t);
    bonus(t);
    float haut = h.chance ? 1 : m;  // the title stays on the black band
    if (haut > 0) {
        plan_marge(haut);
        plan_image(&hud, ICONE_TITRE, LIEUX->icone.x, LIEUX->icone.y - bande_haut * (1 - haut), 1, BLANC, EN_HAUT);
        if (!h.fin && haut >= 1) {  // written once the banner is in place
            plan_texte(&police, LIEUX->titre.x + 1, LIEUX->titre.y + 1, 1, 0x40000000, EN_HAUT, h.titre);
            plan_texte(&police, LIEUX->titre.x, LIEUX->titre.y, 1, BLANC, EN_HAUT, h.titre);
        }
    }
    plan_marge(marge);
    if (h.fin)
        ;
    else if (h.paroles && h.spectacle)
        plan_texte(&fen_grande, (int)(240 - plan_largeur(&fen_grande, h.paroles) / 2), LIEUX->paroles_clip, 1, BLANC, EN_BAS, h.paroles);
    else if (h.paroles) {
        plan_texte(&police, LIEUX->paroles.x + 1, LIEUX->paroles.y + 1, 1, 0x60000000, EN_BAS, h.paroles);
        plan_texte(&police, LIEUX->paroles.x, LIEUX->paroles.y, 1, BLANC, EN_BAS, h.paroles);
    }
    plan_fin();
}
