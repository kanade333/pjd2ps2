// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Files made by outils/exporter_ps2.py. Addresses are relative to the start of the file.
#pragma once
#include <tamtypes.h>

typedef struct {
    char magie[4];  // DMD1
    u32 taille, n_textures, textures, n_lots, lots, n_matrices, matrices;
    u32 coiffure;      // of a head: 0 two pigtails, 1 one in the middle, 2 one on the left, COURTS without animation
    u32 reserve[3];
} ModeleFichier;

enum { COURTS = 3 };

typedef struct {
    u16 largeur, hauteur;
    u8 psm, tw, th, tbw;
    u32 pixels, taille, palette;
    u32 blocs;           // room taken in video memory, in blocks of 256 bytes
    u32 vram;            // current address (block), 0 = not in video memory
    const u8 *fichier;   // filled in at load time
} TextureFichier;

typedef struct {
    u32 texture, n_matrices;
    u8 matrices[8];
    u32 vif, qwc;             // VIF1 packets ready to send
    u32 n_sommets, n_morphs, morphs, base;
    u32 paquet, positions;    // size of a full packet, location of its first position
    char nom[24];
    u32 faces;                // 1: do not draw back faces
    u32 par;                  // vertices per packet
} LotFichier;

typedef struct {
    u32 n, indices, deltas, reserve;
} MorphFichier;

typedef struct {
    char magie[4];  // DAN2
    u32 taille, n_os;
    s32 tete, hanches, main_d, main_g, reserve;  // bone numbers, -1 if missing
    u32 n_inverses, parents, translations, inverses, os_de_bm;
    u32 n_mouvements, mouvements;                // MouvementFichier
    u32 fin;
} DanseFichier;

typedef struct {
    s32 numero;              // 1 to 24: MOUVEMENT command; 101 to 104: success; 100: failure; 0: rest
    s32 racine;              // bone that moves, -1 = none
    u32 n_images;            // one every 1/30 s
    float duree;             // seconds
    u32 quats, racines;      // s16[n_images][n_os][4], float[n_images][4]
    u32 tenue;               // 1: stays on the last frame, 0: loops
    u32 reserve;
} MouvementFichier;

// ---- scenes: outils/scene.py ----
typedef struct {
    char magie[4];             // DSC6
    u32 taille;
    u32 n_textures, textures;  // TextureFichier
    u32 n_noeuds, noeuds;      // NoeudFichier, parents first
    u32 n_pieces, pieces;      // PieceFichier, in drawing order
    u32 n_groupes, groupes;    // GroupeFichier, one per child of the root
    u32 n_couleurs, couleurs;  // SequenceFichier
    u32 n_cameras, cameras;    // CameraFichier
    float duree;               // seconds
    u32 horloges;              // HorlogeFichier of the attached objects
} SceneFichier;

typedef struct {
    float m[4][4];             // fixed matrix
    s32 parent;                // -1: none
    u32 sequence;              // SequenceFichier that replaces the matrix, 0 = none
    u32 panneau;               // 1: turns around the vertical to face the eye, 4: faces the eye; 0 = no
                               // NOEUD_UV: texture matrix, without parent
    u32 reserve;
} NoeudFichier;

enum { NOEUD_UV = 8 };

typedef struct { float duree, decalage; } HorlogeFichier;  // an object loops over its own duration

enum { CANAL_T = 1, CANAL_QUATERNION = 2, CANAL_EULER = 4, CANAL_S = 8 };
enum { PALIER, DROITE, BEZIER, ARC };                      // interpolations
enum { BOUCLE, TENUE, ALLER_RETOUR, BOUCLE_CONTINUE };     // after the last key

typedef struct {
    u32 n;                     // number of keys
    u8 canaux, it, ir, is;     // channels present, interpolation of T, R, S
    u32 mode;
    float duree, decalage, pivot[3];
    u32 temps, t, r, s;        // float[n], [n][3], [n][4], [n][3]
    u32 ct, cr, cs;            // control points of the curves, [2n][3]
    u32 horloge;               // clock number starting from 1, 0 = that of the scene
} SequenceFichier;

enum { MELANGE_AUCUN, MELANGE_NORMAL, MELANGE_ADDITIF };

