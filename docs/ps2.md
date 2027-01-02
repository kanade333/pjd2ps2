# Building, testing, understanding

## Building
Four parts, in this order. All of it was done on Windows; the PS2 program and the conversion should also work on Linux, which was not tried.

**1. The PS2 program.** It needs the [PS2DEV](https://github.com/ps2dev/ps2dev) kit (tested with PS2SDK 2.0.0, GCC 15.2 and `dvp-as`).

    export PS2DEV=/path/to/the/kit      # or a line "PS2DEV := /path/to/the/kit" in ps2/local.mk
    make -C ps2                         # -> ps2/obj/portage.elf

The program displays the date of its compilation; `make -C ps2 VERSION=3.0.1-beta8` (the number in the name of the source zip) gives the published one, byte for byte with the same kit.

On Windows, use MSYS2. The programs of the kit need its 32-bit libraries; without them, `make` only says "Error 127":

    pacman -S make mingw-w64-i686-gcc-libs mingw-w64-i686-{gmp,isl,libiconv,libwinpthread,mpc,mpfr,zstd}

and in `ps2/local.mk`:

    PS2DEV := C:/path/to/the/kit
    export PATH := /mingw32/bin:$(PATH)

The scripts `ps2/*.sh` also need `python` in the `PATH` (tested with 3.14).

**2. The small FFmpeg**, which reads the intro and the music of the game, and the mp3 of the added song. In MSYS2 (MINGW64), with the archive
`ffmpeg-9.1.tar.xz` from ffmpeg.org, whose checksum is verified by the script:

    pacman -S make mingw-w64-x86_64-gcc
    bash fabrique/ffmpeg/compiler.sh ffmpeg-9.1.tar.xz        # -> fabrique/obj/ffmpeg.exe

**3. The Wii program.** It needs devkitPPC (GCC 16.2.0) and libogc 3.2.1, from devkitPro:

    DEVKITPRO=/path/to/devkitPro bash wii/compiler.sh         # -> wii/obj/jeu/sys

**4. The Windows tool.** 64-bit Python from python.org (3.14.6, the one described in `licenses/THIRD-PARTY.txt`), Pillow 13.0.0 and Windows are
enough: the C# compiler is the one that comes with Windows.

    python -I -X utf8 fabrique/compiler.py                    # -> fabrique/obj/PrimaPort.exe

**Without the tool**: `python -I -X utf8 outils/convertir.py game.iso output.iso` does everything in one go, once the PS2 program is
compiled. FFmpeg is looked for in the `PATH`, then in `fabrique/obj`. The files taken from the game go to a temporary folder, deleted at
the end. To work on the code, keep them between two tests, then rebuild only what changes:

    python -I -X utf8 outils/convertir.py game.iso output.iso travail=donnees
    python -I -X utf8 outils/fabriquer.py commun chanson:3 costume:12        # into donnees/ps2; "tout": everything
    bash ps2/iso.sh                                                          # program and ISO, into donnees/iso_ps2

`donnees/` then contains files from the game, about 3 GB: never publish them (`.gitignore` already excludes them). Empty it before you
convert another image. After a change to the readers, `outils/valider_igb.py` and `outils/valider_modeles.py` (on
`donnees/afs/DivaDataList`) and `outils/dsc.py` (on `donnees/afs/DivaScriptList`) read all the files of the game and list what they could
not read.

## Checking the published exe
The build is reproducible: the same sources and the same versions of the tools always give the same exe, byte for byte. To get the one of
version 3.0, take the source code of that version, run the four steps of "Building", with `make -C ps2 VERSION=3.0` for the first one, then
compare the sum with the one in `SHA256SUMS.txt`, on the releases page:

    sha256sum fabrique/obj/PrimaPort.exe

| Part | Tools used for the published exe |
|---|---|
| PS2 program | `ps2dev-windows-latest.tar.gz` from the [v2.0.0 release of PS2DEV](https://github.com/ps2dev/ps2dev/releases/tag/v2.0.0) |
| Wii program | devkitPPC with GCC 16.2.0, libogc 3.2.1 |
| FFmpeg | MSYS2 packages (MINGW64): GCC 16.2.0-4, binutils 2.47-3, mingw-w64 14.0.0.r426.g4564ee4b5-1 |
| Exe | Python 3.14.6 (64-bit, python.org) and the C# compiler of Windows 11, version 14.8.10001.0 |

With other versions the tool should work the same, but the sum may differ. This was checked on one computer only.

## Testing
You need a portable copy of PCSX2 in `donnees/pcsx2-test`, set up once by hand, with the BIOS of your console, and in
`inis/PCSX2.ini`: `HostFs`, `EnableFileLogging`, `EnableTimestamps` and `EnableEEConsole` set to `true`. The tests run on an
invisible Windows desktop, several at a time, each in its own copy.

`bash ps2/essai.sh "arguments" [seconds]`, or several tests at once:

    PLANCHES=folder bash ps2/essai.sh <<'FIN'
    name seconds columns width essai=jeu chanson=1 auto touches=3:ROND,8:START capture=7.9,8.5
    FIN

The pictures of each test are gathered in one sheet, `folder/name.png`; this needs a full FFmpeg in the `PATH`, not the small one. The
folder is created if needed. `essai.sh` returns 1 if a test finds an error, does not reach its end in time or has no sheet, and 2 if it
stopped before the tests.

The command-line words are French:

| Word | Meaning |
|---|---|
| `travail` | work folder |
| `commun` | common files |
| `tout` | everything |
| `essai` | test |
| `jeu` | game |
| `visages` | faces |
| `son` | sound |
| `jugement` | judgement |
| `niveau` | level (`niveau=0-2`: Easy, Normal, Hard) |
| `fichiers` | files |
| `chanson` | song |
| `auto`, `auto2` | automatic play |
| `robot` | robot (presses the buttons) |
| `touches` | buttons |
| `ROND` `CROIX` `TRIANGLE` `CARRE` | Circle, Cross, Triangle, Square |
| `HAUT` `BAS` `GAUCHE` `DROITE` | Up, Down, Left, Right |
| `H` `B` `G` `D` | Up, Down, Left, Right |
| `O` `X` `T` `C` | Circle, Cross, Triangle, Square |
| `S` `E` | START, SELECT |
| `FACES` `TC` `OX` | all four; Triangle + Square; Circle + Cross |
| `capture` | capture |
| `fin` | end |
| `saut` | skip |
| `rang` | rank |
| `ecran` | screen (picture format) |
| `costume` | costume |
| `taille` | size (of the picture) |
| `nu` | bare |
| `clip` | video clip (without the game) |
| `bords` | edges |
| `mesure` | measurement |
| `compter` | count |
| `deblocage` | unlocking |
| `presque` | almost |
| `suite` | next (activity) |
| `prefixe` | prefix |
| `depuis` | from |
| `chambre` | room |
| `piece` | room style |
| `objets` | items |
| `generique` | credits |
| `editeur` | editor |
| `carte` | memory card |
| `sale` | dirty |
| `panne` | failure |
| `coupe` | cut (the files stop answering) |
| `hasard` | random |
| `plante` | crash |
| `fige` | freeze |
| `message` | message |
| `PLANCHES` | sheets (folder for the captures) |
| `CIBLE` | target (what to run) |
| `STRICT=lent` | slow |
| `CLE` | USB stick |

And those of the scripts:

| Word | Meaning |
|---|---|
| `entree`, `sortie` | input, output |
| `programme` | program |
| `processus` | processes |
| `verifier`, `verifiee` | check, checked |
| `lister`, `extraire` | list, extract |
| `planche`, `police` | sheet, font |
| `paroles` | lyrics |
| `musique`, `bruit`, `morceau` | music, sound effect, piece of music |
| `cheveux`, `attente`, `acte`, `objet`, `galerie` | hair, loading screen, activity, item, gallery |

- `essai=jeu`: runs the game with controller input written in advance; `capture=` saves pictures; `fin=60` switches to real time with
  sound and compares the clocks; `saut=150` starts the song further on (negative: counted from the end, only with the sound, so
  with `fin=`); `rang=0-4` forces the rank; `auto` plays without a mistake, `auto2` with mistakes, `robot` really presses the buttons.
- `touches=6x12:ROND`: 12 presses, one every half second; `6-6.5:DROITE`: held down. In one letter: `H B G D` arrows, `O X T C`
  buttons, `S` START, `E` SELECT, `L1` ... `R2`. `ecran=0-2`, `costume=0-52`, `taille=0-8`: these options, without the menus.
- `chanson=1-36 capture=20,60`: pictures of the songs without the menus (`nu`: the clip alone). `essai=visages`: the expressions up
  close. `essai=jeu chanson=1 clip`: the clip as the menu "Watch clips" plays it. `prefixe=abc`: beginning of the names of the pictures.
- `chanson=1-36 bords`: looks for the edges of the stages, which 4:3 can show. `chanson=1-36 mesure`: computing and drawing times all
  along the songs. `chanson=1-36 compter`: how much is drawn; with `capture=`, the picture shows how many times each dot is drawn.
- `deblocage`: the rewards have to be won, as in a new game; `presque`: all the songs already cleared but one.
- `essai=son`, `essai=jugement`, `essai=niveau`: checks of the sound, the timing accuracy and the editor. `essai=fichiers`: opens each
  file by its path, to be run on the ISO (`CIBLE=donnees/iso_ps2/portage.iso`) whenever a file is added.
- `essai=jeu chambre=3.4 piece=2 objets=1.5.23.2.6`: the room, activity 3, gesture 4; items A, B, C, wall, floor (0 = none);
  `suite=5`: activity 5 comes next, right away.
  `essai=jeu generique=20`: the credits at the twentieth second. `essai=jeu chanson=1 editeur`: the level editor.
- `carte`: uses the memory card of the test emulator. `sale`: video memory full of leftovers at startup.
  `panne=plante|fige|ecran|message`: deliberate failures, to see the rescue screen.
- `coupe=12.2.30`: after 12 s the files stop answering for 30 s (0: for good). The number in the middle: 1 reads that lie, 2 one that lies
  and then silence, 3 errors, 4 silence, 5 the memory card alone, 6 the card and the files together (like the virtual card of OPL), 7 the card for
  good (see `disque.c`). `hasard=5`: losses at random, again and again.
- `STRICT=ee`, `vu` or `lent`: a more faithful and much slower PCSX2. Run it before publishing a version: the emulator forgives
  things that a console refuses. `CLE=stick.img`: USB stick plugged in (`outils/cle_usb.py`); `depuis=mass:/PORTAGE/PORTAGE.ELF`: as if
  the program had been started from there.
- `bash ps2/references.sh`: redoes 72 pictures and compares them with those in `donnees/reference/` (copy them there a first time).
  After a change to the engine, the picture must not move.
- The window of the tool, on an invisible desktop too (the beginning of the script lists its words):

      python -I -X utf8 fabrique/essai.py fabrique/obj/PrimaPort.exe folder dump=game.iso but=out.iso attendre=25 \
          "clic=This is a copy of my own disc, and I will keep the result to myself." clic=Create fin=300 image=end

- Fewer than 250 characters of arguments: beyond that they overwrite the memory of the program.

## Startup
`principal.c`: rescue screen, IOP reset, graphics circuits (`aff_reset`), monitoring, then the files.
- **Resetting the IOP** is necessary: when launched by uLaunchELF, the program inherits its modules.
- `dma_reset` calls `ResetEE(1)`, which turns off the vertical blank interrupt: everything that uses it is installed afterwards.
- `fichiers_init`: `cdrom0:` = the disc; otherwise a USB stick, in the folder of the program, then `PORTAGE/`, then the root, on
  `mass0:` to `mass3:` for 15 s; the disc last. Same folders on the disc and on the stick.
- Without a disc, the search goes: USB stick 5 s, SD card in an MX4SIO adapter 6 s, USB stick 15 s, with a reset of the IOP in between. A
  launcher that says `mx4sio:` starts at the card. `usbd` is loaded first each time: it resets the USB controller, which the launcher left
  running. The adapter shares the bus of the controllers and memory cards, and the console's own modules block it: `manette.c` and
  `sauvegarde.c` then take those of the kit. The same when Open PS2 Loader reads the ISO from the adapter: its driver, `mx4sio`, is found in
  the memory of the IOP. Versions before October 2026 leave no SIO2MAN in memory: the driver can hold `rom0:XSIO2MAN` (one library,
  1.2), but neither `rom0:SIO2MAN` (1.1) nor the one of the kit loaded after it (two libraries, it only takes the first). The slot of the adapter is never looked at for a memory card (`manette_adaptateur`). In PCSX2, which would freeze, a USB stick stands in for the card (`console`).
- Rescue screen (`secours.c`): a text to photograph in case of a crash, a freeze or missing files. While the game starts it shows its version and
  `Starting...`; a disc made with `disque.py output.iso discret` (`convertir.py ... discret`, the box in the window) shows nothing there, except
  after an error, or 20 s without anything new in its log.
  `bash outils/adresses.sh 00108768 ...` gives back the functions and the lines of the last compiled program. For another version, write it
  first, as on the screen: `bash outils/adresses.sh 1.0 00108768 ...`. `make -C ps2 VERSION=3.0` compiles a published one again; for a
  dated one, keep its `portage_debug.elf`: the script says how.

## Picture
- 640 x 448 interlaced NTSC, 32 bits, two frames + 16-bit depth, 1,296 KB of textures in a ring.
- One DMA chain per frame to VIF1. The geometries are fixed VIF packets, prepared by `outils/scene.py` and
  `outils/exporter_ps2.py`; `vu/peau.vsm` (characters, lighting, 8 bones) and `vu/decor.vsm` do the computations and send with XGKICK.
- The VUs discard the triangles that leave the GS space or cross the near plane; `scene.c` (`reprendre`) redraws them clipped, only
  against the edges that matter. A piece animated by bones is not redrawn.
- Culling by VU0: one sphere per piece, then one box per packet (`boites`).
- **The GS only counts texels from -2048 to 2047, repeats included.** PCSX2 does not show it. `scene.py` cuts the triangles
  that repeat their texture too much (`recouper`) and stores the scale of animated textures in their points (`_echelle`).
- 4:3 (default), 16:9 (original framing, television set to 16:9) or 4:3 with black bars; picture size from 84 to 100% for
  televisions that cut off the edges (`scene_ecran`, `reprendre`, `point`, `aff_cadre`).
- **`graph_wait_vsync()` also clears the "drawing finished" event of the GS**: before a wait loop that uses it, call
  `aff_attendre()`, otherwise the next `aff_attendre()` never ends and the rescue screen comes up.
- In 4:3 the horizontal angle stays that of the PSP: you see higher and lower. 2D images: x * 1.3333, y * 1.2444, with the bars
  against the real edges. Where a stage stops at the edge of the original picture, `outils/fabriquer.py` says what to do: `CADRE`, songs
  shown in their 16:9 frame; `PLANS`, shots where the camera leaves out a few lines; `VOILES`, veils to stretch or to move. The `bords`
  test finds these places.

## Video and sound
- `intro.m2v` (MPEG-2 480 x 272, 2 Mbit/s) is decoded by the IPU with `libmpeg`; `intro.mus` gives the time. If these two files are missing,
  the game does without them. It takes DMA channels 3, 4, 9 and the scratchpad: nothing else may use them during that time.
- `bgmNN.mus`: 2,048-byte sectors of ADX, instrumental and vocals interleaved, streamed; decoded on the EE.
- `audsrv` plays 0.085% too slowly (it rounds 470.4 samples to 470): **the clock of the game is that of the sound being heard**,
  corrected on every frame, never that of the processor. Its ring holds 18,800 bytes: never put more than `FILE_MAX` in it.
- Start of the sound modules (`son.c`, `son_init`): a reset of the IOP leaves the SPU2 as the launcher had it, and the library of the console, `rom0:LIBSD`, waits
  without end for a transfer that does not finish. `iop/silence.c`, a small IOP module of ours, first makes the chip quiet, with a limit to every wait. The sound
  effects of `commun.pak` are then sent and the music queue is watched, as part of the start. A thread does all this: after 20 s without progress it is abandoned, the
  IOP starts again and the next way is tried (`MANIERES`): the sound alone right after the reset, then the controllers, with the modules of the kit. When no way works,
  the queue of `audsrv` is imitated (`muet`): the clock is the same, and the game goes on without sound. The rescue screen says where the IOP was (`secours_constat`:
  module + offset, read in its memory; `DEAF`: it no longer serves its interrupts).
- Consoles with a boot ROM older than 1.60: on an SCPH-30001 (1.50), the first sound effect sent never ended. An older sound library of Sony, still found inside
  `OSDSND` of ROM 1.60, keeps one of the two transfer channels of the chip for the music and the other one for the effects; `audsrv` does the reverse, and this
  gives exactly that freeze (imitated, not proven on the console). For them, the library of the kit comes first, and `iop/envoi.c` sends the sound effects: it takes
  the place of `sceSdVoiceTrans` and `sceSdVoiceTransStatus` in the table of the library before `audsrv` is linked to it, writes the words with the processor, and
  needs neither the DMA nor its signal. In the next ways it also takes the place of the functions of the music (`sceSdBlockTrans`, its status, its callback): a
  timer looks at the channel every millisecond and starts the next block, and if the channel never moves, the processor writes the samples itself. The library of
  the kit never sends the effects there: its wait for the end, among the interrupts, has no limit, and the IOP could no longer be started again.
- When the queue of the music no longer goes down for a second and a half, the sound is lost: the game goes on in silence, with the imitated queue.
- Tests: `rom=0150AC20001228` imitates the version of the ROM, `sonbloque=N` ways that never answer (31 and more: they load `host:panne_envoi.irx`, a module of yours
  that breaks something), `cartebloque=N` the modules of the memory card, `panne=fige`, `ecran`, `gif` or `plante` the pages of `secours.c`.
- Sound effects: the 24 voices of the second core, in turn. With 8, fast passages lost some (audsrv refuses a busy voice).

## Disc
- The disc drive of the console only reads the first sector of a folder: 40 files at most per folder. The rules of
  `fichier_chemin` (`fichiers.c`) and of `outils/disque.py` must stay the same.
- **Above 927 MB, the image is seen as a DVD.** The BIOS then finds the program only if the path tables and the root are at
  sectors 257 to 261 (`outils/iso_ps2.py`).
- The first twelve sectors are the PlayStation 2 logo that the console shows before a game (`outils/logo_ps2.py`). None is supplied: ours is
  black, unless `logo=PS2_game.iso` (the box in the window) says which game of one's own to copy it from. The picture of the NTSC discs
  has 384 dots per line, the one of the PAL discs 344: a console only shows the one of its region, the other is garbled. Each disc mixes a byte
  of its own into it, which comes from its number, so the copy is mixed again with the byte of ours. Open PS2 Loader shows it if its
  "PS2 Logo" setting is on and the region is right; PCSX2, without Fast Boot. `ENTIER=1` starts `tester_ps2.py` that way.
- The edge reads 2.5 times faster than the center: music at the center, data at the edge.
- Loading screen: one more letter of NOW LOADING every 0.15 s, by the clock (`disque_heure`) and not by the frame, for a read holds the frames back.
  It is half a second on the PSP, where the loading takes about three times as long.

### When the files stop answering (`disque.c`, `panne.c`)
A network cable that comes out, a PC that goes to sleep, a stick that is removed, a disc that cannot be read. A read then never comes back, or it
says that all went well and leaves what was in memory: that is what Open PS2 Loader does with a network share.
- **All reads go through a single thread** (`fil_disque`), the only one that waits for the I/O processor: `disque_ouvrir`, `disque_lire`...
  queue up. It tries again as long as it fails; the thread that draws takes over after 4 s of silence.
- **`panne_passer`**: the picture stays, a window of the game says what happens, and the music stops at the point that was heard. After 20 s,
  then less and less often, the I/O processor starts again from scratch (`relancer`): it is the only way to have Open PS2 Loader make its connection
  again. Drivers, controller, sound and memory card come back, then the read goes on where it was. In a song, the pause window opens.
- A wait of the main thread that depends on another thread calls `panne_guetter`; no reading between `aff_debut` and `aff_fin`.
- **The game is never given data that does not come from the file**: `SOMMES.DAT` (made by `outils/disque.py`) holds a checksum for each 64 KB;
  the `.mus` files hold theirs in each sector (`outils/musique.py`, `ecrire`). Without these sums (older files), nothing is checked.
- `printf` no longer goes through the I/O processor (`journal.c`): it had to wait for the read in progress. On a console it does nothing.
- The memory card has the same guard: after 30 s of silence a window says so, the I/O processor starts again and the save is written; after a
  second silence, the game goes on without the card.
- Before the first picture nothing changes: a read that fails is not tried again, and the rescue screen comes up.

## Memory and saves
4.4 MB in the menus, 5 to 11 in play, 8 in the room and the video (out of 32). Save (`sauvegarde.c`): two files written in turn, with
a checksum; the sequence number only advances once the write has succeeded, so a full or removed card only costs the last save.
Levels from the editor: `levelNNNa` and `levelNNNb`, in the same folder.

## What comes from the disc, and what is ours
The disc provides the images, the dances, the stages, the scripts and the music. The rest is in the game's program, which is encrypted on the
original disc. It is then left alone: what it holds is deduced from the files, or it is ours.

If the image of the person holds that program unencrypted, `convertir.py` turns on the modules of `lecture/`: they have the same names as those of
`outils/` and take their place (`chemins.choisir`). They read the texts of the menus, the names, the table of the songs, the rules, the rewards and
the places of the pictures in the copy of that person: they say where these are, and hold some twenty numbers that its instructions contain. `lecture/programme.py` checks first that it is the program
these places were noted in. If anything fails, the tool goes back to `outils/`. The lyrics are typed by the person, or found in that program by the
shape of their tables (`outils/paroles.py`).

In `outils/`, without that program:
- `outils/chansons.py` deduces what goes with what in each song: from the names of the files, the number of views and of pictures its
  script asks for, its length. The few corrections made by looking at the result are listed at its beginning.
- `outils/regles.py` (required accuracy, scoring, gauge, pace, rewards), `outils/disposition.py` (position of the images on the screen) and
  `outils/visages.py` (expressions, results scene) hold our own settings. The principle of the rules follows the game.
- `outils/accueil.py` (texts of the menus, excerpts, order of the gallery, conditions of the costumes): ours too, except the camera of the home
  screen, which is in a file of the disc.
- A few facts that the files do not tell were noted while studying the game, such as which voice greets which result, or the costume of
  the guest singers.

`outils/tables.py` gathers the settings into `tables.dat`, which `ps2/src/tables.c` reads. The lists follow the order of the fields in
`ps2/src/formats.h`, where the other generated files are described too. A note is judged at the time `music - sound delay`, and the
picture is advanced by `picture delay`; both delays are measured in the options.

## Level editor
- `grille.dat` (`outils/grille.py`, in each song pack): start time of each bar, beats per bar, flight duration, strength of the
  bass and of the rest at each quarter of a beat. The tempo can change along the way.
- `niveau.c`: the level. Notes stored by instant (1/12 of a beat), position automatic (one figure per bar) or given; 1,400 notes
  and 256 bars at most. `editeur.c`: screen, controls, menus, live recording.
- Chords, held notes and slide notes are additions: the first parameter of `NOTE` is the type (4 and 5 = slide notes) | held duration
  in ms << 8; the notes at the same instant form a chord. Their drawings and their sounds are made by `outils/ajouts.py`.

## Custom DLCs
The levels made with the editor of the PSP game, as the console saved them: a folder `ULJM05472EDITnn` with `PARAM.SFO` and `SECURE.BIN`, and the MP3 that the
player gave.
- `python -I -X utf8 outils/dlc.py lire folder` says what a folder, a memory card or a `.zip` holds: one line for each level, with its music and
  its state. The window shows what it prints. A level that the console has encrypted is left alone here: the window opens it with the code of
  `save-manager/`, and gives the readable copy.
- `convertir.py game.iso output.iso dlc=list.txt` puts them on the disc: a text file in UTF-8, one `level<tab>music` per line, in the order of the
  song list, 64 at most. They are checked again first: if one of them is not good any more, nothing is made. The window also writes the checksum and
  the title that the person saw (`level<tab>music<tab>checksum<tab>title`): a level whose files have changed since then is refused too.
  A fifth field, if there is one, is the title to show in the game instead of its own: the name given in Tools or, for the Wii, the English title of an
  official level (`fabrique/Titres.cs`).
- `outils/niveaux.py` makes each one a song of the game, with a single level: numbers 117 to 180, files `per17` to `per80`. Its script, title, outfit,
  stages and dances come from the level, the rest from the game.
- Their records follow the level itself (the checksum of its `SECURE.BIN`), not its place in the list.

## Credits (`generique.c`)
A walk under scrolling names: walk, run (Square), jump three times (Cross), leave on one side and come back from the other.
`outils/generique.py` does the layout (run alone, it prints the list): each line knows its position and the time when it is there,
everything is computed from the current instant, except the character and the displacement of the names she bumps into.

## What does what
`jeu.c` chains the screens; `partie.c` and `notes.c` judge; `interface.c` draws the game, `menu.c` and `fenetre.c` the menus. `miku.c`
handles the character (body, head, face, shadow) for the clips (`pv.c`), the room (`chambre.c`) and the costume preview;
`danse.c` blends two motions for the crossfades. `galerie.c`: the gallery. `progres.c`: what is unlocked. `essais.c`: the tests.

## French words in the code
| French | English |
|---|---|
| `affichage`, `aff_` | display |
| `ajouts` | additions |
| `arbre` | tree |
| `attendre`, `attente` | wait, loading screen |
| `avancer` | advance (one step) |
| `bruit` | sound effect |
| `chambre` | room |
| `chanson` | song |
| `charger` | load |
| `chemin` | path |
| `cheveux` | hair |
| `danse` | dance |
| `debut`, `fin` | start, end |
| `decor` | stage |
| `dessiner` | draw |
| `disposition` | layout |
| `disque` | disc |
| `donnees` | data |
| `ecrire` | write |
| `essai` | test |
| `fabrique`, `fabriquer` | workshop (the Windows tool), build |
| `fenetre`, `fen_` | window |
| `fiche` | song sheet |
| `fichier` | file |
| `generique` | credits |
| `grille` | grid |
| `jeu` | game |
| `liberer` | free |
| `lire` | read |
| `livraisons` | releases |
| `manette` | controller |
| `modele` | model |
| `musique` | music |
| `niveau` | level |
| `nom` | name |
| `outils` | tools |
| `ouvrir`, `fermer` | open, close |
| `panne` | failure (the files stop answering) |
| `paquet` | pack, packet |
| `partie` | play (a song being played) |
| `peau` | skin |
| `perso` | personal (added songs) |
| `planche` | sheet (sprite sheet) |
| `progres` | progress |
| `regles` | rules |
| `relancer` | start again |
| `sauvegarde` | save |
| `secours` | rescue |
| `somme` | checksum |
| `son` | sound |
| `valider` | check |
| `visage` | face |
