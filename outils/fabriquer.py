# pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
"""Makes the PS2 game files from the PSP ones, in donnees/ps2.

  python -I -X utf8 fabriquer.py word ...           for instance: commun chanson:3 costume:12
  python -I -X utf8 fabriquer.py tout               everything

  commun                  commun.pak           interface, notes, sound effects, menus, title screen
  costume:0 to 52         costNN.pak           body and head of a costume
  chanson:1 to 36         chNN.pak             a song: dance, stages, effects, cameras, scripts
  musique:1 to 36         bgmNN.mus            its music; also 0 (title screen), 37 (song list, room), 38 (metronome), 40 to 53 (room), 54 (credits)
  cheveux:1 to 36         c1_NN.dan c2_NN.dan  its hair animation for the hairstyles 1 and 2 (hairstyle 0 is in chNN.pak)
  attente:0 to 58         attNN.pln            illustration of a loading screen
  chambre                 chambre.pak          Miku's room: markers, walk, book, bubbles, thumbnails, sound effects
  acte:0 to 9             acteN.pak            an activity in the room (7 to 9: the rare ones)
  piece:0 to 9            pieceN.scn           a room style
  objet:0 to 111          objNNN.scn           an item to place in the room
  galerie                 galerie.pak          thumbnails and frame of the gallery
  image:0 to 136          galNNN.pln           an image of the gallery, after those of the loading screens
  intro:0, intro:1        intro.m2v intro.mus  the intro video and its sound
  generique               credits.pak          names, stages and character of the end credits
Added songs (the sheets of perso/; the open version has one, number 5): perso:N, son:N, danses:N and decor:N.

Files that are already made are kept as long as the tools have not changed. The slowest ones are kept as soon as they exist: delete them
to have them made again (*.mus, c1_*.dan, c2_*.dan, att*.pln, gal*.pln, intro.*).
"""
import functools
import os
import re
import struct
import sys
from concurrent.futures import ProcessPoolExecutor, as_completed

ICI = os.path.dirname(os.path.abspath(__file__))
if ICI not in sys.path:
    sys.path.insert(0, ICI)
import chemins  # first: it sets where the modules come from
import ajouts
import chambre
import chansons
import costumes
import dsc
import exporter_ps2
import generique
import grille
import icone
import interface
import metronome
import musique
import video
import scene
import tables
try:
    import editeur
    import perso
    AJOUTEES = perso.fiches()
except ImportError:      # only the disc's songs
    AJOUTEES = []

SORTIE, DONNEES, SCRIPTS, SONS = chemins.SORTIE, chemins.DONNEES, chemins.SCRIPTS, chemins.SONS
# 4:3 shows a third more height than the original. What stops at the edge of the original picture (found with the "bords" test), by
# song, starting from 1:
CADRE = {9, 13, 17, 18, 19, 20, 24, 25, 26}     # nearly every stage: the 16:9 frame is kept, between two bars
PLANS = {       # a few shots, by the second they start at: lines the camera leaves out, at the top and at the bottom (448 in the picture)
    1: {0: (0, 17)}, 5: {0: (0, 24)},
    6: {44.4: (49, 52), 51.6: (0, 43), 66.37: (0, 64), 118: (0, 48), 120.93: (0, 51), 168.9: (0, 58)},
    7: {10.03: (32, 0), 14.5: (46, 12), 96.13: (36, 0), 109.6: (0, 32), 133.2: (28, 14)}}
VOILES = {8: {12: (13, 0)}, 7: {9: (0, -11)}, 3: {4: (0, 18), 6: (0, 18)}, 11: {8: (0, 18)}, 15: {7: (0, 18), 8: (0, 18)}}    # screen
# effects, starting from 1: a veil to stretch, a mist to lower, glows of the sun to hang from the top again (see EffetFichier)
MICROS, POING = ("obj_mikeR00.igb", "obj_mikeL00.igb"), 5     # right hand, left hand; the shape of a hand that holds something
ECLATS = [n for n in chansons.DONNEES.values() if re.fullmatch(r"ep00_00_\d\d\.igb", n)]     # note effects, in disc order
BRUITS = [*chansons.BRUITS, *chansons.CLICS, *chansons.CLICS[:1] * (7 - len(chansons.CLICS))]    # seven slots for the presses (son.h)
AMBIANCES = {0: "sound_01.aix", 37: "sound_02.aix"}
ATTENTES = 59
IMAGES = 137    # of the gallery, not counting the loading screen ones: 120 illustrations then 17 posters
METRONOME = 38  # music of the delay settings
PERSO = 100     # number of the first added song, minus 1 (records.h)
donnee = lambda n: os.path.join(DONNEES, n)


