# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""Metronome for the delay settings: one beat at 1 s, then every 0.5 s. Made here, nothing comes from the game.

  python -I -X utf8 metronome.py output.mus
"""
import math
import struct
import sys

CADENCE, VOIES, C1, C2 = 44100, 2, 7334, -3284
BLOCS = 2048 // (18 * VOIES)
TRAMES = BLOCS * 32


def adx(x):
    """Samples (multiple of 32) -> 18-byte ADX blocks; same arithmetic as the decoder in son.c"""
    a1 = a2 = 0
    r = []
    for i in range(0, len(x), 32):
        bloc = x[i:i + 32]
        if not (a1 or a2 or any(bloc)):
            r.append(bytes(18))
            continue
        for ech in [1 << k for k in range(13)]:  # the smallest step that is enough
            p1, p2, n, trop = a1, a2, [], False
            for v in bloc:
                prevu = (C1 * p1 + C2 * p2) >> 12
                q = round((v - prevu) / ech)
                trop |= abs(q) > 7
                q = max(-8, min(7, q))
                p2, p1 = p1, max(-32768, min(32767, q * ech + prevu))
                n.append(q & 15)
            if not trop:
                break
        a1, a2 = p1, p2
        r.append(struct.pack(">H", ech - 1) + bytes(n[j] << 4 | n[j + 1] for j in range(0, 32, 2)))
    return r


def fabriquer(sortie, battements=48):
    """Loop of battements x 0.5 s, starting with a 1 s lead-in; high-pitched every fourth beat"""
    total = CADENCE // 2 * battements
    x = [0] * ((total + TRAMES - 1) // TRAMES * TRAMES)
    for b in range(battements):
        f = 1760 if b % 4 == 2 else 1320  # the first count (1 s) is accented
        for i in range(1500):
            x[CADENCE // 2 * b + i] = int(14000 * math.exp(-i / 300) * math.sin(2 * math.pi * f * i / CADENCE))
    blocs = adx(x)
    secteurs = len(blocs) // BLOCS
    tete = struct.pack("<4s7i", b"MUS1", VOIES, CADENCE, total, TRAMES, secteurs, C1, C2).ljust(2048, b"\0")
    with open(sortie, "wb") as f:
        f.write(tete)
        for s in range(secteurs):
            f.write(b"".join(b * VOIES for b in blocs[s * BLOCS:(s + 1) * BLOCS]).ljust(2048, b"\0"))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    fabriquer(sys.argv[1])
