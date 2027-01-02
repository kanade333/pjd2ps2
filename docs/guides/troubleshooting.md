# Troubleshooting

Look for the message, or for what happens. If nothing here helps, [open an issue](../../../../issues) with the log: "Show log", then "Copy log" or "Save log". The log
does not contain the paths of your files. Please attach no image, no level and no music.

## In the window, before or while the game is made

| What you see | What to do |
|---|---|
| "This is another game" | The PS2 port needs the first *Project DIVA* (`ULJM-05472`). The Wii port needs *2nd* and *Extend*, one of each |
| "Right game, but a version this tool does not know" | The PS2 port knows version 1.01 of the game |
| "Right game, but not an exact copy of the disc" | Your image was modified, or parts of it are missing. You can try: it may work, without any guarantee |
| "This image ends too early", "Files are missing", "This image is damaged" | The image is not complete. Use a complete image of your own disc |
| "This compressed format is not supported", "This kind of .cso is not supported" | Turn the image back into an `.iso` first |
| "One free program is needed first" (Wii) | Open the Runtime tab and click "Download" |
| "The download failed: its site is often too busy" | Try again later, or get `wit-v3.05a-r8638-cygwin64.zip` from [its author's site](https://wit.wiimm.de/) with your browser, then click "Import" |
| "wit could not write the disc" | Look at the Runtime tab: wit must be "Installed". An antivirus may be blocking it |
| "The logo needs a PS2 game" | Click "Import" and pick the image of a PS2 game of your own, or untick the box of the logo |
| "Drive ... is full", "Drive ... is too full" | Free the space that the message asks for. The files of the work go to the temporary folder of Windows, so its drive needs space too |
| "Another window is already making this disc" | Let it finish, or pick another name |
| "One of your Custom DLCs cannot be added" | Open "Custom DLCs": the list says why. See [Custom DLCs](custom-dlcs.md) |
| "Something broke inside the tool" | Try again. If it happens again, click "Copy details" and open an issue |

## On the PS2

| What happens | What to do |
|---|---|
| Black screen with Open PS2 Loader | Use its version 1.2.0 Beta or newer. Its betas from June to early October 2026 leave every game black on an SD card in an MX4SIO adapter: take another one |
| The game stops and says where | Take a photo of the screen and open an issue |
| "The game files cannot be read" | The network cable, the USB stick or the disc was cut off. Put it back. During a song, the pause then opens: choose Resume |
| "The memory card does not answer" | Push it back into its slot: the game goes on by itself |
| It freezes while saving, over the network | Use a real memory card instead of the virtual one (VMC) of Open PS2 Loader |
| No cover in Open PS2 Loader | Copy the whole `ART` folder beside the `DVD` folder, then turn on Cover Art in its settings: [guide](ps2-port.md) |
| No PlayStation 2 logo | Turn on "PS2 Logo" in Open PS2 Loader, or turn off Fast Boot in PCSX2 |

## On the Wii

| What happens | What to do |
|---|---|
| Black screen at the start | In the settings of this game in your loader, choose the custom IOS 249 |
| The game does not show up in the loader | The `wbfs` folder goes to the root of the drive that the loader uses |
| The large letters of the menus are mixed up | The pictures in your copy of 2nd or Extend are not the original ones, and the game was made with version 3.0 or older. Make it again with a newer version |
| No cover | USB Loader GX: copy `apps` to the root too, or to the SD card if your covers are there. WiiFlow: put the pictures of `wiiflow` in its own cover folders |
| DualShock 3: "not with this IOS" | Choose IOS 249 in the settings of this game in your loader |
| DualShock 3: "on: plug in its USB cable" although it is plugged in | Use the other USB port. Try another cable too: some of them only charge |
| "The save file could not be read. Its copy has been loaded." | Nothing else to do: the game keeps your save twice. If it comes back often, the SD card or the USB drive may be worn out |
| "The save file cannot be read now" | Turn the console off, check the SD card or the USB drive, and start again. Do not start a new game before that |
| The save was gone after Data Management was opened in the Wii Menu | The game was made with version 3.0, or with a beta before 3.0.1 beta 8: their saves lacked a file that the Wii Menu expects, and it deletes such a save. It cannot be brought back. Make the game again with a newer version |
| "Another save is still there" | It was put aside, by version 3.0 for example. Choose the one that you want to keep. If you chose the wrong one, **LOAD GAME** asks again at the next start |
| "Saving does not work here" | The game could not write its save. If your loader redirects the saves (EmuNAND), try without it for this game |

## Added levels

See [Custom DLCs](custom-dlcs.md#why-a-level-cannot-be-added).
