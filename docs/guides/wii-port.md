# Wii port

PrimaPort turns your own copies of *Project DIVA 2nd* and *Project DIVA Extend* (PSP) into one Wii game with 76 songs. It uses a Wii program of our own.

**Keep the game you make to yourself: it contains copyrighted works.**

Other guides: [Getting started](getting-started.md) · [Wii controllers](wii-controllers.md) · [Wii level editor](wii-level-editor.md) · [Custom DLCs](custom-dlcs.md) · [Troubleshooting](troubleshooting.md)

## 1. Make the game

![The Wii page, ready to make a game](images/wii.png)

1. Open the **Runtime** tab. The Wii port needs **wit**, a free program that writes the Wii disc. Click **Download** (15 MB, from the site of its author). If this site does not answer, click **Import** and choose the file `wit-v3.05a-r8638-cygwin64.zip`, still zipped. You do this only once.
2. Open the **Wii** tab.
3. **Your two PSP games**: drop both images (`.iso` or `.cso`) in the window. Each one goes to its place. If the window says that the files "are not the usual ones", the image was modified or is not complete. It may still work, without any guarantee.
4. **Custom DLCs (optional)**: add levels to the end of the song list, 64 at most. See [Custom DLCs](custom-dlcs.md).
5. **Folder for the Wii game**: *My Wii game*, on your desktop. Click **Change** for another folder. You can also choose the drive of your Wii: then the game is already in its place.
6. **Options**: tick *English titles for the official levels* if you want English titles for the levels of the two official packs. It is off by default. The 76 songs of the game do not change.
7. Tick "These are copies of my own discs, and I will keep the result to myself."
8. Click **Create**.

It takes one to a few minutes, and you can keep using your computer. About 9 GB must be free during the work, and the game takes 2.8 GB. With Custom DLCs you need more: the window shows how much.

**Stop** ends the work and keeps nothing. The **Log** shows what is being made. If it did not work, **Copy details** and **Save log** help to find out why. See [Troubleshooting](troubleshooting.md).

## 2. Copy it to the drive

Click **Open folder**. Copy what is inside to the drive of your Wii:

| Folder | What it holds | Where it goes |
|---|---|---|
| `wbfs` | The game | The root of the drive |
| `apps` | The covers for USB Loader GX | The root of the drive, or the SD card if your covers are there |
| `wiiflow` | The covers for WiiFlow | The cover folders of WiiFlow |

## 3. Start it

You need a Wii that already runs USB Loader GX or WiiFlow.

1. In the loader, choose *Project DIVA Extend 2nd*.
2. In the settings of this game, choose the custom IOS **249** first. It is the one to choose if the game stays on a black screen, or if you use a DualShock 3.
3. Start the game. On the title screen, press the button that it shows.
4. Choose **NEW GAME** or **LOAD GAME**. If there is already a save, NEW GAME asks first: scores, points and items will be lost. Your settings and the creations of the level editor stay.

## 4. The Home menu

| Line | What it does |
|---|---|
| **Rhythm Game** | **Tutorial**: the lesson, where you cannot lose. **Free Play**: the 36 songs of Extend, then your Custom DLCs. **Extra**: the 40 songs that only 2nd has. |
| **Character Select** | Choose two characters and their costumes (modules). The one with the gold medal dances in the songs, the other one is the partner in duets. + or START changes which one you dress. |
| **DIVA Room** | Visit one of nine rooms. Its menu has **Layout** (a theme, and up to eight items), **Present** (give an item to the character), **Music Box**, **PV Gallery**, **Visual Library**, and three timers: **Sleep timer** turns the Wii off, **Navigate timer** rings an alarm, **Wake-up timer** plays a song at the time you choose. |
| **Shop** | Modules, rooms, room items and help items, for DIVA points. |
| **Play Record** | Your scores, ranks and plays, and the room scenes you have seen. |
| **Edit** | Make, play and watch your own levels: see [Wii level editor](wii-level-editor.md). |
| **Extras** | **PV Gallery**: the clips without the notes. **Modules**: all the costumes. **Music Box**: the songs. **Visual Library**: pictures, movies, and staff credits that you can play. **How to Play**: the rules, with your buttons. |
| **Options** | The settings: see below. |
| **Save** | Saves now. |
| **Title Screen** | Goes back to the title. |

## 5. Play a song

1. Choose **Free Play** or **Extra**, then a song. In the list you can also listen to it, watch its clip, put on a help item or change the characters. **Default** gives the next play to the characters of the song.
2. Choose the level with left and right: **EASY**, **NORMAL**, **HARD** or **EXTREME**. More stars are harder, and red stars are the hardest.
3. On the page before the song, left and right change the button sound. OK starts.

