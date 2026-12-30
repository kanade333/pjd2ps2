# Tools

The Tools tab is PSP Save Manager, as a page of PrimaPort. It opens packs of levels of the first *Project DIVA* (PSP), plays them with their notes, changes their
names, keeps them in a library and sends them to your [Custom DLCs](custom-dlcs.md). It also opens other PSP saves and shows many kinds of files.

**Your files are only read.** Encrypted saves that people made are opened with a key worked out from the `PARAM.SFO` beside them; the programs of games are never
decrypted. Music and levels made by others belong to them.

## Open your packs

1. Open the Tools tab.
2. Click "Add files" or "Add a folder", or drop everything on the page.
3. Wait: all is read and opened by itself. "Stop" ends the work. What was finished stays.

It takes files, folders and archives (`.zip`, `.7z`, `.rar`, `.tar`), even archives inside folders or inside other archives. A damaged archive does not stop the
others. Files with a password are not read. The image of an official pack goes to the page of the [Custom DLCs](custom-dlcs.md), not here.

| View | What it shows |
|---|---|
| Levels | The levels of the first *Project DIVA*, with their music |
| Saves | The PSP saves, file by file |
| Files | Every file, with its folders and a preview |
| Library | What you kept |

At the bottom, the "Console" says what was done and what went wrong.

## Levels

![The view Levels: the list on the left, the notes of a level on the right](images/tools.png)

"Just added" shows what you have just given, "My library" what you kept. You can search, or show only the levels that "Need their music", are "There twice" or
"Cannot be read". To select several levels, hold Ctrl or Shift.

