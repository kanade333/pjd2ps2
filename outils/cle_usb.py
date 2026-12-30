# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""USB stick image (FAT32) for the tests: the whole contents of the ISO in one folder, as on a real stick.

  python -I -X utf8 cle_usb.py game.iso stick.img [folder] [expression for the files to keep]
"""
import os
import re
import struct
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # noqa: must come first
import iso_psp
import nom

S = 512
PARTITION = 2048  # first sector of the partition


def nom83(nom):
    a, _, b = nom.partition(".")
    assert len(a) <= 8 and len(b) <= 3, nom
    return (a.ljust(8) + b.ljust(3)).encode("ascii")


def entree(nom, attribut, grappe, taille=0):
    return struct.pack("<11sBBBHHHHHHHI", nom, attribut, 0, 0, 0, 0x5D98, 0x5D98, grappe >> 16, 0, 0x5D98, grappe & 0xffff, taille)


def fabriquer(iso, sortie, dossier=nom.NOM, garder="."):
    with open(iso, "rb") as f, open(sortie, "wb") as g:
        liste = [(c, lba, t) for c, lba, t, d in iso_psp.entrees(f) if not d and re.search(garder, c)]
        total = sum(t for *_, t in liste)
        par = next(p for p in (1, 2, 4, 8, 16, 32, 64) if total * 1.02 / (p * S) < 65525 * 3)  # sectors per cluster
        grappes = max(65600, int(total * 1.02 / (par * S)) + 2000)  # below 65525 clusters it would no longer be FAT32
        t_fat = (grappes + 2) * 4 // S + 1
        reserve, donnees = 32, PARTITION + 32 + 2 * t_fat
        secteurs = reserve + 2 * t_fat + grappes * par
        fat = [0x0FFFFFF8, 0x0FFFFFFF]

        def allouer(taille):
            n, debut = max(1, -(-taille // (par * S))), len(fat)
            fat.extend([debut + i + 1 for i in range(n - 1)] + [0x0FFFFFFF])
            return debut

        def ecrire(grappe, x):
            g.seek((donnees + (grappe - 2) * par) * S)
            g.write(x)

        dossiers = sorted({c.split("/")[0] for c, *_ in liste if "/" in c})
        contenus = {"": b"", "/": b"", **{d: b"" for d in dossiers}}  # root of the stick, game folder, its subfolders
        places = {"": allouer(par * S)}
        for d in ["/", *dossiers]:
            n = sum(c.rpartition("/")[0] == ("" if d == "/" else d) for c, *_ in liste) + 2 + (len(dossiers) if d == "/" else 0)
            places[d] = allouer(n * 32)
        contenus[""] = entree(b"PORTAGE USB", 8, 0) + entree(nom83(dossier), 16, places["/"])
        contenus["/"] = entree(b".          ", 16, places["/"]) + entree(b"..         ", 16, 0)
        for d in dossiers:
            contenus["/"] += entree(nom83(d), 16, places[d])
            contenus[d] = entree(b".          ", 16, places[d]) + entree(b"..         ", 16, places["/"])
        for c, lba, t in liste:
            d, _, feuille = c.rpartition("/")
            k = allouer(t)
            contenus[d or "/"] += entree(nom83(feuille), 32, k, t)
            f.seek(lba * iso_psp.SECTEUR)
            g.seek((donnees + (k - 2) * par) * S)
            while t:
                x = f.read(min(t, 1 << 22))
                g.write(x)
                t -= len(x)
        for d, x in contenus.items():
            ecrire(places[d], x)
        assert len(fat) <= grappes + 2
        table = struct.pack(f"<{len(fat)}I", *fat)
        for k in (0, 1):
            g.seek((PARTITION + reserve + k * t_fat) * S)
            g.write(table)
        demarrage = struct.pack("<3s8sHBHBHHBHHHIIIHHIHH12sBBBI11s8s", b"\xeb\x58\x90", b"MSDOS5.0", S, par, reserve, 2, 0, 0, 0xF8, 0, 63, 255,
                                PARTITION, secteurs, t_fat, 0, 0, 2, 1, 6, bytes(12), 0x80, 0, 0x29, 0x39390831, b"PORTAGE USB", b"FAT32   ")
        info = b"RRaA" + bytes(480) + b"rrAa" + struct.pack("<II", grappes + 2 - len(fat), len(fat)) + bytes(14) + b"\x55\xaa"
        for k in (0, 6):
            g.seek((PARTITION + k) * S)
            g.write(demarrage.ljust(510, b"\0") + b"\x55\xaa" + info)
        g.seek(0)
        g.write(bytes(446) + struct.pack("<B3sB3sII", 0, b"\xfe\xff\xff", 0x0C, b"\xfe\xff\xff", PARTITION, secteurs) + bytes(48) + b"\x55\xaa")
        g.truncate((PARTITION + secteurs) * S)
        print(f"{sortie}: {(PARTITION + secteurs) * S / 1e6:.0f} MB, {len(liste)} files, clusters of {par * S} bytes")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    fabriquer(*sys.argv[1:])
