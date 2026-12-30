# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Runs a PS2 program in a test copy of PCSX2, on an invisible Windows desktop.

  python -I -X utf8 tester_ps2.py program.elf|game.iso|bios [seconds] [stop text] [program arguments]

STRICT=ee, vu or lent (or ee,vu) in the environment: more faithful emulation, see below.
CLE=image.img in the environment: USB stick plugged in (outils/cle_usb.py).
BIOS=file in the environment: starts with this BIOS instead of the one set in the test emulator.
ENTIER=1 in the environment: complete start-up, with the pictures of the console, instead of going straight to the game; CLAVIER then counts from there.
CARTE=card.ps2 in the environment: this memory card in the first port, updated at the end, and none in the second; CARTE=none: no card at all.
CLAVIER="3:Return,5-5.5:Down" in the environment: keys to press, in seconds after the program starts
(F8: screenshot by PCSX2, in the snaps folder of the copy in use, copied to $PHOTOS).
The files the program writes to host: arrive next to the .elf; its captures cap_*.brut (640 x 448, RGBA)
are converted to PNG. Several tests can run together: each one takes a free copy of the emulator.
Only the PCSX2 launched here is stopped at the end.
"""
import ctypes
import msvcrt
import os
import re
import shutil
import sys
import threading
import time
from ctypes import wintypes as w

RACINE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COPIE = os.path.join(RACINE, "donnees", "pcsx2-test")
COPIES = 8
# STRICT=ee: interpreted CPU with its cache and its alignment faults (ten times slower);
# STRICT=vu: interpreted VUs, not instantaneous, XGKICK and GIF queues at the pace of the console
STRICT = {"ee": {"EnableEE": "false", "EnableEECache": "true"},
          "vu": {"EnableVU0": "false", "EnableVU1": "false", "vuThread": "false", "vu1Instant": "false", "vuFlagHack": "false",
                 "XgKickHack": "true", "GIFFIFOHack": "true", "VIFFIFOHack": "true"},
          "lent": {"vuThread": "false", "vu1Instant": "false", "XgKickHack": "true"},
          # STRICT=gs: drawing by the CPU, the closest to the real GS; the others: the renderers that can be chosen in PCSX2
          "gs": {"Renderer": "13"}, "vulkan": {"Renderer": "14"}, "dx11": {"Renderer": "3"}, "dx12": {"Renderer": "15"},
          "opengl": {"Renderer": "12"}, "x3": {"upscale_multiplier": "3", "ScreenshotSize": "1"}}
# VIDEO=folder: the F7 key (in CLAVIER) starts or stops the emulator's video capture, game picture and sound only; TAILLE=1440x1080
VIDEO = {"EnableVideoCapture": "true", "EnableAudioCapture": "true", "CaptureContainer": "mkv", "VideoCaptureCodec": "libx264",
         "EnableVideoCaptureParameters": "true", "VideoCaptureParameters": "preset=fast:crf=8", "VideoCaptureBitrate": "80000",
         "AudioCaptureCodec": "flac", "upscale_multiplier": "6"}
BUREAU = "essais_portage"
TOUCHES = {"F7": 0x76, "F8": 0x77, "Return": 0x0D, "Backspace": 0x08, "Left": 0x25, "Up": 0x26, "Right": 0x27, "Down": 0x28,
           **{x: ord(x) for x in "IJKLQEWASD123"}}  # d-pad, start, select, triangle I, square J, cross K, circle L, L1 Q, R1 E


class SI(ctypes.Structure):
    _fields_ = [("cb", w.DWORD), ("r1", w.LPWSTR), ("lpDesktop", w.LPWSTR), ("lpTitle", w.LPWSTR)] + \
               [(f"d{i}", w.DWORD) for i in range(8)] + [("wShow", w.WORD), ("cb2", w.WORD), ("r2", ctypes.c_void_p)] + \
               [(f"h{i}", w.HANDLE) for i in range(3)]


class PI(ctypes.Structure):
    _fields_ = [("hProcess", w.HANDLE), ("hThread", w.HANDLE), ("pid", w.DWORD), ("tid", w.DWORD)]


def reserver():
    """A copy of PCSX2 that nobody is using (created if needed, programs as hard links) and its lock."""
    if not os.path.isfile(os.path.join(COPIE, "inis", "PCSX2.ini")):
        sys.exit("ERROR: no test emulator. To do first: a portable PCSX2 in donnees/pcsx2-test, set up as docs/ps2.md says")
    while True:
        for i in range(COPIES):
            dossier = COPIE + (str(i + 1) if i else "")
            verrou = open(f"{dossier}.verrou", "ab")
            journal = os.path.join(dossier, "logs", "emulog.txt")
            try:
                msvcrt.locking(verrou.fileno(), msvcrt.LK_NBLCK, 1)
                if os.path.exists(journal):
                    os.remove(journal)  # refused while the previous emulator is still closing
            except OSError:
                verrou.close()
                continue
            if not os.path.isdir(dossier):
                shutil.copytree(COPIE, dossier, ignore=shutil.ignore_patterns("logs", "cache", "memcards", "snaps", "videos", "sstates"),
                                copy_function=lambda a, b: (shutil.copy2 if a.endswith(".ini") else os.link)(a, b))
                for d in ("logs", "cache", "memcards", "snaps", "videos", "sstates"):
                    os.makedirs(os.path.join(dossier, d), exist_ok=True)
            return dossier, verrou
        time.sleep(0.5)


def taper(u, bureau, pid, plan):
    """Separate thread: sends the keys of plan [(start, end, code)] to the emulator's windows."""
    u.SetThreadDesktop.argtypes = [w.HANDLE]
    u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
    RAPPEL = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    u.EnumDesktopWindows.argtypes = [w.HANDLE, RAPPEL, w.LPARAM]
    u.EnumChildWindows.argtypes = [w.HWND, RAPPEL, w.LPARAM]
    if bureau and not u.SetThreadDesktop(bureau):
        raise ctypes.WinError(ctypes.get_last_error())
    fenetres = []

    @RAPPEL
    def enfant(h, _):
        fenetres.append(h)
        return True

    @RAPPEL
    def voir(h, _):
        p = w.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u.IsWindowVisible(h):
            fenetres.append(h)
            u.EnumChildWindows(h, enfant, 0)
        return True

    debut = time.time()
    for quand, bas, code in sorted([(a, True, c) for a, _, c in plan] + [(b, False, c) for _, b, c in plan], key=lambda x: x[0]):
        time.sleep(max(0, debut + quand - time.time()))
        fenetres.clear()
        u.EnumDesktopWindows(bureau, voir, 0)
        scan = u.MapVirtualKeyW(code, 0) | (0x100 if 0x25 <= code <= 0x28 else 0)  # the arrows are "extended" keys
        for h in fenetres:
            u.PostMessageW(h, 0x100 if bas else 0x101, code, 1 | scan << 16 | (0 if bas else 0xC0000000))


