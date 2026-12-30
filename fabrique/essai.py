# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""Tests the exe on an invisible desktop: starts it, clicks, waits, takes pictures of its window.

  python -I -X utf8 fabrique/essai.py "tool.exe" picture_folder action ...

Actions: dump=path (the image given to the exe), dump2=path (the second one, for the Wii port), but=path (where to save the result, its --output=), attendre=seconds (wait), image=name
         (picture), clic=text of the button, dialogue=path (typed in the window that picks a file), fin=seconds (waits until the work is finished, at most that long), textes (prints them),
         double=text (a double click on it), actif=text of the button (waits until it can be clicked, five minutes at most), quitter (asks to close), fermer (waits until it is closed),
         charge=seconds (the share of one processor it takes during that time). Returns 1 if a wait fails.
Size:    ecran=1366x768@125 (as if maximized on such a screen, with this scaling in %), taille=1280x720 (inside of the window, in pixels), echelle=150 (as if it had just moved to a
         screen with this scaling), minimale (the smallest it accepts), restaurer, agrandir (maximize), controle (what goes out of the window, or covers something else).
Keys:    touche=Tab, Maj+Tab, Entree, Echap, Espace, Gauche, Droite, Haut, Bas, Alt+Bas, Ctrl+Haut, Suppr, Debut, Fin, PageSuivante or PagePrecedente, foyer (prints what has the
         keyboard), molette=-2 (notches of the wheel; at the left, half-way down, or molette=-2,x,y).
Mouse:   souris=x,y (a click there, in pixels of the inside of the window), glisser=x,y,x2,y2 (from there to there, the button held down), autres=name (pictures of the other windows
         of the tool, a menu for instance).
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
u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))    # see the window at its real size
RAPPEL = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
u.CreateDesktopW.restype, u.CreateDesktopW.argtypes = w.HANDLE, [w.LPCWSTR, ctypes.c_void_p, ctypes.c_void_p, w.DWORD, w.DWORD, ctypes.c_void_p]
u.SetThreadDesktop.argtypes = [w.HANDLE]
u.EnumDesktopWindows.argtypes, u.EnumChildWindows.argtypes = [w.HANDLE, RAPPEL, w.LPARAM], [w.HWND, RAPPEL, w.LPARAM]
u.SendMessageW.argtypes = u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
u.GetDC.argtypes, u.GetDC.restype, u.ReleaseDC.argtypes = [w.HWND], w.HDC, [w.HWND, w.HDC]
u.PrintWindow.argtypes = [w.HWND, w.HDC, w.UINT]
u.GetClassNameW.argtypes = [w.HWND, w.LPWSTR, ctypes.c_int]
g.CreateCompatibleDC.argtypes, g.CreateCompatibleDC.restype = [w.HDC], w.HDC
g.CreateCompatibleBitmap.argtypes, g.CreateCompatibleBitmap.restype = [w.HDC, ctypes.c_int, ctypes.c_int], w.HBITMAP
g.SelectObject.argtypes = [w.HDC, w.HGDIOBJ]
g.DeleteObject.argtypes, g.DeleteDC.argtypes = [w.HGDIOBJ], [w.HDC]
g.GetDIBits.argtypes = [w.HDC, w.HBITMAP, w.UINT, w.UINT, ctypes.c_void_p, ctypes.c_void_p, w.UINT]
k.CreateProcessW.argtypes = [w.LPCWSTR, w.LPWSTR, ctypes.c_void_p, ctypes.c_void_p, w.BOOL, w.DWORD, ctypes.c_void_p, w.LPCWSTR, ctypes.POINTER(SI), ctypes.POINTER(PI)]
k.TerminateProcess.argtypes, k.WaitForSingleObject.argtypes, k.GetProcessTimes.argtypes = [w.HANDLE, w.UINT], [w.HANDLE, w.DWORD], [w.HANDLE] + 4 * [ctypes.c_void_p]
u.SetWindowPos.argtypes = [w.HWND, w.HWND, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, w.UINT]
u.GetParent.argtypes, u.GetParent.restype = [w.HWND], w.HWND
TOUCHES = {"Tab": 9, "Entree": 13, "Echap": 27, "Espace": 32, "PagePrecedente": 33, "PageSuivante": 34, "Fin": 35, "Debut": 36, "Gauche": 37, "Haut": 38, "Droite": 39, "Bas": 40, "Suppr": 46}
AVEC = {"Maj": 0x10, "Ctrl": 0x11, "Alt": 0x12}


class GUI(ctypes.Structure):
    _fields_ = [("cb", w.DWORD), ("flags", w.DWORD), *((n, w.HWND) for n in ("actif", "foyer", "capture", "menu", "deplace", "curseur")), ("r", w.RECT)]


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


def cadre(h, dans=None):
    """-> left, top, right, bottom: inside of the window, or the place of h in "dans" """
    r = w.RECT()
    if not dans:
        u.GetClientRect(h, ctypes.byref(r))
    else:
        u.GetWindowRect(h, ctypes.byref(r))
        u.MapWindowPoints(None, w.HWND(dans), ctypes.byref(r), 2)
    return r.left, r.top, r.right, r.bottom


