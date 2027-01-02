// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Module of the I/O processor, loaded between the sound library and the sound server, which stays in memory. It takes the place of two functions of
// the library, before the server is linked to them: sending a sound effect to the sound chip, and waiting for the end. Those of the library need a
// transfer by the chip's own channel and the signal of its end; if it never comes, they wait for ever. Here the processor writes the words itself,
// as the library does once at its start, no signal is needed and no wait is without a limit. On demand, it also takes the place of three others: the
// music, sent without the signal of the channel, and even without the channel.
// Argument: address of a Bilan (son.c has the same) in the memory of the I/O processor, in hexadecimal, 0: none; plus 1: the music too.
#include <intrman.h>
#include <irx.h>
#include <loadcore.h>
#include <thbase.h>

IRX_ID("envoi", 1, 1);

typedef struct {
    unsigned int envois, octets, retards, vues;  // sound effects, bytes, waits that reached their limit, turns where the flag was seen
    unsigned int blocs, bloques, ecrits, pire;   // music: blocks sent, blocks that never ended, blocks written by the processor, the longest one (ms)
} Bilan;
static Bilan sans;
static volatile Bilan *b = &sans;

#define SON(a) (*(volatile unsigned short *)(0xBF900000 + (a)))
#define MOITIE(c, a) SON((c) * 0x400 + (a))      // two halves, the same registers
enum { REGLAGE = 0x19A, ADRESSE = 0x1A8, DONNEE = 0x1AC, ETAT = 0x344 };
enum { SCESD_ENVOYER = 17, SCESD_JOUER, SCESD_FINI, SCESD_OU, SCESD_PREVENIR };      // their places in the table of the library
enum { MONTEE = 40, LIMITE = 20000, TROP = 8 };  // turns of a wait. The flag may rise late: about 20 us, more than the transfer itself; then some ten
                                                 // milliseconds for it to fall. That many late waits: it is given up, and the start tries another way

static int envoyer(short voie, unsigned short sens, const unsigned short *de, unsigned int vers, unsigned int taille)
{
    const int c = voie & 1;
    unsigned int n = taille / 2, retards = 0, vues = 0;
    (void)sens;                                  // the server only writes
    MOITIE(c, REGLAGE) &= ~0x30;
    MOITIE(c, ADRESSE + 2) = vers >> 1;
    MOITIE(c, ADRESSE) = vers >> 17;
    while (n && retards < TROP) {
        unsigned int k = n < 32 ? n : 32, i = 0;
        for (n -= k; k; k--)
            MOITIE(c, DONNEE) = *de++;
        MOITIE(c, REGLAGE) = (MOITIE(c, REGLAGE) & ~0x30) | 0x10;
        while (!(MOITIE(c, ETAT) & 0x400) && ++i < MONTEE)
            ;
        vues += i < MONTEE;
        for (i = 0; MOITIE(c, ETAT) & 0x400 && i < LIMITE; i++)
            ;
        retards += i == LIMITE;
    }
    MOITIE(c, REGLAGE) &= ~0x30;
    b->envois++;
    b->octets += taille - n * 2;
    b->retards += retards;
    b->vues += vues;
    return taille;
}

static int fini(void) { return 1; }

// ---- the music ----
// The server gives two blocks played in turn for ever, 2048 bytes each: twice 256 samples on the left, then 256 on the right, a hundredth of a second.
// The library starts a block when the channel signals the end of the other one: without this signal, the music stops at once, for good. Here the timer
// of the I/O processor looks at the channel every millisecond. The sound chip has 512 samples in hand, in two parts: when it begins one of them, it
// asks for the other. A block may therefore start nine milliseconds after the end of the last one, and nothing is heard.
// If the channel does not move at all, the processor does its work. These two parts are ordinary memory of the chip, which it plays in turn. Another
// memory turns with them, where it writes what its second voice plays, and it raises a flag when it comes to an address that it was given.
#define CANAL(a) (*(volatile unsigned int *)(0xBF801500 + (a)))      // channel 7, of the second half of the chip
#define BUS (*(volatile unsigned int *)0xBF801414)
enum { OU = 0, TAILLE = 4, ORDRE = 8, EN_COURS = 1 << 24, GUET = 0x19C, AUTOMATIQUE = 0x1B0, DRAPEAU = 0x7C2 };
enum { ENTREE = 0x2400, SORTIE = 0xC00, PARTIE = 0x100 };            // memory of the chip, in words: what it plays, what it writes
enum { MILLI = 36864, PAS = MILLI / 8, BLOQUE = 100 };               // turns of the timer: by the channel, by the processor; milliseconds for a block
enum { PAR_LE_CANAL, A_REPRENDRE, A_LA_MAIN };

