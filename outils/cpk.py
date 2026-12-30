# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Lit les archives CPK (CRI) de 2nd et d'Extend, en lecture seule."""
import struct
def utf(d):
    assert d[:4] == b"@UTF", d[:4]
    _, lig, txt, don, _, nc, tl, nl = struct.unpack_from(">IHHIIHHI", d, 4)[0:8] if 0 else (None, *struct.unpack_from(">I", d, 8), *struct.unpack_from(">II", d, 12), None, *struct.unpack_from(">HHI", d, 24))
    lig &= 0xFFFF; txt += 8; don += 8; lig += 8
    F = {0: ">B", 1: ">b", 2: ">H", 3: ">h", 4: ">I", 5: ">i", 6: ">Q", 7: ">q", 8: ">f", 10: ">I", 11: ">II"}
    def s(o): o += txt; return d[o:d.index(b"\0", o)].decode("utf-8", "replace")
    def val(t, p):
        v = struct.unpack_from(F[t], d, p); n = struct.calcsize(F[t])
        return (s(v[0]) if t == 10 else d[don + v[0]:don + v[0] + v[1]] if t == 11 else v[0]), n
    cols, p = [], 32
    for _ in range(nc):
        f = d[p]; nom = s(struct.unpack_from(">I", d, p + 1)[0]); p += 5; c = None
        if f >> 4 == 3: c, n = val(f & 15, p); p += n
        cols.append((nom, f >> 4, f & 15, c))
    r = []
    for i in range(nl):
        q, l = lig + i * tl, {}
        for nom, k, t, c in cols:
            if k == 5: l[nom], n = val(t, q); q += n
            else: l[nom] = c
        r.append(l)
    return r
def table(f, o):
    f.seek(o); h = f.read(16); n, = struct.unpack_from("<Q", h, 8); return utf(f.read(n))
def lire(f, base=0):
    """(dossier/nom, position, taille rangee, taille reelle, identifiant) de chaque fichier de l'archive placee a base."""
    e = table(f, base)[0]; r = []
    if e.get("TocOffset"):
        plus = min(e["TocOffset"], e["ContentOffset"] or 1 << 60)
        for l in table(f, base + e["TocOffset"]):
            r.append(((l["DirName"] + "/" if l["DirName"] else "") + l["FileName"], base + plus + l["FileOffset"], l["FileSize"], l["ExtractSize"], l.get("ID")))
    return e, r
