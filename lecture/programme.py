# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The program of the image, when it can be read as it is: its data and its instructions, for the other modules of this folder.

They take the place of the ones that have the same name in outils/ (chemins.choisir), which do without the program. These modules say where to
read things in the copy of each person, and hold some twenty numbers that its instructions contain. A program that is encrypted, as on the original disc, is left alone;
so is one that is not the one these places were noted in.
"""
import functools
import hashlib
import os
import struct

import chemins  # the folder of outils/ is already in the path: this one is only used after chemins.choisir

SYSDIR = os.path.join(chemins.ISO, "PSP_GAME", "SYSDIR")
BASE, DEBUT = 0x8804000, 0x54               # its address in memory, and where it starts in the file
TEXTE, TOTAL = 0x309BEC, 0x38E0F0           # size of its instructions, then with the data that follows them
EMPREINTE = "86788149e2335edee08f408b51c39fe74f23e1d1"      # SHA-1 of its instructions
LUI, ORI, ADDIU, SLTI, SLTIU, SB = 15, 13, 9, 10, 11, 40


def trouver():
    for n in ("EBOOT.BIN", "BOOT.BIN"):
        c = os.path.join(SYSDIR, n)
        d = open(c, "rb").read() if os.path.isfile(c) else b""
        if d[:4] == b"\x7fELF" and len(d) >= DEBUT + TOTAL and hashlib.sha1(d[DEBUT:DEBUT + TEXTE]).hexdigest() == EMPREINTE:
            return d[DEBUT:DEBUT + TOTAL]
    raise LookupError("no program that these modules can read")


D = trouver()
MOTS = struct.unpack(f"<{TOTAL // 4}I", D)


# ---- data ----
def lire(a, forme):
    return struct.unpack_from("<" + forme, D, a - BASE)


def chaine(a):
    """The text at this address, empty if there is none"""
    return D[a - BASE:D.index(b"\0", a - BASE)].decode("cp932", "replace") if BASE <= a < BASE + TOTAL else ""


# ---- values that the instructions make ----
def mot(a):
    return MOTS[(a - BASE) // 4]


def entier(a):
    """The small number that an instruction stores, adds or compares"""
    m = mot(a)
    if m & 0xFFFF07FF == 0x21:                              # addu register, zero, zero
        return 0
    assert m >> 26 in (ADDIU, SLTI, SLTIU), f"unexpected instruction at {a:#x}"
    return ((m & 0xFFFF) ^ 0x8000) - 0x8000


def reel(haut, bas=None):
    """The float made by a lui, and by the ori that completes it if there is one (the next instruction, unless said otherwise)"""
    m, suite = mot(haut), mot(bas or haut + 4)
    assert m >> 26 == LUI, f"unexpected instruction at {haut:#x}"
    complete = suite >> 26 == ORI and suite >> 21 & 31 == m >> 16 & 31 and (bas or suite >> 16 & 31 == m >> 16 & 31)
    assert complete or not bas, f"unexpected instruction at {bas:#x}"
    return struct.unpack("<f", struct.pack("<I", (m & 0xFFFF) << 16 | (suite & 0xFFFF if complete else 0)))[0]


@functools.lru_cache(None)
def fonctions():
    """Where the functions start: the targets of the calls, and what follows a return"""
    s = {BASE}
    for i in range(TEXTE // 4):
        if MOTS[i] >> 26 == 3:
            s.add((BASE + 4 * i) & 0xF0000000 | (MOTS[i] & 0x3FFFFFF) << 2)
        if MOTS[i] == 0x03E00008 and i + 2 < TEXTE // 4:
            k = i + 2
            while k < TEXTE // 4 and MOTS[k] == 0:
                k += 1
            s.add(BASE + 4 * k)
    return sorted(s)


def flottant(v):
    return None if v is None else round(struct.unpack("<f", struct.pack("<I", v))[0], 4)


def appels(debut, cible):
    """[(address, {integer register: value}, {float register: value})]: the constant arguments of the calls from one function to another. The
    constants are followed in a straight line; None: not a constant"""
    fin = next(x for x in fonctions() if x > debut)
    r, fl, sorties, attente = {0: 0}, {}, [], None
    for a in range(debut, fin, 4):
        m = mot(a)
        op, rs, rt, rd, imm = m >> 26, m >> 21 & 31, m >> 16 & 31, m >> 11 & 31, m & 0xFFFF
        saut, attente = attente, None
        if op == LUI:
            r[rt] = imm << 16
        elif op == ORI:
            r[rt] = r[rs] | imm if r.get(rs) is not None else None
        elif op == ADDIU:
            r[rt] = r[rs] + (imm ^ 0x8000) - 0x8000 & 0xFFFFFFFF if r.get(rs) is not None else None
        elif op == 0 and m & 63 in (33, 37) and rd:         # addu, or
            x, y = r.get(rs), r.get(rt)
            r[rd] = (x + y if m & 63 == 33 else x | y) & 0xFFFFFFFF if x is not None and y is not None else None
        elif op == 17 and rs == 4:                          # mtc1
            fl[rd] = r.get(rt)
        elif op == 17 and rs == 16:                         # mov.s keeps the constant
            fl[m >> 6 & 31] = fl.get(rd) if m & 63 == 6 else None
        elif op == 49:                                      # lwc1
            fl[rt] = None
        elif op in (32, 33, 35, 36, 37) or op == 0 and rd or op in (10, 11, 12, 14):
            r[rd if op == 0 else rt] = None
        elif op == 3:                                       # jal: the call takes place after the next instruction
            attente = 0x08000000 | (m & 0x3FFFFFF) << 2
        if saut is not None:
            if saut == cible:
                sorties.append((a - 4, dict(r), {k: flottant(v) for k, v in fl.items()}))
            r.update(dict.fromkeys([*range(1, 16), 24, 25]))
            fl.update(dict.fromkeys(range(20)))
    return sorties
