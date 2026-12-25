// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// Every text of the window.
using System.Collections.Generic;
using System.Globalization;

static class T
{
    public const string Nom = "pjd2ps2";

    static readonly Dictionary<string, string> Tout = new Dictionary<string, string> {
        {"sous_titre", "Turns your own PSP game into a disc for your PS2"},
        {"dump", "Your PSP game"},
        {"dump_vide", "Drop the image of your own Hatsune Miku: Project DIVA UMD here (.iso or .cso), or click to pick it."},
        {"dump_lecture", "Checking this image… {0}%"},
        {"dump_bon", "Game recognized, exact copy of the disc"},
        {"dump_autre", "Right game, but not an exact copy of the disc"},
        {"dump_reserve", "This image was modified, or parts of it are missing. It may still work, without any guarantee."},
        {"sortie", "Where to save the PS2 disc"},
        {"mien", "This is a copy of my own disc, and I will keep the result to myself."},
        {"pied", "Independent fan project, not affiliated with SEGA, Crypton Future Media or Sony. Nothing from the game is supplied: it all comes from your copy."},
        {"nom", "My PS2 disc"},
        {"changer", "click to change"},
        {"fabriquer", "Create"},
        {"arreter", "Stop"},
        {"recommencer", "Make another one"},
        {"ouvrir", "Open folder"},
        {"apropos", "About"},
        {"licences", "Licenses"},
        {"retour", "Back"},
        {"details", "Copy details"},
        {"copie", "Details copied"},
        {"lecture", "Reading your game"},
        {"donnees", "Converting songs, dances and stages"},
        {"disque", "Writing the PS2 disc"},
        {"preparation", "Getting ready"},
        {"reste_min", "about {0} min left"},
        {"reste_s", "about {0} s left"},
        {"presque", "almost done"},
        {"fini", "It's ready!"},
        {"fini_detail", "{0} ({1} MB), made in {2}."},
        {"sans_intro", "Without the intro video: it could not be converted."},
        {"arrete", "Stopped. Nothing was kept."},
        {"quitter", "The disc is not finished yet. Stop everything?"},
        {"sans_dossier", "No folder can be used for temporary files, not even {0}. Check the TEMP setting of Windows, then try again."},
        {"filtre_dump", "PSP game image (*.iso, *.cso)|*.iso;*.cso|All files|*.*"},
        {"filtre_sortie", "PS2 disc (*.iso)|*.iso"},
        {"memes", "Pick another name: this file is your PSP game."},

        // refusals: the codes come from outils/convertir.py, which reads its sentences here, one per line, when it is run by hand
        {"e_memes", "Pick another name: this file is your PSP game."},
        {"e_pas_iso", "This file is not a disc image."},
        {"e_pas_psp", "This is a disc image, but not one of a PSP game."},
        {"e_autre_jeu", "This is another game: {0}. The first Project DIVA on PSP is needed, ULJM-05472."},
        {"e_version", "Right game, but a version this tool does not know ({0}). It knows version 1.01."},
        {"e_autre_image", "Right game, but not an exact copy of the disc: this image was modified or is damaged. Use an exact image of your own disc."},
        {"e_incomplet", "Files are missing from this image: {0}. Use a complete image of your own disc."},
        {"e_coupe", "This image ends too early. Use a complete image of your own disc."},
        {"e_abime", "This image is damaged. Use an intact image of your own disc."},
        {"e_compresse", "This compressed format is not supported. Turn it back into an .iso first."},
        {"e_format", "This kind of .cso is not supported. Turn it back into an .iso first."},
        {"e_image", "Your PSP image could not be read. Check that it is still there and that no other program is using it: {0}"},
        {"e_sortie", "The PS2 disc could not be saved there. Pick another place, or close the program that is using it: {0}"},
        {"e_occupe", "Another window is already making this disc. Let it finish, or pick another name."},
        {"e_place", "Drive {0} is full. Free some space on it, then try again."},
        {"e_juste", "Drive {0} is too full: about {1} GB must be free."},
        {"e_inattendue", "Something broke inside the tool. Try again, or copy the details so it can be looked into."},
    };

    public static string De(string cle, params object[] valeurs)
    {
        string s;
        if (!Tout.TryGetValue(cle, out s))
            s = cle;
        return valeurs.Length == 0 ? s : string.Format(CultureInfo.InvariantCulture, s, valeurs);
    }
}
