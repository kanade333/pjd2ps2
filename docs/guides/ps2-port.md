# PS2 port

Make a PS2 disc from your own copy of the first *Project DIVA* (PSP, 2009), then play it on a PC or on a real PS2. The PS2 program on the disc is our own.

**Keep the disc to yourself.** It contains copyrighted works: do not share it.

New here? Read [Getting started](getting-started.md) first. A problem? See [Troubleshooting](troubleshooting.md).

## Make the disc

![The PlayStation 2 page, ready to make a disc](images/ps2.png)

1. Open PrimaPort and click the tab "PlayStation 2".
2. **Your PSP game**: drop the image of your own disc (`.iso` or `.cso`) anywhere in the window, or click "Browse". The tool checks it.
3. **Custom DLCs (optional)**: add more levels, or skip this step. See [Custom DLCs](custom-dlcs.md).
4. **Where to save the PS2 disc**: your desktop, unless you click "Change".
5. **Options**: see the table below.
6. Tick "This is a copy of my own disc, and I will keep the result to myself."
7. Click "Create".

| Option | What it does |
|---|---|
| Hide the start-up text | On by default. The game starts without any text. The text still shows up if something goes wrong |
| PlayStation 2 logo at start-up | Off by default. The logo is not supplied: click "Import" and pick the image (`.iso` or `.bin`) of a PS2 game of your own, from the same region as your console. To see it, turn on "PS2 Logo" in Open PS2 Loader, or turn off Fast Boot in PCSX2. Tried on PCSX2 only |

It takes one to a few minutes, and you can keep using your computer. The disc takes about 1.2 GB, and about 4.5 GB must be free during the work.
Custom DLCs need more: the window shows how much.

- "Stop" stops the work. Nothing is kept.
- The log shows what the tool is doing. You can hide, copy or save it. Your name and your folders are not in it.
- At the end, "Open folder" shows your disc. The `ART` folder beside it holds a cover for Open PS2 Loader.

## Lyrics on the screen

We do not supply any lyrics. The tool takes them from your image if it can read them there. If not, you can type them:

1. Keep the `lyrics` folder beside `PrimaPort.exe`, in a place you can write to.
2. Make the disc once. The tool writes a text file in `lyrics` for each song that shows lyrics, with the time of each line.
   `01.txt` is the first song of the list.
3. Open the files with Notepad, type the words after the times, and save.
4. Make the disc again. `check.txt` says what was found and what does not fit.

A line holds 50 letters, or 25 Japanese signs. Songs 33 to 36 take the words of songs 17 and 18. An `.lrc` file (`01.lrc`) works too.
Lyrics are copyrighted works: please do not post them.

## Start the game

**On a PC**: use PCSX2 with the BIOS of your own console. Drag the disc into the PCSX2 window.

**On a PS2, with uLaunchELF and a USB stick (FAT32)**

1. Open the disc in Windows, and copy everything into a folder named `PORTAGE` at the root of the stick.
2. On the PS2, run `mass:/PORTAGE/PORTAGE.ELF`.

**On a PS2, with Open PS2 Loader (OPL)**

