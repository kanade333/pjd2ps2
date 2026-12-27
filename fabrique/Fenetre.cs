// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// The window: choose the game, choose where to save the disc, build.
using System;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Runtime.Versioning;
using System.Text;
using System.Threading;
using System.Windows.Forms;

[assembly: AssemblyTitle(T.Nom)]
[assembly: AssemblyProduct(T.Nom)]
[assembly: AssemblyDescription("Turns your own PSP game into a disc for your PS2")]
[assembly: AssemblyVersion("2.0.0.0")]
[assembly: TargetFramework(".NETFramework,Version=v4.6.2")]      // from this version on, a path can be longer than 260 characters
[assembly: DefaultDllImportSearchPaths(DllImportSearchPath.System32)]

static class Programme
{
    [DllImport("kernel32.dll")] static extern bool SetDefaultDllDirectories(int ou);

    [STAThread]
    static void Main(string[] a)
    {
        // Libraries come from Windows only, never from the download folder the exe may be in. Not with Wine (Linux): its .NET, which comes
        // from Mono, would not find any of them any more, and the window could not open
        if (Type.GetType("Mono.Runtime") == null)
            SetDefaultDllDirectories(0x800);
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        using (Graphics g = Graphics.FromHwnd(IntPtr.Zero))
            Style.E = g.DpiX / 96;
        string premier = null, but = null;      // an image dropped on the icon of the tool; --output=file.iso: where to save the disc
        foreach (string x in a)                 // of several images, only the first one counts: the others are never written to
            if (x.StartsWith("--output="))
                but = x.Length > 9 ? x.Substring(9) : null;
            else if (premier == null && x != "")
                premier = x;
        Fenetre f;
        try { f = new Fenetre(premier, but); }
        catch (Exception e)                     // no window to say it in
        {
            MessageBox.Show(e.Message, T.Nom, MessageBoxButtons.OK, MessageBoxIcon.Error);
            return;
        }
        Application.ThreadException += delegate(object o, ThreadExceptionEventArgs e) { f.Casse(e.Exception); };
        Application.Run(f);
    }
}

sealed class Fenetre : Form
{
    enum Page { Choix, Travail, Fini }
    const double GO = 1 << 30;

    readonly Atelier atelier = new Atelier();
    readonly Disque disque = new Disque();
    readonly Carte dump = new Carte(), sortie = new Carte();
    readonly Case mien = new Case();
    readonly Bouton agir = new Bouton(17), second = new Bouton(13), apropos = new Bouton(12), licences = new Bouton(13);
    readonly Label titre = new Label(), sousTitre = new Label(), etape = new Label(), detail = new Label(), page = new Label(), pied = new Label();
    readonly System.Windows.Forms.Timer horloge = new System.Windows.Forms.Timer();
    Bitmap fond;
    Page ou;
    string cheminDump, cheminSortie, erreurDump = "", journal = "", panne = "", ouverte = "";
    string[] champsDump = new string[0], champsPanne = new string[0];
    bool regarde, exacte, arrete, muet;       // muet: no intro video on the disc
    int controle;               // share of the game image already checked, in hundredths
    int essai;                  // number of the last check: late answers are thrown away
    Travail travail, controleur;
    Stopwatch depuis = new Stopwatch(), pas = Stopwatch.StartNew();
    double part, reste = -1;
    string quoi = "";
    long octets;

    public Fenetre(string premier, string but)
    {
        AutoScaleMode = AutoScaleMode.None;
        Text = T.Nom;
        ClientSize = new Size(Style.P(900), Style.P(560));
        FormBorderStyle = FormBorderStyle.FixedSingle;
        MaximizeBox = false;
        StartPosition = FormStartPosition.CenterScreen;
        BackColor = Style.Bas;
        try { Icon = Icon.ExtractAssociatedIcon(Assembly.GetExecutingAssembly().Location); }
        catch (ArgumentException) { }           // started from a network folder: no icon
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint, true);

        Placer(titre, 38, 26, 520, 46, 30, true, Style.Clair);
        Placer(sousTitre, 42, 72, 560, 24, 14, false, Style.Doux);
        Placer(etape, 40, 420, 330, 26, 16, true, Style.Clair);
        Placer(detail, 40, 448, 330, 80, 13, false, Style.Doux);
        Placer(page, 412, 128, 448, 330, 13.5, false, Style.Clair);
        Placer(pied, 40, 527, 820, 31, 11.5, false, Color.FromArgb(140, 128, 172));      // two lines with the wider fonts of other systems
        etape.TextAlign = detail.TextAlign = ContentAlignment.TopCenter;
        disque.Bounds = Boite(50, 108, 310, 310);
        Controls.Add(disque);

