# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The game's AFS archives (CRI).

  python -I -X utf8 afs.py lister   archive.afs [output.tsv]
  python -I -X utf8 afs.py extraire archive.afs folder       also writes liste_<folder>.tsv, next to the folder
"""
import os
import re
import struct
import sys


def lire_table(f, base=0):
    """f: open file; base: where the archive starts inside it -> [(position, size)], [name]"""
    f.seek(base)
    if f.read(4) != b"AFS\0":
        raise ValueError("not an AFS archive")
    n, = struct.unpack("<I", f.read(4))
    toc = struct.unpack(f"<{2 * n + 2}I", f.read(8 * n + 8))
    fichiers = [(toc[2 * i], toc[2 * i + 1]) for i in range(n)]
    pos, taille = toc[2 * n], toc[2 * n + 1]
    if not pos:  # variant: pointer just before the first file
        premier = min(o for o, t in fichiers if t)
        f.seek(base + premier - 8)
        pos, taille = struct.unpack("<II", f.read(8))
    noms = [None] * n
    if pos and taille >= 48 * n:
        f.seek(base + pos)
        bloc = f.read(48 * n)
        noms = [bloc[48 * i:48 * i + 32].split(b"\0")[0].decode("cp932", "replace") for i in range(n)]
    return fichiers, noms


def tsv(fichiers, noms):
    return "\n".join(["index\tsize\tposition\tname"] + [f"{i}\t{t}\t{o}\t{nom or ''}" for i, ((o, t), nom) in enumerate(zip(fichiers, noms))]) + "\n"


def extraire(f, dossier, base=0, fait=None):
    """fait(bytes): called after each file written"""
    fichiers, noms = lire_table(f, base)
    os.makedirs(dossier, exist_ok=True)
    vus = set()
    for i, ((o, t), nom) in enumerate(zip(fichiers, noms)):
        propre = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", nom or "unnamed.bin")
        if propre.lower() in vus:  # duplicate: keep the index
            propre = f"{i:04d}_{propre}"
        vus.add(propre.lower())
        f.seek(base + o)
        donnees = f.read(t)
        if len(donnees) != t:
            raise ValueError(f"truncated archive: entry {i} {nom}")
        with open(os.path.join(dossier, propre), "wb") as s:
            s.write(donnees)
        if fait:
            fait(t)
    dossier = os.path.abspath(dossier)
    with open(os.path.join(os.path.dirname(dossier), f"liste_{os.path.basename(dossier)}.tsv"), "w", encoding="utf-8", newline="\n") as s:
        s.write(tsv(fichiers, noms))
    return fichiers, noms


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    action, archive, *reste = sys.argv[1:]
    with open(archive, "rb") as f:
        if action == "lister":
            fichiers, noms = lire_table(f)
            if reste:
                with open(reste[0], "w", encoding="utf-8", newline="\n") as s:
                    s.write(tsv(fichiers, noms))
            else:
                print(tsv(fichiers, noms), end="")
        elif action == "extraire":
            fichiers, noms = extraire(f, reste[0])
        else:
            raise SystemExit(__doc__)
    print(f"{os.path.basename(archive)}: {len(fichiers)} files, {sum(t for _, t in fichiers)} bytes, {sum(1 for x in noms if x)} names")


if __name__ == "__main__":
    main()