typedef struct {
    s32 texture, noeud, couleur;  // -1 = none
    u32 vif, qwc, n_sommets;
    u8 melange, faces;            // faces: 1 = discard back faces
    s16 noeud_uv;                 // texture matrix, -1 = none
    float echelle_uv;
    float centre[3], rayon;       // bounding sphere, in the node's space
    u32 peau;                     // PeauFichier, 0 = rigid piece
    u32 boites;                   // rigid piece: float[n][2][4], center and half sizes of each packet
    float rang;                   // among the transparent ones: highest first, 0 = by distance
    u32 reserve;
} PieceFichier;

enum { PAQUET_QWC = 124 };        // a vertex packet of a rigid piece; the last one may be shorter

typedef struct {
    u32 n;                        // matrices, 8 at most
    s16 noeuds[8];                // the bones; -1 = stage space
    u32 inverses;                 // float[n][4][4]: base pose -> bone
    u32 reserve[2];
} PeauFichier;

typedef struct {
    u32 piece, n_pieces, noeud, n_noeuds;
    float duree;
    char nom[12];
} GroupeFichier;

typedef struct {
    s32 noeud, numero;
    float fov, pres, loin;     // horizontal angle in degrees
    u32 reserve[3];
} CameraFichier;

// ---- 2D images: outils/interface.py ----
typedef struct {
    char magie[4];             // DPL1
    u32 taille, n_morceaux, morceaux;
    TextureFichier texture;
} PlancheFichier;

typedef struct { u16 x, y, l, h; } MorceauFichier;  // x = 0xFFFF: black rectangle

// ---- a song: outils/fabriquer.py ----
typedef struct {
    s32 debut, fin;            // a shot, in the unit of the scripts
    s16 haut, bas;             // lines to keep out of the picture in 4:3, at the top and at the bottom: the stage stops before them
} PlanFichier;

typedef struct {
    char magie[4];             // CHA1
    u32 taille;
    u32 titre;                 // text
    u32 n_paroles, paroles;    // u32[n] -> texts
    u32 n_effets, effets;      // EffetFichier
    s32 micro;                 // 0 = right hand, 1 = left hand, -1 = none
    u32 cadre;                 // 1: nothing is meant to be seen outside the original 16:9 frame
    u32 clic;                  // sound effect of the presses, starting from BRUIT_CLIC
    u32 n_plans, plans;        // PlanFichier
} ChansonFichier;

// The staging of an added song: the slots its script refers to, -1 = free
enum { CLIP_DECORS = 20, CLIP_DANSES = 30 };
typedef struct {
    char magie[4];             // CLP1
    u32 taille;
    s16 decors[CLIP_DECORS], danses[CLIP_DANSES];  // dance 0: at rest
} ClipFichier;

typedef struct {
    char magie[4];             // LST1
    u32 taille, n, titres;     // TitreFichier, in menu order
} ListeFichier;

typedef struct {
    s16 numero, tempo;         // song starting from 1
    u8 etoiles[3];             // easy, normal, hard
    u8 costume;                // imposed costume + 1, 0 = free choice, 128 + n = n as long as the player keeps the original one
    u32 titre;                 // text
} TitreFichier;

enum { EFFET_UNE_FOIS = 1, EFFET_LIBRE, EFFET_BOUCLE };  // what happens at the end of its duration

enum { DEVANT, ECRAN, FOND };                           // an effect is drawn after Miku; fixed in front of the camera, on top of everything; before her

typedef struct {
    float duree;
    u8 mode, couche;
    s8 rallonge, montee;       // of a screen effect in 4:3, where it would stop short of the edges: height to add, and how far to raise it;
} EffetFichier;                // hundredths of the height, and of half the height, of the picture

// ---- pack: several files read in one go, outils/fabriquer.py ----
typedef struct {
    char magie[4];             // PAK1
    u32 taille, n, reserve;
} PaquetFichier;

typedef struct {
    char nom[20];
    u32 adresse, taille, reserve;
} PaquetEntree;

// ---- the room: outils/chambre.py ----
typedef struct { float oeil[3], cible[3], fov, pres; } VueFichier;  // fov in degrees