| Sign | What to do |
|---|---|
| A note | Press its button when it reaches its target. |
| An arrow | Press the direction and a button at the same time: see [Wii controllers](wii-controllers.md). |
| A grey sign with a ribbon | Press its button and hold it. Let go when the end of the ribbon arrives. |

- COOL and FINE keep your combo. SAFE, SAD and WORST stop it.
- SAD and WORST lower the gauge at the bottom left. When it is empty, the song stops.
- **Chance Time**: notes give double points and the gauge does not move. At the end there is a bonus if 80% of these notes or more are COOL or FINE.

Your rank is the share of COOL and FINE: 100% is PERFECT, 97% EXCELLENT, 95% GREAT, 85% STANDARD, and less is CHEAP. The song is cleared from STANDARD up.

Each song keeps the rules of its own game:

| | Songs of Extend | Songs of 2nd |
|---|---|---|
| Wrong button | The note is lost. | It costs a WORST, but you can still hit the note. |
| Other button during a held note | The held note is lost. | It costs a WORST, but the note is still held. |
| Help items | Five. Two of them make the song harder. | Six others |

+ or START opens the pause: RESUME, RETRY, TIMING, RETURN. After the song, the results show your notes, your score, your rank and the DIVA points you won. Below are HELP ITEM, RETRY and RETURN. When you have cleared all the songs of Extend, its staff credits start by themselves.

Custom DLCs have a single difficulty, *Play Edit*, and no help items.

## 6. Everything open, or to unlock

Everything is open from the start, so the shop has nothing left to sell you. To win things by playing, set **Shop items** to **Unlock** in Options. Then you buy modules, rooms and items with DIVA points, most of them after you clear certain songs. A help item is gone once you have used it. In the song list, a clip opens when you have cleared its song. In the Visual Library, a loading picture opens when you have seen it.

All the songs and their four difficulties stay open. The songs of the game give points with both settings.

## 7. Options

| Setting | What it does | At first |
|---|---|---|
| PV BGM | Volume of the songs and clips, 0 to 10 | 7 |
| SYSTEM BGM | Volume of the music of the menus | 7 |
| SE | Volume of the buttons and voices | 7 |
| Timing | From -200 to +200 ms. On time but judged late: go down. Judged early: go up. | 0 |
| Note signs | The signs of the game, or the buttons of your controller | Game |
| Opening video | When the title screen is left alone for 15 seconds, it shows a video or a song, in turn. Off: only songs. | On |
| Shop items | Open, or Unlock | Open |
| Picture size | Makes the picture smaller if your TV cuts its sides off. The game takes 4:3 or 16:9 from the settings of the console. | 100% |
| Buttons | The buttons of the notes, for the controller in use: see [Wii controllers](wii-controllers.md) | |
| Controllers | Which controller is used, and the DualShock 3 | Automatic |
| Erase the records | Erases scores and ranks. What you bought stays. | |

## 8. The HOME Menu

Press HOME at any time, even during a song. On the GameCube Controller, press Z and START together. Everything waits. **Wii Menu** leaves the game, **Title Screen** goes back to the title. Both ask first, then save. Some pages add a button of their own. The bottom shows the batteries of the Wii Remotes. Press HOME again to close it.

The Power and Reset buttons of the console also save before they stop the game.

## 9. Saves

- The game saves by itself, in the memory of the console: after a song, after a purchase, and when you leave a page. Do not turn the console off at that moment.
- The level editor does not save by itself.
- The game keeps your save twice, and a third time as it was when you started the game. If one of them is damaged or cannot be read, it uses another one by itself, and says so on the title screen. Your creations, your playlists and the records of the Custom DLCs are kept twice too.
- If the title screen says that the save cannot be read now, turn the console off and on again before you start a new game: the SD card or the USB drive may only have been slow.
- In the Wii Menu, the save is under Data Management, Save Data, Wii, with its name and a picture. **With a game made by version 3.0 or by a beta before 3.0.1 beta 8, do not open that page**: the Wii Menu deletes the save, whole. Make the game again and start it once, then the save is protected.
- If you made many creations in the level editor (18 or more), do not erase or move the save from that page: the Wii Menu may crash.
- Version 3.0 could put a good save aside by mistake. If there is one, **LOAD GAME** asks whether you want to use it again.
- If you make the game again, for example with other Custom DLCs, you keep your save.

## 10. What is missing

The PSP games have these, and the Wii game does not:

- lyrics on the screen;
- the ad hoc mode, the profile, the friends, and the player titles to win;
- photos;
- the import of PSP editor data, inside the game. PrimaPort can add levels of the first game: see [Custom DLCs](custom-dlcs.md).

Six songs are in both PSP games. Here you find each of them once, in its Extend version. The English texts are our own.