def lancer(cible, duree=20.0, arret=None, arguments="", visible=False, clavier=""):
    k, u = ctypes.WinDLL("kernel32", use_last_error=True), ctypes.WinDLL("user32", use_last_error=True)
    u.CreateDesktopW.restype = w.HANDLE
    u.CreateDesktopW.argtypes = [w.LPCWSTR, ctypes.c_void_p, ctypes.c_void_p, w.DWORD, w.DWORD, ctypes.c_void_p]
    u.CloseDesktop.argtypes = [w.HANDLE]
    k.CreateProcessW.argtypes = [w.LPCWSTR, w.LPWSTR, ctypes.c_void_p, ctypes.c_void_p, w.BOOL, w.DWORD,
                                 ctypes.c_void_p, w.LPCWSTR, ctypes.POINTER(SI), ctypes.POINTER(PI)]
    k.TerminateProcess.argtypes = [w.HANDLE, w.UINT]
    k.WaitForSingleObject.argtypes = [w.HANDLE, w.DWORD]
    k.CloseHandle.argtypes = [w.HANDLE]
    plan, tenir = [], bool(clavier)  # with planned keys, an error does not stop the run
    for x in filter(None, clavier.split(",")):
        quand, _, nom = x.partition(":")
        a, _, b = quand.partition("-")
        plan.append((float(a), float(b or float(a) + 0.1), TOUCHES[nom]))
    dossier, verrou = reserver()
    pcsx2, journal = os.path.join(dossier, "pcsx2-qt.exe"), os.path.join(dossier, "logs", "emulog.txt")
    bios = cible == "bios"
    cible = os.path.abspath(cible)
    assert len(arguments) < 250, "arguments too long: they would overwrite the program's memory"
    option = ["-elf", cible] if cible.lower().endswith(".elf") else ["--", cible]
    if os.environ.get("ENTIER"):
        option = ["-slowboot", *option]
    if arguments:
        option = ["-gameargs", arguments, *option]
    if bios:
        option = ["-bios"]
    photos = os.path.join(dossier, "snaps")
    for f in os.listdir(photos):
        os.remove(os.path.join(photos, f))
    ligne = " ".join(f'"{x}"' for x in [pcsx2, "-batch", "-nogui", "-nofullscreen", *option])
    si, pi, bureau = SI(), PI(), None
    si.cb = ctypes.sizeof(SI)
    if not visible:
        bureau = u.CreateDesktopW(BUREAU, None, None, 0, 0x10000000, None)
        if not bureau:
            raise ctypes.WinError(ctypes.get_last_error())
        si.lpDesktop = BUREAU
    ini = os.path.join(dossier, "inis", "PCSX2.ini")
    reglages = open(ini, encoding="utf-8").read()
    stricts = reglages
    for x in filter(None, os.environ.get("STRICT", "").split(",")):
        for nom, v in STRICT[x].items():
            stricts, n = re.subn(rf"(?m)^{nom} = .*$", f"{nom} = {v}", stricts)
            assert n == 1, nom
    if os.environ.get("CLE"):
        stricts, n = re.subn(r"(?m)^\[USB1\]\nType = None$", lambda _: "[USB1]\nType = Msd\nMsd_ImagePathMsd = " + os.path.abspath(os.environ["CLE"]), stricts)
        assert n == 1, "USB"
    if os.environ.get("BIOS"):
        d, f = os.path.split(os.path.abspath(os.environ["BIOS"]))
        for nom, v in {"Bios": d, "BIOS": f}.items():
            stricts, n = re.subn(rf"(?m)^{nom} = .*$", lambda _: f"{nom} = {v}", stricts)
            assert n == 1, nom
    sans = os.environ.get("CARTE") == "none"
    carte = not sans and os.environ.get("CARTE") and os.path.join(dossier, "memcards", "essai.ps2")
    if carte:
        shutil.copy2(os.environ["CARTE"], carte)
    if carte or sans:
        for nom, v in {"Slot1_Enable": "false" if sans else "true", "Slot1_Filename": "essai.ps2", "Slot2_Enable": "false"}.items():
            stricts, n = re.subn(rf"(?m)^{nom} = .*$", f"{nom} = {v}", stricts)
            assert n == 1, nom
    films = os.path.join(dossier, "videos")
    if os.environ.get("VIDEO"):
        for f in os.listdir(films):
            os.remove(os.path.join(films, f))
        large, haut = os.environ.get("TAILLE", "1920x1080").split("x")
        for nom, v in {**VIDEO, "VideoCaptureWidth": large, "VideoCaptureHeight": haut}.items():
            stricts, n = re.subn(rf"(?m)^{nom} =.*$", f"{nom} = {v}", stricts)
            assert n == 1, nom
        stricts = stricts.replace("[Hotkeys]\n", "[Hotkeys]\nToggleVideoCapture = Keyboard/F7\n", 1)
    if stricts != reglages:
        with open(ini, "w", encoding="utf-8") as f:
            f.write(stricts)
    if not k.CreateProcessW(pcsx2, ctypes.create_unicode_buffer(ligne), None, None, False, 0, None, dossier, ctypes.byref(si), ctypes.byref(pi)):
        raise ctypes.WinError(ctypes.get_last_error())

    def lire():
        if not os.path.exists(journal):
            return ""
        with open(journal, encoding="utf-8", errors="replace") as f:
            return f.read()

    debut, texte, raison = time.time(), "", "time is up"
    try:
        while time.time() - debut < duree:
            if k.WaitForSingleObject(pi.hProcess, 200) == 0:
                raison = "PCSX2 stopped"
                break
            texte = lire()
            if arret and arret in texte:
                raison = f"text found: {arret}"
                break
            if not tenir and ("Trap exception" in texte or "ERROR: Game files" in texte or "ERROR: crash" in texte or "ERROR: The display" in texte):
                raison = "crash"
                break
            if plan and (bios or os.environ.get("ENTIER") or ": start (" in texte):
                threading.Thread(target=taper, args=(u, bureau, pi.pid, plan), daemon=True).start()
                plan = []
    finally:
        k.TerminateProcess(pi.hProcess, 0)
        k.WaitForSingleObject(pi.hProcess, 5000)
        for h in (pi.hProcess, pi.hThread):
            k.CloseHandle(h)
        if bureau:
            u.CloseDesktop(bureau)
        if stricts != reglages:
            with open(ini, "w", encoding="utf-8") as f:
                f.write(reglages)
        texte = lire()
        if carte:
            shutil.move(carte, os.environ["CARTE"])
        if os.environ.get("PHOTOS"):
            for f in sorted(os.listdir(photos)):
                shutil.copy2(os.path.join(photos, f), os.environ["PHOTOS"])
        if os.environ.get("VIDEO"):
            for f in sorted(os.listdir(films)):
                shutil.move(os.path.join(films, f), os.path.join(os.environ["VIDEO"], f))
        verrou.close()
    return re.sub(r"\x1b\[[0-9;]*m", "", texte), raison, time.time() - debut


