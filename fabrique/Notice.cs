// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The text pages of the window: paragraphs, one empty line between them. When a paragraph has two lines, the first one is its title.
namespace PrimaPort
{
static class Notice
{
    const string Attente =
        "You can keep using your computer: this tool gives way to other programs.\n\n" +
        "Everything happens here, on your PC. Nothing is sent over the Internet, and your PSP images are not modified.\n\n" +
        "Working files are deleted at the end.";

    const string Jouer =
        "On a PC\nWith PCSX2 and the BIOS of your own console: drag the disc into the PCSX2 window.\n\n" +
        "On a PS2, with Open PS2 Loader\nUse its version 1.2.0 Beta or newer (an SD card in an MX4SIO adapter works too, in the second memory card slot). Over the network, use a real memory card, not its virtual one (VMC). " +
        "Copy the disc into its DVD folder.\n\n" +
        "The cover in Open PS2 Loader\nIt is in the ART folder, made next to your disc. Copy this whole folder beside the DVD folder, on the same drive or shared folder, without renaming anything. " +
        "Then, in Open PS2 Loader: START, Display Settings, turn on Cover Art, and Save Changes.\n\n" +
        "On a PS2, with uLaunchELF\nWith a USB stick (FAT32): open the disc in Windows, copy everything into a PORTAGE folder at the root of the stick, then run mass:/PORTAGE/PORTAGE.ELF.\n\n";

    const string Logo =
        "PlayStation 2 logo\nTo see it, turn on “PS2 Logo” in the settings of Open PS2 Loader, or turn off Fast Boot in PCSX2.\n\n";

    const string Garder =
        "Keep it to yourself\nThis disc contains copyrighted works: do not share it.";

    const string JouerWii =
        "Copy the files\nCopy what is inside the folder to the root of the drive that USB Loader GX uses: “wbfs” holds the game, “apps” the covers. If your covers are on " +
        "the SD card, copy “apps” there. For WiiFlow, put the pictures of “wiiflow” in its own cover folders.\n\n" +
        "Start the game\nStart USB Loader GX on your own modified Wii. If the game stays on a black screen, choose IOS 249 in its settings.\n\n" +
        "Keep it to yourself\nThis game contains copyrighted works: do not share it.";

    const string Apropos =
        "Free software\nFree software, free of charge, under the GNU GPL 3 or later: you can study it, change it and pass it on, with its source code. This " +
        "license covers our code, not the game nor the disc it makes. The song that comes with it, “myself theme”, and the sounds of the HOME menu on the Wii have their own terms (songs.txt).\n\n" +
        "Fan project\nFan project, neither made nor endorsed by SEGA, Crypton Future Media, Sony or Nintendo. Names are only given to say what the tool works with. It " +
        "contains no file from the game. If your image holds the game's program unencrypted, it reads the texts of the menus, the settings and the lyrics in it. " +
        "Encrypted programs and encrypted official packs stay closed. Only saves and levels that you give are decrypted, with a key worked out from their own PARAM.SFO.\n\n" +
        "Made with\nThis software uses libraries from the FFmpeg project under the LGPLv2.1 or later (ffmpeg.org), Python (PSF License 2) and, on the console, " +
        "PS2SDK (Academic Free License 2.0: by taking this tool, you accept it) with audsrv, © 2005 ps2dev (GNU Library GPL 2). This software is " +
        "based in part on the work of the Independent JPEG Group. It also uses Pillow and FreeType and, on the Wii, libogc. " +
        "Tools reads kanji with JMdict and KANJIDIC, which belong to the Electronic Dictionary Research and Development Group (edrdg.org), under its licence (CC BY-SA 4.0). Authors and full texts: “Licenses”. No warranty.";

    const string Dlc =
        "What to give\nWhat the editor of the first Project DIVA saved on the PSP: folders named like ULJM05472EDIT00, on their own, in PSP\\SAVEDATA, on a whole memory card or in an archive (.zip, .7z, .rar), even inside another one. Those that are encrypted are decrypted by themselves. " +
        "The image (.iso) of an official pack works too: its levels come with their music. Your files are only read.\n\n" +
        "The music\nThe PSP takes it from the MUSIC folder of the memory card. Give it too: the file with the name of the level is found by itself, or the only one that comes with it. Otherwise you choose it, once: this choice is kept.\n\n" +
        "What cannot be added\nLevels that are damaged, or whose key cannot be proven, and those of other games. They are shown with the reason, and the others are added without them.\n\n" +
        "Many of them\nIn Tools, you can listen to levels with their notes, change their names, all at once if you like, and keep them in a library. “Add to disc” brings them here.\n\n" +
        "On your console\nUp to 64 levels, at the end of the song list: Free Play. On the Wii, they are in Edit too, and an option gives the official ones their English titles. They replace nothing, and each one keeps its own records.";

    const string Runtime =
        "What it is\nwit is needed for the Wii port only. It is free software (GNU GPL 2), and not part of PrimaPort.\n\n" +
        "Download\nTakes it from the site of its author, " + Wit.Site + " (15 MB).\n\n" +
        "Import\nWhen this site does not answer, takes the same file from your PC: wit-v3.05a-r8638-cygwin64.zip, still zipped. You can also drop it here.\n\n" +
        "Your privacy\nBoth check that it is exactly the expected file. Nothing else is downloaded, and nothing about you or your games is sent. Kept in: AppData\\Local\\PrimaPort";

    public static string De(string page)
    {
        return page == "runtime" ? Runtime : page == "dlc" ? Dlc : page == "attente" ? Attente : page == "jouer" ? Jouer + Garder : page == "jouer_logo" ? Jouer + Logo + Garder : page == "jouer_wii" ? JouerWii : Apropos;
    }
}
}
