# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Reader for IGB files (Intrinsic Alchemy, version 8).

The format describes its own classes: we read the types, the classes, then the
objects and the memory blocks. A reference is an index into the common table
objects + memories (Igb.refs).
"""
import struct

MAGIC = 0xFADA


class Objet:
    __slots__ = ("igb", "index", "classe", "champs", "pool")

    def __init__(self, igb, index, classe, champs, pool):
        self.igb, self.index, self.classe = igb, index, classe
        self.champs, self.pool = champs, pool  # champs: {slot: (type, value)}

    def __getitem__(self, slot):
        return self.champs[slot][1]

    def get(self, slot, defaut=None):
        return self.champs[slot][1] if slot in self.champs else defaut

    def est(self, nom):
        return self.igb.herite(self.classe, nom)

    def __repr__(self):
        return f"<{self.classe} #{self.index}>"


class Memoire:
    __slots__ = ("index", "type", "donnees", "pool", "position")

    def __init__(self, index, type_, donnees, pool, position):
        self.index, self.type, self.donnees = index, type_, donnees
        self.pool, self.position = pool, position

    def __repr__(self):
        return f"<Memoire #{self.index} {self.type} {len(self.donnees)} bytes>"


class Externe:
    """Object stored in another file."""
    __slots__ = ("index", "sorte", "valeurs", "chaines")

    def __init__(self, index, sorte, valeurs, chaines):
        self.index, self.sorte, self.valeurs, self.chaines = index, sorte, valeurs, chaines

    def __repr__(self):
        return f"<{self.sorte} #{self.index} {self.valeurs}>"


def _chaines(d, pos, longueurs):
    r = []
    for l in longueurs:
        r.append(d[pos:pos + l].split(b"\0")[0].decode("cp932", "replace"))
        pos += l
    return r, pos


EXACT = True           # False: what follows the end of a file is let through. An image changed by someone else, a translation for example, can hold some


class Igb:
    def __init__(self, donnees):
        d = self.d = donnees
        h = struct.unpack_from("<12I", d, 0)
        if h[10] != MAGIC:
            raise ValueError("IGB signature missing")
        self.version, self.drapeaux = h[11] & 0xFFFF, h[11] >> 28
        # bit 31: root list, 30: external folders, 29: shared entries, 28: pools
        if self.version not in (8, 9) or self.drapeaux & 0b1011 != 0b1011:
            raise ValueError(f"unsupported version/flags: {h[11]:08x}")
        t_ent, n_ent, t_cls, n_cls, t_obj, n_obj, t_mem, n_mem, t_typ, n_typ = h[:10]
        pos = 48

        # shared strings
        taille, n = struct.unpack_from("<2I", d, pos)
        p, self.chaines = pos + 8, []
        for _ in range(n):
            l, = struct.unpack_from("<I", d, p)
            self.chaines.append(d[p + 4:p + 4 + l].split(b"\0")[0].decode("cp932", "replace"))
            p += 4 + l
        self._verifie(p == pos + taille, "strings")
        pos += taille

        # field types
        l = [struct.unpack_from("<3I", d, pos + 12 * i)[0] for i in range(n_typ)]
        self.types, p = _chaines(d, pos + 12 * n_typ, l)
        self._verifie(p == pos + t_typ, "types")
        pos += t_typ

        # memory alignment names
        taille, _, n = struct.unpack_from("<3I", d, pos)
        self.alignements, p = _chaines(d, pos + 12 + 4 * n, struct.unpack_from(f"<{n}I", d, pos + 12))
        self._verifie(p == pos + taille, "alignments")
        pos += taille

        # classes: name, parent, [(type, slot, size)]
        entetes = [struct.unpack_from("<4IiI", d, pos + 24 * i) for i in range(n_cls)]
        p, self.classes = pos + 24 * n_cls, []
        for l, _, _, n_champs, parent, _ in entetes:
            nom = d[p:p + l].split(b"\0")[0].decode("ascii")
            p += l
            champs = [struct.unpack_from("<3H", d, p + 6 * k) for k in range(n_champs)]
            p += 6 * n_champs
            self.classes.append((nom, parent, champs))
        self._verifie(p == pos + t_cls, "classes")
        self._verifie(all(pa < i for i, (_, pa, _) in enumerate(self.classes)) and len({n for n, *_ in self.classes}) == len(self.classes), "parents")
        pos += t_cls
        self.parents = {n: (self.classes[pa][0] if pa >= 0 else None) for n, pa, _ in self.classes}

        # external folders, then names of the memory pools
        self.externes = []
        if self.drapeaux & 4:
            taille, _, n = struct.unpack_from("<3I", d, pos)
            self.externes, p = _chaines(d, pos + 12 + 4 * n, struct.unpack_from(f"<{n}I", d, pos + 12))
            self._verifie(p == pos + taille, "external references")
            pos += taille
        taille, n = struct.unpack_from("<2I", d, pos)
        self.pools = [x.decode("ascii") for x in d[pos + 8:pos + taille].split(b"\0")[:n]]
        pos += taille

        # directory entries
        p, entrees = pos, []
        for _ in range(n_ent):
            c, t = struct.unpack_from("<2I", d, p)
            entrees.append((self.classes[c][0], struct.unpack_from(f"<{t // 4 - 2}i", d, p + 8)))
            p += t
        self._verifie(p == pos + t_ent, "entries")
        pos += t_ent
        taille, n = struct.unpack_from("<2I", d, pos)
        index = struct.unpack_from(f"<{n}H", d, pos + 8)
        self._verifie(8 + 2 * n == taille, "index")
        self.racine, = struct.unpack_from("<i", d, pos + taille)  # igInfoList
        pos += taille + 4

        # objects then memories, in the order of the common table
        p_obj, p_mem = pos, pos + t_obj
        self.refs = [None] * n
        for i, e in enumerate(index):
            sorte, v = entrees[e]
            if sorte == "igObjectDirEntry":
                c, t = struct.unpack_from("<2I", d, p_obj)
                self._verifie(c == v[1], f"class of object {i}")
                self.refs[i] = self._objet(i, c, p_obj + 8, p_obj + t, self._pool(v[2]))
                p_obj += t
            elif sorte == "igMemoryDirEntry":
                t = v[1]
                self.refs[i] = Memoire(i, self.types[v[2]] if v[2] >= 0 else None,
                                       d[p_mem:p_mem + t], self._pool(v[5]), p_mem)
                p_mem += (t + 3) & ~3
            else:
                self.refs[i] = Externe(i, sorte, v, self.chaines)
        self._verifie(p_obj == pos + t_obj, "objects")
        self._verifie(p_mem == pos + t_obj + t_mem, "memory blocks")
        self.fin = p_mem
        self._verifie(self.fin == len(d) or not EXACT and self.fin < len(d), f"end of file ({len(d) - self.fin} bytes too many)")

    @staticmethod
    def _verifie(ok, quoi):
        if not ok:
            raise ValueError(f"inconsistency: {quoi}")

    def _pool(self, i):
        return self.pools[i] if 0 <= i < len(self.pools) else i

    def _objet(self, i, c, p, fin, pool):
        nom, _, desc = self.classes[c]
        champs, d = {}, self.d
        for t, slot, taille in desc:
            champs[slot] = (self.types[t], self._valeur(self.types[t], d, p, taille))
            p += (taille + 3) & ~3
        self._verifie(p == fin, f"size of object {i} ({nom})")
        return Objet(self, i, nom, champs, pool)

    def _valeur(self, t, d, p, taille):
        if t == "igStringMetaField":
            i, = struct.unpack_from("<i", d, p)
            return self.chaines[i] if 0 <= i < len(self.chaines) else None
        if t in ("igObjectRefMetaField", "igMemoryRefMetaField", "igIntMetaField",
                 "igEnumMetaField", "igLongMetaField") and taille == 4:
            return struct.unpack_from("<i", d, p)[0]
        if t == "igUnsignedIntMetaField":
            return struct.unpack_from("<I", d, p)[0]
        if t == "igBoolMetaField":
            return bool(d[p])
        if t == "igShortMetaField":
            return struct.unpack_from("<h", d, p)[0]
        if t == "igUnsignedShortMetaField":
            return struct.unpack_from("<H", d, p)[0]
        if t in ("igUnsignedCharMetaField", "igCharMetaField"):
            return d[p]
        if t == "igLongMetaField":
            return struct.unpack_from("<q", d, p)[0]
        if t in ("igFloatMetaField", "igVec2fMetaField", "igVec3fMetaField",
                 "igVec4fMetaField", "igMatrix44fMetaField", "igQuaternionfMetaField"):
            v = struct.unpack_from(f"<{taille // 4}f", d, p)
            return v[0] if taille == 4 else v
        return bytes(d[p:p + taille])

    # -- access ---------------------------------------------------------------
    def herite(self, classe, ancetre):
        while classe:
            if classe == ancetre:
                return True
            classe = self.parents.get(classe)
        return False

    def ref(self, i):
        return self.refs[i] if isinstance(i, int) and 0 <= i < len(self.refs) else None

    def objets(self, classe=None):
        return [o for o in self.refs if isinstance(o, Objet) and (classe is None or o.est(classe))]

    def infos(self, classe):
        """Those of the root, in the order of its list: the game refers to them by this rank"""
        return [o for o in self.liste(self.ref(self.racine)) if isinstance(o, Objet) and o.est(classe)]

    def memoires(self):
        return [m for m in self.refs if isinstance(m, Memoire)]

    def liste(self, o):
        """Contents of an igDataList / igObjectList (count, capacity, data)."""
        if o is None:
            return []
        m = self.ref(o[4])
        if m is None:
            return []
        if o.est("igObjectList") or m.type == "igObjectRefMetaField":
            return [self.ref(x) for x in struct.unpack_from(f"<{o[2]}i", m.donnees)]
        return m


def ouvrir(chemin):
    with open(chemin, "rb") as f:
        return Igb(f.read())