def tailler(h, large, haut):
    """Gives the inside of the window this size, even larger than the screen"""
    r = w.RECT()
    u.GetWindowRect(h, ctypes.byref(r))
    _, _, a, b = cadre(h)
    u.SetWindowPos(h, None, 0, 0, large + r.right - r.left - a, haut + r.bottom - r.top - b, 0x414)      # neither moved up nor asked: it would refuse


def echelle(h, pour_cent):
    """As if the window had just moved to a screen with this scaling. Windows does not let a program send the real message (0x2E0) to another one: Fenetre.cs has its own for this"""
    u.SendMessageW(h, 0x82E0, 96 * int(pour_cent) // 100, 0)


def occupation(processus):
    """-> seconds of processor used so far"""
    x = [w.FILETIME() for _ in range(4)]
    k.GetProcessTimes(processus, *map(ctypes.byref, x))
    return sum(f.dwHighDateTime << 32 | f.dwLowDateTime for f in x[2:]) / 1e7


def foyer(h):
    i = GUI(cb=ctypes.sizeof(GUI))
    u.GetGUIThreadInfo(u.GetWindowThreadProcessId(h, None), ctypes.byref(i))
    return i.foyer


def touche(h, nom):
    *avec, nom = nom.split("+")
    c, fil, moi = foyer(h) or h, u.GetWindowThreadProcessId(h, None), k.GetCurrentThreadId()
    etat = (ctypes.c_ubyte * 256)()
    u.AttachThreadInput(moi, fil, True)
    for x in avec:
        etat[AVEC[x]] = etat[0xA0 + 2 * (AVEC[x] - 0x10)] = 0x80
    u.SetKeyboardState(etat)
    alt = "Alt" in avec
    u.PostMessageW(c, 0x104 if alt else 0x100, TOUCHES[nom], 1 | alt << 29)
    time.sleep(.15)
    u.PostMessageW(c, 0x105 if alt else 0x101, TOUCHES[nom], 0xC0000001 | alt << 29)
    time.sleep(.1)
    u.SetKeyboardState((ctypes.c_ubyte * 256)())
    u.AttachThreadInput(moi, fil, False)


def dessous(h, x, y):
    """The innermost control there"""
    c = h
    while (d := u.ChildWindowFromPointEx(c, w.POINT(x - cadre(c, h)[0] if c != h else x, y - cadre(c, h)[1] if c != h else y), 1)) and d != c:
        c = d
    return c


def souris(h, points):
    """A click, or a drag from the first point to the last one, by steps"""
    x, y = points[0]
    c = dessous(h, x, y)
    gauche, haut = cadre(c, h)[:2] if c != h else (0, 0)
    (x, y), (x2, y2) = points[0], points[-1]
    pas = 12 if len(points) > 1 else 0
    ou = lambda i: (y + (y2 - y) * i // max(1, pas) - haut & 0xFFFF) << 16 | x + (x2 - x) * i // max(1, pas) - gauche & 0xFFFF
    u.PostMessageW(c, 0x200, 0, ou(0))
    u.PostMessageW(c, 0x201, 1, ou(0))
    for i in range(1, pas + 1):
        time.sleep(.03)
        u.PostMessageW(c, 0x200, 1, ou(i))
    time.sleep(.05)
    u.PostMessageW(c, 0x202, 0, ou(pas))
    time.sleep(.2)


def controler(h, e):
    """What is cut by the edges of what holds it, or covers something else -> how many"""
    vus, faux = [(c, t, u.GetParent(c)) for c, t, visible, _ in e if visible], 0
    parents = {p for _, _, p in vus}
    glisse = {p for _, t, p in vus if t == "Next port"}         # the row of ports: those that do not fit slide
    for i, (c, t, p) in enumerate(vus):
        x, y, a, b = cadre(c, p)
        _, _, large, haut = cadre(p)
        if (x < 0 or a > large) and p not in glisse or p == h and (y < 0 or b > haut) or a <= x:
            faux += 1
            print("cut:", repr(t[:50]), (x, y, a, b), "in", (large, haut))
        for d, s, q in vus[i + 1:]:
            if q == p and (c not in parents or d not in parents):
                x2, y2, a2, b2 = cadre(d, p)
                m = min(a, a2) - max(x, x2), min(b, b2) - max(y, y2)
                if min(m) > cadre(h)[3] // 60 + 2:             # shadows and focus rings may touch
                    faux += 1
                    print("over each other:", repr(t[:40]), repr(s[:40]), m)
    return faux


def image(h, sortie):
    r = w.RECT(*cadre(h))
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
    ligne = subprocess.list2cmdline([os.path.abspath(exe), *([dump] if dump else []), *([dict(a)["dump2"]] if "dump2" in dict(a) else []), *(["--output=" + but] if but else [])])
    if not k.CreateProcessW(None, ctypes.create_unicode_buffer(ligne), None, None, False, 0, None, None, ctypes.byref(si), ctypes.byref(pi)):
        raise ctypes.WinError(ctypes.get_last_error())
    code, debut = 0, time.time()
    try:
        principale = None
        while not principale and time.time() - debut < 60:
            time.sleep(.05)
            principale = next((h for h, e in fenetres(bureau, pi.pid) if len(e) > 8), None)
        for quoi, v in a:
            f = fenetres(bureau, pi.pid)
            if quoi == "attendre":
                time.sleep(float(v))
            elif quoi == "image":
                image(principale, os.path.join(dossier, v + ".png"))
            elif quoi == "clic":
                la = [(t.replace("&", ""), c) for h, e in f for c, t, visible, actif in e if visible and actif and t]
                c = next((c for t, c in la if t == v), None) or next((c for t, c in la if len(t) > 8 and (v.startswith(t + ".") or t.startswith(v))), None)
                if not c:
                    print("button missing:", v, [t for h, e in f for _, t, x, _ in e if x])
                    code = 1
                else:
                    u.PostMessageW(c, 0xF5, 0, 0)
            elif quoi == "actif":
                t = time.time()
                while not any(x and actif and s.replace("&", "") == v for h, e in fenetres(bureau, pi.pid) for _, s, x, actif in e) and time.time() - t < 300:
                    time.sleep(.2)
                print(v, f"after {time.time() - t:.1f} s")
                code |= time.time() - t >= 300
            elif quoi == "double":
                c = next(c for h, e in f for c, t, visible, _ in e if visible and t == v)
                x = (cadre(c)[3] // 2) << 16 | cadre(c)[2] // 2
                for m in (0x201, 0x202, 0x203, 0x202):
                    u.PostMessageW(c, m, int(m != 0x202), x)
            elif quoi == "fin":
                t = time.time()
                while occupe := any(x and s == "Stop" for h, e in fenetres(bureau, pi.pid) for _, s, x, _ in e):
                    if time.time() - t > float(v):
                        code = 1
                        break
                    time.sleep(.2)
                print("not finished after" if occupe else "finished in", f"{time.time() - t:.1f} s")
            elif quoi == "dialogue":
                classe = ctypes.create_unicode_buffer(64)
                h, e = next(((h, e) for h, e in f if u.GetClassNameW(h, classe, 64) and classe.value == "#32770"), (None, []))
                c = next((c for c, _, visible, _ in e if visible and u.GetClassNameW(c, classe, 64) and classe.value == "Edit"), None)
                if not c:
                    print("no window to pick a file")
                    code = 1
                else:
                    t = ctypes.create_unicode_buffer(v)
                    u.SendMessageW(c, 0xC, 0, ctypes.addressof(t))
                    time.sleep(.5)
                    u.PostMessageW(h, 0x111, 1, 0)
            elif quoi == "charge":
                c = occupation(pi.hProcess)
                time.sleep(float(v))
                print(f"{100 * (occupation(pi.hProcess) - c) / float(v):.0f}% of a processor")
            elif quoi == "textes":
                print([t for h, e in f for _, t, x, _ in e if x and t])
            elif quoi in ("ecran", "taille"):
                v, _, e = v.partition("@")
                large, haut = map(int, v.split("x"))
                if quoi == "ecran":
                    e = int(e or 100)
                    echelle(principale, e)
                    haut -= round(.71 * e)          # the task bar (48) and the title bar of a maximized window (23)
                tailler(principale, large, haut)
                time.sleep(.3)
            elif quoi == "echelle":
                echelle(principale, v)
                time.sleep(.3)
            elif quoi == "minimale":
                u.ShowWindow(principale, 9)
                u.SetWindowPos(principale, None, 0, 0, 1, 1, 0x16)
                time.sleep(.3)
                print("smallest:", cadre(principale)[2:])
            elif quoi in ("restaurer", "agrandir"):
                u.PostMessageW(principale, 0x112, 0xF120 if quoi == "restaurer" else 0xF030, 0)
                time.sleep(.5)
                x = w.RECT()
                u.GetWindowRect(principale, ctypes.byref(x))
                print(quoi, cadre(principale)[2:], "at", (x.left, x.top))
            elif quoi == "controle":
                n = controler(principale, next(e for h, e in f if h == principale))
                code = code or int(n > 0)
            elif quoi == "touche":
                touche(principale, v)
            elif quoi == "foyer":
                c = foyer(principale)
                print("keyboard:", repr(texte(c)[:80]) if c else None)
            elif quoi == "molette":
                v, *n = v.split(",")
                p = [int(x) for x in n] or [200, cadre(principale)[3] // 2]
                c, x = dessous(principale, *p), w.POINT(*p)
                u.ClientToScreen(principale, ctypes.byref(x))
                u.PostMessageW(c, 0x20A, (int(float(v) * 120) & 0xFFFF) << 16, (x.y & 0xFFFF) << 16 | x.x & 0xFFFF)
                time.sleep(.3)
            elif quoi in ("souris", "glisser"):
                n = [int(x) for x in v.split(",")]
                souris(principale, list(zip(n[::2], n[1::2])))
            elif quoi == "autres":
                for i, h in enumerate((h for h, _ in f if h != principale), 1):
                    image(h, os.path.join(dossier, f"{v}_{i}.png"))
                    print("other window", i, cadre(h)[2:])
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
