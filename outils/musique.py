# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Game sounds (AIX and ADX) to the formats read by the PS2 program.

musique.py musique input.aix output.mus    interleaved stream of the ADX channels, in 2048-byte sectors
musique.py wav input.aix|.adx output.wav [track]    decoding, for checking
musique.py bruit input.adx output.vag     short sound in SPU2 ADPCM (single channel, original sample rate)
musique.py morceau input.mp3 output.mus   any sound file, read by a full ffmpeg (the small one of fabrique/ffmpeg only knows the sounds of the game and mp3)

.mus file: 1 header sector, then the data sectors. Each sector contains
2016 bytes of 18-byte ADX blocks (32 samples), one channel after the other, then what identifies it (ecrire).
"""
import array
import math
import os
import struct
import subprocess
import sys
import zlib
from concurrent.futures import ProcessPoolExecutor

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins

SECTEUR = 2048
DONNEES = 2016


def coefficients(cadence, coupure=500):
    a = math.sqrt(2) - math.cos(2 * math.pi * coupure / cadence)
    b = math.sqrt(2) - 1
    c = (a - math.sqrt((a + b) * (a - b))) / b
    return math.floor(c * 8192), math.floor(-c * c * 4096)


def entete_adx(d):
    assert d[:2] == b"\x80\x00", "not an ADX"
    debut = struct.unpack(">H", d[2:4])[0] + 4
    codage, bloc, bits, voies = d[4:8]
    cadence, total = struct.unpack(">2I", d[8:16])
    coupure = struct.unpack(">H", d[16:18])[0]
    assert (codage, bloc, bits) == (3, 18, 4), (codage, bloc, bits)
    return {"debut": debut, "voies": voies, "cadence": cadence, "total": total, "coupure": coupure, "version": d[18]}


def pistes_adx(chemin):
    """The tracks of an .aix, each as a complete .adx file"""
    d = open(chemin, "rb").read()
    assert d[:4] == b"AIXF"
    i, p = 8 + struct.unpack(">I", d[4:8])[0], {}
    while d[i:i + 4] in (b"AIXP", b"AIXE"):
        t = struct.unpack(">I", d[i + 4:i + 8])[0]
        if d[i:i + 4] == b"AIXE":
            break
        n, _, l = struct.unpack(">BBH", d[i + 8:i + 12])
        p.setdefault(n, []).append(d[i + 16:i + 16 + l])
        i += 8 + t
    return [b"".join(p[n]) for n in sorted(p)]


def pistes_aix(chemin):
    r = []
    for n, x in enumerate(pistes_adx(chemin)):
        h = entete_adx(x)
        blocs = -(-h["total"] // 32) * 18 * h["voies"]
        x = x[h["debut"]:h["debut"] + blocs]
        assert len(x) == blocs, (n, len(x), blocs)
        r.append((h, x))
    return r


def lire_adx(chemin):
    d = open(chemin, "rb").read()
    h = entete_adx(d)
    return h, d[h["debut"]:h["debut"] + -(-h["total"] // 32) * 18 * h["voies"]]


def decoder(h, x, maxi=None):
    """-> one list of samples per channel"""
    c1, c2 = coefficients(h["cadence"], h["coupure"])
    v = h["voies"]
    s = [[] for _ in range(v)]
    p = [[0, 0] for _ in range(v)]
    n = len(x) // (18 * v)
    if maxi:
        n = min(n, -(-maxi // 32))
    for b in range(n):
        for k in range(v):
            o = (b * v + k) * 18
            e = ((x[o] << 8 | x[o + 1]) & 0x1FFF) + 1
            a1, a2 = p[k]
            for q in x[o + 2:o + 18]:
                for m in (q >> 4, q & 15):
                    y = (m - 16 if m > 7 else m) * e + (c1 * a1 + c2 * a2 >> 12)
                    y = 32767 if y > 32767 else -32768 if y < -32768 else y
                    a2, a1 = a1, y
                    s[k].append(y)
            p[k] = [a1, a2]
    return [z[:h["total"]] for z in s]


def ecrire(sortie, voies, cadence, total, trames, c1, c2, secteurs):
    """The .mus file. Each sector ends with its number, then the sum of that number, of its words and of a mark that belongs to the file:
    the game can tell it from what a read that did not take place leaves in memory (son.c)"""
    secteurs = [x.ljust(DONNEES, b"\0") for x in secteurs]
    marque = zlib.crc32(b"".join(secteurs)) | 1
    with open(sortie, "wb") as f:
        f.write(struct.pack("<4s7iI", b"MUS1", voies, cadence, total, trames, len(secteurs), c1, c2, marque).ljust(SECTEUR, b"\0"))
        for i, x in enumerate(secteurs, 1):
            f.write((x + struct.pack("<2I", i, i + marque + sum(memoryview(x).cast("I")) & 0xFFFFFFFF)).ljust(SECTEUR, b"\0"))


def musique(entree, sortie):
    pistes = pistes_aix(entree)
    h = pistes[0][0]
    assert all((q["voies"], q["cadence"], q["total"], q["coupure"]) == (2, h["cadence"], h["total"], h["coupure"]) for q, _ in pistes)
    voies = 2 * len(pistes)
    par = DONNEES // (18 * voies)
    n = -(-h["total"] // 32)
    flux = bytearray()
    for b in range(n):
        for _, x in pistes:
            flux += x[b * 36:b * 36 + 36]
    c1, c2 = coefficients(h["cadence"], h["coupure"])
    s = -(-n // par)
    ecrire(sortie, voies, h["cadence"], h["total"], par * 32, c1, c2, [bytes(flux[i * par * 18 * voies:(i + 1) * par * 18 * voies]) for i in range(s)])
    return voies, h["total"], s


PART = 1 << 20      # samples turned into a list at once: a whole song would take 300 MB


def encoder(tout, c1, c2):
    """16-bit samples (multiple of 32) -> 18-byte ADX blocks; same arithmetic as the decoder in son.c"""
    a1 = a2 = 0
    r = bytearray()
    for debut in range(0, len(tout), PART):
        x = [*(tout[debut - 2:debut] if debut else (0, 0)), *tout[debut:debut + PART]]
        for b in range(2, len(x), 32):
            ecart = max(abs(x[i] - (c1 * x[i - 1] + c2 * x[i - 2] >> 12)) for i in range(b, b + 32))
            e = max(1, min(0x1000, -(-ecart // 7)))
            while True:
                p1, p2, n, trop = a1, a2, [], 0
                for v in x[b:b + 32]:
                    prevu = c1 * p1 + c2 * p2 >> 12
                    q = (2 * (v - prevu) + e) // (2 * e)
                    if not -8 <= q <= 7:
                        trop = max(trop, abs(q))
                        q = -8 if q < 0 else 7
                    y = q * e + prevu
                    p2, p1 = p1, 32767 if y > 32767 else -32768 if y < -32768 else y
                    n.append(q & 15)
                if not trop or e == 0x1000:
                    break
                e = min(0x1000, max(e + 1, e * trop // 7))
            a1, a2 = p1, p2
            r += struct.pack(">H", e - 1) + bytes(n[j] << 4 | n[j + 1] for j in range(0, 32, 2))
    return bytes(r)


def morceau(entree, sortie, debut=0.0, volume=0.0, silence=2.0, duree=0.0):
    """A sound file -> .mus. debut: seconds removed from the start (added if negative); volume in decibels; silence added at the end;
    duree: seconds in all, whatever the length of the file"""
    cadence = 44100
    limite = ["-t", f"{max(.1, debut + duree):.3f}"] if duree else []
    brut = subprocess.run([chemins.FFMPEG, "-v", "error", "-i", entree, *limite, "-af", f"volume={volume}dB", "-ac", "2", "-ar", str(cadence), "-f", "s16le", "-"],
                          capture_output=True, check=True, **chemins.SANS_FENETRE).stdout
    x = array.array("h")
    x.frombytes(brut[:len(brut) & ~3])
    k = round(debut * cadence)
    x = x[2 * k:] if k >= 0 else array.array("h", bytes(-4 * k)) + x
    x.extend([0] * (2 * int(silence * cadence)))
    if duree:
        n = 2 * round(duree * cadence)
        x = x[:n] + array.array("h", bytes(2 * max(0, n - len(x))))
    par = DONNEES // 36
    total = len(x) // 2
    n = -(-total // 32)
    x.extend([0] * (2 * (32 * n - total)))
    c1, c2 = coefficients(cadence)
    with ProcessPoolExecutor(2) as ex:
        g, d = ex.map(encoder, (x[0::2], x[1::2]), (c1, c1), (c2, c2))
    s = -(-n // par)
    ecrire(sortie, 2, cadence, total, par * 32, c1, c2,
           [b"".join(g[18 * b:18 * b + 18] + d[18 * b:18 * b + 18] for b in range(i * par, min(n, (i + 1) * par))) for i in range(s)])
    return 2, total, s


FILTRES = [(0, 0), (60, 0), (115, -52), (98, -55), (122, -60)]


def adpcm(e):
    """16-bit samples -> 16-byte Sony ADPCM blocks (28 samples), without a loop."""
    r, a1, a2 = bytearray(16), 0, 0
    e = list(e) + [0] * (-len(e) % 28)
    for i in range(0, len(e), 28):
        mieux = None
        for f, (k1, k2) in enumerate(FILTRES):
            p1, p2, crete = a1, a2, 0
            for x in e[i:i + 28]:
                d = x - (k1 * p1 + k2 * p2 + 32 >> 6)
                crete = max(crete, abs(d))
                p2, p1 = p1, x
            dec = 12
            while dec > 0 and crete >> (12 - dec) > 7:
                dec -= 1
            for q in {dec, max(dec - 1, 0)}:
                p1, p2, err, bloc = a1, a2, 0, []
                for x in e[i:i + 28]:
                    pred = k1 * p1 + k2 * p2 + 32 >> 6
                    pas = 4096 >> q
                    n = max(-8, min(7, (x - pred + (pas >> 1)) // pas))
                    y = max(-32768, min(32767, n * pas + pred))
                    err += (x - y) ** 2
                    bloc.append(n & 15)
                    p2, p1 = p1, y
                if mieux is None or err < mieux[0]:
                    mieux = err, f << 4 | q, bloc, p1, p2
        _, tete, bloc, a1, a2 = mieux
        fin = 1 if i + 28 >= len(e) else 0
        r += bytes([tete, fin]) + bytes(bloc[j] | bloc[j + 1] << 4 for j in range(0, 28, 2))
    return bytes(r)


def bruit(entree, sortie):
    h, x = lire_adx(entree)
    s = decoder(h, x)
    e = s[0] if h["voies"] == 1 else [(a + b) >> 1 for a, b in zip(*s)]
    # without the silence at the end (below -60 dB): as long as the sound lasts, it takes one of the console's 24 voices
    e = e[:max((i for i, x in enumerate(e) if abs(x) > 32), default=0) + 1]
    d = adpcm(e)
    # header expected by audsrv: "APCM", version, channels, loop, reserved, pitch (4096 = 48 kHz), samples
    with open(sortie, "wb") as f:
        f.write(struct.pack("<4s4B2I", b"APCM", 1, 1, 0, 0, round(h["cadence"] * 4096 / 48000), len(e)) + d)
    return h, len(d)


def wav(entree, sortie, piste=0):
    h, x = pistes_aix(entree)[piste] if entree.lower().endswith(".aix") else lire_adx(entree)
    s = decoder(h, x)
    d = struct.pack(f"<{len(s) * len(s[0])}h", *(y for z in zip(*s) for y in z))
    v = len(s)
    with open(sortie, "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", 36 + len(d)) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, v, h["cadence"], h["cadence"] * 2 * v, 2 * v, 16)
                + b"data" + struct.pack("<I", len(d)) + d)


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    quoi, entree, sortie = sys.argv[1:4]
    if quoi == "musique":
        print(os.path.basename(sortie), "channels, samples, sectors:", musique(entree, sortie))
    elif quoi == "morceau":
        print(os.path.basename(sortie), "channels, samples, sectors:", morceau(entree, sortie))
    elif quoi == "bruit":
        h, n = bruit(entree, sortie)
        print(os.path.basename(sortie), f"{h['cadence']} Hz, {n} bytes")
    else:
        wav(entree, sortie, int(sys.argv[4]) if len(sys.argv) > 4 else 0)
