# pjd2ps2

**A simple Project Diva (PSP) port to PS2**

**[Download](../../releases/latest)** (Windows 10 or 11, 64-bit; Linux with Wine) · [Using it](#using-it) · [Building it](#building-it)

A small Windows tool that turns **your own copy** of the first *Project DIVA* on PSP (2009, `ULJM-05472`) into a disc for the
PlayStation 2. The PS2 program is our own code, apart from three small parts that started from PS2SDK code: it is neither an emulator
nor a recompiled version of the game.

Free fan project, not affiliated with SEGA, Crypton Future Media or Sony, and neither approved nor officially tolerated by them.

## What is inside, and what is not
- Inside: our PS2 program, our conversion scripts, our window, one song of our own ("myself theme", by kanade), and software made by others (free software, and one Microsoft runtime
  file; listed in [licenses/THIRD-PARTY.txt](licenses/THIRD-PARTY.txt)).
- **No file from the game**: no music, picture, model or text. Everything comes from the image you provide, on your own computer;
  nothing is sent over the Internet.
- The tool reads the data files of the disc: models, dances, stages, scripts of the songs, music, pictures, intro video, title sheet and
  icon. What goes with what in each song is deduced from these files. The settings of the rules (accuracy, points, gauge, pace), the
  layout of the screens and the facial expressions are our own; the principle of the rules and the course of the screens follow the game.
- The game's program is encrypted on the original disc, and the tool leaves it alone. If your image holds it unencrypted, the tool looks
  for the lyrics in it, which are nowhere else, and for nothing else.
- It does not get around any protection and contains no key. Encrypted images are not read.

Writing all this did require studying the game, and a few facts that its files do not tell, such as which voice greets which result,
were noted along the way. You are responsible for what you do with the tool: depending on your country, copying a game, even your own, may not
be allowed. This text is not legal advice.

## Using it
1. You need an image of **your own disc**, as `.iso` or `.cso`. We do not supply any, and we do not help finding or making one.
2. Download `pjd2ps2-2.0.zip` from the [releases page](../../releases/latest), unzip it and run `pjd2ps2.exe`. Drop the image into the
   window, choose where to save the result, tick the box, click "Create". It takes one to a few minutes depending on the computer, and
   needs about 4.5 GB of free space while it works. The disc itself takes about 1.2 GB.
3. On a PC: PCSX2, with the BIOS of your own console. On a PS2 with uLaunchELF: copy the contents of the disc into a `PORTAGE` folder on
   a FAT32 USB stick, then run `mass:/PORTAGE/PORTAGE.ELF`. With Open PS2 Loader (OPL): use
   [1.2.0 Beta](https://github.com/ps2homebrew/Open-PS2-Loader/releases/tag/latest) or newer. An older version can leave the last slim
   consoles on a black screen. OPL can also read the disc from an SD card in an MX4SIO adapter: put the adapter in the second memory card
   slot. If all your games stay black that way, change OPL: its betas from June to early October 2026 have that problem.

On Linux, the tool runs with Wine and its Mono: `wine pjd2ps2.exe`. It was tried on Ubuntu with Wine 9.0.

Keep the resulting disc to yourself: it contains copyrighted works. **No images, no links and no requests for images here.**

The exe is not signed, so Windows may show a warning. You do not have to take our word for what it contains: built from this source
code with the same versions of the tools, it comes out identical, byte for byte. [docs/ps2.md](docs/ps2.md#checking-the-published-exe)
says how; the SHA-256 sum to compare is in `SHA256SUMS.txt`, on the releases page.

### Lyrics
The tool has no lyrics of its own. If they cannot be read in your image, you can type them: the first conversion writes one text
file for each song in the `lyrics` folder, next to the exe (keep that folder there, in a place you can write to), with the time of each line. Open it with Notepad, type the words after the times,
save, and convert again. The number of the file is the place of the song in the list. A line holds 50 letters, or 25 Japanese signs;
`check.txt` says what was found and what does not fit. An `.lrc` file named like the others also works, if its times are those of the song as
the game plays it. What you type replaces what is in the image. Your saves are not affected. Lyrics are copyrighted works too: please do not post any here.

## What the port does
All 36 songs with their videos (3D, rendered in real time; still pictures for five of them), one more song, "myself theme" by kanade, three difficulty levels, costumes, room,
gallery, a level editor on the console, intro video, memory card saves, 4:3 and 16:9. Differences from the original: lyrics
only if your image lets them be read or if you type them ([above](#lyrics)), numbers instead of some names, no photos in the room, the same press sound for all the songs, menu sounds chosen by us, a level
editor of our own, star ratings computed from the notes, and our own settings (timing, scoring, pace, rewards).

What was tried: the disc made by this tool, on the PCSX2 emulator. The PS2 program also runs on a real console
(SCPH-90001), from a USB stick and from an SD card with an MX4SIO adapter and OPL, but that was the author's own build. Only one image of the game was used, and it is not an exact copy of the Japanese disc: such a copy
remains to be tried.

## Building it
See [docs/ps2.md](docs/ps2.md): the PS2 program (PS2DEV), the small FFmpeg, then the exe. To convert without the window:

    python -I -X utf8 outils/convertir.py game.iso output.iso

The files taken from the game go to a temporary folder, deleted at the end.

The game's file formats are described in [docs/formats.md](docs/formats.md).

The comments and the documentation are in English. The names of files, functions and command-line words are French, because the project
was started in French; [docs/ps2.md](docs/ps2.md#french-words-in-the-code) has a short glossary.

## License
GNU GPL 3 or later ([LICENSE](LICENSE)), with an additional permission for PS2SDK
([licenses/pjd2ps2.txt](licenses/pjd2ps2.txt)). You can use, study, change and pass on this program, as long as you give the source
code of your version under the same license. **It covers our code only**: it gives no rights to the game, nor to the disc the tool makes
on your computer. Contributions are made under the same license, with the same permission.

**"myself theme" is not under the GPL.** The music, its title picture and its thumbnail are (c) 2026 kanade, all rights reserved:
[licenses/songs.txt](licenses/songs.txt) says what is allowed. To make a disc without it, remove the files of `perso/` and its name from
`CHANSONS` in `fabrique/compiler.py`.

Hatsune Miku is a character of Crypton Future Media. *Project DIVA* and SEGA are trademarks of SEGA; PlayStation, PS2 and PSP, of Sony
Interactive Entertainment. These names are only used to say what the tool works with.

The code was written with the help of an AI (Claude, by Anthropic), directed and tested by the project's author.

Thanks to ps2dev and all the authors of PS2SDK, to FFmpeg, Python and the PCSX2 team, and to Hydr8gon, whose notes in
[Project DS](https://github.com/Hydr8gon/Project-DS) explain what the script commands do.
