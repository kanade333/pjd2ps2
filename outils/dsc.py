# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Song scripts (.dsc): a sequence of 32-bit integers, a code then its parameters.

  python -I -X utf8 dsc.py script.dsc         prints the script
  python -I -X utf8 dsc.py folder             checks all the scripts
"""
import collections
import functools
import os
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins

# The commands, in the order of their codes; names from the DIVA games community (see Project DS, by Hydr8gon)
NOMS = """FIN TEMPS MIKU_POSITION MIKU_ROTATION MIKU_VISIBLE MIKU_OMBRE NOTE MOUVEMENT DONNEES_JEU EFFET DECOR_FONDU_ENTREE EFFET_FIN
    CAMERA CAMERA_DONNEES DECOR DECOR_CACHE DECOR_POSITION DECOR_FONDU_SORTIE YEUX BOUCHE MAIN REGARD EXPRESSION REGARD_CAMERA
    PAROLES MUSIQUE MODE MOUVEMENT_EDIT MESURE HAUTEUR_OMBRE VISAGE_EDIT CAMERA_MOBILE FIN_PV OMBRE_POSITION""".split()
A_NOUS = {"CAMERA": 6, "DECOR_CACHE": 1, "DECOR_POSITION": 3, "REGARD_CAMERA": 2, "MOUVEMENT_EDIT": 2, "VISAGE_EDIT": 2,
          "CAMERA_MOBILE": 19}        # absent from the disc's scripts: for those of the added songs (read by script.c and pv.c)


def deduire(scripts, maxi=24):
    """-> {code: number of parameters}. A script is a sequence (code, parameters) that ends with code 0 then zeros, and its times (code 1)
    never go backward: for each code, we keep the smallest number that allows all of them to be read to the end."""
    def avance(v, n, i, t):
        while i < len(v) and 0 <= v[i] < len(NOMS):
            c = v[i]
            if c not in n:
                return c, i, t
            if c == 0:
                return (None if any(v[i + 1:]) else "lu"), i, t
            if c == 1:
                if i + 1 == len(v) or v[i + 1] < t:
                    return None, i, t
                t = v[i + 1]
            i += 1 + n[c]
        return None, i, t

    def chercher(n, ou):
        bloques = {}
        for k, (c, _, _) in enumerate(ou):
            if c != "lu":
                bloques.setdefault(c, []).append(k)
        if not bloques:
            return n
        c = max(bloques, key=lambda x: len(bloques[x]))      # the unknown command that stops the most scripts
        for x in range(maxi + 1):
            suite, places = {**n, c: x}, list(ou)
            for k in bloques[c]:
                places[k] = avance(scripts[k], suite, *ou[k][1:])
                if places[k][0] is None:
                    break
            else:
                r = chercher(suite, places)
                if r:
                    return r

    depart = {0: 0, 1: 1}
    return chercher(depart, [avance(v, depart, 0, -1) for v in scripts])


@functools.lru_cache(None)
def parametres():
    """Number of parameters of each command, in code order"""
    scripts = [open(os.path.join(chemins.SCRIPTS, f), "rb").read() for f in sorted(os.listdir(chemins.SCRIPTS)) if f.endswith(".dsc")]
    r = deduire([struct.unpack(f"<{len(d) // 4}i", d[:len(d) // 4 * 4]) for d in scripts])
    if not r:
        raise ValueError("unreadable scripts")
    return [r[k] if k in r else A_NOUS[n] for k, n in enumerate(NOMS)]


def lire(d):
    v = struct.unpack(f"<{len(d) // 4}i", d)
    i, r = 0, []
    while i < len(v):
        if not 0 <= v[i] < len(NOMS):
            raise ValueError(f"unknown code {v[i]} at word {i} after {r[-3:]}")
        nom, n = NOMS[v[i]], parametres()[v[i]]
        if i + 1 + n > len(v):
            raise ValueError(f"{nom} truncated at the end")
        r.append((nom, v[i + 1:i + 1 + n]))
        i += 1 + n
        if nom == "FIN":
            break
    return r, v[i:]


def trajectoire():
    """Distance, amplitude and waviness (in thousandths, except the last) of the first note of the game's first level"""
    f = min(os.listdir(chemins.SCRIPTS))
    s, _ = lire(open(os.path.join(chemins.SCRIPTS, f), "rb").read())
    return next(p for n, p in s if n == "NOTE")[4:7]


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    if os.path.isfile(sys.argv[1]):
        t = 0
        for nom, p in lire(open(sys.argv[1], "rb").read())[0]:
            if nom == "TEMPS":
                t = p[0] / 100000
            else:
                print(f"{t:9.3f} s  {nom:18} {' '.join(map(str, p))}")
        return
    compte, valeurs, ok = collections.Counter(), collections.defaultdict(collections.Counter), 0
    for f in sorted(os.listdir(sys.argv[1])):
        try:
            s, reste = lire(open(os.path.join(sys.argv[1], f), "rb").read())
        except ValueError as e:
            print("!", f, e)
            continue
        T = [p[0] for n, p in s if n == "TEMPS"]
        soucis = []
        if T != sorted(T):
            soucis.append("time goes backwards")
        if s[-1][0] != "FIN":
            soucis.append(f"ends with {s[-1]}")
        if any(reste):
            soucis.append(f"{len(reste)} nonzero words left")
        ok += not soucis
        if soucis:
            print("!", f, soucis)
        for n, p in s:
            compte[n] += 1
            for k, x in enumerate(p):
                valeurs[n, k][x] += 1
    print(f"{ok} consistent scripts")
    for n, c in compte.most_common():
        det = "; ".join(f"p{k}: {len(valeurs[n, k])} values [{min(valeurs[n, k])}..{max(valeurs[n, k])}] ex. "
                        + ",".join(str(x) for x, _ in valeurs[n, k].most_common(8))
                        for k in range(len([1 for a, b in valeurs if a == n])))
        print(f"{c:7}  {n:18} {det}")


if __name__ == "__main__":
    main()
