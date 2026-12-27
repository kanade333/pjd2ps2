# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""Builds the Windows tool: a single .exe, with nothing to install. It needs Windows and 64-bit Python, the version named in
licenses/THIRD-PARTY.txt; nothing else to download.

  python -I -X utf8 fabrique/compiler.py [output.exe]        -> fabrique/obj/pjd2ps2.exe

To do first:
  ps2/obj/portage.elf        the PS2 program, with "make -C ps2" (see docs/ps2.md); "make -C ps2 VERSION=1.0" for the published one
  fabrique/obj/ffmpeg.exe    with fabrique/ffmpeg/compiler.sh

The exe contains an archive, extracted to a temporary folder at each launch: this computer's Python interpreter (python.exe, its
library, reduced to what is used), the scripts of outils/ that convertir.py needs, the PS2 program, FFmpeg, and their licenses.
The same files always give the same exe, byte for byte.
"""
import calendar
import glob
import hashlib
import importlib.util
import io
import marshal
import modulefinder
import os
import subprocess
import sys
import uuid
import zipfile

ICI = os.path.dirname(os.path.abspath(__file__))
PROJET = os.path.dirname(ICI)
OUTILS, OBJ = os.path.join(PROJET, "outils"), os.path.join(ICI, "obj")
CSC = os.path.join(os.environ.get("WINDIR", ""), "Microsoft.NET", "Framework64", "v4.0.30319", "csc.exe")
DLLS = os.path.join(sys.base_prefix, "DLLs")
VERSION = "%d%d" % sys.version_info[:2]
DATE = 2026, 1, 1, 0, 0, 0     # of everything in the exe
# Python modules not needed here, including those that have their own license (bz2, ctypes, decimal, lzma, zstd)
ECARTES = """tkinter test unittest pydoc doctest pdb lib2to3 ssl _ssl asyncio xmlrpc http email urllib sqlite3 curses readline ensurepip venv idlelib
turtle turtledemo distutils bz2 lzma compression ctypes decimal _pydecimal _hashlib select selectors tarfile zipfile gzip typing argparse pathlib
difflib statistics fractions json csv pprint importlib.metadata importlib.resources sysconfig base64 glob gettext tracemalloc py_compile getopt
numbers secrets hmac _osx_support _aix_support""".split()
# Stages and effects of ours that outils/perso.py takes if they are there: the tool has none
AJOUTS = ["magie"]
# The added songs that go with the tool (perso/): the sheet, the thumbnail, the title and the music of each. Their own terms: licenses/songs.txt
CHANSONS = ["theme"]
# What licenses/THIRD-PARTY.txt describes. unicodedata must stay: without it, an error message with accents breaks
PYD = {"_multiprocessing.pyd", "_queue.pyd", "_socket.pyd", "unicodedata.pyd"}


def modules():
    """What convertir.py can load -> {name: file}"""
    m = modulefinder.ModuleFinder([OUTILS, os.path.join(sys.base_prefix, "Lib"), DLLS], excludes=ECARTES + AJOUTS)
    m.run_script(os.path.join(OUTILS, "convertir.py"))
    r = {n: x.__file__ for n, x in m.modules.items() if x.__file__ and n != "__main__"}
    for f in glob.glob(os.path.join(sys.base_prefix, "Lib", "encodings", "*.py")):
        r["encodings." + os.path.basename(f)[:-3] if not f.endswith("__init__.py") else "encodings"] = f
    nos = {"__main__"} | {n for n, f in r.items() if os.path.dirname(os.path.abspath(f)) == OUTILS}
    for n, qui in m.badmodules.items():
        if nos & set(qui) and any((n + ".").startswith(x + ".") for x in ECARTES):
            raise SystemExit(f"{n} is left out of the tool (ECARTES), but our scripts use it: {', '.join(nos & set(qui))}")
    return r


def compile_(f, nom):
    """.pyc without a date or a path of this computer"""
    code = compile(open(f, "rb").read(), nom, "exec", dont_inherit=True, optimize=0)
    return importlib.util.MAGIC_NUMBER + bytes(12) + marshal.dumps(code)


def archive():
    """-> outil.zip"""
    tous = modules()
    ajouter = lambda z, nom, d: z.writestr(zipfile.ZipInfo(nom, DATE), d, zipfile.ZIP_DEFLATED, 9)
    lire = lambda *c: open(os.path.join(*c), "rb").read()
    biblio, sortie, scripts, pyd = io.BytesIO(), io.BytesIO(), [], set()
    with zipfile.ZipFile(biblio, "w") as z:
        for nom, f in sorted(tous.items()):
            if os.path.dirname(os.path.abspath(f)) == OUTILS:
                scripts.append(f)
            elif f.endswith(".pyd"):
                pyd.add(f)
            else:
                but = nom.replace(".", "/") + ("/__init__" if os.path.basename(f) == "__init__.py" else "")
                ajouter(z, but + ".pyc", compile_(f, but + ".py"))
    if {os.path.basename(f) for f in pyd} != PYD or "Python %d.%d.%d " % sys.version_info[:3] not in lire(PROJET, "licenses", "THIRD-PARTY.txt").decode():
        raise SystemExit("licenses/THIRD-PARTY.txt does not describe this Python: update it, with the licenses of its modules")
    with zipfile.ZipFile(sortie, "w") as z:
        for f in ("python.exe", f"python{VERSION}.dll", "vcruntime140.dll"):
            ajouter(z, "python/" + f, lire(sys.base_prefix, f))
        for f in sorted(pyd):
            ajouter(z, "python/" + os.path.basename(f), lire(f))
        ajouter(z, f"python/python{VERSION}._pth", f"python{VERSION}.zip\n.\n".encode())
        ajouter(z, f"python/python{VERSION}.zip", biblio.getvalue())
        for f in [*scripts, os.path.join(OUTILS, "convertir.py")]:
            ajouter(z, "outils/" + os.path.basename(f), lire(f))
        for n in CHANSONS:
            for f in (n + ".txt", n + ".png", n + "_titre.png", n + ".mp3"):
                ajouter(z, "chansons/" + f, lire(PROJET, "perso", f))
        ajouter(z, "portage.elf", lire(PROJET, "ps2", "obj", "portage.elf"))
        ajouter(z, "ffmpeg.exe", lire(OBJ, "ffmpeg.exe"))
        for f in sorted(glob.glob(os.path.join(PROJET, "licenses", "**"), recursive=True)):
            if os.path.isfile(f):
                ajouter(z, "licenses/" + os.path.relpath(f, os.path.join(PROJET, "licenses")).replace(os.sep, "/"), lire(f))
    print(f"{len(scripts) + 1} scripts, {len(tous) - len(scripts) - len(pyd)} Python modules, {', '.join(sorted(map(os.path.basename, pyd)))}")
    return sortie.getvalue()


def figer(exe):
    """csc writes the time into the exe, and twice an identifier (MVID) drawn at random: a fixed date instead, and a digest of the rest"""
    with open(exe, "rb") as f:
        d = bytearray(f.read())
    nombre = lambda o, n=4: int.from_bytes(d[o:o + n], "little")
    pe = nombre(0x3C)
    code = pe + 24 + nombre(pe + 20, 2)         # header of the first section, which holds all that follows
    place = lambda adresse: adresse - nombre(code + 12) + nombre(code + 20)     # in memory -> in the file
    meta = place(nombre(place(nombre(pe + 232)) + 8))       # .NET header, then its metadata: a version text and a list of heaps
    p = meta + 20 + nombre(meta + 12)
    while d[p + 8:p + 14] != b"#GUID\0":
        p = d.index(b"\0", p + 8) // 4 * 4 + 4
    ou = meta + nombre(p)
    avant = uuid.UUID(bytes_le=bytes(d[ou:ou + 16]))
    en_lettres = lambda x: str(x).upper().encode()          # the other place: the name of a class
    d[pe + 8:pe + 12], d[ou:ou + 16] = calendar.timegm(DATE).to_bytes(4, "little"), bytes(16)
    apres = uuid.UUID(bytes=hashlib.sha256(d.replace(en_lettres(avant), b"")).digest()[:16], version=4)
    d[ou:ou + 16] = apres.bytes_le
    with open(exe, "wb") as f:
        f.write(d.replace(en_lettres(avant), en_lettres(apres)))


def main():
    but = os.path.abspath(sys.argv[1]) if sys.argv[1:] else os.path.join(OBJ, "pjd2ps2.exe")
    for f, quoi in ((CSC, "this step needs Windows and its .NET Framework 4"),
                    (os.path.join(PROJET, "ps2", "obj", "portage.elf"), "to do first: make -C ps2"),
                    (os.path.join(OBJ, "ffmpeg.exe"), "to do first, in MSYS2: bash fabrique/ffmpeg/compiler.sh ffmpeg-9.1.tar.xz")):
        if not os.path.isfile(f):
            raise SystemExit(f"{f} is missing; {quoi}")
    os.makedirs(OBJ, exist_ok=True)
    with open(os.path.join(OBJ, "outil.zip"), "wb") as f:
        f.write(archive())
    subprocess.run([sys.executable, "-I", "-X", "utf8", os.path.join(ICI, "icone.py"), os.path.join(OBJ, "icone.ico")], check=True)
    r = subprocess.run([CSC, "/nologo", "/target:winexe", "/platform:anycpu", "/optimize+", "/warn:4", "/codepage:65001", "/out:" + but,
                        "/win32icon:" + os.path.join(OBJ, "icone.ico"), "/win32manifest:" + os.path.join(ICI, "manifeste.xml"),
                        "/resource:" + os.path.join(OBJ, "outil.zip") + ",outil.zip", "/r:System.IO.Compression.dll", "/r:System.IO.Compression.FileSystem.dll",
                        *sorted(glob.glob(os.path.join(ICI, "*.cs")))], capture_output=True)
    print(r.stdout.decode("mbcs", "replace").strip())
    if r.returncode:
        raise SystemExit(1)
    figer(but)
    print(f"{but}: {os.path.getsize(but) / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
