# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The sounds of the HOME menu: from the .wav files of a folder to those that the program holds.
Usage: python -X utf8 wii/outils/sons_maison.py <folder of ouvrir.wav, fermer.wav, bouger.wav, choisir.wav>     -> wii/jeu/sons/*.wav (48 kHz, 16 bits, 1 or 2 channels, the samples from byte 64 on)
The silence before is taken off, and what can no longer be heard after. One gain for all of them, so that they stay as loud one against the other as they were made."""
import array, os, struct, subprocess, sys
NOMS = ("ouvrir", "fermer", "bouger", "choisir"); HZ = 48000; POINTE = 10 ** (-7 / 20); ICI = os.path.dirname(os.path.abspath(__file__)); SORTIE = os.path.join(os.path.dirname(ICI), "jeu", "sons")
def lire(f):                                                     # -> left, right, from -1 to 1
    r = subprocess.run([os.environ.get("FFMPEG", "ffmpeg"), "-v", "error", "-i", f, "-af", f"aresample={HZ}:resampler=soxr:precision=28", "-ac", "2", "-f", "f32le", "-"], capture_output=True, check=True).stdout
    a = array.array("f", r); return a[0::2], a[1::2]
def main(d):
    S = {n: lire(os.path.join(d, n + ".wav")) for n in NOMS if os.path.exists(os.path.join(d, n + ".wav"))}
    if not S: sys.exit("no sound there")
    haut = max(max(map(abs, v)) for s in S.values() for v in s); k = POINTE / haut; os.makedirs(SORTIE, exist_ok=True)
    for n, (g, dr) in S.items():
        m = max(max(map(abs, g)), max(map(abs, dr))); de = max(0, next(i for i in range(len(g)) if max(abs(g[i]), abs(dr[i])) > m / 1000) - 24); g, dr = g[de:], dr[de:]
        bruit = [i for i in range(0, len(g), 480) if sum(x * x for v in (g, dr) for x in v[i:i + 480]) / 960 > 10 ** (-59 / 10)]; fin = min(9600, len(g) // 4); a = min(len(g), bruit[-1] + 480 + fin); g, dr = g[:a], dr[:a]      # from -59 dB on it fades away
        double = max(abs(x - y) for x, y in zip(g, dr)) > m * .002; o = array.array("h")
        for i in range(len(g)):
            f = k * 32767 * min(1, (len(g) - i) / fin) ** 2
            for v in ((g[i], dr[i]) if double else ((g[i] + dr[i]) / 2,)): o.append(max(-32767, min(32767, round(v * f))))
        o.extend([0] * (-len(o) % 16)); v = 1 + double; p = o.tobytes()
        with open(os.path.join(SORTIE, n + ".wav"), "wb") as w: w.write(struct.pack("<4sI4s4sIHHIIHH4sI12x4sI", b"RIFF", 56 + len(p), b"WAVE", b"fmt ", 16, 1, v, HZ, HZ * 2 * v, 2 * v, 16, b"JUNK", 12, b"data", len(p)) + p)
        print(f"{n}: {len(g) / HZ:.2f} s, {de / HZ * 1000:.0f} ms of silence before taken off, {'stereo' if double else 'mono'}, {len(o) * 2 // 1024} KB, peak {m * k:.2f}")
    print(f"gain {k:.3f}")
main(sys.argv[1])
