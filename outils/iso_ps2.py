# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Makes a PS2 disc image (ISO 9660, 2048-byte sectors), without any external tool.

  python -I -X utf8 iso_ps2.py output.iso program.elf [NAME_ON_THE_DISC=file ...]

NAME_ON_THE_DISC can be in a folder (CH/CH01.PAK). The console's drive only reads the first sector of a
folder: about forty files at most in each. Beyond 927 MB the image is seen as a DVD, and the BIOS then
only finds the program if the tables and the root are where commercial discs have them (sectors 257 to 261).
"""
import os
import struct
import sys
import time

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # noqa: first, it sets where the modules come from
import logo_ps2
import nom

SECTEUR = 2048
TABLES, RACINE, DONNEES = (257, 259), 261, 300


def deux(fmt, x):
    """Number written in little then big endian."""
    return struct.pack("<" + fmt, x) + struct.pack(">" + fmt, x)


def entree(nom, secteur, taille, date, dossier=False):
    n = nom if isinstance(nom, bytes) else (nom + ";1").encode("ascii")
    d = struct.pack("7B", date.tm_year - 1900, date.tm_mon, date.tm_mday, date.tm_hour, date.tm_min, date.tm_sec, 0)
    r = b"\0" + deux("I", secteur) + deux("I", taille) + d + bytes([2 if dossier else 0, 0, 0]) + deux("H", 1) + bytes([len(n)]) + n
    r += bytes((len(r) + 1) % 2)
    return bytes([len(r) + 1]) + r


def fabriquer(sortie, fichiers, fait=None, logo=None):
    """fichiers: [(name, path or bytes)]; SYSTEM.CNF is added. fait(bytes): called as the writing goes on. logo: the picture that comes before
    the game (logo_ps2.py)"""
    date = time.gmtime(1767225600)      # always the same: one game image gives one disc, bit for bit
    cnf = f"BOOT2 = cdrom0:\\{nom.DEMARRAGE};1\r\nVER = 1.00\r\nVMODE = NTSC\r\n".encode()
    fichiers = [("SYSTEM.CNF", cnf)] + list(fichiers)
    for n, _ in fichiers:
        assert all(len(x) <= 30 for x in n.split("/")) and n.count("/") < 2 and n == n.upper(), n
    tailles = {n: len(c) if isinstance(c, bytes) else os.path.getsize(c) for n, c in fichiers}
    racine = RACINE
    dossiers = sorted({n.split("/")[0] for n, _ in fichiers if "/" in n})
    ou = {"": racine, **{d: racine + 1 + i for i, d in enumerate(dossiers)}}
    places, s = {}, max(racine + 1 + len(dossiers), DONNEES)
    for n, _ in fichiers:  # on the disc, in the given order
        places[n] = s
        s += (tailles[n] + SECTEUR - 1) // SECTEUR
    total = s + 16

    def dossier(d):
        r = entree(b"\0", ou[d], SECTEUR, date, True) + entree(b"\1", racine, SECTEUR, date, True)
        contenu = [(n[len(d) + 1:] if d else n, n) for n in places if n.rpartition("/")[0] == d]
        if not d:
            contenu += [(x, None) for x in dossiers]
        for n, complet in sorted(contenu):
            r += entree(n, places[complet], tailles[complet], date) if complet else entree(n.encode(), ou[n], SECTEUR, date, True)
        assert len(r) <= SECTEUR, f"too many files in {d or 'the root'}"
        return r

    chemins = {}
    for boutisme in "<>":
        r = struct.pack(boutisme + "BBIH", 1, 0, racine, 1) + b"\0\0"
        for d in dossiers:
            r += struct.pack(boutisme + "BBIH", len(d), 0, ou[d], 1) + d.encode() + bytes(len(d) % 2)
        chemins[boutisme] = r
    d17 = time.strftime("%Y%m%d%H%M%S00", date).encode() + b"\0"
    pvd = b"\1CD001\1\0" + b"PLAYSTATION".ljust(32) + nom.NOM.encode().ljust(32) + bytes(8) + deux("I", total) + bytes(32)
    pvd += deux("H", 1) + deux("H", 1) + deux("H", SECTEUR) + deux("I", len(chemins["<"]))
    pvd += struct.pack("<II", TABLES[0], 0) + struct.pack(">II", TABLES[1], 0) + entree(b"\0", racine, SECTEUR, date, True)
    pvd += nom.NOM.encode().ljust(128) + b" " * 128 + b"NATIVE PS2 PORT".ljust(128) + b"PLAYSTATION".ljust(128) + b" " * 111
    pvd += d17 + d17 + b"0" * 16 + b"\0" + b"0" * 16 + b"\0" + b"\1\0"
    with open(sortie, "wb") as f:
        def ecrire(secteur, x):
            f.seek(secteur * SECTEUR)
            f.write(x)
        ecrire(0, logo_ps2.secteurs(nom.DEMARRAGE, logo))
        ecrire(16, pvd.ljust(SECTEUR, b"\0"))
        ecrire(17, b"\xffCD001\1".ljust(SECTEUR, b"\0"))
        ecrire(TABLES[0], chemins["<"].ljust(SECTEUR, b"\0"))
        ecrire(TABLES[1], chemins[">"].ljust(SECTEUR, b"\0"))
        for d, secteur in ou.items():
            ecrire(secteur, dossier(d).ljust(SECTEUR, b"\0"))
        for n, c in fichiers:
            if isinstance(c, bytes):
                ecrire(places[n], c)
            else:
                f.seek(places[n] * SECTEUR)
                with open(c, "rb") as g:
                    while b := g.read(1 << 22):
                        f.write(b)
                        if fait:
                            fait(len(b))
        f.truncate(total * SECTEUR)
    return f"{sortie}: {total * SECTEUR / 1e6:.1f} MB, {len(fichiers)} files"


if __name__ == "__main__":
    if len(sys.argv) < 3 or not all("=" in x for x in sys.argv[3:]):
        sys.exit(__doc__)
    print(fabriquer(sys.argv[1], [(nom.DEMARRAGE, sys.argv[2])] + [tuple(x.split("=", 1)) for x in sys.argv[3:]]))