def convertir_captures(dossier, prefixe="", l=640, h=448):
    """cap_<prefixe>NNN.brut -> PNG; returns the list of PNGs."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import png
    r = []
    for f in sorted(os.listdir(dossier)):
        if re.fullmatch(rf"cap_{re.escape(prefixe)}\d\d\d\.brut", f):
            with open(os.path.join(dossier, f), "rb") as s:
                px = bytearray(s.read())
            px[3::4] = b"\xff" * (len(px) // 4)
            r.append(os.path.join(dossier, f[:-5] + ".png"))
            png.ecrire(r[-1], l, h, bytes(px))
            os.remove(os.path.join(dossier, f))
    return r


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    a = sys.argv[1:] + [None] * 4
    texte, raison, t = lancer(a[0], float(a[1] or 20), a[2], a[3] or "", clavier=os.environ.get("CLAVIER", ""))
    lignes = texte.splitlines()
    print("\n".join(x for x in lignes if re.search(r"PORTAGE|ERROR|error|exception|TLB|unknown", x, re.I)) if len(lignes) > 60 else texte)
    print(f"--- {raison}, {t:.1f} s")
    prefixe = re.search(r"prefixe=(\w+)", a[3] or "")
    for c in convertir_captures(os.path.dirname(os.path.abspath(a[0])), prefixe.group(1) if prefixe else ""):
        print(c)