@functools.lru_cache(None)
def script(b):
    """[(time, command, parameters)] of this song, in the unit of the scripts"""
    t, r = 0, []
    for nom, p in dsc.lire(open(os.path.join(SCRIPTS, f"pv_{b + 1:02}_easy.dsc"), "rb").read())[0]:
        if nom == "TEMPS":
            t = p[0]
        else:
            r.append((t, nom, p))
    return r


def micro(b):
    """Hand that holds a microphone, as in MICROS, or -1: from one end of the script to the other, it keeps the same shape"""
    formes = [{p[1] for _, nom, p in script(b) if nom == "MAIN" and p[0] == main} for main in (1, 0)]
    return formes.index({POING}) if {POING} in formes else -1


def fiche(k, sortie):
    """chanson.dat: title, effect settings, and the lyrics if the song module gives any"""
    c, b, t = chansons.chanson(k), chansons.base(k), exporter_ps2.Tampon()
    t.ajouter(bytes(48))
    titre = t.ajouter(interface.texte(c["nom"]) + b"\0")
    lignes = [t.ajouter(interface.texte(l) + b"\0", 4) for l in chansons.paroles(k)]
    a = t.ajouter(struct.pack(f"<{len(lignes)}I", *lignes))
    voiles, marges = VOILES.get(b + 1, {}), PLANS.get(b + 1, {})
    e = t.ajouter(b"".join(struct.pack("<f2B2b", d, mode, 1 if ecran else 2 if fond else 0, *voiles.get(i, (0, 0)))
                           for i, (mode, ecran, fond, _, _, d) in enumerate(c["effets"], 1)))
    temps = [t for t, nom, _ in script(b) if nom == "CAMERA_DONNEES"]
    plans = [(debut, fin, *marges[round(debut / 100000, 2)]) for debut, fin in zip(temps, temps[1:]) if fin > debut and round(debut / 100000, 2) in marges]
    if len(plans) < len(marges):
        raise ValueError(f"song {b + 1}: a shot of PLANS does not start where it says")
    p = t.ajouter(b"".join(struct.pack("<2i2h", *x) for x in plans))
    t.aligner(64)
    t.d[:48] = struct.pack("<4s6Ii4I", b"CHA1", len(t.d), titre, len(lignes), a, len(c["effets"]), e, micro(b), b + 1 in CADRE,
                           chansons.CLICS.index(c["clic"]), len(plans), p)
    open(sortie, "wb").write(t.d)


def liste(sortie):
    """chansons.dat: the songs in menu order, the added ones first; imposed costume + 1, 128 + suggested costume, or 0"""
    t = exporter_ps2.Tampon()
    lignes = [(PERSO + f["numero"], f["bpm"], *f["etoiles"], 128 + int(f["costume"]) if "costume" in f else 0, f["titre"]) for f in AJOUTEES]
    for k in chansons.ORDRE:
        c = chansons.chanson(k)
        lignes.append((k + 1, c["tempo"], *c["etoiles"], c["costume"] + 1 if k in chansons.VARIANTES else 0, c["nom"]))
    t.ajouter(bytes(16 + 12 * len(lignes)))
    for i, (*l, nom) in enumerate(lignes):
        struct.pack_into("<2h4BI", t.d, 16 + 12 * i, *l, t.ajouter(interface.texte(nom) + b"\0"))
    t.aligner(64)
    t.d[:16] = struct.pack("<4s3I", b"LST1", len(t.d), len(lignes), 16)
    open(sortie, "wb").write(t.d)


