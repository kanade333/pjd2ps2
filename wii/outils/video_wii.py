# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Videos of the discs (PSP PMF: H.264 and ATRAC3plus) and voices of the results, for the Wii game.
  python -I -X utf8 wii/outils/video_wii.py tout folder_of_the_pmf folder_of_the_voices output
Video: film_N.vid = "VID1", images, images per second x 1000, width, height, biggest image, 8 free bytes, then where each image starts
(and where the last one ends) in units of 32 bytes; each image is a baseline JPEG, 4:2:0, on its own: the player can jump anywhere.
Sound: film_N.adx, the blocks of the musics (18 bytes per side). Voices: vCC_NN.adx, same blocks."""
import array, os, re, struct, subprocess, sys, tempfile
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [ICI, os.path.join(os.path.dirname(os.path.dirname(ICI)), "outils")]
import chansons  # noqa: E402    ours, not the one of the PS2 program: before chemins, which moves outils/ to the front
AVANT = list(sys.path)
import chemins  # noqa: E402
import video  # noqa: E402
sys.path[:] = AVANT
FILMS = ("extend", "Opening"), ("2nd", "Opening"), ("extend", "Bonus01"), ("extend", "Bonus02")
VOIX = "miku", "rin", "len", "luka", "kait", "mei", "nel", "haku", "saki"     # in the order of the characters of the costumes
QUALITE = 4


def ffmpeg(*a):
    subprocess.run([chemins.FFMPEG, "-hide_banner", "-loglevel", "fatal", "-y", *a], check=True, stdin=subprocess.DEVNULL, **chemins.SANS_FENETRE)


def images(d):
    """The JPEG images of a MJPEG file: no thumbnail in there, so a start mark always starts an image"""
    p = [m.start() for m in re.finditer(rb"\xff\xd8\xff", d)]
    return [d[a:b] for a, b in zip(p, p[1:] + [len(d)])]


def film(pmf, sortie):
    """-> sortie.vid, sortie.adx"""
    with tempfile.TemporaryDirectory(dir=os.path.dirname(os.path.abspath(sortie))) as t:
        m, a, b = (os.path.join(t, x) for x in ("i.mjpeg", "s.at3", "s.raw"))
        ffmpeg("-threads", "1", "-i", pmf, "-an", "-vf", "scale=out_range=pc", "-pix_fmt", "yuvj420p", "-c:v", "mjpeg", "-threads", "1", "-q:v", str(QUALITE), "-huffman", "optimal", "-f", "mjpeg", m)
        with open(m, "rb") as f:
            l = images(f.read())
        with open(pmf, "rb") as f:
            trames, k, reglage, avance = video.demonter(f.read())
        guid = bytes.fromhex("bfaa23e958cb7144a119fffa01e4ce62")
        fmt = struct.pack("<HHIIHHHHI", 0xFFFE, 2, 44100, k * 44100 // 2048, k, 0, 34, 2048, 3) + guid + struct.pack("<H2s", 1, reglage) + bytes(8)
        corps = b"WAVEfmt " + struct.pack("<I", len(fmt)) + fmt + b"fact" + struct.pack("<3I", 8, len(trames) * 2048, 2048) + b"data" + struct.pack("<I", k * len(trames)) + b"".join(trames)
        with open(a, "wb") as f:
            f.write(b"RIFF" + struct.pack("<I", len(corps)) + corps)
        ffmpeg("-i", a, "-f", "s16le", "-ac", "2", "-ar", "44100", b)
        with open(b, "rb") as f:
            e = array.array("h", f.read())
    e = e[2 * round(avance * 44100 / 90000):] if avance > 0 else array.array("h", [0] * (2 * round(-avance * 44100 / 90000))) + e
    e.extend([0] * (-len(e) % 64))
    with open(sortie + ".adx", "wb") as f:
        for g, d in zip(video.adx(e[0::2]), video.adx(e[1::2])):
            f.write(g + d)
    L, H = struct.unpack_from(">2H", l[0], l[0].index(b"\xff\xc0") + 5)[::-1]
    o = (32 + 4 * (len(l) + 1) + 31) // 32
    ou = [o]
    for x in l:
        ou.append(ou[-1] + (len(x) + 31) // 32)
    with open(sortie + ".vid", "wb") as f:
        f.write(struct.pack(">4s5I8x", b"VID1", len(l), 29970, L, H, max(b - a for a, b in zip(ou, ou[1:])) * 32) + struct.pack(f">{len(ou)}I", *ou))
        f.write(bytes(ou[0] * 32 - f.tell()))
        for x in l:
            f.write(x + bytes(-len(x) % 32))
    return len(l), L, H, ou[-1] * 32


def voix(dossier, sortie):
    n = 0
    for c, q in enumerate(VOIX):
        for k in range(1, 13):
            with open(f"{dossier}/result_{q}{k:02d}.aix", "rb") as f:
                d = chansons.blocs(f.read())
            with open(f"{sortie}/v{c:02d}_{k:02d}.adx", "wb") as f:
                f.write(d)
            n += len(d)
    return n


if __name__ == "__main__":
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    from concurrent.futures import ProcessPoolExecutor
    os.makedirs(sys.argv[4], exist_ok=True)
    with ProcessPoolExecutor(4) as x:
        for r in x.map(film, [f"{sys.argv[2]}/{j}_{n}.pmf" for j, n in FILMS], [f"{sys.argv[4]}/film_{i}" for i in range(4)]):
            print(r)
    print(voix(sys.argv[3], sys.argv[4]))
