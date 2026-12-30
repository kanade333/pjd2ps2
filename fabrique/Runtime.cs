// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The programs that some ports need and that this tool does not contain: downloaded from the site of their author, only when asked.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.IO.Compression;
using System.Net;
using System.Security.Cryptography;
using System.Threading;
using System.Windows.Forms;

namespace PrimaPort
{

// wit (Wiimms ISO Tools), by Dirk Clemens, GPL 2: writes the Wii disc
static class Wit
{
    public const string Adresse = "https://wit.wiimm.de/download/wit-v3.05a-r8638-cygwin64.zip", Site = "wit.wiimm.de";
    public const int Octets = 14895025;
    const string Archive = "049670558970f0cea2796d68e0ba1e48491474b5708bf12a95ab8a185f4e59c1";      // SHA-256 of the file above
    const string Exe = "46026c652117628a25882a9c2615844c5054e347ed5144bb78fbf8c8285e3e83";          // and of the wit.exe it holds

    public static string Dossier { get { return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "PrimaPort", "wit-3.05a"); } }
    public static string Chemin { get { return Path.Combine(Dossier, "wit.exe"); } }

    static string Empreinte(string f)
    {
        using (SHA256 h = SHA256.Create())
        using (FileStream s = File.OpenRead(f))
            return BitConverter.ToString(h.ComputeHash(s)).Replace("-", "").ToLowerInvariant();
    }

    public static bool Installe()
    {
        try { return File.Exists(Chemin) && Empreinte(Chemin) == Exe; }
        catch (Exception) { return false; }
    }

    // -> "" or the code of a sentence. "temp": a file of ours; "part": 0 to 1, returns false to give up
    static string Telecharger(string temp, Func<double, bool> part)
    {
        try
        {
            ServicePointManager.SecurityProtocol |= SecurityProtocolType.Tls12;
            HttpWebRequest q = (HttpWebRequest)WebRequest.Create(Adresse);
            q.UserAgent = "PrimaPort";
            q.AllowAutoRedirect = false;
            q.Timeout = q.ReadWriteTimeout = 60000;         // this site can take half a minute to answer
            using (HttpWebResponse r = (HttpWebResponse)q.GetResponse())
            using (Stream s = r.GetResponseStream())
            using (FileStream f = File.Create(temp))
            {
                if (r.StatusCode != HttpStatusCode.OK)
                    return "r_reseau";
                byte[] b = new byte[65536];
                int fait = 0;
                for (int n; (n = s.Read(b, 0, b.Length)) > 0; )
                {
                    fait += n;
                    if (fait > Octets)
                        return "r_autre";
                    f.Write(b, 0, n);
                    if (!part((double)fait / Octets))
                        return "arrete";
                }
                if (fait < Octets)
                    return "r_reseau";
            }
            return Empreinte(temp) == Archive ? "" : "r_autre";
        }
        catch (WebException) { return "r_reseau"; }
        catch (IOException e) { return (e.HResult & 0xFFFF) == 112 ? "r_place" : "r_reseau"; }
    }

    // The same file, already on this computer
    static bool Copier(string f, string temp)
    {
        try
        {
            if (!File.Exists(f) || Empreinte(f) != Archive)
                return false;
            File.Copy(f, temp, true);
            return true;
        }
        catch (IOException) { return false; }
        catch (UnauthorizedAccessException) { return false; }
    }

