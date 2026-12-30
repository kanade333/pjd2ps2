# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""4x4 matrices the Alchemy way: 16 floats in rows, row vectors
(v' = v * M), translation in the last row. This is also, as is, the
memory layout expected by OpenGL and by the VU1 of the PS2."""


def mul(a, b):
    return [sum(a[4 * i + k] * b[4 * k + j] for k in range(4)) for i in range(4) for j in range(4)]


def vecteur(v, m):
    return tuple(sum(v[i] * m[4 * i + j] for i in range(3)) for j in range(3))


def point(v, m):
    return tuple(x + t for x, t in zip(vecteur(v, m), m[12:15]))


def depuis_quat_trans(q, t):
    """Alchemy quaternion (x, y, z, w): conjugate of the usual convention."""
    x, y, z, w = q
    n = (x * x + y * y + z * z + w * w) ** 0.5 or 1.0
    x, y, z, w = x / n, y / n, z / n, w / n
    return [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 0,
            2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), 0,
            2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), 0,
            t[0], t[1], t[2], 1]


IDENTITE = [1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0]
