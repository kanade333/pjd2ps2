# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Minimal ISO9660 reader for the game image.

  python -I iso_psp.py lister   image.iso [output.tsv]
  python -I iso_psp.py extraire image.iso folder
"""
import os
import struct
import sys

SECTEUR = 2048


def lire_dossier(f, lba, taille, chemin=""):
    f.seek(lba * SECTEUR)
    donnees = f.read(taille)
    pos = 0
    while pos < len(donnees):
        longueur = donnees[pos]
        if longueur == 0:  # entries never cross a sector boundary
            pos = (pos // SECTEUR + 1) * SECTEUR
            continue
        e = donnees[pos:pos + longueur]
        pos += longueur
        e_lba, = struct.unpack_from("<I", e, 2)
        e_taille, = struct.unpack_from("<I", e, 10)
        nom_brut = e[33:33 + e[32]]
        if nom_brut in (b"\x00", b"\x01"):  # . and ..
            continue
        nom = nom_brut.decode("ascii", "replace").split(";")[0]
        complet = f"{chemin}/{nom}" if chemin else nom
        if e[25] & 2:
            yield complet, e_lba, e_taille, True
            yield from lire_dossier(f, e_lba, e_taille, complet)
        else:
            yield complet, e_lba, e_taille, False


def entrees(f):
    f.seek(16 * SECTEUR)
    pvd = f.read(SECTEUR)
    if pvd[1:6] != b"CD001":
        raise ValueError("not an ISO9660 image")
    racine = pvd[156:190]
    return list(lire_dossier(f, struct.unpack_from("<I", racine, 2)[0],
                             struct.unpack_from("<I", racine, 10)[0]))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    action, image, *reste = sys.argv[1:]
    with open(image, "rb") as f:
        liste = entrees(f)
        if action == "lister":
            lignes = ["size\tsector\tpath"]
            lignes += [f"{t}\t{lba}\t{c}" for c, lba, t, d in liste if not d]
            texte = "\n".join(lignes) + "\n"
            if reste:
                with open(reste[0], "w", encoding="utf-8", newline="\n") as s:
                    s.write(texte)
            print(texte, end="")
        elif action == "extraire":
            base = os.path.realpath(reste[0])
            for c, lba, t, d in liste:
                cible = os.path.realpath(os.path.join(base, *c.split("/")))
                if not cible.startswith(base + os.sep):
                    raise SystemExit(f"Suspicious path: {c}")
                if d:
                    os.makedirs(cible, exist_ok=True)
                    continue
                os.makedirs(os.path.dirname(cible), exist_ok=True)
                f.seek(lba * SECTEUR)
                reste_a_lire = t
                with open(cible, "wb") as s:
                    while reste_a_lire:
                        bloc = f.read(min(reste_a_lire, 1 << 22))
                        if not bloc:
                            raise SystemExit(f"Truncated image: {c}")
                        s.write(bloc)
                        reste_a_lire -= len(bloc)
                print(f"{t:>12}  {c}")
        else:
            raise SystemExit(__doc__)


if __name__ == "__main__":
    main()
