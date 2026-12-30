# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""From a person's own images of 2nd and Extend to the Wii game, in one go. This is what the fabrique/ window runs; it also works by hand:

  python -X utf8 convertir_wii.py verifier image.iso
  python -X utf8 convertir_wii.py image_2nd.iso image_extend.iso output_folder wit=wit.exe [travail=folder] [programme=folder] [processus=N] [dlc=list.txt]

Only files that the discs let anyone read are used. Nothing encrypted is opened: neither their program nor DATA1.DNS.
The lines written are those of outils/convertir.py; "bon" is followed by the game: 2nd | extend.
output_folder receives  wbfs/   the game      apps/usbloader_gx/images/ and wiiflow/   its covers: to copy as they are to the root of the drive or card.
programme  main.dol, apploader.img, bi2.bin: ours, already compiled; wii/obj/jeu/sys by default
travail    8 GB; kept. Without it, a temporary folder, deleted at the end
dlc        levels of the editor of the first game to add (outils/dlc.py: one line each, its folder, its music): they come after the songs of Free Play (dlc_wii.py)
"""
import concurrent.futures as cf
import contextlib
import functools
import glob
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import traceback
import zlib
ICI = os.path.dirname(os.path.abspath(__file__))
RACINE = os.path.dirname(os.path.dirname(ICI))
sys.path[:0] = [ICI, os.path.join(RACINE, "outils")]
import banniere
import convertir as c
import cpk
import igb
import iso_psp
from convertir import Refus, dire
igb.EXACT = False            # an image changed by someone else can hold files with something after their end: seen in the lesson of an extend that was not the original one

ID, NOM = "XPEP00", "Project DIVA Extend 2nd"
JEUX = {"2nd": "Diva2", "extend": "Diva2Ex"}            # the start of the name of its archives
ARCHIVES = "Data", "Script", "Sound"
EN_PLUS = {"2nd": (), "extend": ("UmdData",)}            # stages of the level editor
BRUITS = {"b_curseur": "se_sy_07", "b_ok": "se_sy_01", "b_retour": "se_sy_08", "b_page": "se_sy_24", "b_note": "EDIT_002", "b_prix": "se_sy_19", "b_refus": "se_sy_22", "b_liste": "se_sy_25",      # each one where the real menus play it
          "b_titre": "se_sy_00", "b_depart": "se_sy_26", "b_anneau": "se_sy_29", "b_anneau2": "se_sy_32", "b_colonne": "se_sy_34", "b_achat": "se_sy_30", "b_impossible": "se_sy_31",
          "b_nombre": "se_sy_20", "b_rate": "se_sy_27", "b_pose": "se_vo_13", "b_alarme": "se_vo_14", "b_tic": "se_sy_11", "b_habit": "se_sy_28", "b_tenue": "se_sy_13", "b_echange": "se_sy_33"}
LOGOS = [f"rogo{k:02d}" for k in range(1, 10)]           # the name of the first company, said by each of the nine singers when the game starts
MUSIQUES = {"m_titre": "BGM_TITLE_00", "m_menu": "BGM_HOME_00", "m_home": "BGM_HOME_01", "m_shop": "BGM_SHOP_00", "m_etat": "BGM_PLAYSTATUS_00", "m_galerie": "BGM_GALLERY_00", "m_room": "BGM_ROOM_00"}
FILMS = ("extend", "Opening"), ("2nd", "Opening"), ("extend", "Bonus01"), ("extend", "Bonus02")      # film_0 to film_3
GENERIQUES = {("extend", "BGM_STAFFROLL_00.aix"): "m_staff0", ("2nd", "BGM_STAFFROLL_00.aix"): "m_staff1"}      # the musics of the two staff credits, under the same name in both games
VOIX = "miku", "rin", "len", "luka", "kait", "mei", "nel", "haku", "saki"      # of the results, in the order of the characters
VOIX = {f"result_{q}{k:02d}.aix": f"v{i:02d}_{k:02d}" for i, q in enumerate(VOIX) for k in range(1, 13)}
CHAMBRE = 445                                            # converted files of the DIVA Room (its sounds are only copied)
DANSES = 134                                             # of the songs: 76, 14 partners, and 44 for the small and tall characters of eleven duets
EDITION = 480                                   # dances, stages, effects, objects, musics and button sounds of the level editor
VUES = (41, 104.5), (68, 60), (39, 40), (51, 50)        # song, second: the pictures on the back of the cover
CONTENU = {"2nd": 0xf8aa83e2, "extend": 0xbfc302fd}                       # digests of the lists of files of the discs we know
PLACE = 8 << 30
# measured on one processor, in hundredths of a second: how much each piece moves the bar
POIDS = {"scene": 37, "danse": 58, "costume": 10, "image": 1, "petit": 30, "film": 700, "chambre": 3, "animation": 93, "vue": 135, "pages": 100, "fin": 180, "edition": 6, "generique": 16, "niveau": 420}      # niveau: one side of the music of an added level
c.PARTS = {"lecture": .12, "donnees": .53, "disque": .35}


def reconnaitre(image):
    """-> game, {archive: [(name, position, size)]}"""
    image.seek(16 * iso_psp.SECTEUR)
    if image.read(6)[1:] != b"CD001":
        raise Refus("pas_iso")
    fichiers = {n: (s * iso_psp.SECTEUR, t) for n, s, t, dossier in iso_psp.entrees(image) if not dossier}
    if "PSP_GAME/PARAM.SFO" not in fichiers:
        raise Refus("pas_psp")
    o, t = fichiers["PSP_GAME/PARAM.SFO"]
    image.seek(o)
    f = c.fiche(image.read(t))
    ou = "PSP_GAME/USRDIR/media/afs/{}{}.cpk"
    jeu = next((j for j, d in JEUX.items() if ou.format(d, "Data") in fichiers), None)
    if not jeu:
        raise Refus("autre_jeu_wii", f"{f.get('TITLE') or 'untitled'} ({f.get('DISC_ID')})")
    r = {}
    for a in (*ARCHIVES, *EN_PLUS[jeu]):
        n = ou.format(JEUX[jeu], a)
        if n not in fichiers:
            raise Refus("incomplet", n.rsplit("/", 1)[-1])
        o, t = fichiers[n]
        image.seek(o + t - 1)
        if len(image.read(1)) != 1:
            raise Refus("coupe")
        try:
            r[a] = [(x[0], x[1], x[2]) for x in cpk.lire(image, o)[1]]
        except (AssertionError, struct.error, KeyError, IndexError, ValueError) as e:
            raise Refus("abime", repr(e)) from e
        for x, p, k in r[a]:
            if not re.fullmatch(r"[\w .()+-]+", x) or p < o or p + k > o + t:
                raise Refus("abime", x)
    r["films"] = []
    for i, (j, n) in enumerate(FILMS):
        if j == jeu:
            x = f"PSP_GAME/USRDIR/media/movie/{n}.pmf"
            if x not in fichiers:
                raise Refus("incomplet", n + ".pmf")
            r["films"].append((f"film_{i}.pmf", *fichiers[x]))
    return jeu, r


def digest(archives):
    return zlib.crc32(repr([[(n, t) for n, _, t in sorted(archives[a])] for a in ARCHIVES]).encode())


def silence(dossier):
    os.chdir(dossier)
    sys.stdout = open(os.devnull, "w", encoding="utf-8")


# ---- one file at a time, in the worker processes, whose current folder is travail ----
F, D = "jeu/files", "donnees/wii/"


def costume(n): import costumes; return costumes.un((n, F))[2]
def danse(q, S, nc, nt): import danses; return danses.un((*q[:2], S, nc, nt, *q[2:]))
def scene(q): import mises_en_scene; return mises_en_scene.un((*q, F))[-1]
def illustration(i, f): import habillage; return habillage.galerie((i, f, F))
def accueil(nc, nt): import danses, glob; e = danses.J["extend"][0] + "EDT_EX_00_000A_b00"; danses.seule(e + "_body.igb", sorted(glob.glob(e + "_head*.igb")), F + "/accueil.dan", nc, nt)
def fonds(): import accueil as f, lecon, pointeur, signes; f.tout(F); signes.tout(F); lecon.tout(F); pointeur.tout(F)
def home(i, nc, nt): import danses; danses.home(i, F, nc, nt)
def film(i): import video_wii; video_wii.film(f"films/film_{i}.pmf", f"{F}/film_{i}")
def menu(*a): import chansons; chansons.menu(F, *a)
def generique_(j): import generique; generique.convertir(j, F); j or generique.sons(F)
def edition_(L, nc, nt): import edition; return [edition.un((*q, F, nc, nt)) for q in L] and None
def edition_fin(L, nc, nt): import edition; edition.images(F); edition.fin(F, nc, nt); edition.catalogue(F, L)
def niveau_son(k, cote): import dlc_wii; return dlc_wii.son(k, F, cote)
def niveau(k, g, d): import dlc_wii; dlc_wii.reunir(k, F, g, d); dlc_wii.creation(k, F)
def niveaux_index(): import dlc_wii; dlc_wii.index(F)


def noms():
    import danses, glob
    x = danses.J["extend"][0]
    return danses.noms(x + "skin00_000b.igb"), sorted({p for f in glob.glob(x + "song68_anim_head*.igb") for d in danses.ouvrir(f).values() for p in d.p})


def pages(costumes):
    import habillage, rendu
    habillage.menus(F, costumes, {n: rendu.portrait(F, F, n) for n in habillage.sans_vignette(costumes)})


@functools.lru_cache(1)
def spectacle(n): import rendu; return rendu.Spectacle(F, F, n)


def vue(n, t, ordres=None):
    s = spectacle(n)
    s.debut()
    s.avancer(t if ordres is None else ordres)
    return s.image(t)


def image_banniere(i):
    import banniere
    return banniere.vue(vue(banniere.CHANSON, banniere.DEBUT + i * banniere.PAS / 60))


def banniere_(images):
    import banniere
    with open(f"{F}/{banniere.CHANSON}.adx", "rb") as f:
        banniere.ecrire(images, f.read(), banniere.DEBUT, F + "/opening.bnr")


def jaquettes(images):
    import jaquette
    jaquette.tout("sortie", images)


# ---- steps ----
def extraire(images):
    """The archives; music goes straight to the disc, without its container"""
    import chansons
    voulus = {}
    for jeu, (image, archives) in images.items():
        for a in (*ARCHIVES, *EN_PLUS[jeu], "films"):
            for n, p, t in archives[a]:
                if a != "Sound" or re.fullmatch(r"BGM_PV_\d\d\.aix", n) or jeu == "extend" and (n[:-4] in MUSIQUES.values() or n in VOIX) or re.fullmatch(r"BGM_EDIT_\w+\.aix", n) or (jeu, n) in GENERIQUES:
                    voulus[jeu, a, n] = image, p, t
    deja = {n for j, a, n in voulus if j == "extend" and a == "Sound"}
    voulus = {k: v for k, v in voulus.items() if k[1] != "Sound" or k[0] == "extend" or k[2] not in deja or "_EDIT_" in k[2] or (k[0], k[2]) in GENERIQUES}
    noms = {v: k for k, v in MUSIQUES.items()}
    a = c.Avance("lecture", sum(t for _, _, t in voulus.values()))
    musiques = {j: sorted(int(n[7:9]) for n, _, _ in x["Sound"] if re.fullmatch(r"BGM_PV_\d\d\.aix", n)) for j, (_, x) in images.items()}
    for (jeu, ar, n), (image, p, t) in voulus.items():
        image.seek(p)
        d = image.read(t)
        if len(d) != t:
            raise Refus("coupe")
        if ar == "Sound" and "_EDIT_" not in n:
            but, d = f"{F}/{GENERIQUES.get((jeu, n)) or noms.get(n[:-4]) or VOIX.get(n) or n[7:9]}.adx", chansons.blocs(d)
        elif ar == "films":
            but = "films/" + n
        else:
            but = f"{D}{jeu}/{JEUX[jeu]}{ar}/{n}"
        os.makedirs(os.path.dirname(but), exist_ok=True)
        with open(but, "wb") as f:
            f.write(d)
        a(t)
    for x, n in (*BRUITS.items(), *((n, n) for n in LOGOS)):
        shutil.copyfile(f"{D}extend/Diva2ExData/{n}.adx", f"{F}/{x}.adx")
    return musiques


def donnees(musiques, processus, niveaux=0):
    import chambre
    import costumes
    import danses
    import chansons
    import edition
    import habillage
    bon = chansons.selection()
    N = [(j, f"{n:02d}") for j, n in [*bon, chansons.TUTO]]
    K = sorted({os.path.basename(f)[4:-5] for d in (habillage.E, habillage.D2) for f in glob.glob(d + "skin*b.igb") if os.path.exists(f[:-5] + "h.igb")})
    ill = habillage.images()
    choix = [(j, n, k, t) for j, n in N[:-1] for k in range(1 + (n in danses.DUOS)) for t in danses.tailles(danses.J[j][0], n)]          # nobody dances in the lesson; in eleven duets each one has a dance as tall as Miku (M), small (S) and tall (L)
    E = edition.liste()
    # the numbers our program expects
    if (len(bon), len(K), len(ill), len(E), len(choix)) != (76, 176, 239, EDITION, DANSES):
        raise Refus("autre_contenu", f"{len(bon)} songs, {len(K)} costumes, {len(ill)} pictures, {len(E)} things of the editor, {len(choix)} dances")
    E = [E[i::24] for i in range(24)]
    inutiles = {f"{n:02d}.adx" for x in musiques.values() for n in x} - {n + ".adx" for _, n in N}
    for n in inutiles:
        with contextlib.suppress(FileNotFoundError):
            os.remove(f"{F}/{n}")
    dire("note", f"{processus} files at the same time")
    P = POIDS
    a = c.Avance("donnees", P["costume"] * len([*K, *costumes.DEUX]) + P["danse"] * len(choix) + P["scene"] * len(N) + P["image"] * len(ill) + P["petit"] * 12 + P["film"] * len(FILMS)
                 + P["chambre"] * CHAMBRE + P["animation"] * 96 + P["vue"] * len(VUES) + P["pages"] + P["fin"] * 2 + P["edition"] * 25 + P["generique"] * 2 + P["niveau"] * 2 * niveaux)
    with c.Equipe(processus, silence, os.getcwd()) as x:
        def compter(futurs):                    # {piece: its share of the bar}, counted as soon as it is done, in whatever order
            for f, p in futurs.items():
                f.add_done_callback(lambda f, p=p: a(p))

        def suivre(futurs):
            compter(futurs)
            attendre(futurs)

        def attendre(futurs):
            for f in cf.as_completed(futurs):
                f.result()
        try:
            nc, nt = x.nommer("list of the bones", noms).result()
            T = {x.nommer(f"video {i + 1} of {len(FILMS)}", film, i): P["film"] for i in range(len(FILMS))}               # the longest first
            T |= {x.nommer(f"song {q[1]}: stages, effects, cameras", scene, q): P["scene"] for q in N}
            T |= {x.nommer(f"song {q[1]}: dance" + " of the partner" * q[2] + {"M": "", "S": " (small)", "L": " (tall)"}[q[3]], danse, q, F, nc, nt): P["danse"] for q in choix}
            T |= {x.nommer(f"costume {n}", costume, n): P["costume"] for n in [*K, *costumes.DEUX]}
            T |= {x.nommer(f"picture {i + 1} of {len(ill)}", illustration, i, f): P["image"] for i, f in enumerate(ill)}
            T |= {x.nommer("backgrounds of the menus", fonds): P["petit"], x.nommer("menu dance", accueil, nc, nt): P["petit"], x.nommer("songs of the menu", menu, bon, [os.path.getsize(f"{F}/{n}.adx") for _, n in N], musiques): P["petit"]}
            T |= {x.nommer(f"home page: character {i + 1}", home, i, nc, nt): P["petit"] for i in range(9)}
            T |= {x.nommer(f"staff credits {j + 1}", generique_, j): P["generique"] for j in range(2)}
            T |= {x.nommer(f"level editor {i + 1}", edition_, q, nc, nt): P["edition"] for i, q in enumerate(E)}
            N_ = {(k, s): x.nommer(f"added level {k + 1}: music, {('left', 'right')[s]} side", niveau_son, k, s) for k in range(niveaux) for s in (0, 1)}
            T |= {f: P["niveau"] for f in N_.values()}
            compter(T)
            chambre.convertir(D + "extend/Diva2ExData", D + "extend/Diva2ExScript", F, x, lambda: a(P["chambre"]), x.nommer)
            attendre(T)
            G = {x.nommer(f"start animation: image {i + 1} of {banniere.N}", image_banniere, i): P["animation"] for i in range(banniere.N)}       # these need the files above
            H = {x.nommer(f"cover: picture {i + 1}", vue, *q): P["vue"] for i, q in enumerate(VUES)}
            suivre({**G, **H, x.nommer("pages of the menus", pages, K): P["pages"], x.nommer("lists of the level editor", edition_fin, sum(E, []), nc, nt): P["edition"]})
            attendre([x.nommer(f"added level {k + 1}", niveau, k, *(N_[k, s].result() for s in (0, 1))) for k in range(niveaux)])          # these need the dances of the editor
            if niveaux:
                attendre([x.nommer("titles of the added levels", niveaux_index)])
            suivre({x.nommer("start animation", banniere_, [f.result() for f in G]): P["fin"], x.nommer("covers", jaquettes, [f.result() for f in H]): P["fin"]})
        except BaseException:
            x.shutdown(wait=False, cancel_futures=True)
            raise


def wit(exe, *a, suivi=None):
    """The Wii disc is written by wit, that the person downloaded"""
    with open("wit.log", "wb") as log:
        try:
            p = subprocess.Popen([exe, *a], stdin=subprocess.DEVNULL, stdout=log, stderr=log, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        except OSError as e:
            raise Refus("wit", repr(e)) from e
        while p.poll() is None:
            time.sleep(.2)
            if suivi:
                suivi()
    if p.returncode:
        with open("wit.log", encoding="utf-8", errors="replace") as f:
            texte = re.sub(r"[^\r\n]*% copied[^\r\n]*[\r\n]*", "", f.read())
        print(texte, file=sys.stderr)
        if shutil.disk_usage(".").free < 1 << 27:
            raise Refus("place", c.lecteur(os.getcwd()))
        raise Refus("wit", texte[-300:])


def disque(exe, programme, sortie):
    os.makedirs("jeu/sys", exist_ok=True)
    for n in "main.dol", "apploader.img", "bi2.bin":
        shutil.copyfile(os.path.join(programme, n), "jeu/sys/" + n)
    b = bytearray(0x440)
    b[:6] = ID.encode()
    struct.pack_into(">I", b, 0x18, 0x5D1C9EA3)
    b[32:32 + len(NOM)] = NOM.encode()
    with open("jeu/sys/boot.bin", "wb") as f:
        f.write(b)
    a, vu = c.Avance("disque", 100), [0]

    def suivi():                                    # wit reserves the whole file at once: only its own count says how far it is
        with contextlib.suppress(OSError), open("wit.log", "rb") as f:
            f.seek(max(0, f.seek(0, 2) - 200))
            if m := re.findall(rb"(\d+)% copied", f.read()):
                p = min(55, 55 * int(m[-1]) // 100)
                if p > vu[0]:
                    a(p - vu[0])
                    vu[0] = p
    c.dire("debut", "writing the disc")
    t = time.perf_counter()
    wit(exe, "copy", "jeu", "jeu.wbfs", "--wbfs", "-o", "--progress", "--dsync=off", suivi=suivi)
    c.dire("fait", "writing the disc", f"{time.perf_counter() - t:.1f}")
    a(55 - vu[0])
    c.dire("debut", "checking the disc")
    t = time.perf_counter()
    wit(exe, "verify", "jeu.wbfs")
    c.dire("fait", "checking the disc", f"{time.perf_counter() - t:.1f}")
    a(40)
    but = os.path.join(sortie, "wbfs", f"{NOM} [{ID}]")
    with c.vers(sortie):
        os.makedirs(but, exist_ok=True)
        fin = os.path.join(but, ID + ".wbfs")
        try:
            os.replace("jeu.wbfs", fin)
        except OSError:                             # another drive
            try:
                shutil.copyfile("jeu.wbfs", fin + ".partiel")
                os.replace(fin + ".partiel", fin)
            finally:
                with contextlib.suppress(OSError):
                    os.remove(fin + ".partiel")
        shutil.copytree("sortie", sortie, dirs_exist_ok=True)
    a(5)
    return fin


def fabriquer(images, sortie, options):
    programme = options.get("programme") or os.path.join(RACINE, "wii", "obj", "jeu", "sys")
    exe = options.get("wit") or ""
    if not os.path.isfile(os.path.join(programme, "main.dol")):
        sys.exit(f"The Wii program is missing: {programme}")
    if not os.path.isfile(exe):
        raise Refus("wit", "wit.exe")
    with c.vers(sortie):
        os.makedirs(sortie, exist_ok=True)
        with tempfile.TemporaryFile(dir=sortie):
            pass
    if shutil.disk_usage(os.getcwd()).free < PLACE:
        raise Refus("place", c.lecteur(os.getcwd()))
    os.makedirs(F, exist_ok=True)
    niveaux = c.niveaux(options.get("dlc"))              # checked before anything long begins
    for x in ("u_c??.bin", "u_m??.adx", "dlc*.*"):            # those of an earlier conversion in the same folder
        for f in glob.glob(f"{F}/{x}"):
            os.remove(f)
    musiques = extraire(images)
    donnees(musiques, int(options.get("processus", c.seuls())), niveaux)
    fin = disque(os.path.abspath(exe), os.path.abspath(programme), sortie)
    if options.get("dlc"):
        dire("niveaux", niveaux)
    dire("fini", sortie, os.path.getsize(fin))


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "verifier":
        f, image = c.ouvrir(c.complet(sys.argv[2]))
        jeu, archives = reconnaitre(image)
        dire("bon", jeu, "exacte" if digest(archives) == CONTENU[jeu] else "autre")
        return
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    options = dict(x.partition("=")[::2] for x in sys.argv[4:])
    if set(options) - {"travail", "programme", "processus", "wit", "dlc"}:
        sys.exit(__doc__)
    options |= {k: os.path.abspath(v) for k, v in options.items() if k != "processus"}
    images = {}
    for x in sys.argv[1:3]:
        f, image = c.ouvrir(c.complet(x))
        jeu, archives = reconnaitre(image)
        images[jeu] = image, archives
    if len(images) < 2:
        raise Refus("deux_fois", jeu)
    sortie = c.complet(sys.argv[3])
    ici = os.getcwd()
    with contextlib.nullcontext(options["travail"]) if options.get("travail") else tempfile.TemporaryDirectory(prefix="primaport_", ignore_cleanup_errors=True) as d:
        os.makedirs(d, exist_ok=True)
        os.environ["FABRIQUE_TRAVAIL"] = d
        os.chdir(d)
        try:
            fabriquer(images, sortie, options)
        except (Refus, OSError, SystemExit):
            raise
        except Exception as e:
            if c.accident(e):
                raise
            traceback.print_exc()
            raise Refus("abime", repr(e)[:500]) from e
        finally:
            os.chdir(ici)


if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        if not isinstance(e, Refus):
            traceback.print_exc()
            e = Refus("place", c.lecteur(os.environ.get("FABRIQUE_TRAVAIL", ""))) if c.plein(e) else Refus("inattendue", repr(e)[:500])
        elif e.__cause__:
            print(repr(e.__cause__), file=sys.stderr)
        dire("erreur", *e.args)
        c.expliquer(*e.args)
        sys.exit(4 if e.args[0] == "inattendue" else 2)
