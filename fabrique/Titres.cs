// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The 27 levels of the two official packs of the first Project DIVA (PSP), told apart by their digest, and the titles that their songs are known by in English.
// Only for those who ask for them, on the page of the Wii (Fenetre.cs): otherwise these levels keep the titles that they have on the PSP.
using System;
using System.Collections.Generic;

namespace PrimaPort
{

static class Titres
{
    static readonly Dictionary<string, string> anglais = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
    {
        // as SEGA writes them in its own games outside Japan
        {"9fb57373", "Though My Song Has No Form"},
        {"b287a327", "Two-Sided Lovers"},
        {"a1a17b1e", "Two Breaths Walking"},
        {"f25e6621", "Puzzle"},
        {"62a97f4e", "*Hello, Planet."},
        {"5baf80fe", "To the End of Infinity"},
        {"06d656d3", "Luka Luka ★ Night Fever"},
        // the English title that the author gave the song
        {"5de665c9", "MobiRe:Sensation"},
        {"5f55960a", "THE WANDERLAST (A.R.MAGE-EDIT)"},
        {"ae3fa42a", "Crimson Leaf"},
        // no official one: the title that the reference sites give (Vocaloid Lyrics Wiki, VocaDB)
        {"9279426f", "I Like You, I Love You"},
        {"6180f768", "Self-Hatred"},
        {"cdcab276", "Why Don't You Call Me Yet?"},
        {"0ae37feb", "Gonna Outrun You for Good!♪"},
        {"66a3464e", "Sandscraper -Desert Express Line-"},
        {"897ad381", "Princess Round Dance Songs"},
        // nothing to translate, only Japanese letters: a name, and the wide figures and letters of the PSP
        {"04b8a3cd", "Toeto"},
        {"f61384d3", "1/6 -d2 mix-"}
        // and those that are in our letters already: celluloid, SPiCa, Alice, RING×RING×RING, Transmit, RIP=RELEASE, Palette, filozofio, No Logic
    };

    // "" for any other level
    public static string De(string empreinte)
    {
        string r;
        return anglais.TryGetValue(empreinte, out r) ? r : "";
    }
}
}