    // One or the other, then its files are put in their folder. "fichier": the file chosen; null: from its site, unless it is next to this program
    public static string Prendre(string fichier, string temp, Func<double, bool> part)
    {
        string mot = Copier(fichier ?? Path.Combine(AppDomain.CurrentDomain.BaseDirectory, Path.GetFileName(Adresse)), temp) ? "" : fichier != null ? "r_pas_lui" : "r_reseau";
        for (int essai = 0; essai < 3 && mot == "r_reseau"; essai++)
            mot = part(0) ? Telecharger(temp, part) : "arrete";
        if (mot != "")
            return mot;
        try
        {
            // only what is used: wit.exe last, so that a folder half filled never counts as installed
            Directory.CreateDirectory(Dossier);
            using (ZipArchive z = ZipFile.OpenRead(temp))
                for (int tour = 0; tour < 2; tour++)
                    foreach (ZipArchiveEntry e in z.Entries)
                    {
                        bool exe = e.Name == "wit.exe", utile = e.FullName.Contains("/bin/") && e.Name.EndsWith(".dll") || e.Name == "gpl-2.0.txt" || e.Name == "wit-source.txt";
                        if (tour == 0 ? utile : exe)
                            e.ExtractToFile(Path.Combine(Dossier, e.Name), true);
                    }
            return Installe() ? "" : "r_ecrire";
        }
        catch (Exception) { return "r_ecrire"; }
        finally
        {
            try { File.Delete(temp); }
            catch (Exception) { }
        }
    }
}

// One program of the Runtime page: its name, what it is for, its state, and the two ways to get it
sealed class SectionProgramme : Section
{
    public string Nom = "", Detail = "", Mot = "";
    public Color Teinte = Style.Doux;
    public double Part = -1;            // 0 to 1 during the download
    public bool Installe, Vu;           // Vu: its state is known
    public readonly Bouton Prendre = new Bouton(14.5), Importer = new Bouton(14.5);
    Rectangle plaque;

    public SectionProgramme()
    {
        Prendre.Principal = true;
        Importer.TabIndex = 1;
        Controls.Add(Prendre);
        Controls.Add(Importer);
    }

    protected override int Remplir(int x, int y, int large, int plus)
    {
        int m = Style.P(22), h = Style.P(78) + (Installe ? 0 : Style.P(8) + Style.Hauteur(Mot, Style.Police(14, false), large - 2 * m)), l = Style.P(132);
        bool boutons = Vu && !Installe && Part < 0;
        Prendre.Visible = Importer.Visible = boutons;
        Poser(Prendre, x + m, y + h + Style.P(18), l, Style.P(42));
        Poser(Importer, x + m + l + Style.P(14), y + h + Style.P(18), l, Style.P(42));
        plaque = new Rectangle(x, y, large, h + (boutons ? Style.P(60) : Part >= 0 ? Style.P(26) : 0) + m);
        return plaque.Height;
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        Graphics g = e.Graphics;
        Style.Soigner(g);
        Style.Plaque(g, plaque, Style.P(14), Color.FromArgb(78, 58, 92, 98), Color.FromArgb(78, 26, 42, 46), Installe ? Color.FromArgb(110, Style.Vert) : Color.FromArgb(60, 176, 240, 234));
        int m = Style.P(22), x = plaque.X + m, y = plaque.Y + Style.P(20), large = plaque.Width - 2 * m;
        Style.Texte(g, Nom, Style.Police(20, true), new Rectangle(x, y, large, Style.P(28)), Style.Clair, Style.Gauche | TextFormatFlags.VerticalCenter);
        if (Installe)
            Style.Texte(g, "\u2713 " + Mot, Style.Police(16, true), new Rectangle(x, y, large, Style.P(28)), Teinte, TextFormatFlags.Right | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding);
        Style.Texte(g, Detail, Style.Police(14, false), new Rectangle(x, y + Style.P(32), large, Style.P(24)), Style.Doux, Style.Gauche | TextFormatFlags.EndEllipsis);
        if (!Installe)
            Style.Texte(g, Mot, Style.Police(14, false), new Rectangle(x, plaque.Y + Style.P(86), large, plaque.Height), Teinte, Style.Gauche | Style.Lignes);
        if (Part >= 0)
        {
            RectangleF b = new RectangleF(x, plaque.Bottom - m - Style.P(6), large, Style.P(6));
            Barre(g, b, Color.FromArgb(60, 134, 158, 160));
            b.Width = Math.Max(b.Height, b.Width * (float)Part);
            Barre(g, b, Style.Lampe);
        }
    }

    static void Barre(Graphics g, RectangleF r, Color c)
    {
        using (GraphicsPath p = Style.Arrondi(r, r.Height / 2))
        using (SolidBrush b = new SolidBrush(c))
            g.FillPath(b, p);
    }
}
}