static struct {
    const unsigned char *blocs;                  // of the server, 0: stopped
    int (*prevenu)(void *);                      // the server: a block is over
    int facon;
    unsigned int octets, bloc, duree, echecs;    // of a block; the one being sent, for how long; how many were given up in a row
    unsigned int partie, groupe, fait;           // by hand: the part that comes next, the 1024 bytes of the block that go there, how many are there
} m;

static void partir(void)
{
    CANAL(OU) = (unsigned int)m.blocs + m.bloc * m.octets;
    CANAL(TAILLE) = m.octets / 64 << 16 | 16;
    CANAL(ORDRE) = EN_COURS | 0x201;
    m.duree = 0;
}

static void couper(void)
{
    CANAL(ORDRE) &= ~EN_COURS;
    MOITIE(1, AUTOMATIQUE) = 0;
    MOITIE(1, REGLAGE) &= ~0x70;
}

static void brancher(void)                       // what the library writes, in the same order
{
    MOITIE(1, ADRESSE) = 0;
    MOITIE(1, ADRESSE + 2) = 0;
    MOITIE(1, AUTOMATIQUE) = 2;                  // the chip asks for its samples
    BUS = (BUS & 0xF0FFFFFF) | 0x20000000;
    partir();
}

static void prevenir_serveur(void)               // it then looks for the block it may fill: the one that is not being sent
{
    b->blocs++;
    if (m.prevenu)
        m.prevenu(0);
}

static void a_la_main(void)                      // 64 bytes at most, eight times per millisecond: it needs three
{
    if (MOITIE(1, REGLAGE) & 0x40) {
        if (SON(DRAPEAU) & 8) {                  // it begins the part that was being filled: the other one is free
            MOITIE(1, REGLAGE) &= ~0x40;         // the flag falls
            m.partie ^= 1;
            m.fait = 0;
        }
    } else if (!(SON(DRAPEAU) & 8)) {
        MOITIE(1, GUET) = 0;
        MOITIE(1, GUET + 2) = SORTIE + m.partie * PARTIE;
        MOITIE(1, REGLAGE) |= 0x40;
    }
    if (m.fait == 1024)
        return;
    for (int i = 0; MOITIE(1, ETAT) & 0x400; i++)        // only when turns are late, one after the other: the last bytes are not gone yet
        if (i == 5 * MONTEE)
            return;
    if (!(m.fait & 511)) {                       // left, then right: another address, and the chip has to leave the last transfer before
        if (MOITIE(1, REGLAGE) & 0x30) {
            MOITIE(1, REGLAGE) &= ~0x30;
            return;
        }
        MOITIE(1, ADRESSE + 2) = ENTREE + m.partie * PARTIE + (m.fait & 512);
        MOITIE(1, ADRESSE) = 0;
    }
    const unsigned short *de = (const unsigned short *)(m.blocs + m.bloc * m.octets + m.groupe * 1024 + m.fait);
    for (int i = 0; i < 32; i++)
        MOITIE(1, DONNEE) = de[i];
    MOITIE(1, REGLAGE) = (MOITIE(1, REGLAGE) & ~0x30) | 0x10;
    for (int i = 0; !(MOITIE(1, ETAT) & 0x400) && i < MONTEE; i++)
        ;
    m.fait += 64;
    if (m.fait == 1024 && !(m.groupe ^= 1)) {
        m.bloc ^= 1;
        b->ecrits++;
        prevenir_serveur();
    }
}