        dump.Numero = "1";
        dump.Click += delegate { Choisir(); };
        sortie.Numero = "2";
        sortie.Click += delegate { ChoisirSortie(); };
        mien.CheckedChanged += delegate { Ecrire(); };
        agir.Principal = true;
        agir.Click += delegate { Agir(); };
        second.Click += delegate { Second(); };
        apropos.Click += delegate { Ouvrir(ouverte == "apropos" ? "" : "apropos"); };
        licences.Click += delegate { atelier.Sortir(); Montrer("\"" + atelier.Chemin("licenses") + "\""); };
        apropos.Bounds = Boite(794, 30, 86, 34);
        dump.Bounds = Boite(404, 112, 460, 92);
        sortie.Bounds = Boite(404, 214, 460, 92);
        mien.Bounds = Boite(404, 318, 460, 48);
        licences.Bounds = Boite(392, 478, 170, 46);
        Controls.AddRange(new Control[] {dump, sortie, mien, agir, second, licences, apropos});
        foreach (Control c in new Control[] {this, dump, sortie, mien, disque})
        {
            c.AllowDrop = true;
            c.DragEnter += Survol;
            c.DragOver += Survol;
            c.DragLeave += delegate { Deposer(false); };
            c.DragDrop += Depot;
        }
        Control[] ordre = {dump, sortie, mien, agir, second, licences, apropos};
        for (int i = 0; i < ordre.Length; i++)
            ordre[i].TabIndex = i;