def decors(k, sortie):
    c = chansons.chanson(k)
    hasard = lambda i: (i * 2654435761 % 2 ** 32) / 2 ** 32 * 5
    objets = [{**o, "decalage": hasard(i + 1) if o["hasard"] else 0} for i, o in enumerate(c["objets"])]
    if c["fond"]:
        s = scene.exporter(donnee(c["fond"]), sortie, table=c["fonds"], objets=objets)
    else:
        s = scene.exporter(donnee(c["decors"][0]), sortie, un_groupe=True, objets=objets)
    if s.manquants:
        print("  !", os.path.basename(sortie), "anchors not found:", s.manquants)


def effets(k, sortie):
    e = chansons.chanson(k)["effets"]
    source = donnee(f"pve_{chansons.base(k) + 1:02}.igb")
    if len(e) == 1:
        scene.exporter(source, sortie, un_groupe=True)
    else:
        scene.exporter(source, sortie, table=[x[3:] for x in e])


def paquet(dossier, sortie):
    noms = sorted(os.listdir(dossier))
    t = exporter_ps2.Tampon()
    t.ajouter(bytes(16 + 32 * len(noms)))
    for i, n in enumerate(noms):
        d = open(os.path.join(dossier, n), "rb").read()
        struct.pack_into("<20s3I", t.d, 16 + 32 * i, n.encode(), t.ajouter(d, 64), len(d), 0)
    t.aligner(2048)
    t.d[:16] = struct.pack("<4s3I", b"PAK1", len(t.d), len(noms), 0)
    open(sortie, "wb").write(t.d)
    print(f"{os.path.basename(sortie)}: {len(t.d) / 1024:.0f} KB, {len(noms)} files")


def copier(source, sortie):
    open(sortie, "wb").write(open(source, "rb").read())


def repos(n, sortie):
    """Standing, without moving: Miku's posture in front of her bookcase"""
    exporter_ps2.exporter_danse(donnee(chansons.DONNEES[n]), sortie, {"Standby": 0})


