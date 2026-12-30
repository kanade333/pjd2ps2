# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Skeletons and animations of the igAnimationDatabase databases."""
import struct

import mat


class Squelette:
    def __init__(self, g, o):
        self.nom = o[2]
        os_ = g.liste(g.ref(o[4]))
        self.noms = [b[2] for b in os_]
        self.parents = [b[3] for b in os_]
        self.bm = [b[4] for b in os_]  # bone -> skin matrix index
        tr = g.ref(o[3]).donnees
        self.translations = [struct.unpack_from("<3f", tr, 12 * i) for i in range(len(os_))]
        inv = g.ref(o[5]).donnees
        self.inverses = [struct.unpack_from("<16f", inv, 64 * i) for i in range(o[6])]


class Piste:
    """One track per bone: constant, or keys with their times in nanoseconds."""

    def __init__(self, g, o):
        self.nom, self.q_const = o[2], o[4]
        self.temps = self.quats = self.trans = None
        self.tenue = None
        s = g.ref(o[3])
        if s is None:
            return
        self.tenue = s[8] == 1  # stays on the last key; otherwise loops
        l = g.ref(s[11])
        self.temps = struct.unpack_from(f"<{l[2]}q", g.ref(l[4]).donnees) if len(g.ref(l[4]).donnees) == 8 * l[2] \
            else struct.unpack_from(f"<{l[2]}i", g.ref(l[4]).donnees)
        if s[2] >= 0:
            l = g.ref(s[2])
            self.trans = list(struct.iter_unpack("<3f", g.ref(l[4]).donnees[:12 * l[2]]))
        if s[3] >= 0:
            l = g.ref(s[3])
            self.quats = list(struct.iter_unpack("<4f", g.ref(l[4]).donnees[:16 * l[2]]))


def _instants(temps, n, ips):
    """(key, fraction) at times k / ips."""
    k = 0
    for i in range(n):
        t = i * 1e9 / ips
        while k + 1 < len(temps) - 1 and temps[k + 1] <= t:
            k += 1
        yield k, min(max((t - temps[k]) / ((temps[k + 1] - temps[k]) or 1), 0), 1) if len(temps) > 1 else 0


def reechantillonner(piste, n, ips):
    if piste is None or not piste.quats:
        return [piste.q_const if piste else (0, 0, 0, 1)] * n
    r, Q = [], piste.quats
    for k, f in _instants(piste.temps, n, ips):
        (a, b, c, d), (e, g, h, i) = Q[k], Q[min(k + 1, len(Q) - 1)]
        s = -1 if sum((a * e, b * g, c * h, d * i)) < 0 else 1
        u = 1 - f
        r.append((a * u + s * e * f, b * u + s * g * f, c * u + s * h * f, d * u + s * i * f))
    return r


def translations(piste, n, ips):
    T = piste.trans
    return [tuple(x * (1 - f) + y * f for x, y in zip(T[k], T[min(k + 1, len(T) - 1)]))
            for k, f in _instants(piste.temps, n, ips)]


def animations(g):
    return {a[2]: ([Piste(g, p) for p in g.liste(g.ref(a[5]))], a[9]) for a in g.objets("igAnimation")}


def pose(sq, pistes, image, racine=None):
    """World matrices of each bone, at key `image`."""
    par_nom = {p.nom: p for p in pistes}
    monde = []
    for i, nom in enumerate(sq.noms):
        p = par_nom.get(nom)
        q = (0, 0, 0, 1) if p is None else p.quats[min(image, len(p.quats) - 1)] if p.quats else p.q_const
        # a translation track replaces the skeleton's (checked on miku_base)
        t = p.trans[min(image, len(p.trans) - 1)] if p and p.trans else sq.translations[i]
        local = mat.depuis_quat_trans(q, t)
        pa = sq.parents[i]
        monde.append(mat.mul(local, monde[pa]) if pa >= 0 else mat.mul(local, racine) if racine else local)
    return monde
