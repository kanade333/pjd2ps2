# PrimaPort

**Project Diva (PSP) ports for your consoles: PS2 and Wii**

**[Download](../../releases/latest)** (Windows 10 or 11, 64-bit; Linux with Wine) · **[Guides](#guides)** · [Using it](#using-it) · [Building it](#building-it)

![The first page of the tool: one card for each console](docs/guides/images/ports.png)

A Windows tool (formerly pjd2ps2) that turns **your own copies** of PSP games into games for your consoles:

| Console | You need | You get |
|---|---|---|
| PlayStation 2 | the first *Project DIVA* (2009, `ULJM-05472`) | a disc image |
| Wii | *Project DIVA 2nd* **and** *Project DIVA Extend* | both games in one, for USB Loader GX or WiiFlow |

The PS2 and Wii programs are our own code, apart from three small parts of the PS2 one that started from PS2SDK code: they are neither
emulators nor recompiled versions of the games.

Free fan project, not affiliated with SEGA, Crypton Future Media, Sony or Nintendo, and not endorsed by them.

## Guides
Everything step by step, for each part:

| Guide | What it explains |
|---|---|
| [Getting started](docs/guides/getting-started.md) | What you need, the window, making a game in short |
| [PS2 port](docs/guides/ps2-port.md) | Making the disc, playing it on a console or in PCSX2, the menus, the options, the saves |
| [PS2 level editor](docs/guides/ps2-level-editor.md) | Making your own levels on the PS2 |
| [Wii port](docs/guides/wii-port.md) | Making the game, copying it, the menus, the options, the saves |
| [Wii controllers](docs/guides/wii-controllers.md) | The buttons of the five controllers, the DualShock 3 |
| [Wii level editor](docs/guides/wii-level-editor.md) | Making your own levels on the Wii |
| [Custom DLCs](docs/guides/custom-dlcs.md) | Adding levels made with the editor of the PSP game |
| [Tools](docs/guides/tools.md) | Opening packs of levels, listening to them, names, library |
| [Troubleshooting](docs/guides/troubleshooting.md) | Messages, black screens, controllers |

## What is inside, and what is not
- Inside: our PS2 and Wii programs, our conversion scripts, our window, one song of our own ("myself theme", by kanade), and software made by others (free software, and one Microsoft runtime
  file; listed in [licenses/THIRD-PARTY.txt](licenses/THIRD-PARTY.txt)).
- **No file from the games**, no Custom DLC and no logo of the consoles: no music, picture, video or model. All of that comes from the images you provide, on your own computer;
  nothing is sent over the Internet. The tool only goes online if you click "Download" on its Runtime page, to take
  wit, a free program that the Wii port needs, from [its author's site](https://wit.wiimm.de/). "Import" takes it from a file you already have.
- For the PS2 port, the tool reads the data files of the disc: models, dances, stages, scripts of the songs, music, pictures, intro video, title sheet and
  icon.
- The first game's program is encrypted on the original disc, and the tool leaves it alone. What goes with what in each song is then deduced from
  the files; the texts of the menus, the settings of the rules (accuracy, points, gauge, pace, rewards) and the facial expressions are our own; the
  principle of the rules, the layout and the course of the screens follow the game.
- If your image holds that program unencrypted, the tool reads the texts of the menus, the names, these settings and the lyrics in it, in your
  own copy: our source code says where they are, and holds some twenty numbers that cannot be read that way.
- For the Wii port, it reads the archives, the videos and the description files of the two discs, which anyone can read, and nothing else: neither their programs nor their encrypted file.
  What only these programs hold was noted on the screen while playing, or comes from what players wrote about the games, and it is in our source code: titles of the songs, names, prices and conditions of the shop, lists of the
  level editor, names of the illustrators (they are credited under their pictures), placements and timings. The English names and sentences are ours; many of them translate what the Japanese games say.
- Encrypted images, encrypted programs and encrypted official packs stay closed. The tool opens the saves and the levels that people made, and that you give: the PSP encrypts them
  with a key that can be worked out from the `PARAM.SFO` beside them. It contains the constants of that format, as the source code of the PPSSPP emulator does, and the key of no game.

Writing all this did require studying the game, and a few facts that its files do not tell, such as which voice greets which result,
were noted along the way. You are responsible for what you do with the tool: depending on your country, copying a game, even your own, may not
be allowed. Check the rules of your own country first.

## Using it
1. You need an image of **your own disc** (of both discs for the Wii), as `.iso` or `.cso`. We do not supply any, and we do not help finding or making one.
2. Download `PrimaPort-3.0.1-beta8.zip` from the [releases page](../../releases/), unzip it and run `PrimaPort.exe`. Choose a port, drop the image into the
   window, choose where to save the result, tick the box, click "Create". It takes one to a few minutes depending on the computer, and
   needs about 4.5 GB of free space while it works (9 GB for the Wii). The result takes about 1.2 GB (2.8 GB for the Wii).
3. On a Wii that already runs USB Loader GX: copy what is inside the folder to the root of its drive (`wbfs`: the game, `apps`: the covers).
   For WiiFlow, put the pictures of `wiiflow` in its own cover folders.
4. PS2 port, on a PC: PCSX2, with the BIOS of your own console. On a PS2 with uLaunchELF: copy the contents of the disc into a `PORTAGE` folder on
   a FAT32 USB stick, then run `mass:/PORTAGE/PORTAGE.ELF`. With Open PS2 Loader (OPL): use
   [1.2.0 Beta](https://github.com/ps2homebrew/Open-PS2-Loader/releases/tag/latest) or newer. An older version can leave the last slim
   consoles on a black screen. OPL can also read the disc from an SD card in an MX4SIO adapter: put the adapter in the second memory card
   slot. If all your games stay black that way, change OPL: its betas from June to early October 2026 have that problem. Over the network
   (SMB), use a real memory card rather than the virtual one of OPL (VMC): both share one connection, and OPL can freeze when it fails.

On Linux, the tool runs with Wine and its Mono: `wine PrimaPort.exe`. Version 2.0 was tried on Ubuntu with Wine 9.0; this one was not yet.

Keep the resulting games to yourself: they contain copyrighted works. **No images, no links and no requests for images here.**

The exe is not signed, so Windows may show a warning. You do not have to take our word for what it contains: built from this source
code with the same versions of the tools, it comes out identical, byte for byte. [docs/ps2.md](docs/ps2.md#checking-the-published-exe)
says how; the SHA-256 sum to compare is in `SHA256SUMS.txt`, on the releases page.

### Custom DLCs (both ports)
Levels made with the editor of the first PSP game can go on the disc, at the end of the song list. Nothing is replaced. Click "Add Custom DLCs...", then give what the
editor saved: the folder of a level (`ULJM05472EDIT00` to `ULJM05472EDIT89`), a folder that holds several of them, a whole memory card, or an archive (`.zip`, `.7z`, `.rar`), even inside another one. The image (`.iso`) of an official pack works too. Levels that are still
encrypted are decrypted by themselves, in copies: your files do not change. Give their
music too, in `.mp3`: the PSP takes it from the `MUSIC` folder of the memory card, and a level does not say which file it needs. The tool takes the one that has the title
of the level, or the only one of its pack; if it is not the right one, or if the tool is not sure, choose it in the list. This choice is kept for the next time.

The list shows each level with its music and its state. You can change the order, and take levels out. A disc holds 64 of them, and each one takes
about 3 MB per minute of music. In the game they have a single difficulty, "Play Edit", as on the PSP, and their records follow them from one disc to the next.
On the Wii, a box in "Options" gives the 27 levels of the two official packs the titles that their songs are known by in English. It is off by default: they keep their own.

A level that is damaged, whose key cannot be proven, or made for another game cannot be added: the list says why, and the disc is made with the others. The tool supplies no level and no
music, and does not help finding any. The music of a level is a copyrighted work too.

### Tools
The tab holds PSP Save Manager, whose sources are in `save-manager/`: the same code also makes the program of that name. It opens packs of levels, saves and all sorts of files,
plays a level with its notes, changes the names of many levels at once (romaji, among others: a name that is only a guess is marked, and the original title is always kept), shows what
is there twice, and keeps what the levels need in a library, `Documents\PSP Custom Content Library`. "Add to disc" puts levels in the list above, ready, with their music and their name.

### Lyrics (PS2 port)
The tool has no lyrics of its own. If they cannot be read in your image, you can type them: the first conversion writes one text
file for each song that shows lyrics in the `lyrics` folder, next to the exe (keep that folder there, in a place you can write to), with the time of each line. Open it with Notepad, type the words after the times,
save, and convert again. The number of the file is the place of the song in the list. A line holds 50 letters, or 25 Japanese signs;
`check.txt` says what was found and what does not fit. An `.lrc` file named like the others also works, if its times are those of the song as
the game plays it. What you type replaces what is in the image. Your saves are not affected. Lyrics are copyrighted works too: please do not post any here.

### PlayStation 2 logo (PS2 port)
The logo that a PS2 shows before a game is not supplied. If you want it, tick its box and click "Import": it is copied from the image (`.iso` or `.bin`)
of a PS2 game of your own. Take a game from the same region as your console: NTSC (America, Japan) or PAL (Europe). To see it, turn on "PS2 Logo" in the
settings of OPL, or turn off Fast Boot in PCSX2. The game starts without it otherwise. It was tried on PCSX2, not yet on a console.

## What the Wii port does
The 76 songs of both games, with their videos rendered in real time, four difficulty levels, the lesson, costumes, shop, DIVA Room
(furniture, presents, timers), level editor on the console, music box, picture library, movies, playable staff credits, records and saves. Controllers: Wii Remote, Wii
Remote with Nunchuk, Classic Controller and GameCube Controller; their buttons can be changed. A DualShock 3 works too with its USB cable, once turned on in Options (it has
worked on a real Wii with IOS 249; the other IOS were only tried in an emulator). The menus look, sound and move like those of Extend, and each song keeps
the rules, the signs and the results of its own game. These rules were measured by playing the games: their programs are encrypted, and the tool leaves them alone. The English
texts are our own ([more about it](#what-is-inside-and-what-is-not)). Differences from the originals: no lyrics, no ad hoc mode, no profiles, titles or photos, everything open from the start (with a setting, costumes, rooms and items have to be won by playing),
some pages of our own (controllers, buttons, timing, how to play). An earlier build of the author runs on a real Wii with USB Loader GX, and another player runs the game on
theirs with WiiFlow.

## What the PS2 port does
All 36 songs with their videos (3D, rendered in real time; still pictures for five of them), one more song, "myself theme" by kanade, three difficulty levels, costumes, room,
gallery, a level editor on the console, levels made with the editor of the PSP game if you add some ([above](#custom-dlcs-both-ports)), intro video, memory card saves, 4:3 and 16:9. Songs, costumes and items are won by playing. The menus, their music and their sounds, the loading screens, the results and
the credits follow the PSP game. If the files stop answering during a song or in the room (network cable, USB stick, disc), it says so and waits: once they are back, the pause of the song opens, and you choose Resume; in the menus, the picture can freeze until they are back. Differences from the original: a level editor of our own, settings for the buttons, the screen and the delays, automatic saves, no photos, no ad hoc mode, no music from a memory stick.
If the program of your image is encrypted, there is more: lyrics only if you type them ([above](#lyrics-ps2-port)), texts of the menus of our own, numbers instead of some names, the same press
sound for all the songs, star ratings computed from the notes, and our own settings (timing, scoring, pace, rewards).

What was tried: the disc made by this tool, on the PCSX2 emulator, without Custom DLCs, with 15 and with 64 of them (nearly all made for these tests). The PS2 program also runs on a real console
(SCPH-90001), from a USB stick and from an SD card with an MX4SIO adapter and OPL, but that was the author's own build, without Custom DLCs. Only one image of the game was used, and it is not an exact copy of the Japanese disc: such a copy
remains to be tried.

## Building it
See [docs/ps2.md](docs/ps2.md): the PS2 program (PS2DEV), the Wii program (devkitPPC), the small FFmpeg, then the exe. To convert without the window:

    python -I -X utf8 outils/convertir.py game.iso output.iso

The files taken from the game go to a temporary folder, deleted at the end.

The game's file formats are described in [docs/formats.md](docs/formats.md).

The documentation and nearly all the comments are in English; a few files of the Wii part still have some in French. The names of files, functions and command-line words are French, because the project
was started in French; [docs/ps2.md](docs/ps2.md#french-words-in-the-code) has a short glossary.

## License
GNU GPL 3 or later ([LICENSE](LICENSE)), with an additional permission for PS2SDK
([licenses/PrimaPort.txt](licenses/PrimaPort.txt)). You can use, study, change and pass on this program, as long as you give the source
code of your version under the same license. **It covers our code only**: it gives no rights to the game, nor to the disc the tool makes
on your computer. Contributions are made under the same license, with the same permission.

**"myself theme" and the four sounds of the HOME menu of the Wii port are not under the GPL.** The music, its title picture, its thumbnail and
these sounds (`wii/jeu/sons/`) are (c) 2026 kanade, all rights reserved: [licenses/songs.txt](licenses/songs.txt) says what is allowed. To make a disc without it, remove the files of `perso/` and its name from
`CHANSONS` in `fabrique/compiler.py`.

Hatsune Miku is a character of Crypton Future Media. *Project DIVA* and SEGA are trademarks of SEGA; PlayStation, PS2 and PSP, of Sony
Interactive Entertainment; Wii, of Nintendo. These names are only used to say what the tool works with.

The code was written with the help of an AI (Claude, by Anthropic), directed and tested by the project's author.

Thanks to ps2dev and all the authors of PS2SDK, to devkitPro and the authors of libogc, to Wiimm for wit, to FFmpeg, Python, Pillow and the PCSX2 team, and to Hydr8gon, whose notes in
[Project DS](https://github.com/Hydr8gon/Project-DS) explain what the script commands do, and to the players who wrote down the prices and the conditions
of the shop: the *mikudiva* pages of atwiki, hiro-p and the Project DIVA Wiki.