def travaux(quoi):
    """-> folder, [(file, function, arguments before the output)]"""
    genre, _, n = quoi.partition(":")
    if genre == "commun":
        r = [("cibles.scn", scene.exporter, donnee("target.igb"))]
        r += [(f"effet{i}.scn", scene.exporter, donnee(n)) for i, n in enumerate(ECLATS)]
        r += [("ombre.scn", scene.exporter, donnee("sh_char00.igb"))]
        r += [(p + ".pln", interface.planche, donnee(i + ".png"), d and donnee(d + ".txt"))
              for p, i, d in (("hud", "pv_sprite01", "pv_sprite01_log"), ("chiffres", "pv_num", "pv_num_log"), ("ligne", "line", None),
                              ("fenetre", "menu_basic", "menu_basic_log"), ("barre", "menu_basic04", "menu_basic04_log"),
                              ("aide", "menu_basic02", "menu_basic02_log"), ("resultat", "menu_result", "menu_result"),
                              ("resfond", "result_win_nm", "result_win_nm"), ("titre", "title", "title_log"),
                              ("vignette", "free_thum1", "free_thum1_log"), ("vignette2", "free_thum2", "free_thum2_log"), ("attente", "loading", "loading_log"))]
        r += [("fond.pln", interface.illustration, donnee("load_00.png")), ("invite.pln", interface.planche, donnee("start.png"), donnee("start_log.txt"))]
        r += [("libre.pln", interface.planche, donnee("menu_common.png"), donnee("menu_common_log.tx")),
              ("absente.pln", interface.planche, chambre.fichier(0x5E), chambre.fichier(0x5D))]
        r += [("fin.scn", scene.exporter, donnee("field_sys.igb")), ("titre.scn", scene.exporter, donnee("tit00_00_00.igb")), ("chansons.dat", liste)]
        r += [(f"bruit{i:02}.vag", musique.bruit, donnee(x)) for i, x in enumerate(BRUITS)]
        r += [(f"bruit{len(BRUITS) + i:02}.vag", ajouts.bruit, i) for i in range(len(ajouts.BRUITS))] + [("ajouts.pln", ajouts.planche), ("editeur.pln", ajouts.planche_editeur)]
        r += [("police.pln", interface.police, 16), ("police12.pln", interface.police, 12)]
        r += [("icone.sys", icone.sys_), ("icone.icn", icone.icn), ("costumes.dat", costumes.liste), ("lots.dat", chambre.lots), ("tables.dat", tables.fichier)]
        r += [("repos.dan", repos, 1655)] + [(f"repos{i}.dan", repos, 1656 + i) for i in range(3)]
        r += [("vignette3.pln", perso.vignettes)] if AJOUTEES else []
        return "commun", r
    if genre == "chambre":
        r = [("chambre.dat", chambre.reperes), ("marche.dan", chambre.marche, chambre.fichier(chambre.MARCHE))]
        r += [(f"marche{i}.dan", chambre.marche, chambre.fichier(0x169 + i)) for i in range(3)]
        r += [("livre.mdl", exporter_ps2.exporter_modele, chambre.fichier(0x5D9), 0), ("livre.dan", chambre.livre, chambre.fichier(0x5DA))]
        r += [("bulles.scn", scene.exporter, chambre.fichier(0x5D8))]
        r += [(f"vign{i}.pln", interface.planche, chambre.fichier(0x69B + 2 * i), chambre.fichier(0x69A + 2 * i)) for i in range(2)]
        r += [(f"son{i:02}.vag", musique.bruit, chambre.fichier(x)) for i, x in enumerate(chambre.BRUITS)]
        return "chambre", r
    if genre == "generique":
        r = [("hachune.mdl", exporter_ps2.exporter_modele, chambre.fichier(generique.MODELE), 0),
             ("hachune.dan", generique.danse, chambre.fichier(generique.ANIMATIONS)),
             ("vue.scn", scene.exporter, chambre.fichier(generique.CAMERA)), ("generique.dat", generique.noms), ("noms.pln", generique.police)]
        r += [(f"paysage{i}.scn", scene.exporter, chambre.fichier(generique.EFFETS + i)) for i in range(4)]
        r += [(f"ciel{i}.pln", generique.fond, i) for i in range(5)] + [("sega.pln", interface.illustration, chambre.fichier(generique.LOGOS))]
        r += [(f"logo{i}.pln", generique.logo, i) for i in range(1, 4)]
        r += [(f"gen{i}.vag", musique.bruit, chambre.fichier(x)) for i, x in enumerate(generique.SONS)]
        return "credits", r
    if genre == "galerie":
        r = [(nom + ".pln", interface.planche, chambre.fichier(rang + 1), chambre.fichier(rang))
             for nom, rang in (("infos", 0x69E), ("vues0", 0x6A0), ("vues1", 0x6A2), ("vues2", 0x6A4), ("vues3", 0x6A6), ("titregal", 0x6A8))]
        return "galerie", r
    n = int(n)
    if genre == "acte":
        corps, cheveux, script = chambre.acte(n)
        r = [("acte.dan", chambre.gestes, chambre.fichier(corps)), ("acte.bin", copier, chambre.fichier(script))]
        return f"acte{n}", r + [(f"acte{i}.dan", chambre.gestes, chambre.fichier(x)) for i, x in enumerate(cheveux)]
    if genre == "costume":
        return f"cost{n:02}", [("corps.mdl", exporter_ps2.exporter_modele, donnee(costumes.CORPS[n]), 0),
                               ("tete.mdl", exporter_ps2.exporter_modele, donnee(costumes.TETES[n]), costumes.coiffure(n))]
    if genre == "perso":
        r = [("chanson.dat", perso.donnees, n), ("depart.pln", perso.carte, n), ("clip.dat", perso.mise_en_scene, n), ("grille.dat", grille.grille, PERSO + n)]
        return f"per{n:02}", r + [(f"script{i}.dsc", perso.script, n, i) for i in range(3)] + perso.fichiers_de_scene(n)
    k = n - 1
    c = chansons.chanson(k)
    r = [("chanson.dat", fiche, k), ("effets.scn", effets, k), ("grille.dat", grille.grille, n),
         ("depart.pln", interface.planche, donnee(f"pv_start_{n:02}.png"), donnee(f"pv_start_{n:02}.txt")),
         ("corps.dan", exporter_ps2.exporter_danse, donnee(c["danse"])),
         ("tete.dan", exporter_ps2.exporter_danse, donnee(chansons.DONNEES[c["danse_no"] + 1]))]
    r += [(f"camera{i}.scn", scene.exporter, donnee(x)) for i, x in enumerate(c["cameras"]) if x]
    r += [(f"script{i}.dsc", copier, os.path.join(SCRIPTS, c["script"].replace("_easy", x))) for i, x in enumerate(("_easy", "_normal", "_hard"))]
    if c["decors"] and c["decors"][0].endswith(".png"):
        r += [(f"fond{i + 1:02}.pln", interface.illustration, donnee(x)) for i, x in enumerate(c["decors"])]
    else:
        r.append(("decor.scn", decors, k))
    if (main := micro(chansons.base(k))) >= 0:
        r.append(("micro.scn", scene.exporter, donnee(MICROS[main])))
    return f"ch{n:02}", r