| Sign | Meaning | What to do |
|---|---|---|
| Check mark | The level can be read, and its music is known | Listen to it, or click "Add to disc" |
| Music notes, "Choose its music" | No file is surely the right one | [Choose its music](#choose-the-music) |
| Lock, "Encrypted" | Nothing proves its key: its file is damaged, or its `PARAM.SFO` is not the right one | Add the level again, with the `PARAM.SFO` saved with it |
| Cross, "Damaged" | Its file is changed, cut short or missing | Take another copy |
| Two sheets | The same level is already there, in this list or in your library | Nothing: a disc takes it only once |
| Disc | It is already in the list of your disc | Nothing |

"There twice" also shows the levels that have the same sound as another one, even if the tags of the files differ. Nothing is removed by itself.

| Button | What it does |
|---|---|
| "Add to disc", "Names…" | [Sends](#add-to-disc) or [renames](#change-names) the selected levels |
| "Add to library" | Keeps their packs in the library |
| "Export ZIP" | Writes their packs in a ZIP: readable levels, music and texts |
| "Take off the list" | Takes their packs off the list. Nothing is deleted from your PC |

The last three work on whole packs, not only on the levels that you selected.

## Listen to a level

1. Click one level: its notes appear.
2. Click the Play button.

Triangle, circle, cross and square each have their line, and a row lasts half a minute. A white line follows the music, and each note lights up when it is played.
Only the music is heard, not the buttons.

| To | Do this |
|---|---|
| Stop, then go on | Click the same button |
| Go to another moment | Click in the notes, or move the bar |
| Change the volume | Move the small bar on the right |

The music starts where the level says, even in the middle of the file. At the end, the level goes back to its start.

## Choose the music

A level does not say which music it needs. PrimaPort takes the one that you chose before, or the one with the title of the level, or the only `.mp3` near it. Under
the name of the music, you see how it was found: "Your choice", "Found by its title" or "The only MP3 near this level". When it is not the right one, or when there
is none, you choose:

- "Choose" shows the files that may be right, with their length. Click one.
- "Another file…" takes any `.mp3` of your PC.
- "Forget my choice" lets PrimaPort look for it again.

Your choice is saved at once. It goes with the level and the sound themselves, so you can rename or move the files.

## Change names

![The table of the names: the current ones, the new ones, and what to check](images/tools-names.png)

1. Select one level, or many, then click "Names…".
2. Type in "New name", or use the buttons. They change all the names of the table.
3. Read "To check", then click "Save names". Before that, nothing changes.

| Button | What it does |
|---|---|
| "Romaji" | Writes Japanese titles in our letters, without Internet |
| "Capitals" | Puts a capital at the start of each word |
| "Replace" | Puts one text in the place of another |
| "Start or end" | Adds a text at the start or at the end, or removes it |
| "Original titles" | Puts the original titles back |
| "Undo" | Takes back the last change |

| "To check" says | Meaning |
|---|---|
| Sure | Nothing was guessed |
| Check the spaces and the "wa" | Where the words stop is a guess |
| A guess: usual reading of the kanji | The author may read them in another way |
| Doubtful: several readings | These kanji are read in several ways |
| Some signs could not be read | They stay as they were |
| Written by you | You typed this name |
| A name is needed | The field is empty: nothing can be saved |

The original title is always kept. The new name follows the level in the library, in the list of the disc and in the game, which shows 40 letters at most.

## The library

It is the folder `Documents\PSP Custom Content Library`, or a folder with this name beside `PrimaPort.exe` if there is one.

"Add to library" copies what the levels need: one folder for each pack, with the readable levels, their `PARAM.SFO`, their pictures, their music and the texts that
name the authors. Your own files stay where they are, unchanged. The names and the music that you chose are kept there too.

| Button | What it does |
|---|---|
| "Explore" | Shows its files in the view "Files" |
| "Extract", "Export ZIP" | Copies its files to a folder, or in a ZIP |
| "Verify" | Checks that its files are the same as on the day when they were added |
| "Open folder" | Opens its folder in Windows |
| "Remove" | Asks first, then sends its folder to the Recycle Bin |

You can search, write notes, and sort your packs in collections.

## Add to disc

1. Select levels that have the check mark.
2. Click "Add to disc". The line below says how many of the 64 places are left. If you selected too many, "Keep the first ..." selects only those that fit.
3. Open the tab of your console: they are in the [Custom DLCs](custom-dlcs.md), with their names and their music.

You cannot add levels while a game is being made. A level without its `PARAM.SFO` can be played here, but not added to a disc.

## Saves

PrimaPort does all the work of this view when you add files. Leave "Game Key" empty.

| Button | What it does |
|---|---|
| "Analyze Save" | Looks at all the saves again. Then click "Decrypt Save" |
| "Decrypt Save" | Opens, in memory, the files that passed |
| "Export ZIP" | Writes all the readable saves in a ZIP, with their music and texts |
| "Clear" | Empties the list. Nothing is deleted from your PC |

| State of the save | Meaning | What to do |
|---|---|---|
| Not analyzed | Nothing is known yet | "Analyze Save" |
| Ready to decrypt | Its files are whole, and the key is proven | "Decrypt Save" |
| Decrypted | The readable copy is only in memory | "Export ZIP" or "Add to library" |
| Readable | There is nothing to decrypt | Nothing |
| Partly decrypted | A file stayed closed, or is damaged or missing | Look at its files |
| Key not proven | It is damaged, or the game compresses it | Take another copy |
| Damaged | A file is changed, cut short or missing | Take another copy |
| Not recognized | There is no readable `PARAM.SFO` | Add the whole folder |

| "State" of a file | Meaning |
|---|---|
| Not analyzed | Nothing is known yet |
| Encrypted | Closed, as the PSP saved it |
| Decrypted | Opened by PrimaPort |
| Already decrypted | Opened before you added it |
| Not encrypted | It never was |
| Companion | A picture, a sound or `PARAM.SFO` |
| Too short | Too small to hold anything: take another copy |
| Unknown | Nothing says what it is: add its `PARAM.SFO` too |
| Missing | `PARAM.SFO` names it, but it is not there: add the whole folder |

| "Check" of a file | Meaning |
|---|---|
| Intact | It matches what `PARAM.SFO` says |
| Hash differs | It was changed or damaged: take another copy |
| Readable, no hash | It opens, but nothing proves that it is whole |
| No hash | There is nothing to compare it with |
| Key not proven | It stays closed: take another copy |
| – | It was not checked |

## Files

Files are sorted by what they hold, not by their names. Click one to see it.

| File | What you see |
|---|---|
| MP3, WAV, FLAC, WMA, M4A | A player |
| Other sounds | No player, but you can extract them |
| PNG, JPEG, GIF, BMP | The picture |
| Text, HTML, JSON, XML, `PARAM.SFO` | The text |
| Level of the first *Project DIVA* | Its notes, title, tempo and length |
| Others | Their first bytes |

Names that end in `.decrypted` or `.chart.json` are made by PrimaPort: the opened save, and all the notes of a level for other programs.

After "Extract:", choose "Selection", "All audio", "Custom content" (saves, levels, music, pictures and texts) or "Everything", then a folder. A file that
is already there is never replaced: the new one gets another name. "Export ZIP" and "Add to library" take everything that you added.
