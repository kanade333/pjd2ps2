// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Visual Library: the pictures and the films of both games, page after page, as in extend. A small picture grows to the whole screen; the loading screens of the game are chosen here.
#include <stdio.h>
#include <string.h>
#include "temps.h"
#include "jeu.h"
#include "menus.h"
#include "film.h"
#include "generique.h"
#include "musique.h"
#include "sauvegarde.h"
#define N_PAGES N_ELEMENTS(biblio_pages)
#define A_LA(t, i) ((t)[(i) >> 5] >> ((i) & 31) & 1)
#define METTRE(t, i) ((t)[(i) >> 5] |= 1u << ((i) & 31))
static const f32 GLISSE = .5f, ZOOM = .5f, RETOUR = .4f;   // a page or a picture gives way to the next one; a picture grows; it goes back to its place
static Image petites, pieces, noms_, grande[2]; static int grande_i[2];   // grande_i: which pictures they are
static int page_, ici;                                    // the page on the screen, the picture of the cursor in it
static struct { int sens, avant; u64 d; } tourne;         // the page is turning: 1 = to the next one, -1 = to the one before
enum { V_RIEN, V_OUVRE, V_LA, V_PASSE, V_FERME };
static struct { int etat, k, sens; u64 d; } vue;          // the big picture, grande[k]
static f32 depuis(u64 d) { return ticks_to_microsecs(gettime() - d) * 1e-6f; }
static int numero(void) { return biblio_pages[page_][0] + ici; }
static int ouverte(int i) { return !s_.boutique.verrou || biblio[i].genre != IM_CHARGEMENT || A_LA(s_.biblio.eues, biblio[i].image); }   // where things are won one after the other, a loading screen is there once the game has shown it
int images_ouvertes(void) { int n = 0; for (int i = 0; i < N_BIBLIO; i++) n += ouverte(i); return n * 100 / N_BIBLIO; }
int image_au_hasard(void)                                 // the next loading screen: one of those the player has chosen, any of them if none is
{
    static u32 g; if (!g) g = gettime(); g = g * 1103515245 + 12345; u8 v[N_IMAGES]; int n = 0; for (int i = 0; i < N_IMAGES; i++) if (A_LA(s_.biblio.choisies, i)) v[n++] = i;
    int i = n ? v[(g >> 16) % n] : (g >> 16) % N_IMAGES; METTRE(s_.biblio.eues, i); return i;
}
static void grille(int p, f32 dx, int curseur_)
{
    f32 c = 33 + dx + 70 * (curseur_ % 6), l = 58 + 41 * (curseur_ / 6); if (curseur_ >= 0) coin(&pieces, 0, 17, 76, 46, c - 6, l - 7, 0xFFFFFFFF);
    for (int i = 0; i < biblio_pages[p][1]; i++) {
        int k = biblio_pages[p][0] + i, la = ouverte(k); f32 x = 33 + dx + 70 * (i % 6), y = 58 + 41 * (i / 6); if (x > 480 || x < -64) continue;
        if (la) poser(&petites, k % 16 * 64 + .5f, k / 16 * 32 + .5f, 63, 31, x + 32, y + 16, 64, 32, 0xFFFFFFFF); else coin(&pieces, 76, 17, 64, 32, x, y, 0xFFFFFFFF);
        if (la && biblio[k].genre == IM_CHARGEMENT && A_LA(s_.biblio.choisies, biblio[k].image)) coin(&pieces, 76, 49, 64, 32, x, y, 0xFFFFFFFF);
        if (la && !A_LA(s_.biblio.vues, k)) coin(&pieces, 140, 17, 15, 5, x, y - 6, 0xFFFFFFFF);
    }
}
static const struct { u8 i; s8 film; const char *nom; } films[] = {{34, 0, "OP demo movie"}, {35, -1, "Staff credits"}, {36, 2, "Bonus movie 1"}, {37, 3, "Bonus movie 2"}, {243, 1, "OP demo movie"}, {244, -2, "Staff credits"}};   // film: -1, -2: the credits of extend, of 2nd
static int film_de(int i) { int k = 0; while (films[k].i != i) k++; return k; }
static void contenu(void)                                 // everything between the title and the help bar; also under a question
{
    static const char *const genres[] = {"Loading screens", "Room items", "Edit backgrounds", "SG illustrations"}; char t[24]; int k = numero(), g = biblio[k].genre; snprintf(t, sizeof t, "Page   %2d / %2d", page_ + 1, N_PAGES); sous_titre(t);
    f32 s = tourne.sens ? (depuis(tourne.d) - .07f) / GLISSE : 1; if (s >= 1) tourne.sens = 0; else if (s < 0) s = 0;
    if (tourne.sens) { grille(tourne.avant, -480 * s * tourne.sens, -1); grille(page_, 480 * (1 - s) * tourne.sens, -1); } else { grille(page_, 0, ici); coin(&pieces, 467, 0, 18, 30, 7, 121, 0xFFFFFFFF); coin(&pieces, 489, 0, 18, 30, 454, 121, 0xFFFFFFFF); }
    coin(&pieces, 0, 0, 460, 17, 10, 224, 0xFFFFFFFF); ecrire(0, 240, 233, 12, 1, 0xFFFFFFFF, "%d%%", images_ouvertes()); if (tourne.sens) return;
    ecrire(0, 107, 233, 12, 1, 0xFFFFFFFF, "%s", g == IM_FILM ? films[film_de(k)].nom : genres[g]);
    if (auteurs[k].l && ouverte(k)) { poser(&noms_, auteurs[k].x, auteurs[k].y, auteurs[k].l, 13, 372.5f, 232.5f, auteurs[k].l, 13, 0xFFFFFFFF); return; }
    ecrire(0, 372, 233, 12, 1, 0xFFFFFFFF, "%s", g == IM_FILM || !ouverte(k) ? FERME : k < films[4].i && k >= 38 ? "Project DIVA 2nd" : "Project DIVA extend");
}
static void poser_grande(int k, f32 x, f32 y, f32 e, int a)  // three pictures of extend are narrower than the screen, between two black bands, though their files fill it
{
    int i = grande_i[k], l = i == 2 ? 384 : i == 5 ? 387 : i == 10 ? 385 : 480; Image *g = &grande[k]; f32 w = 96 + 384 * e, h = 54.4f + 217.6f * e; if (l < 480) rectangle(x - w / 2, y - h / 2, w, h, a); poser(g, 0, 0, g->l, g->h, x, y, w * l / 480, h, 0xFFFFFF00 | a);
}
static void image_vue(void)                               // it grows from its small one while it appears; the next one pushes it out of the screen
{
    f32 s = depuis(vue.d), e = vue.etat == V_OUVRE ? s / ZOOM : vue.etat == V_FERME ? 1 - s / RETOUR : 1, x = 65 + 70 * (ici % 6), y = 74 + 41 * (ici / 6); if (e > 1) e = 1; if (e < 0) e = 0;
    if (vue.etat == V_PASSE) { f32 q = s < GLISSE ? s / GLISSE : 1; poser_grande(!vue.k, 240 - 480 * q * vue.sens, 136, 1, 255); poser_grande(vue.k, 240 + 480 * (1 - q) * vue.sens, 136, 1, 255); }
    else poser_grande(vue.k, x + (240 - x) * e, y + (136 - y) * e, e, 255 * (vue.etat == V_FERME ? .2f + .8f * e : e));
    if (s >= (vue.etat == V_PASSE ? GLISSE : vue.etat == V_FERME ? RETOUR : ZOOM)) vue.etat = vue.etat == V_FERME ? V_RIEN : V_LA;
}
static void dessiner(void)
{
    static const Aide a[] = {{15, "Move"}, {A_AVANT, ""}, {A_APRES, "Switch"}, {A_ECOUTER, "Select / Unselect"}, {A_OK, "View"}, {A_RETOUR, "Back"}, {A_REMETTRE, "Unselect all"}, {0, "Select all"}}, s[] = {{A_AUTRE, ""}, {A_EDITER, "Unselect all"}, {0, "Select all"}}; static Aide b[9]; memcpy(b, a, sizeof a);
    int n = 8; if (manette.active == M_WIIMOTE) { memcpy(b + 6, s, sizeof s); n = 9; } b[n - 1].action = menu_start();   // the Wii Remote alone: A and B together
    if (vue.etat != V_LA && vue.etat != V_PASSE) { page_avec("Visual Library", 1); contenu(); aide(b, n); } if (vue.etat) image_vue(); montrer();
}
static int lire_grande(int i, int k)                      // meanwhile the page goes on moving
{
    char f[24]; snprintf(f, sizeof f, "image_%03d.tex", biblio[i].image); pendant = dessiner; int r = image_relire(&grande[k], f); pendant = NULL; if (!r) grande_i[k] = i; DIRE("library picture %d %s\n", i, r ? "fails" : f); if (!r) METTRE(s_.biblio.vues, i); return r;
}
static int voisine(int i, int sens) { int k = i; do k = (k + sens + N_BIBLIO) % N_BIBLIO; while (k != i && (biblio[k].image < 0 || !ouverte(k))); return k; }
static void aller(int i) { for (page_ = 0; i >= biblio_pages[page_][0] + biblio_pages[page_][1]; page_++); ici = i - biblio_pages[page_][0]; }
static void lire_boutons(void) { manettes_perso = 2; menu_image(); manettes_perso = 0; }
static void film(int k)                                   // white comes over the page and stays a moment, then the film; the page comes out of white
{
    son_bruit(B_OK); musique_baisser(.47f); for (int i = 1; i <= 30; i++) { lire_boutons(); film_avancer(films[k].film); blanc = i < 28 ? i / 28.f : 1; dessiner(); } for (int i = 0; i < 2; i++) image_rendre(&grande[i]); METTRE(s_.biblio.vues, films[k].i);
    film_jouer(films[k].film); son_sortie("m_galerie.adx", 80); sortir_du_blanc(5, 28); DIRE("page library\n");
}
static void credits(int k)                                // a loading picture at once when the question goes, then white, and they come out of it
{
    for (int i = 0; i < 2; i++) image_rendre(&grande[i]); METTRE(s_.biblio.vues, films[k].i); film_oublier(); menu_chargement_doux(); attente_tenir(.5f); if (films[k].film == -1) attente_fondre(BLANC, 6); else attente_fondre(0, 2);   // extend: the white rises over the picture, 2nd: it is there at once
    generique(films[k].film == -1 ? 0 : 1); menu_chargement(); attente_tenir(1.8f); son_sortie("m_galerie.adx", 100);   // a loading picture behind them too
    DIRE("page library\n");
}
void page_images(void)                                    // called while the screen is white, or shows a loading picture; when it ends the next one can be shown at once
{
    if (!attente_la()) { menu_chargement(); attente_tenir(1.6f); } son_sortie("m_galerie.adx", 100); if (image(&petites, "biblio.tex") || image(&pieces, "galerie.tex") || image(&noms_, "auteurs.tex")) DIRE("library fails\n");
    page_ = ici = 0; tourne.sens = 0; vue.etat = V_RIEN; page_dessous = contenu; menu_arrive(0); DIRE("page library\n");
    for (;;) {
        lire_boutons(); u32 m = menu_boutons(1); int k = numero(), n = biblio_pages[page_][1], x = ici % 6, y = ici / 6; if (tourne.sens || vue.etat == V_OUVRE || vue.etat == V_PASSE || vue.etat == V_FERME) m = 0;
        if (vue.etat) {
            int sens = m & A_DROITE ? 1 : m & A_GAUCHE ? -1 : 0, v = sens ? voisine(k, sens) : k;
            if (m & (A_OK | A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); vue.etat = V_FERME; vue.d = gettime(); }
            else if (v != k) { son_bruit(B_CURSEUR); if (!lire_grande(v, !vue.k)) { vue.k ^= 1; vue.etat = V_PASSE; vue.sens = sens; vue.d = gettime(); aller(v); } }
        } else if (m & (A_RETOUR | A_QUITTER)) { son_bruit(B_RETOUR); if (menu_question(page_sortie ? page_sortie : "Return to Home?", NULL, NULL)) break; DIRE("page library\n"); continue; }
        else if (m & (A_AVANT | A_APRES)) { tourne.avant = page_; tourne.sens = m & A_APRES ? 1 : -1; tourne.d = gettime(); page_ = (page_ + tourne.sens + N_PAGES) % N_PAGES; n = biblio_pages[page_][1]; if (ici >= n) ici = n - 1; son_bruit(B_PAGE); DIRE("library page %d\n", page_ + 1); }
        else if (m & A_OK && ouverte(k)) {
            if (biblio[k].genre == IM_FILM) { k = film_de(k); if (films[k].film >= 0) film(k); else { son_bruit(B_OK); if (menu_question("Watch the staff credits?", NULL, NULL)) credits(k); else DIRE("page library\n"); } continue; }
            son_bruit(B_OK); if (!lire_grande(k, 0)) { vue.k = 0; vue.etat = V_OUVRE; vue.d = gettime(); }
        } else if (m & A_ECOUTER) { if (biblio[k].genre == IM_CHARGEMENT && ouverte(k)) s_.biblio.choisies[biblio[k].image >> 5] ^= 1u << (biblio[k].image & 31); }   // the three buttons of the choice make no sound
        else if (m & A_REMETTRE) memset(s_.biblio.choisies, 0, sizeof s_.biblio.choisies);
        else if (m & A_PAUSE) { for (int i = 0; i < N_IMAGES; i++) if (!s_.boutique.verrou || A_LA(s_.biblio.eues, i)) METTRE(s_.biblio.choisies, i); }
        else { x = menu_bouger(x, n - 6 * y < 6 ? n - 6 * y : 6, A_GAUCHE, A_DROITE); y = menu_bouger(y, (n - x + 5) / 6, A_HAUT, A_BAS); ici = 6 * y + x; }
        k = numero(); if (!vue.etat && !tourne.sens && biblio[k].genre == IM_FILM && ouverte(k) && films[film_de(k)].film >= 0) film_prevoir(films[film_de(k)].film);   // the sound of the video under the cursor is read while the page is there
        dessiner();
    }
    film_oublier(); page_dessous = NULL; if (!page_sortie) { sauvegarde_ecrire(); menu_chargement(); } image_rendre(&petites); image_rendre(&pieces); image_rendre(&noms_); for (int i = 0; i < 2; i++) image_rendre(&grande[i]);
}
