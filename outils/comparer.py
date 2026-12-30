# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Compares captures two by two: python -I -X utf8 comparer.py a.png b.png [a2.png b2.png ...]
For each pair: share of different pixels, maximum difference."""
import os
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import png

if len(sys.argv) < 3:
    sys.exit(__doc__)
for a, b in zip(sys.argv[1::2], sys.argv[2::2]):
    (l, h, p), (_, _, q) = png.lire(a), png.lire(b)
    n = pire = 0
    for y in range(h):
        x, z = p[y * l * 4:(y + 1) * l * 4], q[y * l * 4:(y + 1) * l * 4]
        if x != z:
            for i in range(0, l * 4, 4):
                e = max(abs(x[i + k] - z[i + k]) for k in range(3))
                n += e > 0
                pire = max(pire, e)
    print(f"{os.path.basename(a)} / {os.path.basename(b)}: {100 * n / l / h:.3f} % of pixels different, maximum difference {pire}")