typedef struct {
    float debut[4], fin[4];    // she walks from one to the other: x, y, z, angle
    VueFichier vue;
    float limites[3][2];       // deviations allowed to the camera: height and turn in radians, distance
} ActiviteFichier;

typedef struct {
    float lieu[4];             // x, y, z, angle of the item
    VueFichier vue;
    s32 premier, nombre;       // possible items
} PlaceFichier;

typedef struct { u32 titre; s32 fichier; } MusiqueFichier;  // bgmNN.mus, -1 = none

typedef struct {
    char magie[4];             // CHB1
    u32 taille;
    u32 activites;             // ActiviteFichier[10], the last three are rare
    u32 places;                // PlaceFichier[6]: the whole room, then the five items
    u32 styles, objets;        // u32[] -> texts
    u32 n_musiques, musiques;
    float gestes[2], sejour[2];  // seconds between two gestures, and before changing activity
    VueFichier survol;         // while she walks
    u8 rare[2];                // chances out of 100 of a rare activity, without then with all the songs cleared
    u8 heures[5];              // the hour when each line of the draw starts (the last one the evening before)
    u8 tirage[5][7];           // out of 100, cumulative
    u8 pas[10];                // first of the two footstep sounds of each room style, starting from BRUIT_CHAMBRE
} ChambreFichier;

typedef struct {               // a line of a gesture's script (acte.bin); -1 = change nothing
    float date;
    s32 regard;
    float saut, saut_ligne;      // saut < 0: resume at instant -saut, at this line
    s32 expression, yeux;
    float yeux_duree;
    s32 bouche;
    float bouche_duree;
    s32 mains[2];
    s32 bulle, bruit;          // bulle: -2 = change nothing, -1 = clear it
} LigneActe;

// ---- credits: outils/generique.py ----
typedef struct {
    float date, pause;         // seconds: when it is in its place, and how long it stays there
    float vitesse;             // pixels per second, to the left
    s16 x, y, l, h;            // its place and size, in an image of 480 x 272 pixels
    u32 couleur;
    u32 texte;                 // u16[n]: pieces of noms.pln, 0 = space
    u16 n, logo;               // characters; or logoN.pln, 0 = text
} LigneGenerique;

typedef struct {
    float date, fondu;         // seconds
    u32 numero;                // cielN.pln; there are two per landscape
} CielGenerique;

typedef struct {
    char magie[4];             // GEN2
    u32 taille;
    u32 n_lignes, lignes;      // LigneGenerique, in the order they enter the image
    u32 n_ciels, ciels;        // CielGenerique, the first one from the very start
    float merci, fin;          // seconds
    u8 formes[13][4];          // per animation of hachune.dan: face, eyebrows, right hand, left hand; too large = base shape
} GeneriqueFichier;

// ---- tables and positions: outils/tables.py ----
typedef struct { float x, y; } Lieu;       // a point of the original screen, 480 x 272

typedef struct {
    float fov, pres, loin;                 // default camera; horizontal angle in degrees
    float fenetres[4];                     // COOL, FINE, SAFE, SAD: seconds before or after the exact instant
    s32 en_vol;                            // notes at once
    float trainees[4][3];                  // color of each button
    s32 distance, amplitude, ondulation;   // flight of the notes of a level written on the console
    s32 points[9], vie[9], images[9];      // per judgement
    s32 vie_debut, vie_max;
    float standard, great, great_chance;   // share of the possible score required
    s32 notes_chance;                      // great_chance is enough from this many notes during the Chance Time
    s32 par_dizaine, dizaines;             // extra points per note and per ten notes of the combo, up to this many tens
    s32 par_chance, chances;               // during the Chance Time: per note of the combo, up to this many notes
    s32 combo_visible;                     // the combo is displayed from this point on
} TablesNotes;

typedef struct {
    float oeil[3], cible[3];
    s32 mains[2], expression, bouche, regard;  // -1 = at rest
    float bouche_duree, regard_duree, regard_force;
} PoseFichier;

