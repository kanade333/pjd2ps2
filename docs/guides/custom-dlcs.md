# Custom DLCs

Custom DLCs are levels for the first *Project DIVA* on PSP: those that people made with its editor, and those of its two official packs. PrimaPort adds up to
64 of them to your [PS2 disc](ps2-port.md) or to your [Wii game](wii-port.md). They come after the songs of the game, and they replace nothing.

PrimaPort supplies no level and no music, and does not help finding any. Music and levels made by others belong to them.

## What to give

| Give | Good to know |
|---|---|
| The folder of a level, `ULJM05472EDIT00` to `ULJM05472EDIT89` | Give the whole folder: `SECURE.BIN` and `PARAM.SFO` are both needed |
| A whole memory card, or any folder that holds levels | PrimaPort finds the levels inside |
| An archive: `.zip`, `.7z` or `.rar` | It can hold other archives. If it has a password, extract it first |
| The image (`.iso`) of an official pack of the first game | Its levels come with their music |
| The music, in `.mp3` | A level does not hold its music. The PSP takes it from the `MUSIC` folder of the memory card |

Some levels are still encrypted, as the PSP saved them. PrimaPort opens them by itself and works on readable copies: your files do not change.

## Add your levels

1. Open the tab of your console.
2. At the step "Custom DLCs (optional)", click "Add Custom DLCs...".
3. Give the levels and their music. "Browse folders" takes one or several folders. "Browse files" takes archives, packs and music. You can also drop everything in
   the window.
4. Look at the list. The levels that say "Ready" will be in the game.
5. Click "Done", then make your game as usual.

You can add more later: new music finds its level too. The list is the same for the PS2 and the Wii.

A level that you give twice is added once. Two different levels with the same number on the PSP are both kept.

## The list

![The list of the added levels, here with invented ones](images/custom-dlcs.png)

Each line shows the place of the level in the game, its title, the name that its maker gave it, its number on the PSP (`EDIT00` to `EDIT89`) and its music.

| The line says | Meaning | What to do |
|---|---|---|
| "Ready", its length and its notes | The level will be in the game | Nothing |
| "The music ends ... s before the level" | It will be in the game, with silence at its end | Check that this is the right music |
| "No notes in it" | It will be in the game, but there is nothing to press | Keep it or remove it |
| "No music yet: ..." | The level is good, but its music is not known | Click "Choose music" |
| "Left out: a disc holds 64 levels at most" | 64 levels come before it | Move it up, or remove others |
| "Cannot be added" | Something is wrong with it | Read [why](#why-a-level-cannot-be-added) |

The game is made with the levels that are ready, and without the others.

| Button | What it does |
|---|---|
| "Choose music", "Change music" | Shows the music that you gave, the names closest to the title first. "Browse..." takes any other `.mp3` |
| "Up", "Down" | Moves the level. The game keeps the order of the list |
| "Remove" | Takes the level off the list |
| "Remove all" | Empties the list, after a question |
| "Done" | Goes back to the page of your console |

"Remove" and "Remove all" do not touch your files.

## The music

A level does not say which music it needs. PrimaPort takes, in this order:

1. the music that you chose for this level another time;
2. the `.mp3` that has the title of the level;
3. the only `.mp3` that comes with it.

When several files could be right, or none, you choose. Your choice is kept for the next time. It goes with the level and the sound themselves, so you can rename
or move the files. Only the choice is kept, not the music: give the `.mp3` again too.

## How many levels, how much room

- A game holds 64 levels. If more are ready, the first 64 of the list go in.
- A level takes about 3 MB for each minute of music. The page of your console shows the new size, and the free space that is needed.
- The limits are one hour for a level, 16 hours for all the levels of a game, and 64 MB for a music file.

## Why a level cannot be added

| The list says | What to do |
|---|---|
| "it is encrypted, and nothing proves its key" | Its file may be damaged. Give the whole folder as the PSP saved it, or another copy |
| "PARAM.SFO is missing", "SECURE.BIN is missing" | Give the whole folder of the level |
| `PARAM.SFO` or `SECURE.BIN` is "cut", "damaged", "empty", "too long", "far too big", "not a file of that kind" or has "no level in it" | Take another copy of the level |
| "Made for Project DIVA 2nd", "Extend" or "another game" | Only the levels of the first game can be added, on the Wii too |
| "... is in an archive with a password", "of a kind that is not read here" | Extract the archive, then give the folder |
| "... is damaged in this archive" | Take another copy of the archive |
| "This level lasts more than an hour" | Leave it out |
| "It is not there any more", "... cannot be read" | Put the file or its drive back, then give the level again |

Above the list, "no level here" means that PrimaPort found no level in this place.

PrimaPort checks the levels again when you click "Create". If a file was moved or changed since, it makes nothing and says "One of your Custom DLCs cannot be
added". Look at the list, then try again.

## Names

- If you gave a level another name in [Tools](tools.md#change-names), the list and the game show it. In the list, the original title stays under the new name.
- The game shows 40 letters at most, and "?" in the place of a sign that it cannot write.
- On the page of the Wii, "Options" has a box, "English titles for the official levels". It is off at first. It gives the 27 levels of the two official packs the
  titles that their songs are known by in English. Nine of them are in our letters already, and do not change. A name that you gave in Tools comes first.

## In the game

| | PS2 | Wii |
|---|---|---|
| To play them | The end of the song list: "Free Play" or "Play a Song", the name depends on your image | "Rhythm Game", then "Free Play": the end of the list |
| Elsewhere | Not in the level editor | "Edit": Edit Play, Edit Viewing and Edit Mode. Their lines start with "Disc" |
| Records | Of the last 128 levels that you played | Of the last 127 |

- They have a single difficulty, "Play Edit", and no stars.
- The outfit, the stages and the dances are those of the level. On the Wii, a stage that is a still picture becomes black.
- Each level keeps its own record. It goes with the level itself, whatever its place or its name.
- In the [editor of the Wii](wii-level-editor.md), saving a level makes a copy in the memory of the console. The level of the game does not change.

## Make the game again with another list

To change the levels, change the list, then click "Create" again.

- The new game holds the levels of the new list, and no others.
- A level that stays keeps its record, even at another place.
- The record of a level that you took out stays in your save, and comes back with the level.
- On the Wii, a creation of yours that uses the music of a level needs this level in the game. Without it, it gets another music.
- PrimaPort forgets the list when you close it. Keep your levels in the [library](tools.md#the-library): "Add to disc" puts them back in the list.