def faire(fonction, sortie, *a):
    provisoire = sortie + ".tmp"
    fonction(*a, provisoire)
    os.replace(provisoire, sortie)


def faire_musique(n):
    if n == METRONOME:
        metronome.fabriquer(os.path.join(SORTIE, f"bgm{n}.mus"))
        return
    sortie = os.path.join(SORTIE, f"bgm{n:02}.mus")
    if not os.path.exists(sortie):
        bonus = n >= chambre.PREMIERE_BONUS and chansons.SONS[n - chambre.PREMIERE_BONUS + chansons.NOMBRE]
        faire(musique.musique, sortie, os.path.join(SONS, bonus or AMBIANCES.get(n) or chansons.chanson(n - 1)["son"]))
        print(f"bgm{n:02}.mus: {os.path.getsize(sortie) / 2 ** 20:.1f} MB")


def faire_son(n):
    """Music of an added song, made again if it or its song sheet has changed"""
    sortie, f = os.path.join(SORTIE, f"per{n:02}.mus"), perso.fiche(n)
    sources = [*f["fiches"], os.path.join(perso.DOSSIER, f["musique"])]
    if not os.path.exists(sortie) or os.path.getmtime(sortie) < max(map(os.path.getmtime, sources)):
        faire(perso.son, sortie, n)
        print(f"per{n:02}.mus: {os.path.getsize(sortie) / 2 ** 20:.1f} MB")


def faire_cheveux(n):
    for coiffure in (1, 2):
        sortie = os.path.join(SORTIE, f"c{coiffure}_{n:02}.dan")
        if not os.path.exists(sortie):
            faire(exporter_ps2.exporter_danse, sortie, donnee(chansons.DONNEES[chansons.chanson(n - 1)["danse_no"] + 1 + coiffure]))


def faire_attente(n):
    sortie = os.path.join(SORTIE, f"att{n:02}.pln")
    if not os.path.exists(sortie):
        faire(interface.illustration, sortie, donnee(f"load_{n:02}.png"))


def faire_image(n):
    sortie = os.path.join(SORTIE, f"gal{n:03}.pln")
    if not os.path.exists(sortie):
        faire(interface.illustration, sortie, chambre.fichier(0x270 + 2 * n))


def faire_intro(n):
    nom, fonction = (("intro.m2v", video.image), ("intro.mus", video.son))[n]
    sortie = os.path.join(SORTIE, nom)
    if not os.path.exists(sortie):
        faire(fonction, sortie, os.path.join(chemins.ISO, "PSP_GAME", "USRDIR", "media", "movie", "Opening.pmf"))


def faire_seul(sortie, outils, fonction, *a):
    sortie = os.path.join(SORTIE, sortie)
    if not os.path.exists(sortie) or os.path.getmtime(sortie) < outils:
        faire(fonction, sortie, *a)


SEULS = {  # files outside the packs: name, function, arguments before the output
    "piece": lambda n: (f"piece{n}.scn", scene.exporter, chambre.fichier(chambre.PIECE + n)),
    "objet": lambda n: (f"obj{n:03}.scn", scene.exporter, chambre.fichier(chambre.OBJET + n)),
    "danses": lambda n: (f"danses{n - 1 if n else ''}.dan", editeur.danses, n),
    "decor": lambda n: (f"dec{n:02}.scn", editeur.decor, n),
}