        cheminSortie = Complet(but) ?? Path.GetFullPath(Libre(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory)));
        horloge.Interval = 33;
        horloge.Tick += delegate { Battre(); };
        Shown += delegate
        {
            horloge.Start();
            if (premier != null)
                PrendreDump(Complet(premier) ?? premier);
            else
                ThreadPool.QueueUserWorkItem(delegate       // ready before the person has chosen
                {
                    try { atelier.Sortir(); }
                    catch (Exception e) { Dire(delegate { if (!regarde) Casse(e); }); }
                });
            if (but != null && Complet(but) == null)
                Refuser("sortie", but);
        };
        Ecrire();
    }

    // null if Windows does not accept this path
    static string Complet(string x)
    {
        try { return x == null ? null : Path.GetFullPath(x); }
        catch (Exception) { return null; }
    }

    static Rectangle Boite(int x, int y, int l, int h) { return new Rectangle(Style.P(x), Style.P(y), Style.P(l), Style.P(h)); }

    void Placer(Label t, int x, int y, int l, int h, double taille, bool gras, Color c)
    {
        t.Bounds = Boite(x, y, l, h);
        t.Font = Style.Police(taille, gras);
        t.ForeColor = c;
        t.BackColor = Color.Transparent;
        t.UseMnemonic = false;
        Controls.Add(t);
    }

    // A name that does not exist yet
    static string Libre(string dossier)
    {
        for (int i = 1; ; i++)
        {
            string c = Path.Combine(dossier, i == 1 ? T.De("nom") + ".iso" : T.De("nom") + " (" + i + ").iso");
            if (!File.Exists(c) && !File.Exists(c + ".partiel"))        // nor is being made by another window
                return c;
        }
    }

    // ---- display ----
    void Ecrire()
    {
        titre.Text = T.Nom;
        pied.Text = T.De("pied");
        sousTitre.Text = T.De("sous_titre");
        apropos.Text = T.De(ouverte == "apropos" ? "retour" : "apropos");
        licences.Text = T.De("licences");
        mien.Text = T.De("mien");

        dump.Etat = regarde ? Etat.Attente : erreurDump != "" ? Etat.Mauvais : cheminDump == null ? Etat.Vide : exacte ? Etat.Bon : Etat.Reserve;
        dump.Titre = T.De(dump.Etat == Etat.Bon ? "dump_bon" : dump.Etat == Etat.Reserve ? "dump_autre" : "dump");
        dump.Detail = regarde ? T.De("dump_lecture", controle) : erreurDump != "" ? T.De("e_" + erreurDump, champsDump) : dump.Etat == Etat.Reserve ? T.De("dump_reserve") : cheminDump ?? T.De("dump_vide");
        sortie.Titre = T.De("sortie");
        sortie.Etiquette = T.De("changer");
        sortie.Detail = cheminSortie;
        dump.Chemin = dump.Etat == Etat.Bon;
        sortie.Chemin = true;
        foreach (Carte c in new[] {dump, sortie})
        {
            c.AccessibleName = c.Titre;
            c.AccessibleDescription = c.Detail;
            c.Invalidate();
        }

        bool choix = ou == Page.Choix && ouverte == "";
        dump.Visible = sortie.Visible = mien.Visible = choix;
        licences.Visible = ouverte != "";
        page.Visible = ouverte != "" || ou != Page.Choix;
        agir.Visible = ouverte == "" && ou != Page.Travail;
        second.Visible = ouverte == "" && (ou != Page.Choix || panne != "" && !arrete);
        agir.Bounds = Boite(ou == Page.Fini ? 404 : 604, 466, 260, 58);
        second.Bounds = ou == Page.Travail ? Boite(694, 474, 170, 46) : ou == Page.Fini ? Boite(676, 472, 188, 46) : Boite(404, 472, 180, 46);
        agir.Text = T.De(ou == Page.Fini ? "ouvrir" : "fabriquer");
        agir.Enabled = ou == Page.Fini || mien.Checked && (dump.Etat == Etat.Bon || dump.Etat == Etat.Reserve);
        second.Text = T.De(ou == Page.Travail ? "arreter" : ou == Page.Fini ? "recommencer" : "details");
        page.Bounds = Boite(412, 128, 448, ouverte != "" ? 330 : 308);      // above the buttons, whose height varies
        page.Text = ouverte != "" ? Notice.De(ouverte) : ou == Page.Fini ? Notice.De("jouer") : ou == Page.Travail ? Notice.De("attente") : "";
        Avancement();
        Invalidate();
    }

    void Avancement()
    {
        disque.Tourne = ou == Page.Travail;
        disque.Fini = ou == Page.Fini;
        disque.Part = ou == Page.Fini ? 1 : ou == Page.Travail ? part : 0;
        disque.Milieu = ou == Page.Fini ? "PS2" : ou == Page.Travail ? (int)(100 * part) + "%" : "";
        string e = "", d = "";
        if (ou == Page.Travail)
        {
            e = T.De(quoi == "" ? "preparation" : quoi);
            d = reste < 0 ? "" : reste < 4 ? T.De("presque") : reste < 90 ? T.De("reste_s", Math.Max(5, (int)Math.Round(reste / 5) * 5)) : T.De("reste_min", (int)Math.Round(reste / 60));
        }
        else if (ou == Page.Fini)
        {
            e = T.De("fini");
            d = T.De("fini_detail", Path.GetFileName(cheminSortie), octets / 1000000, Duree(depuis.Elapsed)) + (muet ? "\n" + T.De("sans_intro") : "");
        }
        else if (panne != "")
            e = T.De(arrete ? "arrete" : "e_" + panne, champsPanne);
        // a long sentence wraps to the second line
        bool longue = e.Length > 34;
        etape.ForeColor = panne != "" && !arrete && ou == Page.Choix ? Style.Rouge : Style.Clair;
        Mettre(etape, longue ? "" : e);
        Mettre(detail, longue ? e + (d == "" ? "" : "\n" + d) : d);
        detail.ForeColor = longue && ou == Page.Choix && !arrete ? Color.FromArgb(255, 196, 188) : Style.Doux;
    }

    static void Mettre(Label l, string s) { if (l.Text != s) l.Text = s; }
    static string Duree(TimeSpan t) { return t.TotalMinutes < 1 ? (int)t.TotalSeconds + " s" : (int)t.TotalMinutes + " min " + t.Seconds.ToString("00") + " s"; }

    void Battre()
    {
        double dt = Math.Min(.2, pas.Elapsed.TotalSeconds);
        pas.Restart();
        if (WindowState != FormWindowState.Minimized)
            disque.Avancer(dt);
        if (ou == Page.Travail && part > .04)
        {
            double t = depuis.Elapsed.TotalSeconds, r = t / part * (1 - part);
            reste = reste < 0 ? r : reste + (r - reste) * Math.Min(1, dt * .5);
            Avancement();
        }
    }

    protected override void OnPaintBackground(PaintEventArgs e)
    {
        if (fond == null || fond.Size != ClientSize)
        {
            if (fond != null)
                fond.Dispose();
            fond = new Bitmap(ClientSize.Width, ClientSize.Height);
            using (Graphics g = Graphics.FromImage(fond))
            {
                Style.Soigner(g);
                Style.Fond(g, ClientSize);
            }
        }
        e.Graphics.DrawImageUnscaled(fond, 0, 0);
        if (page.Visible)
        {
            Rectangle r = page.Bounds;
            r.Inflate(Style.P(16), Style.P(14));
            Style.Soigner(e.Graphics);
            Style.Plaque(e.Graphics, r, Style.P(14), Color.FromArgb(70, 128, 104, 182), Color.FromArgb(70, 66, 50, 112), Color.FromArgb(60, 230, 214, 255));
        }
    }

    protected override void OnHandleCreated(EventArgs e)
    {
        base.OnHandleCreated(e);
        int oui = 1, couleur = Style.Haut.R | Style.Haut.G << 8 | Style.Haut.B << 16;
        try
        {
            DwmSetWindowAttribute(Handle, 20, ref oui, 4);          // dark title bar
            DwmSetWindowAttribute(Handle, 35, ref couleur, 4);      // and in the background color (Windows 11)
        }
        catch (DllNotFoundException) { }
    }

    // ---- choices ----
    void Survol(object o, DragEventArgs e)
    {
        bool bon = ou == Page.Choix && e.Data.GetDataPresent(DataFormats.FileDrop);
        e.Effect = bon ? DragDropEffects.Copy : DragDropEffects.None;
        Deposer(bon);
    }

    void Deposer(bool passe)
    {
        if (dump.Depose != passe)
        {
            dump.Depose = passe;
            dump.Invalidate();
        }
    }

    void Depot(object o, DragEventArgs e)
    {
        Deposer(false);
        string[] f = e.Data.GetData(DataFormats.FileDrop) as string[];
        if (f == null || f.Length == 0 || ou != Page.Choix)
            return;
        ouverte = "";
        BeginInvoke((Action)delegate { PrendreDump(f[0]); });
    }

    void Choisir()
    {
        using (OpenFileDialog d = new OpenFileDialog())
        {
            d.Filter = T.De("filtre_dump");
            d.Title = T.De("dump");
            if (d.ShowDialog(this) == DialogResult.OK)
                PrendreDump(d.FileName);
        }
    }

    void ChoisirSortie()
    {
        using (SaveFileDialog d = new SaveFileDialog())
        {
            d.Filter = T.De("filtre_sortie");
            d.Title = T.De("sortie");
            d.DefaultExt = "iso";
            d.InitialDirectory = Path.GetDirectoryName(cheminSortie);
            d.FileName = Path.GetFileName(cheminSortie);
            if (d.ShowDialog(this) != DialogResult.OK)
                return;
            if (string.Equals(d.FileName, cheminDump, StringComparison.OrdinalIgnoreCase))
            {
                MessageBox.Show(this, T.De("memes"), Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            cheminSortie = d.FileName;
            panne = "";
            Ecrire();
        }
    }

    void PrendreDump(string x)
    {
        cheminDump = x;
        erreurDump = panne = "";
        Regarder();
    }

    void Regarder()
    {
        int n = ++essai;
        regarde = true;
        controle = 0;
        Ecrire();
        string[] reponse = {"erreur", "inattendue"};
        if (controleur != null)
            controleur.Arreter();
        Travail t = controleur = new Travail(atelier, new[] {cheminDump, "-", "verifier"});
        t.Ligne += delegate(string[] l)
        {
            if (l[0] == "etape" && l.Length > 2)
                Dire(delegate { if (n == essai) { controle = (int)(100 * Nombre(l[2])); Ecrire(); } });
            else
                reponse = l;
        };
        t.Fini += delegate { Dire(delegate { if (n == essai) Repondre(reponse, t.Erreurs); }); };
        ThreadPool.QueueUserWorkItem(delegate
        {
            try { atelier.Lancer(t); }
            catch (Exception e) { Dire(delegate { if (n == essai) Repondre(Erreur(e), e.ToString()); }); }
        });
    }

    void Repondre(string[] l, string erreurs)
    {
        regarde = false;
        controleur = null;
        erreurDump = "";
        exacte = l[0] == "bon" && l.Length > 1 && l[1] == "exacte";
        if (l[0] != "bon")
        {
            erreurDump = l.Length > 1 ? l[1] : "inattendue";
            champsDump = new[] {l.Length > 2 ? l[2] : ""};
            if (erreurDump == "inattendue")
            {
                panne = erreurDump;
                journal = string.Join(" ", l) + "\r\n" + erreurs;
            }
        }
        Ecrire();
    }

    static double Nombre(string s) { return double.Parse(s, System.Globalization.CultureInfo.InvariantCulture); }

    static void Montrer(string quoi)
    {
        Process.Start(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "explorer.exe"), quoi);
    }

    // ---- build ----
    void Agir()
    {
        if (ou == Page.Fini)
        {
            Montrer("/select,\"" + cheminSortie + "\"");
            return;
        }
        if (string.Equals(Path.GetFullPath(cheminDump), Path.GetFullPath(cheminSortie), StringComparison.OrdinalIgnoreCase))
        {
            MessageBox.Show(this, T.De("memes"), Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        string temp = Path.GetPathRoot(atelier.Dossier), but = Path.GetPathRoot(Path.GetFullPath(cheminSortie));
        bool meme = string.Equals(temp, but, StringComparison.OrdinalIgnoreCase);
        foreach (string x in meme ? new[] {temp} : new[] {temp, but})
        {
            double faut = (x == temp ? 3.2 : 0) + (x == but || meme ? 1.3 : 0);
            try
            {
                if (new DriveInfo(x).AvailableFreeSpace >= faut * GO)
                    continue;
            }
            catch (ArgumentException) { continue; }     // network folder: we will find out
            catch (IOException) { continue; }
            Refuser("juste", x.TrimEnd('\\'), faut.ToString("0.0", CultureInfo.InvariantCulture));
            return;
        }
        panne = "";
        arrete = false;
        part = 0;
        reste = -1;
        quoi = "";
        ou = Page.Travail;
        depuis.Restart();
        SetThreadExecutionState(0x80000001);            // no sleep mode during this time
        string[] fin = {"erreur", "inattendue"};
        travail = new Travail(atelier, new[] {cheminDump, cheminSortie, "verifiee=" + (exacte ? "exacte" : "autre"), "travail=" + atelier.Chemin("travail"),
                                              "programme=" + atelier.Chemin("portage.elf"), "processus=" + Processus()});
        travail.Ligne += delegate(string[] l)
        {
            if (l[0] == "etape" && l.Length > 2)
                Dire(delegate { quoi = l[1]; part = Math.Max(part, Nombre(l[2])); Avancement(); Progres(); });
            else
                fin = l;
        };
        travail.Fini += delegate(int code) { atelier.Vider(); Dire(delegate { Finir(fin, code); }); };
        try { atelier.Lancer(travail); }
        catch (Exception e)
        {
            SetThreadExecutionState(0x80000000);
            travail = null;
            ou = Page.Choix;
            Casse(e);
        }
        Ecrire();
    }

    // A process takes at most 200 MB: keep some for the rest of the computer
    static int Processus()
    {
        MEMOIRE m = new MEMOIRE();
        m.Taille = Marshal.SizeOf(m);
        double libre = GlobalMemoryStatusEx(ref m) ? m.Libre / GO : 2;
        return Math.Max(1, Math.Min(Math.Min(Environment.ProcessorCount, 24), (int)((libre - .7) / .22)));
    }

    void Finir(string[] l, int code)
    {
        SetThreadExecutionState(0x80000000);
        depuis.Stop();
        bool bon = l[0] == "fini";              // even if "Stop" came just after: the disc is there, complete
        arrete = travail.Arrete && !bon;
        journal = string.Join(" ", l) + " (" + code + ")\r\n" + travail.Erreurs;
        travail = null;
        if (bon)
        {
            octets = long.Parse(l[2]);
            muet = l.Length > 3;
            ou = Page.Fini;
        }
        else
        {
            ou = Page.Choix;
            panne = arrete || l.Length < 2 ? "inattendue" : l[1];
            champsPanne = new[] {l.Length > 2 ? l[2] : ""};
        }
        Progres();
        Ecrire();
        if (arrete)
            panne = "";
        if (!ContainsFocus)
            Clignoter();
    }

    void Second()
    {
        if (ou == Page.Travail)
            travail.Arreter();
        else if (ou == Page.Fini)
        {
            ou = Page.Choix;
            cheminSortie = Libre(Path.GetDirectoryName(cheminSortie));
            Ecrire();
        }
        else
        {
            try
            {
                Clipboard.SetText(T.Nom + " " + Assembly.GetExecutingAssembly().GetName().Version + ", " + Environment.OSVersion + "\r\n" + Anonyme(journal));
                second.Text = T.De("copie");
            }
            catch (ExternalException) { }       // another program holds the clipboard: click again
        }
    }

    // The log without anything personal: no name, no folders
    string Anonyme(string s)
    {
        string[] quoi = {atelier.Dossier, cheminDump, cheminSortie, Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), Environment.UserName, Environment.MachineName};
        string[] mis = {"(work folder)", "(game image)", "(PS2 disc)", "(home)", "(user)", "(computer)"};
        for (int i = 0; i < quoi.Length; i++)
            foreach (string x in new[] {quoi[i], (quoi[i] ?? "").Replace("\\", "\\\\"), (quoi[i] ?? "").Replace('\\', '/')})
                if (!string.IsNullOrEmpty(x))
                    s = System.Text.RegularExpressions.Regex.Replace(s, System.Text.RegularExpressions.Regex.Escape(x), mis[i], System.Text.RegularExpressions.RegexOptions.IgnoreCase);
        return s;
    }

    void Ouvrir(string x)
    {
        ouverte = x;
        Ecrire();
    }

    void Dire(Action a)
    {
        try { BeginInvoke(a); }
        catch (InvalidOperationException) { }           // the window has just been closed
    }

    protected override void OnFormClosing(FormClosingEventArgs e)
    {
        if (travail != null && e.CloseReason == CloseReason.UserClosing)
            e.Cancel = MessageBox.Show(this, T.De("quitter"), Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes;
        base.OnFormClosing(e);
    }

    // Everything stops here and not before: Windows can ask all programs to close, then give up
    protected override void OnFormClosed(FormClosedEventArgs e)
    {
        horloge.Stop();
        Hide();
        atelier.Fermer();
        base.OnFormClosed(e);
    }

    // An error nobody expected: say so in the window, with its details to copy, rather than in a box from Windows
    internal void Casse(Exception e)
    {
        journal = e.ToString() + "\r\n" + journal;
        if (ou == Page.Travail)
            return;             // the work goes on elsewhere: let it finish
        string[] l = Erreur(e);
        Refuser(l[1], l[2]);
    }

    // In the form of a line from convertir.py. When the window itself runs out of room, it is on the drive of the temporary files
    string[] Erreur(Exception e)
    {
        bool plein = (e.HResult & 0xFFFF) == 112;
        return new[] {"erreur", plein ? "place" : "inattendue", plein ? Path.GetPathRoot(atelier.Dossier).TrimEnd('\\') : ""};
    }

    void Refuser(string code, params string[] champs)
    {
        arrete = false;
        panne = code;
        champsPanne = champs;
        Ecrire();
    }

    // ---- Windows ----
    ITaskbarList3 barre;
    bool sansBarre;             // no taskbar to talk to: the progress bar on its button is only decoration
    void Progres()
    {
        if (sansBarre)
            return;
        try
        {
            if (barre == null)
            {
                barre = (ITaskbarList3)new Barre();
                barre.HrInit();
            }
            barre.SetProgressState(Handle, ou == Page.Travail ? 2 : 0);
            if (ou == Page.Travail)
                barre.SetProgressValue(Handle, (ulong)(1000 * part), 1000);
        }
        catch (Exception) { sansBarre = true; }
    }

    void Clignoter()
    {
        FLASH f = new FLASH();
        f.Taille = Marshal.SizeOf(f);
        f.Fenetre = Handle;
        f.Comment = 14;     // the taskbar, until the person comes back to the window
        f.Fois = 4;
        FlashWindowEx(ref f);
    }

    [ComImport, Guid("56FDF344-FD6D-11d0-958A-006097C9A090")] class Barre { }
    [ComImport, Guid("ea1afb91-9e28-4b86-90e9-9e9f8a5eefaf"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface ITaskbarList3
    {
        void HrInit(); void AddTab(IntPtr h); void DeleteTab(IntPtr h); void ActivateTab(IntPtr h); void SetActiveAlt(IntPtr h); void MarkFullscreenWindow(IntPtr h, bool b);
        void SetProgressValue(IntPtr h, ulong fait, ulong total);
        void SetProgressState(IntPtr h, int etat);
    }
    [StructLayout(LayoutKind.Sequential)] struct FLASH { public int Taille; public IntPtr Fenetre; public int Comment, Fois, Rythme; }
    [StructLayout(LayoutKind.Sequential)] struct MEMOIRE { public int Taille, Charge; public ulong Total, Libre, A, B, C, D, E; }
    [DllImport("user32.dll")] static extern bool FlashWindowEx(ref FLASH f);
    [DllImport("kernel32.dll")] static extern bool GlobalMemoryStatusEx(ref MEMOIRE m);
    [DllImport("kernel32.dll")] static extern uint SetThreadExecutionState(uint e);
    [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int quoi, ref int valeur, int taille);
}