typedef struct {
    s32 parametres[34];                    // how many, for each script command
    float faces[13][7], sourcils[13][5];   // weights of the morphs, per expression
    PoseFichier poses[5];                  // the results scene, per rank
    float toile_oeil[3], toile_cible[3];   // camera of its backdrop
    float echec_haut;                      // height the camera of a failure looks at first
    float autre_main;                      // PERFECT: seconds before the right hand changes
    float attentes[5];                     // seconds before the panel, per rank
    float ombre;                           // height of her shadow, until the script gives another one
} TablesClip;

typedef struct {                           // during a song, with the banners in view
    Lieu jauge, score, jugement, icone, titre, paroles;
    float score_pas;
    Lieu combo;                            // the word, relative to the number
    float bonus_pas, bonus_y;
    Lieu chance, annonce, gains;
    float haut[2], bas[2];                 // Chance Time bands: where they start from, where they stop
    float paroles_clip, pause;             // height of the lyrics under a clip, where they are centered; width of the pause window
} TablesPartie;

typedef struct {
    Lieu titre, ligne, barre, fleches[2], bouts[2];
    float pas;                             // from one line to the next
    struct { float ecart, opacite; } lignes[10];  // from top to bottom of the list
} TablesListe;

typedef struct {
    Lieu logo, presser, invitation;
    float lettres_x[10];                   // those of the loading screen
    s32 lettres[10];
    float lettres_y;
    Lieu panneau[9], vignette;             // pieces of libre.pln, and the song's picture
    float boutons_x[3], noms_x[3], boutons_y, noms_y, milieu;
} TablesMenu;

typedef struct {
    Lieu morceaux[26];                     // of depart.pln
    Lieu etoiles, score, combo, reussites;
    float etoiles_pas, chiffres_pas;
} TablesDepart;

typedef struct {
    Lieu pied, cadre, niveau, rang_debut, rang, bande;
    Lieu nombres;
    float petits_pas, lignes_pas, grands_pas, grands_bas;
    Lieu etoiles;
    float etoiles_pas;
    Lieu bouton;
    float boutons_pas;
    Lieu titre, choix[2];
} TablesResultats;

typedef struct { s32 chanson, costume, niveau, genre, valeur; } Condition;  // AVEC_TOUTES: the first `genre` songs, `valeur` clears of each

typedef struct {
    s32 n_suites, suites[40][3];           // song cleared, number of times on NORMAL, song it unlocks
    Condition costumes[53][2];
    s32 couleurs[36];                      // of each song, starting from 1
    s32 par_couleur[6], tout_normal, tout_hard;  // costumes won with a GREAT on all these songs
    s32 duo[2];                            // the two songs of a CES_DEUX condition
    struct { s32 n, objets[28]; } lots[5]; // room items, drawn at random from one of these lists
    s32 chances[4];                        // out of 100
    s32 poster, poster_fin, poster_image;  // these items also give a gallery picture
    s32 images[5][3];                      // song, first picture, end
    s32 demos[6];
    u8 chansons[36], objets[122], tenues[53], reserve, vues[198], reserve_2[2];  // 1: unlocked in a new game
} TablesGains;

typedef struct {                           // the pace of the game, in seconds unless stated otherwise
    float entree, pause;                   // a song: its white veil fades away; START does nothing until then
    float bandeaux[2];                     // the banners slide: at the start of a song, then around a Chance Time
    float mot;                             // a judgement word stays this long
    s32 combo;                             // every note shows the burst of the tens from this combo on; 0: never
    float noir, fin;                       // after the last note: fade to black; then the results scene
    float rang;                            // the rank slides into place
    float voile;                           // opacity of the veil behind the pause window
    float marche, pas;                     // Miku in her room: units per second; time between two footsteps
    float activite[2];                     // white fade between two activities: ordinary, after a rare one
    float chance;                          // the bands of a Chance Time slide in, or out
    float chute;                           // a failure: the camera goes down with her
} TablesRythme;

typedef struct {
    char magie[4];                         // TAB1
    u32 taille;
    TablesNotes notes;
    TablesClip clip;
    TablesPartie partie;
    TablesListe liste;
    TablesMenu menu;
    TablesDepart depart;
    TablesResultats resultats;
    TablesGains gains;
    TablesRythme rythme;
} TablesFichier;

#define DANS(f, adresse, type) ((type *)((u8 *)(f) + (adresse)))
