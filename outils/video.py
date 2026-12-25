# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""Intro video (PSP PMF: H.264 and ATRAC3plus) to the files read by the PS2 program. ffmpeg does the decoding.

  python -I -X utf8 video.py image input.pmf output.m2v   MPEG-2 for the IPU, 480 x 272, without B frames
  python -I -X utf8 video.py son input.pmf output.mus     same format as the music, aligned with the first frame
"""
import array
import os
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # noqa: E402
import musique  # noqa: E402

DEBIT = 2000  # kbit/s: a USB 1.1 stick keeps up
FIN = b"\0\0\1\xb7"  # end of sequence code
SECTEUR = 2048
VOIES, C1, C2 = 2, *musique.coefficients(44100)


def ffmpeg(*a, niveau="error"):
    subprocess.run([chemins.FFMPEG, "-hide_banner", "-loglevel", niveau, "-y", *a], check=True, **chemins.SANS_FENETRE)


def image(entree, sortie):
    # one key frame every 15: the video cannot drift for long after a damaged read. Four threads on any computer: their number changes the result
    ffmpeg("-i", entree, "-an", "-c:v", "mpeg2video", "-threads", "4", "-b:v", f"{DEBIT}k", "-maxrate", "4000k", "-bufsize", "1835k", "-g", "15",
           "-bf", "0", "-mbd", "rd", "-trellis", "1", "-cmp", "2", "-subcmp", "2", "-pix_fmt", "yuv420p", "-f", "mpeg2video", sortie)
    n = os.path.getsize(sortie) + len(FIN)
    with open(sortie, "ab") as f:
        f.write(FIN + bytes(-n % SECTEUR + SECTEUR))


def demonter(d):
    """PMF -> ATRAC3plus frames, their size, their two setup bytes, lead of the sound over the picture (90 kHz)"""
    k, son, pts = struct.unpack(">I", d[8:12])[0], bytearray(), {}
    while k < len(d) - 4:
        if d[k:k + 3] != b"\0\0\1":
            k += 1
        elif d[k + 3] == 0xBA:
            k += 14 + (d[k + 13] & 7)
        else:
            genre, l = d[k + 3], struct.unpack(">H", d[k + 4:k + 6])[0]
            if (genre == 0xBD or genre >> 4 == 0xE) and d[k + 7] & 0x80 and genre not in pts:
                a, b, c = d[k + 9], *struct.unpack(">2H", d[k + 10:k + 14])
                pts[genre] = (a >> 1 & 7) << 30 | (b >> 1) << 15 | c >> 1
            if genre == 0xBD:
                son += d[k + 9 + d[k + 8] + 4:k + 6 + l]
            k += 6 + l
    t = ((son[2] & 3) << 8 | son[3]) * 8 + 8
    trames = []
    for i in range(0, len(son) - t - 7, t + 8):
        assert son[i:i + 2] == b"\x0f\xd0", i
        trames.append(bytes(son[i + 8:i + 8 + t]))
    return trames, t, bytes(son[2:4]), min(p for g, p in pts.items() if g != 0xBD) - pts[0xBD]


def adx(x):
    """Samples (multiple of 32) -> 18-byte ADX blocks; step chosen as tightly as possible, same arithmetic as the decoder"""
    a1 = a2 = 0
    r = []
    for i in range(0, len(x), 32):
        bloc = x[i:i + 32]
        p1, p2, crete = a1, a2, 0
        for v in bloc:  # prediction error with the real samples
            crete = max(crete, abs(v - ((C1 * p1 + C2 * p2) >> 12)))
            p2, p1 = p1, v
        ech = min(8192, max(1, (crete + 6) // 7))
        while True:
            p1, p2, n, trop = a1, a2, [], 0
            for v in bloc:
                prevu = (C1 * p1 + C2 * p2) >> 12
                q = (2 * (v - prevu) + ech) // (2 * ech)
                if q > 7 or q < -8:
                    trop = max(trop, abs(q))
                    q = 7 if q > 0 else -8
                y = q * ech + prevu
                p2, p1 = p1, 32767 if y > 32767 else -32768 if y < -32768 else y
                n.append(q & 15)
            if trop < 9 or ech == 8192:
                break
            ech = min(8192, ech * trop // 8 + 1)
        a1, a2 = p1, p2
        r.append(struct.pack(">H", ech - 1) + bytes(n[j] << 4 | n[j + 1] for j in range(0, 32, 2)))
    return r


def son(entree, sortie):
    trames, t, reglage, avance = demonter(open(entree, "rb").read())
    guid = bytes.fromhex("bfaa23e958cb7144a119fffa01e4ce62")
    fmt = struct.pack("<HHIIHHHHI", 0xFFFE, 2, 44100, t * 44100 // 2048, t, 0, 34, 2048, 3) + guid + struct.pack("<H2s", 1, reglage) + bytes(8)
    corps = b"WAVEfmt " + struct.pack("<I", len(fmt)) + fmt + b"fact" + struct.pack("<3I", 8, len(trames) * 2048, 2048)
    corps += b"data" + struct.pack("<I", t * len(trames)) + b"".join(trames)
    with tempfile.TemporaryDirectory(dir=os.path.dirname(os.path.abspath(sortie))) as d:      # in the work folder: it goes away with it
        a, b = os.path.join(d, "son.at3"), os.path.join(d, "son.raw")
        with open(a, "wb") as f:
            f.write(b"RIFF" + struct.pack("<I", len(corps)) + corps)
        ffmpeg("-i", a, "-f", "s16le", "-ac", "2", "-ar", "44100", b, niveau="fatal")  # it complains about the frame numbering
        e = array.array("h", open(b, "rb").read())
    e = e[2 * round(avance * 44100 / 90000):]  # the sound starts with the picture
    total = len(e) // 2
    par = 2016 // (18 * VOIES)
    e.extend([0] * (-len(e) % (64 * par)))
    with ProcessPoolExecutor(2) as ex:
        g, d = ex.map(adx, (e[0::2], e[1::2]))
    n = len(g) // par
    with open(sortie, "wb") as f:
        f.write(struct.pack("<4s7i", b"MUS1", VOIES, 44100, total, par * 32, n, C1, C2).ljust(SECTEUR, b"\0"))
        for s in range(n):
            f.write(b"".join(x for k in range(s * par, s * par + par) for x in (g[k], d[k])).ljust(SECTEUR, b"\0"))
    return total, n


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] not in ("image", "son"):
        sys.exit(__doc__)
    print({"image": image, "son": son}[sys.argv[1]](*sys.argv[2:]))