1. Use its version [1.2.0 Beta](https://github.com/ps2homebrew/Open-PS2-Loader/releases/tag/latest) or newer. An older one can leave the last slim consoles on a black screen.
2. Copy the disc into the `DVD` folder.
3. For the cover, copy the whole `ART` folder beside the `DVD` folder. Then, in OPL: START, Display Settings, turn on Cover Art, and Save Changes.

| You play from | What to know |
|---|---|
| an SD card, in an MX4SIO adapter | The adapter goes in the second memory card slot. If all your games stay black, take another version of OPL: those from June to early October 2026 have this problem |
| the network (SMB) | Use a real memory card, not the virtual one of OPL (VMC): OPL can freeze when the connection fails |

If the network, the stick or the disc stops answering during a song, the game says so and waits. When it is back, the pause opens: choose Resume.

The controller goes in port 1. The picture is always NTSC (60 Hz). Tried on PCSX2, and on one real PS2 (SCPH-90001) with the author's own build.

## The menus

Circle means yes, Cross means back. On the title screen, press START, then choose:

- **LOAD GAME**: go on with your save.
- **NEW GAME**: start from the beginning. If you have a save, the game asks first: your scores will be erased.

| Main menu | What it does |
|---|---|
| Play a Song | Play a song, or watch its clip |
| Costumes | Change Miku's outfit |
| Miku's Room | Watch Miku at home, and arrange her room |
| Level Editor | Write your own levels: [guide](ps2-level-editor.md) |
| Save | Save now. Triangle: delete your scores and prizes |
| Options | Sound, buttons, screen and delays |
| Gallery | Pictures, intro video and credits |
| Title Screen | Back to the first screen |

If the tool can read the texts of the game in your image, the menus use them: some names are different, but the order is the same.

## Play a song

The list has the 36 songs of the game, then "myself theme" by kanade, then your Custom DLCs.

| Button | In the list |
|---|---|
| Up, Down | Move. Left and Right move three lines |
| Square | Listen to a part of the song |
| Circle | Choose the song. Then Left and Right choose Easy, Normal or Hard |
| Triangle | Watch the clip |

Before the song, Circle starts, and Left or Right turns the sound of your presses off or on.

Each sign flies to its target. Press its button when it gets there:

| Sign | Button | With "D-Pad in Songs" ON |
|---|---|---|
| Triangle, Circle, Cross, Square | the same button | also Up, Right, Down, Left |
| Slide to the left | L1, L2, or a stick to the left | also Left |
| Slide to the right | R1, R2, or a stick to the right | also Right |

The songs of the PSP game have no slides, no held notes and no signs at the same time. "myself theme" and the levels you write can have them.

- A press is COOL, FINE, SAFE or SAD. A missed sign is WORST. Only COOL and FINE keep the combo.
- If the gauge is empty, the song stops. During a Chance Time, the gauge does not move.
- START opens the pause: Resume, Restart, Quit.
- At the end you get a rank: CHEAP, STANDARD, GREAT or PERFECT. From STANDARD, the song is cleared. Then choose "Again" or "Finish".

## Watch a clip (PV)

Five songs of the game show still pictures, the others are in 3D. On the screen before the clip, you can hold a button while you press Circle:

- R1: no voice.
- L1 and a direction: a plain background. Right is yellow, Down red, Left green, Up blue.

## Costumes, room and gallery

**Costumes**: the panel says how to win a costume, sometimes only after you have played its song. A few songs have their own costume, whatever you choose.

| Button | In Miku's Room |
|---|---|
| Left stick | Turn around her, move the view up or down |
| Up, Down | Closer, farther |
| SELECT | Back to the first view |
| Square | Arrange the room. L1 and R1: style, three objects, wall, floor. Press Circle twice to place an item |
| Triangle | Choose the music |

What she does changes with the time of the console's clock.

**Gallery**: L1 and R1 turn the pages, Circle opens a picture. During the credits, Left and Right walk, Square runs, Cross jumps, START leaves.

## Options

| Line | Values | What it does |
|---|---|---|
| Music Volume | 0 to 10 | How loud the songs are |
| Sound Volume | 0 to 10 | How loud the buttons and menus are |
| Button Settings | | Two buttons for each sign. Press Circle, then the new button. "Default buttons" puts everything back |
| D-Pad in Songs | OFF, ON | OFF by default: the D-pad is only for the menus |
| Screen | 4:3, 16:9, 4:3 bars | 16:9 is the picture of the PSP: set the TV or the emulator to 16:9 too. In 4:3, some songs keep black bars |
| Picture Size | 84% to 100% | Reduce it if the TV hides the edges |
| Sound Delay | 0 to 200 ms | Raise it if you hear the music late |
| Picture Delay | 0 to 200 ms | Raise it if you see the picture late |
| Measure Delays | | Press Circle on each beat: 12 times by ear, then 12 times by eye. The game sets both delays |

## Win everything, or open everything

| To win | Do this |
|---|---|
| More songs | Clear songs |
| The Hard level of a song | Get GREAT on its Normal level |
| The clip of a song | Get GREAT on any of its levels |
| Items for the room | Clear songs: items come at random |
| The credits | Clear the 36 songs |

"myself theme" and Custom DLCs are always open, and give no prizes.

To open everything at once, press Down, Down, Right, Up, Up, Left, Triangle on the title screen. The game says "nice." Then choose LOAD GAME or NEW GAME.

## Saves

The game saves by itself on the memory card after each song. Do not remove the card while you see "Saving...". A new save needs 48 KB.
Without a card, you can play, but nothing is saved. With an MX4SIO adapter, the memory card goes in the first slot.

## What is different from the PSP game

- No photos, no ad hoc mode, no music from a memory stick. The level editor is ours.
- If the tool cannot read the texts and settings of the game in your image, it uses ours. Costumes and items have numbers instead of names, all songs have the
  same press sound, and the timing, scores, stars and prizes can differ.
