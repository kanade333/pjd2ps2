// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Original song scripts (.dsc), read as they are: a code, then its parameters.
// Command names from the DIVA games community (see Project DS, by Hydr8gon: https://github.com/Hydr8gon/Project-DS).
#pragma once
#include <tamtypes.h>

enum {
    CMD_FIN, CMD_TEMPS, CMD_MIKU_POSITION, CMD_MIKU_ROTATION, CMD_MIKU_VISIBLE, CMD_MIKU_OMBRE, CMD_NOTE, CMD_MOUVEMENT,
    CMD_DONNEES_JEU, CMD_EFFET, CMD_DECOR_FONDU_ENTREE, CMD_EFFET_FIN, CMD_CAMERA, CMD_CAMERA_DONNEES, CMD_DECOR,
    CMD_DECOR_CACHE, CMD_DECOR_POSITION, CMD_DECOR_FONDU_SORTIE, CMD_YEUX, CMD_BOUCHE, CMD_MAIN, CMD_REGARD, CMD_EXPRESSION,
    CMD_REGARD_CAMERA, CMD_PAROLES, CMD_MUSIQUE, CMD_MODE, CMD_MOUVEMENT_EDIT, CMD_MESURE, CMD_HAUTEUR_OMBRE,
    CMD_VISAGE_EDIT, CMD_CAMERA_MOBILE, CMD_FIN_PV, CMD_OMBRE_POSITION,
    // our own, for the added songs
    CMD_AILES,   // wings: 0 hidden, 1 they open, 2 big flaps, 3 they close; halo: 0 or 1; -1 = change nothing
    CMD_ENVOL,   // Miku goes up or down: height (thousandths), duration (ms), 1 = the cameras follow her
    CMD_NOMBRE
};

typedef struct {
    s32 *mots;
    u32 n, pos;
    s32 temps;  // 1/100000 s
} Script;

int script_charger(Script *s, const char *nom);
void script_debut(Script *s);
// Next command dated at most `limite`: its code (parameters in *p, date in s->temps), or -1
int script_suivante(Script *s, s32 limite, const s32 **p);
