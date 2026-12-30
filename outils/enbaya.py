# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Animations compressees Enbaya de 2nd et d'Extend.

Chaque piste a 7 valeurs (quaternion x y z w, position x y z), en pas de `erreur`. En-tete de 0x50 octets, puis les flux : d'abord les
32 bits, puis les 16 bits, puis le reste. Les valeurs de depart, les differences d'une image a l'autre (0, 1, -1 sur 2 bits, sinon 4, 8,
16 ou 32 bits) et des compteurs qui disent quelles valeurs bougent (chaque compteur saute des valeurs, puis bascule la suivante)."""
import math, struct
from itertools import compress
from operator import add
D4 = (0, 8, 2, 3, 4, 5, 6, 7, -8, -7, -6, -5, -4, -3, -2, -9)

DEUX = [bytes(x >> k & 3 for x in range(256)) for k in (6, 4, 2, 0)]; QUATRE = [bytes(x >> k & 15 for x in range(256)) for k in (4, 0)]

def _bits(d, a, n, k):                     # k bits per value, high bits first
    T = DEUX if k == 2 else QUATRE; x = d[a:a + n]; r = bytearray(len(T) * len(x))
    for i, t in enumerate(T): r[i::len(T)] = x.translate(t)
    return bytes(r)

def colonnes(d, ordre=2, controle=None):
    """-> (images par seconde, duree, erreur, nombre d'images, colonnes) : colonnes[7 * piste + k] = la valeur k de chaque image, en pas de `erreur`"""
    h = struct.unpack_from("<IIffI", d); assert h[0] in (0x100A9DA4, 0x100AAD74)     # Extend, 2nd
    n, q, duree, ips = h[1:5]; L = {o: struct.unpack_from("<I", d, o)[0] for o in range(0x14, 0x4c, 4)}; p = 0x50; A = {}
    for o in (0x20, 0x34, 0x44, 0x1c, 0x30, 0x40, 0x14, 0x18, 0x24, 0x28, 0x2c, 0x38, 0x3c, 0x48): A[o] = p; p += L[o]
    f = lambda o, c, t: struct.unpack_from(f"<{L[o] // t}{c}", d, A[o]) if L[o] // t else ()
    b = lambda o, k: _bits(d, A[o], L[o], k)
    t2, t4, t8, t16, t32 = b(0x24, 2), b(0x28, 4), f(0x2c, "b", 1), f(0x30, "h", 2), f(0x34, "i", 4); p2 = p4 = p8 = p16 = p32 = 0
    i2, dep = b(0x14, 2), ((), f(0x18, "b", 1), f(0x1c, "h", 2), f(0x20, "i", 4)); s2, eta = b(0x38, 2), ((), f(0x3c, "B", 1), f(0x40, "H", 2), f(0x44, "I", 4))
    N = n * 7; v, di, ds, ps = [], [0] * 4, [0] * 4, 0
    for i in range(N):
        g = i2[i]
        if g: v.append(dep[g][di[g]]); di[g] += 1
        else: v.append(0)
    vit = [0] * N; bouge = [d[A[0x48] + i // 7] >> i % 7 & 1 for i in range(N)]; actifs = list(compress(range(N), bouge)); reste = 0
    g = s2[ps]; ps += 1
    if g: reste = eta[g][ds[g]]; ds[g] += 1
    images = list(v); nb = 1
    for k in range(1, math.ceil(duree * ips - .01) + 1):
        if k > 1:
            i = 0; change = False
            while i < N:
                if reste: m = min(reste, N - i); i += m; reste -= m
                else:
                    bouge[i] ^= 1; i += 1; change = True; g = s2[ps]; ps += 1
                    if g: reste = eta[g][ds[g]]; ds[g] += 1
            if change: actifs = list(compress(range(N), bouge))
        m = len(actifs); c = t2[p2:p2 + m]; p2 += m
        if len(c) != m: raise IndexError("flux trop court")
        for i, x in compress(zip(actifs, c), c):
            if x == 2:
                x = t4[p4]; p4 += 1
                if x: x = D4[x]
                else:
                    x = t8[p8]; p8 += 1
                    if x == 0:
                        x = t16[p16]; p16 += 1
                        if not x: x = t32[p32]; p32 += 1
                    elif 1 <= x <= 8: x += 127
                    elif -8 <= x < 0: x -= 128
            elif x == 3: x = -1
            vit[i] += x
        v = list(map(add, v, vit)); images += v; nb += 1
        if ordre != 2: vit = [0] * N
    if controle is not None: controle.update(i2=(N, len(i2)), i8=(di[1], len(dep[1])), i16=(di[2], len(dep[2])), t2=(p2, len(t2)), t4=(p4, len(t4)), t8=(p8, len(t8)), t16=(p16, len(t16)), t32=(p32, len(t32)), s2=(ps, len(s2)), s8=(ds[1], len(eta[1])), s16=(ds[2], len(eta[2])))
    return ips, duree, q, nb, [images[i::N] for i in range(N)]

def decoder(d, ordre=2, controle=None):
    """-> (images par seconde, duree, [image][piste] = 7 valeurs)"""
    ips, duree, q, nb, C = colonnes(d, ordre, controle); P = [list(zip(*([x * q for x in c] for c in C[i:i + 7]))) for i in range(0, len(C), 7)]
    return ips, duree, [list(x) for x in zip(*P)] if P else [[] for _ in range(nb)]
