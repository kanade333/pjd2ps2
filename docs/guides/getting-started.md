# Getting started

PrimaPort is a Windows program that turns **your own copies** of Project DIVA games for PSP into games for your consoles. This page covers what is the
same for both ports. Then go to the guide of your console: [PS2](ps2-port.md) or [Wii](wii-port.md).

## What you need

| | PS2 port | Wii port |
|---|---|---|
| Your own game | the first *Project DIVA* (2009, `ULJM-05472`), version 1.01 | *Project DIVA 2nd* **and** *Project DIVA Extend* |
| As a file | one image, `.iso` or `.cso` | two images, `.iso` or `.cso` |
| Free space while it works | about 4.5 GB | about 9 GB |
| Size of the result | about 1.2 GB | about 2.8 GB |
| Other program | none | wit, a free one: the Runtime page gets it |

The PC needs Windows 10 or 11, 64-bit. On Linux, the tool runs with Wine and its Mono: `wine PrimaPort.exe` (version 2.0 was tried on Ubuntu with Wine 9.0,
this one was not).

We do not supply any image, and we do not help finding or making one.

## Install

There is nothing to install.

1. Download `PrimaPort-3.0.1-beta8.zip` from the [releases page](../../../../releases/).
2. Unzip the whole folder somewhere you can write to, your desktop for example. Do not run the program from inside the zip.
3. Run `PrimaPort.exe`.

The program is not signed, so Windows may show a blue warning: click "More info", then "Run anyway". You can check the file first: its SHA-256 sum is in
`SHA256SUMS.txt`, on the releases page.

## The window

![The first page of PrimaPort: one card for each console](images/ports.png)

| Tab | What it is for |
|---|---|
| Ports | The first page: choose a console |
| PlayStation 2 | Makes the PS2 disc: [guide](ps2-port.md) |
| Wii | Makes the Wii game: [guide](wii-port.md) |
| Tools | Opens, reads and keeps your custom levels: [guide](tools.md) |
| Runtime | The free program that the Wii port needs |
| About | Licenses and thanks |

You can drop your images anywhere in the window: each one goes to its place.

## Make a game, in short

1. Open the tab of your console.
2. Drop your image, or both images for the Wii. The tool checks them. "Exact copy" or "all its files are there" is the best answer. If it says that the image was modified,
   it may still work, without any guarantee.
3. If you like, click "Add Custom DLCs..." to add levels: [guide](custom-dlcs.md).
4. Choose where the result goes.
5. Look at the options.
6. Tick "This is a copy of my own disc...", then click "Create".

It takes one to a few minutes. You can keep using your computer: the tool gives way to the other programs. "Stop" stops everything, and keeps nothing.
At the end, the page says how to play.

## Good to know

- **Your files are only read.** Your images, your levels and your music are never changed.
- **Nothing is sent over the Internet.** The tool only goes online if you click "Download" on the Runtime page.
- **A game made before does not change by itself.** After an update of the tool, or to change your list of levels, make the game again. Your saves are kept: they are on your
  console, not in the game.
- **Keep the result to yourself.** It contains copyrighted works. Please do not share it, and do not ask for images here.

Something does not work? See [Troubleshooting](troubleshooting.md).