def tout():
    r = ["commun"] + [f"costume:{n}" for n in range(costumes.NOMBRE)]
    r += [f"{g}:{n}" for n in range(1, chansons.NOMBRE + 1) for g in ("chanson", "musique", "cheveux")]
    r += [f"musique:{n}" for n in (*AMBIANCES, METRONOME)] + [f"attente:{n}" for n in range(ATTENTES)]
    r += ["chambre"] + [f"acte:{n}" for n in range(chambre.ACTIVITES + chambre.RARES)] + [f"piece:{n}" for n in range(chambre.STYLES)]
    r += [f"objet:{n}" for n in range(chambre.OBJETS)] + ["galerie"] + [f"image:{n}" for n in range(IMAGES)]
    r += ["intro:0", "intro:1", "generique", f"musique:{generique.MUSIQUE}"]
    r += [f"danses:{n}" for n in range(4)] + [f"decor:{n}" for n in range(editeur.DECORS_3D)] if AJOUTEES else []
    r += [f"musique:{n}" for n in range(chambre.PREMIERE_BONUS, chambre.PREMIERE_BONUS + chambre.MUSIQUES - 2 - 32)]
    return r + [f"{g}:{f['numero']}" for f in AJOUTEES for g in ("perso", "son")]


SEULES = {"musique": faire_musique, "attente": faire_attente, "cheveux": faire_cheveux, "image": faire_image, "intro": faire_intro, "son": faire_son}


def fabriquer(quoi, processus=24, suivi=None, debut=None):
    """Makes these files in SORTIE -> [(name, error)]. suivi(name, done, total): called after each finished piece; debut: function
    run in each process"""
    dossiers = [d for d in (ICI, chemins.CHANSONS, chemins.PAROLES) if os.path.isdir(d)]
    outils = max(os.path.getmtime(os.path.join(d, f)) for d in dossiers for f in os.listdir(d) if f.endswith((".py", ".txt", ".lrc", ".png")))
    os.makedirs(SORTIE, exist_ok=True)
    if any(q.startswith("perso:") for q in quoi):       # their staging needs the duration of the dances
        faire_seul("danses.dan", outils, editeur.danses, 0)
    erreurs = []
    with ProcessPoolExecutor(processus, initializer=debut) as ex:
        attente, paquets = {}, []
        for q in quoi:
            genre, _, n = q.partition(":")
            if genre in SEULS:
                nom, fonction, *a = SEULS[genre](int(n))
                attente[ex.submit(faire_seul, nom, outils, fonction, *a)] = q
                continue
            if genre in SEULES:
                attente[ex.submit(SEULES[genre], int(n))] = q
                continue
            dossier, liste = travaux(q)
            chemin = os.path.join(SORTIE, "pieces", dossier)
            os.makedirs(chemin, exist_ok=True)
            for f in set(os.listdir(chemin)) - {x[0] for x in liste}:
                os.remove(os.path.join(chemin, f))
            for f, fonction, *a in liste:
                s = os.path.join(chemin, f)
                if not os.path.exists(s) or os.path.getmtime(s) < outils:
                    attente[ex.submit(faire, fonction, s, *a)] = f"{dossier}/{f}"
            paquets.append((chemin, os.path.join(SORTIE, dossier + ".pak")))
        for i, x in enumerate(as_completed(attente), 1):
            if x.exception():
                erreurs.append((attente[x], x.exception()))
            if suivi:
                suivi(attente[x], i, len(attente))
        rates = {nom.split("/")[0] for nom, _ in erreurs}
        for chemin, sortie in paquets:
            if os.path.basename(chemin) not in rates:
                paquet(chemin, sortie)
    return erreurs


def main():
    mots, connus = sys.argv[1:], tout()
    if not mots:
        sys.exit(__doc__)
    faux = [q for q in mots if q not in connus and q != "tout"]
    if faux:
        sys.exit(f"Unknown: {' '.join(faux)}. Run it without any word to see the list.")
    erreurs = fabriquer(connus if "tout" in mots else mots)
    for nom, erreur in erreurs:
        print("ERROR", nom, ":", repr(erreur))
    sys.exit(1 if erreurs else 0)


if __name__ == "__main__":
    main()
