# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""Tests the exe on an invisible desktop: starts it, clicks, waits, takes pictures of its window.

  python -I -X utf8 fabrique/essai.py "tool.exe" picture_folder action ...

Actions: dump=path (the image given to the exe), but=path (where to save the result, its --output=), attendre=seconds (wait), image=name
         (picture), clic=text of the button, fin=seconds (waits until the work is finished, at most that long), textes (prints them),
         quitter (asks to close), fermer (waits until it is closed). Returns 1 if a wait fails.
"""
import ctypes
import os
import subprocess
import sys
import time
from ctypes import wintypes as w

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "outils"))
import png
from tester_ps2 import PI, SI

k, u, g = (ctypes.WinDLL(x, use_last_error=True) for x in ("kernel32", "user32", "gdi32"))
u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-2))    # see the window at its real size
RAPPEL = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
u.CreateDesktopW.restype, u.CreateDesktopW.argtypes = w.HANDLE, [w.LPCWSTR, ctypes.c_void_p, ctypes.c_void_p, w.DWORD, w.DWORD, ctypes.c_void_p]
u.SetThreadDesktop.argtypes = [w.HANDLE]
u.EnumDesktopWindows.argtypes, u.EnumChildWindows.argtypes = [w.HANDLE, RAPPEL, w.LPARAM], [w.HWND, RAPPEL, w.LPARAM]
u.SendMessageW.argtypes = u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
u.GetDC.argtypes, u.GetDC.restype, u.ReleaseDC.argtypes = [w.HWND], w.HDC, [w.HWND, w.HDC]
u.PrintWindow.argtypes = [w.HWND, w.HDC, w.UINT]
g.CreateCompatibleDC.argtypes, g.CreateCompatibleDC.restype = [w.HDC], w.HDC
g.CreateCompatibleBitmap.argtypes, g.CreateCompatibleBitmap.restype = [w.HDC, ctypes.c_int, ctypes.c_int], w.HBITMAP
g.SelectObject.argtypes = [w.HDC, w.HGDIOBJ]
g.DeleteObject.argtypes, g.DeleteDC.argtypes = [w.HGDIOBJ], [w.HDC]
g.GetDIBits.argtypes = [w.HDC, w.HBITMAP, w.UINT, w.UINT, ctypes.c_void_p, ctypes.c_void_p, w.UINT]
k.CreateProcessW.argtypes = [w.LPCWSTR, w.LPWSTR, ctypes.c_void_p, ctypes.c_void_p, w.BOOL, w.DWORD, ctypes.c_void_p, w.LPCWSTR, ctypes.POINTER(SI), ctypes.POINTER(PI)]
k.TerminateProcess.argtypes, k.WaitForSingleObject.argtypes = [w.HANDLE, w.UINT], [w.HANDLE, w.DWORD]


def texte(h):
    b = ctypes.create_unicode_buffer(2000)
    u.SendMessageW(h, 0xD, 2000, ctypes.addressof(b))
    return b.value


def fenetres(bureau, pid):
    """-> [(window, [(child, text, visible, enabled)])] of the program"""
    r = []

    def voir(h, _):
        p = w.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u.IsWindowVisible(h):
            e = []
            u.EnumChildWindows(h, RAPPEL(lambda c, _: e.append((c, texte(c), bool(u.IsWindowVisible(c)), bool(u.IsWindowEnabled(c)))) or True), 0)
            r.append((h, e))
        return True
    u.EnumDesktopWindows(bureau, RAPPEL(voir), 0)
    return r


def image(h, sortie):
    r = w.RECT()
    u.GetClientRect(h, ctypes.byref(r))
    ecran = u.GetDC(h)
    dc = g.CreateCompatibleDC(ecran)
    bmp = g.CreateCompatibleBitmap(ecran, r.right, r.bottom)
    g.SelectObject(dc, bmp)
    u.PrintWindow(h, dc, 3)     # content only, as displayed
    d = ctypes.create_string_buffer(4 * r.right * r.bottom)
    entete = ctypes.create_string_buffer(b"".join(x.to_bytes(4, "little", signed=True) for x in (40, r.right, -r.bottom, 1 | 32 << 16, 0, 0, 0, 0, 0, 0)))
    g.GetDIBits(dc, bmp, 0, r.bottom, d, entete, 0)
    px = bytearray(d.raw)
    px[0::4], px[2::4], px[3::4] = px[2::4], px[0::4], b"\xff" * (len(px) // 4)
    png.ecrire(sortie, r.right, r.bottom, bytes(px))
    g.DeleteObject(bmp)
    g.DeleteDC(dc)
    u.ReleaseDC(h, ecran)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    exe, dossier, *actions = sys.argv[1:]
    os.makedirs(dossier, exist_ok=True)
    a = [x.partition("=")[::2] for x in actions]
    dump, but = dict(a).get("dump"), dict(a).get("but")
    nom = "essai_fabrique"
    bureau = u.CreateDesktopW(nom, None, None, 0, 0x10000000, None)
    u.SetThreadDesktop(bureau)
    si, pi = SI(), PI()
    si.cb, si.lpDesktop = ctypes.sizeof(SI), nom
    ligne = subprocess.list2cmdline([os.path.abspath(exe), *([dump] if dump else []), *(["--output=" + but] if but else [])])
    if not k.CreateProcessW(None, ctypes.create_unicode_buffer(ligne), None, None, False, 0, None, None, ctypes.byref(si), ctypes.byref(pi)):
        raise ctypes.WinError(ctypes.get_last_error())
    code, debut = 0, time.time()
    try:
        principale = None
        while not principale and time.time() - debut < 20:
            time.sleep(.05)
            principale = next((h for h, e in fenetres(bureau, pi.pid) if len(e) > 8), None)
        for quoi, v in a:
            f = fenetres(bureau, pi.pid)
            if quoi == "attendre":
                time.sleep(float(v))
            elif quoi == "image":
                image(principale, os.path.join(dossier, v + ".png"))
            elif quoi == "clic":
                c = next((c for h, e in f for c, t, visible, actif in e if visible and actif and t.replace("&", "") == v), None)
                if not c:
                    print("button missing:", v, [t for h, e in f for _, t, x, _ in e if x])
                    code = 1
                else:
                    u.PostMessageW(c, 0xF5, 0, 0)
            elif quoi == "fin":
                t = time.time()
                while occupe := any(x and s == "Stop" for h, e in fenetres(bureau, pi.pid) for _, s, x, _ in e):
                    if time.time() - t > float(v):
                        code = 1
                        break
                    time.sleep(.2)
                print("not finished after" if occupe else "finished in", f"{time.time() - t:.1f} s")
            elif quoi == "textes":
                print([t for h, e in f for _, t, x, _ in e if x and t])
            elif quoi == "quitter":
                u.PostMessageW(principale, 0x112, 0xF060, 0)      # like the X of the window
            elif quoi == "fermer":
                u.PostMessageW(principale, 0x10, 0, 0)
                if k.WaitForSingleObject(pi.hProcess, 15000):
                    print("does not close")
                    code = 1
    finally:
        if k.WaitForSingleObject(pi.hProcess, 0):
            k.TerminateProcess(pi.hProcess, 1)
            print("stopped by the test")
        sys.stdout.flush()
    return code


if __name__ == "__main__":
    sys.exit(main())
