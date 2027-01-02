// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
#include "panne.h"
#include "affichage.h"
#include "disque.h"
#include "fenetre.h"
#include "fichiers.h"
#include "manette.h"
#include "sauvegarde.h"
#include "secours.h"
#include "son.h"
#include "video.h"
#include <stdio.h>

#define SEC 60                  // pictures without music before it is a failure
#define CARTE_PATIENCE (10 * 60)  // for what is being done with the memory card
#define CARTE_MUETTE (30 * 60)    // nothing takes so long there

// Seconds of silence before the I/O processor starts again, then between one time and the next: the connection to a PC takes a few of them
static const u16 DELAIS[] = {20, 45, 60, 120, 240, 300};
#define N_DELAIS (int)(sizeof DELAIS / sizeof *DELAIS)

extern int bindSCmd;            // libcdvd: how it is linked to its module; it does not see that this one has started again

static int carte_muette(void) { return sauvegarde_silence() > CARTE_MUETTE; }
static int carte_seule(void) { return carte_muette() && disque_silence() <= DISQUE_PATIENCE; }  // the files still answer

static void relancer(void)
{
    const int carte = carte_seule();
    const char *quoi = carte ? "memory card" : disque_attendu();
    printf("PORTAGE: I/O processor started again, %s awaited for %d s\n", quoi, (carte ? sauvegarde_silence() : disque_silence()) / 60);
    if (carte)
        secours_constat(quoi);   // where it is; and if its interrupts are off, it could not hear the reset
    secours_note("no answer (%s): I/O processor reset", quoi);
    son_arreter();
    sauvegarde_arreter(carte);
    disque_arreter();
    iop_neuf();
    secours_vivant();
    const int avant = son_avant();
    if (avant && !son_relancer())
        iop_neuf();
    secours_vivant();
    fichiers_relancer();
    secours_vivant();
    manette_init();
    secours_vivant();
    if (!avant && !son_relancer()) {
        secours_vivant();
        iop_neuf();
        fichiers_relancer();
        manette_init();
    }
    secours_vivant();
    sauvegarde_relancer();
    bindSCmd = -1;
    secours_vivant();
    disque_reprendre();
}

void panne_passer(int musique)
{
    static int ici;
    if (ici || aff_en_cours())  // a picture is being made: it cannot stop there
        return;
    ici = 1;
    char attente[32] = "Waiting for 8888 s";
    const int carte = carte_seule();
    const char *const lignes[] = {"The game files cannot be read.", "Check the network cable, the disc or the USB device.", "The game will go on by itself.", attente};
    const char *const lignes_carte[] = {"The memory card does not answer.", "The game will go on by itself.", attente};
    static const Manette RIEN = {1};
    const u32 debut = disque_heure;
    u32 relance = carte ? debut : debut - disque_silence() + DELAIS[0] * 60;
    int fois = 0;
    printf("PORTAGE: %s silent for %d ms (%s)\n", carte ? "memory card" : "storage", (carte ? sauvegarde_silence() : disque_silence()) * 1000 / 60, disque_attendu());
    musique_retenir(1);
    aff_geler();
    Question q;
    question_debut(&q, Q_MESSAGE, carte ? 3 : 4, carte ? lignes_carte : lignes);
    while (!question_finie(&q)) {
        const int silence = disque_silence();
        if (silence < DISQUE_PATIENCE && !carte_muette() && (!musique || musique_prete()))
            q.ouverte = 0;
        else if ((silence || carte_muette()) && (int)(disque_heure - relance) >= 0 && (!sauvegarde_en_cours() || carte_muette() || (int)(disque_heure - relance) > CARTE_PATIENCE)) {
            relancer();
            fois++;
            relance = disque_heure + DELAIS[fois < N_DELAIS ? fois : N_DELAIS - 1] * 60;
        }
        sprintf(attente, "Waiting for %d s", ((int)(disque_heure - debut) + (carte ? CARTE_MUETTE : DISQUE_PATIENCE)) / 60);
        question_avancer(&q, &RIEN);
        sauvegarde_image();
        Chaine *c = aff_debut(0, 0, 0);
        aff_gele(c);
        plan_debut(c);
        question_dessiner(&q);
        plan_fin();
        aff_fin();
    }
    aff_degeler();
    video_revenir();
    musique_retenir(0);
    printf("PORTAGE: storage back after %d s, I/O processor started again %d times\n", (int)(disque_heure - debut) / 60, fois);
    ici = 0;
}

void panne_guetter(void)
{
    if ((disque_silence() > DISQUE_PATIENCE || carte_muette()) && disque_est_principal())
        panne_passer(0);
}

int panne_en_jeu(void)
{
    if (disque_silence() <= DISQUE_PATIENCE && musique_a_sec() < SEC && !carte_muette())
        return 0;
    panne_passer(1);
    return 1;
}
