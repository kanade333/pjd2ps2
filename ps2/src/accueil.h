// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The home screen of the disc's game: Miku floats in front of her green background, and the pages slide in on the left.
// Also the first pages of the editor, which share its frames.
#pragma once
#include "affichage.h"
#include "manette.h"

enum { ACC_RIEN, ACC_CHANSON, ACC_CHAMBRE, ACC_EDITEUR, ACC_GALERIE, ACC_TITRE, ACC_NIVEAU, ACC_SORTIE };  // where to go: a song, the editor's pages,
                                                                                                       // a level of the player, back home
enum { PG_ACCUEIL, PG_LIBRE, PG_MODULE, PG_OPTIONS, PG_MODES, PG_CHOIX, N_PAGES };
enum { MODE_CREER, MODE_CONTINUER, MODE_JOUER, MODE_REGARDER, N_MODES };       // of the editor

int accueil_charger(void);                       // its files and the costume; 0: unreadable
void accueil_liberer(void);
void accueil_nouvelle_partie(int nouvelle);        // before the first home screen; nouvelle: it will show its first message
void accueil_musique(int page);                    // before the page opens; Free Play does it by itself
void accueil_image(void);                          // time goes by, nobody can press anything any more
void accueil_debut(int page);                    // PG_ACCUEIL, PG_LIBRE (back from a song) or PG_MODES
int accueil_avancer(const Manette *m);
void accueil_dessiner(Chaine *c);
void accueil_fond(Chaine *c);                    // its background alone, for the gallery
void accueil_choisir(int chanson, int niveau);   // the one the list starts from
int accueil_chanson(void);
int accueil_niveau(void);
int accueil_clip(void);                          // 1: PV Mode
int accueil_mode(void);