static unsigned int battre(void *a)              // called by the timer, among the interrupts: the server signals its semaphore from there
{
    (void)a;
    if (!m.blocs)
        return 0;                                // no next time
    if (m.facon == A_LA_MAIN) {
        a_la_main();
        return PAS;
    }
    if (m.facon == A_REPRENDRE) {
        m.facon = PAR_LE_CANAL;
        brancher();
    } else if (!(CANAL(ORDRE) & EN_COURS)) {
        if (m.duree > b->pire)
            b->pire = m.duree;
        m.echecs = 0;
        m.bloc ^= 1;
        partir();
        prevenir_serveur();
    } else if (++m.duree == BLOQUE) {
        b->bloques++;
        couper();
        m.facon = ++m.echecs < 2 ? A_REPRENDRE : A_LA_MAIN;
        m.fait = 1024;                           // by hand, nothing before the flag has told where the chip is
    }
    return MILLI;
}

static int jouer(short voie, unsigned short sens, const unsigned char *de, unsigned int taille)
{
    static iop_sys_clock_t duree;
    int avant;
    (void)voie;                                  // the server only does this with the second half
    DisableIntr(IOP_IRQ_DMA_SPU2, &avant);       // these signals would still call the library, which knows nothing of this transfer
    DisableIntr(IOP_IRQ_SPU, &avant);
    CpuSuspendIntr(&avant);
    couper();
    m.blocs = sens & 3 ? 0 : de;                 // it only writes, or stops
    m.octets = taille / 2;
    m.facon = m.bloc = m.echecs = m.partie = m.groupe = 0;
    if (m.blocs)
        brancher();
    CpuResumeIntr(avant);
    duree.lo = MILLI;
    duree.hi = 0;
    if (m.blocs)
        SetAlarm(&duree, battre, 0);             // refused if it is still there: it goes on
    return 0;
}

static unsigned int ou(void) { return m.bloc << 24 | (CANAL(OU) & 0xFFFFFF); }       // the server only reads the high bits: 0 or 1

static void *prevenir(int voie, int (*qui)(void *))
{
    void *avant = (void *)m.prevenu;
    (void)voie;
    m.prevenu = qui;
    return avant;
}

int _start(int argc, char *argv[])
{
    unsigned int a = 0;
    for (const char *s = argc > 1 ? argv[1] : ""; *s; s++)
        a = a << 4 | ((*s & 15) + (*s > '9' ? 9 : 0));
    const int musique = a & 1;
    a &= ~1;
    if (a >= 0x1000 && a < 0x200000 && !(a & 3))
        b = (Bilan *)a;
    b->envois = b->octets = b->retards = b->vues = b->blocs = b->bloques = b->ecrits = b->pire = 0;
    static struct irx_export_table nom;
    nom.version = 0x101;
    nom.name[0] = 'l', nom.name[1] = 'i', nom.name[2] = 'b', nom.name[3] = 's', nom.name[4] = 'd';
    void **table = QueryLibraryEntryTable((iop_library_t *)&nom);
    if (!table)
        return MODULE_NO_RESIDENT_END;
    for (int i = 0; i <= SCESD_PREVENIR; i++)    // an older library could be shorter: nothing is written after its end
        if (!table[i])
            return MODULE_NO_RESIDENT_END;
    int avant;
    CpuSuspendIntr(&avant);
    table[SCESD_ENVOYER] = envoyer;
    table[SCESD_FINI] = fini;
    if (musique) {
        table[SCESD_JOUER] = jouer;
        table[SCESD_OU] = ou;
        table[SCESD_PREVENIR] = prevenir;
    }
    CpuResumeIntr(avant);
    return MODULE_RESIDENT_END;
}

intrman_IMPORTS_start
I_CpuSuspendIntr
I_CpuResumeIntr
I_DisableIntr
intrman_IMPORTS_end

loadcore_IMPORTS_start
I_QueryLibraryEntryTable
loadcore_IMPORTS_end

thbase_IMPORTS_start
I_SetAlarm
thbase_IMPORTS_end
