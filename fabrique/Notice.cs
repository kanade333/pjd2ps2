// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// The text pages of the window.
static class Notice
{
    const string Attente =
        "You can keep using your computer: this tool gives way to other programs.\n\n" +
        "Everything happens here, on your PC. Nothing is sent over the Internet, and your PSP image is not modified.\n\n" +
        "Working files are deleted at the end.";

    const string Jouer =
        "On a PC, with PCSX2 and the BIOS of your own console: drag the disc into the PCSX2 window.\n\n" +
        "On a PS2 with Open PS2 Loader: use its version 1.2.0 Beta or newer (an SD card in an MX4SIO adapter works too, in the second memory card slot). With uLaunchELF and a USB stick (FAT32): open the disc in Windows, copy everything into a PORTAGE folder at the root of the " +
        "stick, then run mass:/PORTAGE/PORTAGE.ELF.\n\n" +
        "This disc contains copyrighted works: keep it to yourself, do not share it.";

    const string Apropos =
        "Free software, free of charge, under the GNU GPL 3 or later: you can study it, change it and pass it on, with its source code. This " +
        "license covers our code, not the game nor the disc it makes. The song that comes with it, “myself theme”, has its own terms (songs.txt).\n\n" +
        "Fan project, neither made nor endorsed by SEGA, Crypton Future Media or Sony. Names are only given to say what the tool works with. It " +
        "contains no file from the game. In the game's program, it only looks for the lyrics, and only if your image holds it unencrypted.\n\n" +
        "This software uses libraries from the FFmpeg project under the LGPLv2.1 or later (ffmpeg.org), Python (PSF License 2) and, on the console, " +
        "PS2SDK (Academic Free License 2.0: by taking this tool, you accept it) with audsrv, © 2005 ps2dev (GNU Library GPL 2). This software is " +
        "based in part on the work of the Independent JPEG Group. Authors and full texts: “Licenses”. No warranty.";

    public static string De(string page) { return page == "attente" ? Attente : page == "jouer" ? Jouer : Apropos; }
}
