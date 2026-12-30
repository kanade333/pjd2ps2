// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The window: choose the game, choose where to save the disc, build.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Runtime.Versioning;
using System.Text;
using System.Threading;
using System.Windows.Forms;

[assembly: AssemblyTitle(PrimaPort.T.Nom)]
[assembly: AssemblyProduct(PrimaPort.T.Nom)]
[assembly: AssemblyDescription("Turns your own PSP games into discs for your consoles")]
[assembly: AssemblyVersion("3.0.0.0")]
[assembly: TargetFramework(".NETFramework,Version=v4.6.2")]      // from this version on, a path can be longer than 260 characters
[assembly: DefaultDllImportSearchPaths(DllImportSearchPath.System32)]

namespace PrimaPort
{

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
            Style.E = Style.Ecran = g.DpiX / 96;
        string premier = null, autre = null, but = null;     // an image dropped on the icon of the tool, or the two of the Wii port; --output=path: where to save
        foreach (string x in a)                 // of more images, only the first ones count: the others are never written to
            if (x.StartsWith("--output="))
                but = x.Length > 9 ? x.Substring(9) : null;
            else if (premier == null && x != "")
                premier = x;
            else if (autre == null && x != "")
                autre = x;
        Fenetre f;
        try { f = new Fenetre(premier, autre, but); }
        catch (Exception e)                     // no window to say it in
        {
            MessageBox.Show(e.Message, T.Nom, MessageBoxButtons.OK, MessageBoxIcon.Error);
            return;
        }
        Application.ThreadException += delegate(object o, ThreadExceptionEventArgs e) { f.Casse(e.Exception); };
        Application.Run(f);
    }
}

// One of the games the person gives, and what is known about it
sealed class Jeu
{
    public readonly Carte Carte = new Carte();
    public string Nom = "", Chemin, Erreur = "";      // Nom: as the scripts call it ("2nd", "extend"); empty for the PS2 port
    public string[] Champs = new string[0];
    public bool Regarde, Exacte;
    public int Controle, Essai;             // share already checked, in hundredths; number of the last check: late answers are thrown away
    public Travail Controleur;
    public Etat Etat { get { return Regarde ? Etat.Attente : Erreur != "" ? Etat.Mauvais : Chemin == null ? Etat.Vide : Exacte ? Etat.Bon : Etat.Reserve; } }
    public bool Pret { get { return Etat == Etat.Bon || Etat == Etat.Reserve; } }
}

sealed class Fenetre : Form
{
    enum Page { Accueil, Choix, Travail, Fini }
    const double GO = 1 << 30;

    readonly Atelier atelier = new Atelier();
    readonly Jeu ps2 = new Jeu(), deux = new Jeu {Nom = "2nd"}, ext = new Jeu {Nom = "extend"};
    Page ou;
    string ouverte = "";        // "runtime", "apropos" or "dlc" (the levels to add): these pages open over the others, "Back" closes them. "outils": the Tools tab
    bool wii;                   // which port is shown, or being made
    bool? fait;                 // the one whose game has just been made: its page stays there until something else is started
    string cheminSortie, dossierWii, cheminLogo, region;        // cheminLogo: PS2 game that the logo comes from; region: NTSC or PAL
    string remplace;            // the disc that the person has already agreed to replace
    readonly Niveaux Dlc;       // the Custom DLCs: one list, for the game of any port
    readonly Memoire memoire = new Memoire();
    readonly Partage partage;
    Gestionnaire gestionnaire;  // the page of the Tools tab, once it has been opened
    bool onFerme;               // the person wants to leave: it only waits for the work of that page to stop

    // the header: a tab for each page
    readonly Mots nom = new Mots(21, true, Style.Clair);
    readonly Onglet ports = new Onglet(), versPs2 = new Onglet(), versWii = new Onglet(), outils = new Onglet(), runtime = new Onglet(), apropos = new Onglet();
    // the first page
    readonly Mots bienvenue = new Mots(46, true, Style.Clair), choisir = new Mots(17, false, Style.Doux);
    readonly Rangee rangee = new Rangee();
    readonly Bouton gauche = new Bouton(17), droite = new Bouton(17);
    Rectangle trait;            // the pink line
    // the others: a title, and sections. The steps of a port are numbered in the order they have here; one more is one more name
    readonly Defile defile = new Defile();
    readonly Mots titre = new Mots(30, true, Style.Clair), sousTitre = new Mots(15, false, Style.Doux);
    readonly Bouton retour = new Bouton(13), licences = new Bouton(13);
    readonly Section[] pagePs2, pageWii, sections;
    readonly SectionCartes jeuPs2, jeuxWii, versDisque, versDossier, niveaux;
    readonly SectionOptions options = new SectionOptions(), optionsWii = new SectionOptions();
    readonly SectionTexte notice = new SectionTexte(false), colonnes = new SectionTexte(true);
    readonly SectionJournal journal = new SectionJournal();
    readonly SectionProgramme wit = new SectionProgramme();
    readonly SectionDepot depot = new SectionDepot();
    readonly SectionListe liste = new SectionListe();
    readonly Carte disquePs2 = new Carte(), dossier = new Carte(), carteDlc = new Carte();
    readonly Case mien = new Case(), discret = new Case {Checked = true}, logo = new Case(), anglais = new Case();       // discret: no text while the PS2 game starts. anglais: the titles of the official levels, on the Wii
    readonly Bouton importer = new Bouton(13);
    // beside them, or under them in a narrow window: the disc, what is going on, and the main button
    readonly Disque disque = new Disque();
    readonly Mots etape = new Mots(18, true, Style.Clair) {Egal = true}, detail = new Mots(14, false, Style.Doux) {Egal = true};
    readonly Bouton agir = new Bouton(18), second = new Bouton(14);
    readonly Mots pied = new Mots(11.5, false, Color.FromArgb(128, 148, 150)) {Egal = true}, piedDefile = new Mots(11.5, false, Color.FromArgb(128, 148, 150)) {Egal = true};
    bool etroite, vaste;        // one column, or three
    Bitmap fond;
    string fondDe = "";         // what it was drawn for

    bool witPris, witLa, witVu, witFichier;    // being downloaded; there, checked; we know it; being taken from a file
    volatile bool ferme;
    double witPart;
    string witErreur = "";
    readonly System.Windows.Forms.Timer horloge = new System.Windows.Forms.Timer();
    string dernier = "", panne = "";        // the details of the last failure; its code, or "arrete" after "Stop"
    string[] champsPanne = new string[0];
    bool muet;                  // no intro video on the disc
    Travail travail;
    Stopwatch depuis = new Stopwatch(), pas = Stopwatch.StartNew();
    double part, reste = -1;
    // the log: what comes from the scripts waits in arrive, and the clock writes it
    readonly StringBuilder log = new StringBuilder();
    readonly Queue<string[]> arrive = new Queue<string[]>();
    readonly Dictionary<string, double[]> pieces = new Dictionary<string, double[]>();      // being made: since when, when to say so
    string etapeDite = "";
    string quoi = "";
    long octets;
    int graves;                 // Custom DLCs on the disc that has just been made

    public Fenetre(string premier, string autre, string but)
    {
        AutoScaleMode = AutoScaleMode.None;
        Text = T.Nom;
        BackColor = Style.Bas;
        // it opens maximized; this is its size and its place, in the middle of the same screen, when it is not
        Rectangle bureau = Screen.FromPoint(Cursor.Position).WorkingArea;
        ClientSize = new Size(Math.Min((int)(1200 * Style.Ecran), bureau.Width * 85 / 100), Math.Min((int)(760 * Style.Ecran), bureau.Height * 85 / 100));
        StartPosition = FormStartPosition.Manual;
        Location = new Point(bureau.X + (bureau.Width - Width) / 2, bureau.Y + (bureau.Height - Height) / 2);
        WindowState = FormWindowState.Maximized;
        try { Icon = Icon.ExtractAssociatedIcon(Assembly.GetExecutingAssembly().Location); }
        catch (ArgumentException) { }           // started from a network folder: no icon
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint, true);

        // ---- the header
        nom.Text = T.Nom;
        ports.Text = T.De("ports");
        versPs2.Text = T.De("ps2");
        versWii.Text = T.De("wii");
        outils.Text = T.De("outils");
        runtime.Text = T.De("runtime");
        apropos.Text = T.De("apropos");
        ports.Click += delegate { Aller(Page.Accueil, wii); };
        versPs2.Click += delegate { Aller(Page.Choix, false); };
        versWii.Click += delegate { Aller(Page.Choix, true); };
        outils.Click += delegate { OuvrirOutils(); };
        runtime.Click += delegate { Ouvrir("runtime"); };
        apropos.Click += delegate { Ouvrir("apropos"); };

        // ---- the first page
        bienvenue.Text = T.De("bienvenue");
        choisir.Text = T.De("choisir");
        rangee.Ajouter(new Port {Console = "PS2", Titre = T.De("p1"), Detail = T.De("p1_detail"), Besoin = T.De("p1_besoin"), Pret = true});
        rangee.Ajouter(new Port {Console = "Wii", Blanc = true, Titre = T.De("p2"), Detail = T.De("p2_detail"), Besoin = T.De("p2_besoin"), Pret = true});
        rangee.Ajouter(new Port {Titre = T.De("p3"), Detail = T.De("p3_detail")});
        rangee.Change += delegate { if (ou == Page.Accueil) { panne = ""; Ecrire(); } };
        rangee.Ouvre += delegate { if (agir.Enabled) Agir(); };
        gauche.Text = "\u2039";
        droite.Text = "\u203A";
        gauche.AccessibleName = T.De("precedent");
        droite.AccessibleName = T.De("suivant");
        gauche.Click += delegate { rangee.Choisir(rangee.Choix - 1); };
        droite.Click += delegate { rangee.Choisir(rangee.Choix + 1); };

        // ---- the steps
        foreach (Jeu j in Jeux(true))
        {
            Jeu jeu = j;
            jeu.Carte.Receveur = true;
            jeu.Carte.Click += delegate { Choisir(jeu); };
        }
        disquePs2.Click += delegate { ChoisirSortie(); };
        dossier.Click += delegate { ChoisirSortie(); };
        disquePs2.Etiquette = dossier.Etiquette = T.De("changer");
        jeuPs2 = new SectionCartes(ps2.Carte) {Titre = T.De("dump"), Elastique = true};
        jeuxWii = new SectionCartes(deux.Carte, ext.Carte) {Titre = T.De("jeux"), Elastique = true};
        versDisque = new SectionCartes(disquePs2) {Titre = T.De("sortie")};
        versDossier = new SectionCartes(dossier) {Titre = T.De("sortie_wii")};
        options.Titre = optionsWii.Titre = T.De("options");
        options.Ajouter(discret, null);
        options.Ajouter(logo, importer);
        optionsWii.Ajouter(anglais, null);
        discret.Text = T.De("discret");
        discret.Aide = discret.AccessibleDescription = T.De("discret_aide");
        logo.Text = T.De("logo");
        logo.CheckedChanged += delegate { if (panne == "logo") panne = ""; Ecrire(); };
        importer.Text = T.De("importer");
        importer.AccessibleName = T.De("logo_titre");
        importer.Click += delegate { ImporterLogo(); };
        anglais.Text = T.De("anglais");
        anglais.Aide = anglais.AccessibleDescription = T.De("anglais_aide");
        anglais.CheckedChanged += delegate { Ecrire(); };
        Dlc = new Niveaux(atelier, "outils\\dlc.py") {Memoire = memoire};
        partage = new Partage(Dlc, atelier, Dire, Ecrire);
        niveaux = new SectionCartes(carteDlc) {Titre = T.De("dlc_etape")};           // the second step of both ports
        pagePs2 = new Section[] {jeuPs2, niveaux, versDisque, options};
        pageWii = new Section[] {jeuxWii, niveaux, versDossier, optionsWii};
        foreach (Section[] p in new[] {pagePs2, pageWii})
            for (int i = 0; i < p.Length; i++)
                p[i].Numero = (i + 1).ToString();

        // ---- the Custom DLCs: a card among the steps, and their own page
        carteDlc.Click += delegate { Ouvrir("dlc"); };
        depot.Dossiers.Click += delegate { PrendreDlc(Dossiers.Choisir(this, T.De("dlc_dossiers_titre"))); };
        depot.Fichiers.Click += delegate { ChoisirDlc(); };
        depot.Arreter.Click += delegate { Dlc.Arreter(); Ecrire(); };
        liste.Lignes.Change += delegate { liste.Regler(Dlc); };
        liste.Lignes.Demande += delegate { ChoisirMusique(liste.Lignes, liste.Lignes.Coin); };
        liste.Musique.Click += delegate { ChoisirMusique(liste.Musique, new Point(Style.P(Bouton.Bord), liste.Musique.Height)); };
        liste.Lignes.Deplace += Deplacer;
        liste.Monter.Click += delegate { Deplacer(-1); };
        liste.Descendre.Click += delegate { Deplacer(1); };
        liste.Lignes.Retire += Retirer;
        liste.Retirer.Click += delegate { Retirer(); };
        liste.Vider.Click += delegate
        {
            if (MessageBox.Show(this, T.De("dlc_vider_sur"), Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) != DialogResult.Yes)
                return;
            Dlc.Vider();
            Ecrire();
        };
        Dlc.Casse += delegate(string details)
        {
            dernier = details + "\r\n" + dernier;
            if (ou == Page.Choix)
                Refuser("inattendue");
        };

        // ---- the log
        journal.Titre = journal.Lignes.AccessibleName = T.De("journal");
        journal.Voir.Click += delegate { journal.Ouvert = !journal.Ouvert; Ecrire(); if (journal.Ouvert) journal.Descendre(); };
        journal.Copier.Click += delegate { CopierLog(); };
        journal.Garder.Click += delegate { GarderLog(); };

        // ---- the pages that open over the others
        wit.Nom = "wit";
        wit.Detail = T.De("wit_detail");
        wit.Prendre.Text = T.De("telecharger");
        wit.Prendre.AccessibleName = T.De("telecharger") + " wit";
        wit.Importer.Text = T.De("importer");
        wit.Importer.AccessibleName = T.De("importer") + " wit";
        wit.Prendre.Click += delegate { PrendreWit(null); };
        wit.Importer.Click += delegate { ImporterWit(); };
        retour.Text = T.De("retour");
        retour.Click += delegate { Ouvrir(""); };
        licences.Text = T.De("licences");
        licences.Click += delegate { atelier.Sortir(); Montrer("\"" + atelier.Chemin("licenses") + "\""); };

        // ---- the disc and the main button
        agir.Principal = true;
        agir.Click += delegate { Agir(); };
        second.Click += delegate { Second(); };
        mien.CheckedChanged += delegate { Ecrire(); };
        pied.Text = piedDefile.Text = T.De("pied");

        sections = pagePs2.Union(pageWii).Concat(new Section[] {depot, liste, notice, colonnes, wit, journal}).ToArray();
        defile.Controls.AddRange(new Control[] {titre, sousTitre});
        defile.Controls.AddRange(sections);
        defile.Controls.AddRange(new Control[] {licences, retour, piedDefile});
        // in the order of the keyboard: what the page holds, the main button, then the header
        Controls.AddRange(new Control[] {gauche, rangee, droite, defile, mien, second, agir, ports, versPs2, versWii, outils, runtime, apropos, nom, bienvenue, choisir, disque, etape, detail, pied});
        foreach (Control c in new Control[] {this, defile})
            for (int i = 0; i < c.Controls.Count; i++)
                c.Controls[i].TabIndex = i;
        AcceptButton = agir;
        Recevoir(this);
        Suivre(defile);
        MouseWheel += delegate(object o, MouseEventArgs e)
        {
            if (ou == Page.Accueil && ouverte == "")
                rangee.Choisir(rangee.Choix + (e.Delta < 0 ? 1 : -1));
            else
                defile.Defiler(-e.Delta * Style.P(90) / 120);
        };

        cheminSortie = Complet(but) ?? Path.GetFullPath(Libre(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory)));
        dossierWii = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), T.De("nom_wii"));
        horloge.Interval = 33;
        horloge.Tick += delegate { Battre(); };
        Shown += delegate
        {
            horloge.Start();
            ThreadPool.QueueUserWorkItem(delegate
            {
                bool la = Wit.Installe();
                Dire(delegate { witLa = la || witLa; witVu = true; Ecrire(); });
            });
            if (autre != null)
            {
                dossierWii = Complet(but) ?? dossierWii;
                PrendreDump(deux, Complet(premier) ?? premier);
                PrendreDump(ext, Complet(autre) ?? autre);
            }
            else if (premier != null)
                PrendreDump(ps2, Complet(premier) ?? premier);
            else
                ThreadPool.QueueUserWorkItem(delegate       // ready before the person has chosen
                {
                    try { atelier.Sortir(); }
                    catch (Exception e) { Dire(delegate { if (!Jeux(true).Any(delegate(Jeu j) { return j.Regarde; })) Casse(e); }); }
                });
            if (but != null && Complet(but) == null)
            {
                ou = Page.Choix;
                Refuser("sortie", but);
            }
        };
        Clavier(false);
        Ecrire();
    }

    // Files can be dropped anywhere in the window, on what a section adds later too
    void Recevoir(Control c)
    {
        if (c.AllowDrop || gestionnaire != null && c == gestionnaire.Hote)          // the Tools page takes them for itself
            return;
        c.AllowDrop = true;
        c.ControlAdded += delegate(object o, ControlEventArgs e) { Recevoir(e.Control); };
        c.DragEnter += Survol;
        c.DragOver += Survol;
        c.DragLeave += delegate { Deposer(false, false); };
        c.DragDrop += Depot;
        c.MouseDown += delegate { Clavier(false); };
        foreach (Control x in c.Controls)
            Recevoir(x);
    }

    // The ring around what has the keyboard only shows while it is used, or all the time if Windows is set so
    void Clavier(bool sert)
    {
        sert |= SystemInformation.MenuAccessKeysUnderlined;
        if (Style.Clavier != sert && ActiveControl != null)
            ActiveControl.Invalidate();
        Style.Clavier = sert;
    }

    // What the keyboard reaches must be seen. Not with the mouse: what is being clicked would move away from it
    void Suivre(Control c)
    {
        Control ici = c;
        c.GotFocus += delegate { if (MouseButtons == MouseButtons.None) defile.Montrer(ici); };
        c.ControlAdded += delegate(object o, ControlEventArgs e) { Suivre(e.Control); };
        foreach (Control x in c.Controls)
            Suivre(x);
    }

    // null if Windows does not accept this path
    static string Complet(string x)
    {
        try { return x == null ? null : Path.GetFullPath(x); }
        catch (Exception) { return null; }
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
    // The sections of the page that is shown
    Section[] Montrees()
    {
        if (ouverte == "dlc")               // in a very wide window, the list has a column of its own
            return Dlc.Liste.Count == 0 ? new Section[] {depot, notice} : vaste ? new Section[] {depot, notice, liste} : new Section[] {depot, liste};
        if (ouverte != "")
            return ouverte == "runtime" ? new Section[] {wit, notice} : ouverte == "outils" ? new Section[0] : new Section[] {colonnes};
        Section[] p = ou == Page.Accueil ? new Section[0] : ou == Page.Choix ? (wii ? pageWii : pagePs2) : new Section[] {notice};
        bool lisible = log.Length > 0 && (ou == Page.Travail || ou == Page.Fini || ou == Page.Choix && panne != "");
        return lisible ? p.Concat(new Section[] {journal}).ToArray() : p;
    }

    void MontrerSections()
    {
        Section[] montrees = Montrees();
        foreach (Section s in sections)
            s.Visible = montrees.Contains(s);
    }

    bool Rate { get { return ou == Page.Choix && panne != "" && panne != "arrete"; } }      // it did not work, and its details can be copied

    // What is still missing before the main button can be used: the code of its sentence, or "pret"
    string Manque()
    {
        Jeu[] j = Jeux(false);
        if (wii && witVu && !witLa)
            return "wit_manque";
        if (j.All(delegate(Jeu x) { return x.Etat == Etat.Vide; }))
            return wii ? "manque_jeux" : "manque_jeu";
        if (j.Any(delegate(Jeu x) { return x.Etat == Etat.Mauvais; }))
            return "manque_autre";
        if (j.Any(delegate(Jeu x) { return x.Etat == Etat.Vide; }))
            return "manque_second";
        if (j.Any(delegate(Jeu x) { return x.Etat == Etat.Attente; }))
            return "manque_controle";
        if (!wii && logo.Checked && cheminLogo == null)
            return "manque_logo";
        if (Dlc.Cherche)
            return "manque_dlc";
        return !mien.Checked ? "manque_case" : wii && !witVu ? "preparation" : "pret";
    }

    void Ecrire()
    {
        bool accueil = ou == Page.Accueil && ouverte == "", port = ou != Page.Accueil && ouverte == "", occupe = ou == Page.Travail;
        // the header. During the work, the other pages of ports are closed
        ports.Choisi = accueil;
        versPs2.Choisi = (port || ouverte == "dlc") && !wii;
        versWii.Choisi = (port || ouverte == "dlc") && wii;
        outils.Choisi = ouverte == "outils";
        runtime.Choisi = ouverte == "runtime";
        apropos.Choisi = ouverte == "apropos";
        ports.Enabled = !occupe;
        versPs2.Enabled = !occupe || !wii;
        versWii.Enabled = !occupe || wii;

        // the first page
        rangee.Visible = bienvenue.Visible = choisir.Visible = accueil;

        // the title of the others
        titre.Text = T.De(ouverte != "" ? ouverte : wii ? "p2" : "p1");
        sousTitre.Text = T.De(ouverte == "dlc" && Dlc.Liste.Count == 0 ? "dlc_vide" : ouverte != "" ? ouverte + "_detail" : wii ? "sous_titre_wii" : "sous_titre");
        retour.Visible = ouverte != "";
        retour.Principal = ouverte == "dlc" && Dlc.Liste.Count > 0;
        retour.Text = T.De(retour.Principal ? "dlc_fini" : "retour");
        retour.Invalidate();
        licences.Visible = ouverte == "apropos";
        defile.Visible = !accueil && ouverte != "outils";
        if (gestionnaire != null)
            gestionnaire.Hote.Visible = ouverte == "outils";
        partage.Prevenir(!occupe);

        // the steps
        foreach (Jeu j in Jeux(true))
        {
            Carte c = j.Carte;
            string n = j.Nom == "" ? "" : "_" + j.Nom;
            c.Etat = j.Etat;
            c.Part = j.Controle / 100.0;
            // the only image of the PS2 port has its title above it already
            c.Titre = c.Etat == Etat.Bon ? T.De("dump_bon" + n) : c.Etat == Etat.Reserve ? T.De("dump_autre" + n) : n != "" ? T.De("dump" + n) : j.Chemin == null ? "" : Path.GetFileName(j.Chemin);
            c.Detail = j.Regarde ? T.De("dump_lecture", j.Controle) : j.Erreur != "" ? Phrase(j.Erreur, j.Champs) : c.Etat == Etat.Reserve ? T.De("dump_reserve") : c.Etat == Etat.Vide ? T.De("dump_vide" + n) : "";
            c.Chemin = c.Etat == Etat.Vide || n == "" && (j.Regarde || j.Erreur != "") ? "" : j.Chemin;
            c.Etiquette = T.De(j.Chemin == null ? "parcourir" : "changer");
            c.Text = T.De("dump" + n);
        }
        disquePs2.Chemin = cheminSortie;
        dossier.Chemin = dossierWii;
        versDisque.Aide = T.De("sortie_taille", Virgule(1.2 + Dlc.Taille), Virgule(4.5 + 2.5 * Dlc.Taille));
        versDossier.Aide = T.De("sortie_wii_taille", Virgule(2.8 + Dlc.Taille), Math.Round(9 + 3 * Dlc.Taille).ToString());
        disquePs2.Text = T.De("sortie");
        dossier.Text = T.De("sortie_wii");
        Dlc.Traduire(wii && anglais.Checked);
        DireDlc(Dlc, carteDlc);
        if (ouverte == "dlc")
        {
            depot.Mettre(Dlc);
            liste.Mettre(Dlc);
        }
        foreach (Carte c in new[] {ps2.Carte, deux.Carte, ext.Carte, disquePs2, dossier, carteDlc})
        {
            c.AccessibleName = c.Text;
            c.AccessibleDescription = (c.Titre + " " + c.Detail + " " + c.Chemin).Trim();
            c.Invalidate();
        }
        logo.Aide = logo.AccessibleDescription = cheminLogo == null ? T.De("logo_manque") : T.De("logo_" + region, Path.GetFileName(cheminLogo));
        logo.Teinte = logo.Checked && cheminLogo == null ? Style.Alerte : Style.Doux;
        logo.Invalidate();

        // the texts, the program that the Wii port needs, the log
        notice.Text = ouverte == "runtime" || ouverte == "dlc" ? Notice.De(ouverte) : ou == Page.Fini ? Notice.De(wii ? "jouer_wii" : logo.Checked ? "jouer_logo" : "jouer") : Notice.De("attente");
        colonnes.Text = Notice.De("apropos");
        wit.Installe = witLa;
        wit.Vu = witVu;
        wit.Part = witPris ? witPart : -1;
        wit.Teinte = witLa ? Style.Vert : witErreur != "" && !witPris ? Style.Rouge : Style.Doux;
        wit.Mot = T.De(witLa ? "installe" : witPris ? witFichier ? "importe" : "telecharge" : witErreur != "" ? witErreur : witVu ? "pas_installe" : "verifie", (int)(100 * witPart));
        wit.AccessibleName = wit.Nom + ": " + wit.Mot;
        journal.Actif = occupe;
        journal.Voir.Text = T.De(journal.Ouvert ? "log_cacher" : "log_voir");
        journal.Copier.Text = T.De("log_copier");
        journal.Garder.Text = T.De("log_enregistrer");
        MontrerSections();

        // the disc and the buttons
        mien.Text = T.De(wii ? "mien_wii" : "mien");
        mien.Visible = port && ou == Page.Choix;
        agir.Visible = ouverte == "" && !occupe;
        agir.Text = T.De(accueil ? "continuer" : ou == Page.Fini ? "ouvrir" : wii && witVu && !witLa ? "runtime" : "fabriquer");
        agir.Enabled = ou == Page.Fini || (accueil ? rangee.Ports[rangee.Choix].Pret : Manque() == "pret" || Manque() == "wit_manque");
        second.Visible = port && (occupe || ou == Page.Fini || Rate);
        second.Text = T.De(occupe ? "arreter" : ou == Page.Fini ? "recommencer" : "details");
        etape.Visible = detail.Visible = ouverte == "";
        Avancement();
        Disposer();
        if (ActiveControl != null && !ActiveControl.Visible)        // the keyboard was on something that is not there any more
            ActiveControl = accueil ? rangee.Ports[rangee.Choix] : ouverte == "outils" ? gestionnaire.Hote : ouverte == "runtime" ? runtime : ouverte == "dlc" ? (Dlc.Liste.Count > 0 ? liste.Lignes : (Control)depot.Dossiers) : ouverte != "" ? apropos
                : ou == Page.Choix ? (wii ? deux.Carte : ps2.Carte) : wii ? versWii : (Control)versPs2;
    }

    // Was the picture for Open PS2 Loader made with the disc? (outils/jaquette_ps2.py)
    bool Jaquette()
    {
        try { return Directory.GetFiles(Path.Combine(Path.GetDirectoryName(cheminSortie), "ART"), "*_COV.png").Length > 0; }
        catch (Exception) { return false; }
    }

    // What is going on, on the disc and under it. Returns true if a text has changed
    bool Avancement()
    {
        bool occupe = ou == Page.Travail;
        disque.Tourne = occupe;
        disque.Fini = ou == Page.Fini;
        disque.Part = ou == Page.Fini ? 1 : occupe ? part : 0;
        disque.Milieu = ou == Page.Fini ? (wii ? "Wii" : "PS2") : occupe ? (int)(100 * part) + "%" : "";
        disque.AccessibleName = disque.Milieu;
        string e, d = "";
        bool rouge = false;
        if (occupe)
        {
            e = (etroite ? (int)(100 * part) + "%  " : "") + T.De(quoi == "" ? "preparation" : wii && quoi != "donnees" ? quoi + "_wii" : quoi);
            d = reste < 0 ? "" : reste < 4 ? T.De("presque") : reste < 90 ? T.De("reste_s", Math.Max(5, (int)Math.Round(reste / 5) * 5)) : T.De("reste_min", (int)Math.Round(reste / 60));
        }
        else if (ou == Page.Fini)
        {
            e = T.De("fini");
            d = T.De("fini_detail", Path.GetFileName(wii ? dossierWii.TrimEnd('\\') : cheminSortie), octets / 1000000, Duree(depuis.Elapsed)) + (graves > 0 ? "\n" + T.Nombre("dlc_disque", graves) : "")
                + (!wii && Jaquette() ? "\n" + T.De("fini_jaquette") : "") + (muet ? "\n" + T.De("sans_intro") : "");
        }
        else if (panne != "")
        {
            rouge = panne != "arrete";
            e = T.De(rouge ? "rate" : panne);
            d = rouge ? Phrase(panne, champsPanne) : "";
        }
        else if (ou == Page.Accueil)
        {
            Port p = rangee.Ports[rangee.Choix];
            e = p.Titre + (p.Console == "" ? "" : ", " + p.Console);
            d = p.Pret ? "" : T.De("pas_pret");
        }
        else
        {
            string m = Manque();
            e = T.De(m);
            d = T.Existe(m + "_aide") ? T.De(m + "_aide") : "";
            if (m == "pret" && Dlc.Liste.Count > 0)
                d = (Dlc.Choisis.Length > 0 ? T.Nombre("dlc_avec", Dlc.Choisis.Length) : T.De("dlc_sans")) + " " + d;
        }
        etape.Teinte = rouge ? Style.Rouge : Style.Clair;
        detail.Teinte = rouge ? Style.Alerte : Style.Doux;
        string compte = occupe && ouverte != "" ? (int)(100 * part) + "%" : "";
        bool change = Mettre(etape, e) | Mettre(detail, d);
        foreach (Onglet o in new[] {versPs2, versWii})
        {
            string c = o == (wii ? versWii : versPs2) ? compte : "";
            if (o.Compte == c)
                continue;
            change |= o.Compte == "" || c == "";
            o.Compte = c;
            o.Invalidate();
        }
        return change;
    }

    static bool Mettre(Control l, string s)
    {
        bool change = l.Text != s;
        if (change)
            l.Text = s;
        return change;
    }

    // ---- layout ----
    const int Deux = 1040, Trois = 1900;        // from these widths, in units, a page has two columns, then three

    // Everything is in units of Style.E pixels: the larger the window, the larger what it shows, but not as fast, so that a large screen also has more room
    static float Echelle(Size t)
    {
        float e = Echelle(t, 560);              // three columns are not as tall as two: they can be larger
        return t.Width / e >= Trois ? e : Echelle(t, 690);
    }

    static float Echelle(Size t, double haut)
    {
        double k = Math.Min(t.Width / 1240.0, t.Height / haut) / Style.Ecran;
        return (float)(Style.Ecran * Math.Round(20 * Math.Max(.85, Math.Min(2.4, 1 + (k - 1) * .65))) / 20);
    }

    void Disposer()
    {
        Size t = ClientSize;
        if (sections == null || t.Width < 10 || t.Height < 10 || WindowState == FormWindowState.Minimized)
            return;
        Style.E = Echelle(t);
        float large = t.Width / Style.E, haut = t.Height / Style.E;
        int colonnes = large >= Trois ? 3 : large >= Deux ? 2 : 1, marge = Style.P(colonnes == 1 ? 28 : 48), tete = Style.P(haut < 440 ? 48 : haut < 720 ? 56 : 64);
        bool accueil = ou == Page.Accueil && ouverte == "";
        if (etroite != (colonnes == 1))
        {
            etroite = colonnes == 1;
            Avancement();
        }
        if (vaste != (colonnes == 3))
        {
            vaste = colonnes == 3;
            MontrerSections();
        }
        SuspendLayout();
        defile.SuspendLayout();
        Entete(marge, tete, t.Width);

        Rectangle corps = new Rectangle(0, tete, t.Width, t.Height - tete), cote = Rectangle.Empty;
        disque.Visible = ouverte == "" && (accueil || !etroite || ou != Page.Choix);
        if (ouverte == "" && !accueil && etroite)
        {
            int h = DisposerBarre(marge, t);
            cote = new Rectangle(0, t.Height - h, t.Width, h);
            corps.Height -= h;
        }
        else if (ouverte == "" && !accueil)
        {
            int l = Style.P(colonnes == 3 ? Math.Min(860, large * .28) : Math.Max(390, Math.Min(640, large * .36)));
            cote = new Rectangle(t.Width - l, tete, l, corps.Height);
            corps.Width -= l;
            DisposerCote(cote);
        }
        int lp = corps.Width - 2 * marge, hp = pied.Haut(lp);
        pied.Bounds = new Rectangle(marge, corps.Bottom - Style.P(14) - hp, lp, hp);
        hp += Style.P(20);
        trait = Rectangle.Empty;
        gauche.Visible = droite.Visible = false;
        if (ouverte == "outils")
        {
            pied.Visible = true;
            corps.Height -= hp;
        }
        else if (accueil)
        {
            pied.Visible = true;
            DisposerAccueil(new Rectangle(corps.X, corps.Y, corps.Width, corps.Height - hp), marge);
        }
        else
            DisposerPage(corps, hp, marge, ouverte != "" && !Montrees().Contains(liste) ? Math.Min(2, colonnes) : Math.Max(1, colonnes - 1));
        defile.ResumeLayout(false);
        ResumeLayout(false);
        Peindre(t, tete, cote);
        if (ouverte == "outils")
            gestionnaire.Placer(corps, marge, fond);
    }

    void Entete(int marge, int haut, int large)
    {
        int x = marge, hn = Style.Ligne(nom.Police), ln = Style.Taille(nom.Text, nom.Police).Width, droit = large - marge + Style.P(16);
        foreach (Onglet o in new[] {apropos, runtime})
        {
            droit -= o.Large;
            o.Bounds = new Rectangle(droit, 0, o.Large, haut);
        }
        Onglet[] pages = {ports, versPs2, versWii, outils};
        nom.Visible = x + ln + Style.P(20) + pages.Sum(delegate(Onglet o) { return o.Large; }) <= droit;         // the title bar of Windows says it too
        if (nom.Visible)
        {
            nom.Bounds = new Rectangle(x, (haut - hn) / 2 - Style.P(1), ln + Style.P(2), hn);
            x += ln + Style.P(24);
        }
        x -= Style.P(nom.Visible ? 0 : 16);
        foreach (Onglet o in pages)
        {
            o.Bounds = new Rectangle(x, 0, o.Large, haut);
            x += o.Large;
        }
    }

    // The first page: the disc and the title, the ports, the main button. On a very wide screen, the title is on the left of the ports;
    // in a very low window, it is smaller, then it goes
    void DisposerAccueil(Rectangle r, int marge)
    {
        int n = rangee.Ports.Count, entre = Style.P(22), niveau = 0, hb, hh, y;
        bool cote = r.Width >= Style.P(Trois);
        int lt = cote ? Style.P(480) : 0, large = Math.Min(r.Width - 2 * marge, cote ? lt + n * Style.P(640) + (n - 1) * entre : Style.P(1640)), x = r.X + (r.Width - large) / 2;

        // the ports, all of them if they fit; otherwise they slide between two arrows. At least as tall as their texts
        int l1 = Math.Min(Style.P(640), (large - lt - (n - 1) * entre) / n), f = Style.P(38), lc = large - lt;
        bool glisse = l1 < Style.P(236);
        if (glisse)
        {
            l1 = Style.P(276);
            lc -= 2 * (f + Style.P(14));
            int vus = (lc + entre) / (l1 + entre);
            if (vus > 0 && lc - vus * (l1 + entre) < Style.P(24))
                l1 = (lc - (vus - 1) * entre) / vus;        // none, rather than just the edge of the next one
        }
        int besoin = rangee.Ports.Max(delegate(Port p) { return p.Haut(l1); });
        for (; ; niveau++)
        {
            bienvenue.Taille = niveau == 0 ? 46 : 28;
            hb = Style.P(niveau == 0 ? 58 : 48);
            hh = Style.Ligne(choisir.Police) + (niveau == 2 ? 0 : Style.Ligne(bienvenue.Police) + Style.P(niveau == 0 ? 26 : 2));
            if (cote || niveau == 2 || hh + besoin + hb + 4 * Style.P(niveau == 0 ? 12 : 6) <= r.Height)
                break;
        }
        double h = r.Height / Style.E;
        int hc = Math.Max(besoin, niveau > 0 ? 0 : Style.P(Math.Max(h < 360 ? 138 : 160, Math.Min(cote ? 330 : 300, h * (cote ? .46 : .40)))));
        int d = niveau > 0 || h < 360 ? 0 : Style.P(cote ? Math.Min(400, h * .52) : Math.Max(hh / Style.E, Math.Min(230, h * .28)));
        if (cote)
        {
            y = r.Y + (r.Height - d - Style.P(14) - hh) / 2;
            disque.Bounds = new Rectangle(x - Style.P(14), y, d, d);
            Bienvenue(x, y + d + Style.P(14), lt, niveau);
            x += lt;
            large -= lt;
            y = r.Y + (r.Height - hc - Style.P(44) - hb) / 2;
        }
        else
        {
            int tete = Math.Max(d, hh), vide = Math.Max(Style.P(6), (r.Height - tete - hc - hb) / 4);
            y = r.Y + vide;
            disque.Bounds = new Rectangle(x - Style.P(8), y + (tete - d) / 2, d, d);
            Bienvenue(x + (d == 0 ? 0 : d + Style.P(20)), y + (tete - hh) / 2, large - d - Style.P(20), niveau);
            y += tete + vide;
        }
        disque.Visible = d > 0;

        int b = Style.P(Bouton.Bord);
        Section.Placer(gauche, x, y + (hc - f) / 2, f, f);
        Section.Placer(droite, x + large - f, y + (hc - f) / 2, f, f);
        gauche.Visible = droite.Visible = glisse;
        rangee.Bounds = new Rectangle(x + (large - lc) / 2 - b, y - b, lc + 2 * b, hc + 2 * b);
        rangee.Regler(l1 + 2 * b, entre - 2 * b);
        int fin = glisse ? x + large : Math.Min(x + large, x + n * l1 + (n - 1) * entre);

        y += hc + (cote ? Style.P(44) : Math.Max(Style.P(6), (r.Bottom - y - hc - hb) / 2));
        int lb = Style.P(large < Style.P(640) ? 210 : 280), le = fin - x - lb - Style.P(20), he = etape.Haut(le), hd = detail.Haut(le);
        etape.Centre = detail.Centre = false;
        Section.Placer(agir, fin - lb, y, lb, hb);
        etape.Bounds = new Rectangle(x, y + (hb - he - hd) / 2, le, he);
        detail.Bounds = new Rectangle(x, y + (hb - he - hd) / 2 + he, le, hd);
    }

    // The title with its pink line; smaller and without it in a low window (1); gone (2). What to do is always there
    void Bienvenue(int x, int y, int large, int niveau)
    {
        int h = Style.Ligne(bienvenue.Police), dx = Style.P(niveau == 0 ? 2 : 0);
        bienvenue.Visible = niveau < 2;
        bienvenue.Bounds = new Rectangle(x, y, large, h);
        trait = niveau > 0 ? Rectangle.Empty : new Rectangle(x + dx, y + h + Style.P(6), Style.P(56), Style.P(4));
        choisir.Bounds = new Rectangle(x + dx, y + (niveau == 2 ? 0 : h + Style.P(niveau == 0 ? 26 : 2)), large - dx, choisir.Haut(large));
    }

    // The side of a port: the disc, what is going on, and at the bottom the main button, always at the same place
    void DisposerCote(Rectangle r)
    {
        int l = Math.Min(r.Width - 2 * Style.P(34), Style.P(430)), x = r.X + (r.Width - l) / 2, hb = Style.P(58), y = r.Bottom - Style.P(34) - hb;
        Section.Placer(ou == Page.Travail ? second : agir, x, y, l, hb);
        if (ou == Page.Fini)
        {
            y -= Style.P(14 + 44);
            Section.Placer(second, x, y, l, Style.P(44));
        }
        else if (ou == Page.Choix)
        {
            int h = mien.Haut(l);
            y -= Style.P(16) + h;
            mien.Bounds = new Rectangle(x, y, l, h);
            if (Rate)
            {
                y -= Style.P(16 + 36);
                Section.Placer(second, x + (l - Style.P(180)) / 2, y, Style.P(180), Style.P(36));
            }
        }
        else
            y -= Style.P(58);           // so that the disc stays where it is when the work starts
        // in the middle of the rest, the disc, as large as it can be, and its text
        etape.Centre = detail.Centre = true;
        int he = etape.Haut(l), hd = detail.Haut(l), textes = Math.Max(Style.P(68), he + Style.P(4) + hd), libre = y - r.Y - Style.P(20 + 22);
        int d = Math.Max(0, Math.Min(Math.Min(r.Width - 2 * Style.P(20), Style.P(470)), libre - Style.P(10) - textes)), haut = r.Y + Style.P(20) + (libre - d - Style.P(10) - textes) / 2;
        disque.Bounds = new Rectangle(r.X + (r.Width - d) / 2, haut, d, d);
        etape.Bounds = new Rectangle(x, haut + d + Style.P(10), l, he);
        detail.Bounds = new Rectangle(x, etape.Bottom + Style.P(4), l, hd);
    }

    // The same, at the bottom of a narrow window. Returns its height
    int DisposerBarre(int marge, Size t)
    {
        int bord = Style.P(14), large = t.Width - 2 * marge, lb = Style.P(210), hb = Style.P(ou == Page.Travail ? 48 : 54), h2 = Style.P(38), d = ou == Page.Choix ? 0 : Style.P(96);
        bool deux = ou == Page.Fini || Rate;
        int xt = marge + (d == 0 ? 0 : d + Style.P(12)), lt = t.Width - marge - lb - Style.P(22) - xt, he = etape.Haut(lt), hd = detail.Haut(lt), textes = he + (hd == 0 ? 0 : Style.P(2) + hd);
        int hm = ou == Page.Choix ? mien.Haut(large) + Style.P(8) : 0, boutons = hb + (deux ? Style.P(8) + h2 : 0), rang = Math.Max(d, Math.Max(boutons, textes));
        int haut = hm + rang + 2 * bord, y = t.Height - haut + bord, xb = t.Width - marge - lb;
        if (hm > 0)
            mien.Bounds = new Rectangle(marge - Style.P(4), y, large, hm - Style.P(8));
        y += hm;
        int yb = y + (rang - boutons) / 2;
        Section.Placer(ou == Page.Travail ? second : agir, xb, yb, lb, hb);
        if (deux)
            Section.Placer(second, xb, yb + hb + Style.P(8), lb, h2);
        disque.Bounds = new Rectangle(marge - Style.P(4), y + (rang - d) / 2, d, d);
        etape.Centre = detail.Centre = false;
        etape.Bounds = new Rectangle(xt, y + (rang - textes) / 2, lt, he);
        detail.Bounds = new Rectangle(xt, etape.Bottom + Style.P(2), lt, hd);
        return haut;
    }

    // The title and the sections, in one or two columns: down the first one, then the second one. "hp": what the last line of the window takes
    void DisposerPage(Rectangle r, int hp, int marge, int nombre)
    {
        Section[] s = Montrees();
        int large = r.Width - 2 * marge, n = Math.Max(1, Math.Min(s.Length, nombre)), entre = Style.P(56), l = Math.Min(Style.P(s.Contains(colonnes) || s.Contains(liste) ? 1720 : 1080), (large - (n - 1) * entre) / n);
        int boutons = 0, lt, hTitre, hSous, haut, trou, plein, reste2;
        foreach (Bouton b in new[] {retour, licences})
            if (b == retour ? ouverte != "" : ouverte == "apropos")
                boutons += Math.Max(Style.P(92), b.Large) + Style.P(12);
        int[] h = null;
        int[][] suites;
        haut = trou = plein = 0;
        Func<int[], int> reste = delegate(int[] c) { return r.Height - hp - plein - c.Sum(delegate(int i) { return h[i]; }) - (c.Length - 1) * trou; };       // under this column
        for (Style.Serre = false; ; Style.Serre = true)
        {
            // two columns: cut where the taller one is the shortest
            h = s.Select(delegate(Section x) { return x.Mesurer(l); }).ToArray();
            int coupe = n < 2 ? s.Length : Enumerable.Range(1, s.Length - 1).OrderBy(delegate(int i) { return Math.Max(h.Take(i).Sum(), h.Skip(i).Sum()); }).First();
            suites = new[] {Enumerable.Range(0, coupe).ToArray(), Enumerable.Range(coupe, s.Length - coupe).ToArray()}.Take(n).ToArray();
            titre.Taille = Style.Serre ? 26 : 30;
            lt = large - boutons;
            hTitre = titre.Haut(lt);
            hSous = sousTitre.Haut(lt);
            haut = Style.P(Style.Serre ? 14 : 32);
            trou = Style.P(Style.Serre ? 16 : 28);
            plein = haut + hTitre + hSous + Style.P(Style.Serre ? 14 : 26);
            reste2 = suites.Min(reste);
            if (reste2 >= Style.P(14) || Style.Serre)       // closer together rather than scrolling, or touching the last line
                break;
        }
        if (Style.Serre && reste2 > 0)          // what is left goes between the sections first
        {
            int d = Math.Min(Style.P(12), reste2 / (suites.Max(delegate(int[] c) { return c.Length; }) + 1));
            haut += d;
            plein += 2 * d;
            trou += d;
        }
        else if (Style.Serre && reste2 < 0)     // and the little that is missing is taken there too
        {
            int d = suites.Max(delegate(int[] c) { return (c.Length - reste(c)) / (c.Length + 1); });
            if (d <= Style.P(6))
            {
                haut -= d;
                plein -= 2 * d;
                trou -= d;
                reste2 = 0;
            }
        }
        // when it scrolls, the last line of the window does too
        pied.Visible = reste2 >= 0;
        piedDefile.Visible = !pied.Visible;
        defile.Bounds = new Rectangle(r.X, r.Y, r.Width, r.Height - (pied.Visible ? hp : 0));

        defile.Poser(titre, marge, haut, lt, hTitre);
        defile.Poser(sousTitre, marge + Style.P(1), haut + hTitre, lt, hSous);
        int xb = marge + large;
        foreach (Bouton b in new[] {retour, licences})
            if (b == retour ? ouverte != "" : ouverte == "apropos")
            {
                int lb = Math.Max(Style.P(92), b.Large);
                defile.Poser(b, xb - lb, haut + Style.P(6), lb, Style.P(34));
                xb -= lb + Style.P(12);
            }

        int fin = plein, bord = Style.P(Section.Bord);
        for (int c = 0; c < suites.Length; c++)
        {
            int y = plein, elastiques = suites[c].Count(delegate(int i) { return s[i].Elastique; });
            int plus = Math.Max(0, defile.Height - Style.P(8) - plein - suites[c].Sum(delegate(int i) { return h[i]; }) - (suites[c].Length - 1) * trou);
            foreach (int i in suites[c])
            {
                int hs = s[i].Ranger(l, elastiques > 0 ? plus / elastiques : 0);
                defile.Poser(s[i], marge + c * (l + entre) - bord, y - bord, s[i].Width, s[i].Height);
                y += hs + trou;
            }
            fin = Math.Max(fin, y - trou);
        }
        if (piedDefile.Visible)
        {
            int h2 = piedDefile.Haut(large);
            defile.Poser(piedDefile, marge, fin + Style.P(18), large, h2);
            fin += h2 + Style.P(18 + 14);
        }
        defile.Etendre(fin);
    }

    // The background, with the header and the side of the page in it
    void Peindre(Size t, int tete, Rectangle cote)
    {
        string cle = t + "|" + tete + "|" + cote + "|" + trait + "|" + Style.E;
        if (cle == fondDe)
            return;
        fondDe = cle;
        if (fond != null)
            fond.Dispose();
        fond = new Bitmap(t.Width, t.Height, System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
        using (Graphics g = Graphics.FromImage(fond))
        using (SolidBrush filet = new SolidBrush(Style.Filet), ombre = new SolidBrush(Color.FromArgb(70, 0, 0, 0)), voile = new SolidBrush(Color.FromArgb(56, 44, 72, 77)), rose = new SolidBrush(Style.Rose))
        {
            Style.Soigner(g);
            Style.Fond(g, t);
            int f = Math.Max(1, Style.P(1));
            g.FillRectangle(voile, cote);
            g.FillRectangle(filet, etroite ? new Rectangle(cote.X, cote.Y, cote.Width, Math.Min(f, cote.Height)) : new Rectangle(cote.X, cote.Y, Math.Min(f, cote.Width), cote.Height));
            g.FillRectangle(ombre, 0, 0, t.Width, tete);
            g.FillRectangle(filet, 0, tete - f, t.Width, f);
            g.FillRectangle(rose, trait);
        }
        Invalidate(true);
    }

    protected override void OnClientSizeChanged(EventArgs e)
    {
        base.OnClientSizeChanged(e);
        Disposer();
    }

    static string Duree(double secondes) { return (int)secondes / 60 + ":" + ((int)secondes % 60).ToString("00"); }
    static string Duree(TimeSpan t) { return t.TotalMinutes < 1 ? (int)t.TotalSeconds + " s" : (int)t.TotalMinutes + " min " + t.Seconds.ToString("00") + " s"; }

    void Battre()
    {
        double dt = Math.Min(.2, pas.Elapsed.TotalSeconds);
        pas.Restart();
        if (WindowState != FormWindowState.Minimized)
        {
            if (disque.Visible)
                disque.Avancer(dt);
            if (rangee.Visible)
                rangee.Avancer(dt);
            if (depot.Visible)
                depot.Tourner(dt);
            if (carteDlc.Visible && carteDlc.Etat == Etat.Attente)
            {
                carteDlc.Tour = (carteDlc.Tour + 300 * dt) % 360;
                carteDlc.Invalidate();
            }
        }
        if (Dlc.Avancer())
        {
            Ecrire();
            if (Dlc.AMontrer != null)        // in a long list, they could be out of sight
                liste.Lignes.Amener(Dlc.AMontrer);
            Dlc.AMontrer = null;
        }
        Journaliser();
        if (ou == Page.Travail && part > .04)
        {
            double t = depuis.Elapsed.TotalSeconds, r = t / part * (1 - part);
            reste = reste < 0 ? r : reste + (r - reste) * Math.Min(1, dt * .5);
            if (Avancement())
                Disposer();
        }
    }

    protected override void OnPaintBackground(PaintEventArgs e)
    {
        if (fond == null)
            return;
        Rectangle r = Rectangle.Intersect(e.ClipRectangle, new Rectangle(Point.Empty, fond.Size));
        if (r.Width > 0 && r.Height > 0)
            e.Graphics.DrawImage(fond, r, r, GraphicsUnit.Pixel);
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
        try
        {
            int d = GetDpiForWindow(Handle);        // the scaling of the screen it is on, which may not be that of the main one
            if (d > 0)
                Style.Ecran = d / 96f;
        }
        catch (EntryPointNotFoundException) { }     // before Windows 10 1607
        Borner();
        Disposer();
    }

    // Under this size, it could not be used any more
    void Borner()
    {
        Size m = SizeFromClientSize(new Size((int)(640 * Style.Ecran), (int)(470 * Style.Ecran))), e = Screen.FromHandle(Handle).WorkingArea.Size;
        MinimumSize = new Size(Math.Min(m.Width, e.Width), Math.Min(m.Height, e.Height));
    }

    protected override void WndProc(ref Message m)
    {
        const int Echelle = 0x2E0, Essai = 0x82E0;      // Essai: the same from essai.py, which is not allowed to send the other one
        if (m.Msg != Echelle && m.Msg != Essai)
        {
            base.WndProc(ref m);
            return;
        }
        // the window is now on a screen with another scaling: Windows says which one, and where to put it
        Style.Ecran = (m.WParam.ToInt64() & 0xFFFF) / 96f;
        Borner();
        if (m.Msg == Echelle)
        {
            RECT r = (RECT)Marshal.PtrToStructure(m.LParam, typeof(RECT));
            SetWindowPos(Handle, IntPtr.Zero, r.Gauche, r.Haut, r.Droite - r.Gauche, r.Bas - r.Haut, 0x14);
        }
        Disposer();
        m.Result = IntPtr.Zero;
    }

    // Escape: back to where one comes from. Page Up, Page Down: what is above or below, when the page is too tall
    protected override bool ProcessCmdKey(ref Message m, Keys k)
    {
        Clavier(true);
        if (ouverte == "outils")            // these keys are for the page
            return base.ProcessCmdKey(ref m, k);
        if (k == Keys.Escape && ouverte != "")
            Ouvrir("");
        else if (k == Keys.Escape && (ou == Page.Choix || ou == Page.Fini))
            Aller(Page.Accueil, wii);
        else if ((k == Keys.PageDown || k == Keys.PageUp) && defile.Visible && defile.Deborde && ActiveControl != journal.Lignes && ActiveControl != liste.Lignes)
            defile.Defiler((k == Keys.PageDown ? 1 : -1) * defile.Height * 9 / 10);
        else
            return base.ProcessCmdKey(ref m, k);
        return true;
    }

    // ---- pages ----
    // From a tab. During the work only its own page can be shown again; a game that has just been made is found again too
    void Aller(Page p, bool pourWii)
    {
        ouverte = "";
        if (ou != Page.Travail)
        {
            if (p == Page.Choix && fait == pourWii)
                p = Page.Fini;
            if (p != ou || pourWii != wii)
                panne = "";
            wii = pourWii;
            ou = p;
            rangee.Choisir(wii ? 1 : 0);
        }
        Ecrire();
    }

    void Ouvrir(string x)
    {
        bool dlc = ouverte == "dlc" && x == "";
        ouverte = x;
        Ecrire();
        if (dlc && carteDlc.Visible)
            ActiveControl = carteDlc;       // the keyboard goes back to where it was
    }

    // Its page takes a moment to load the first time
    void OuvrirOutils()
    {
        if (gestionnaire == null)
        {
            Cursor.Current = Cursors.WaitCursor;
            try { ChargerOutils(); }
            catch (Exception e)             // the .NET of Wine does not have all of it
            {
                dernier = e.ToString() + "\r\n" + dernier;
                MessageBox.Show(this, T.De("outils_rate", e.Message), Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            finally { Cursor.Current = Cursors.Default; }
        }
        bool deja = ouverte == "outils";
        Ouvrir("outils");
        ActiveControl = gestionnaire.Hote;
        if (!deja)
            gestionnaire.Viser();
    }

    void ChargerOutils()
    {
        memoire.Charger();
        Gestionnaire g = new Gestionnaire(this, partage, memoire.Bibliotheque, delegate { Dire(Close); });
        gestionnaire = g;
        g.Hote.Visible = false;
        Controls.Add(g.Hote);
        g.Hote.TabIndex = 0;
    }

    // The game that has just been made stays where it is: the next one gets another name
    void Oublier()
    {
        if (fait == false)
            cheminSortie = Libre(Path.GetDirectoryName(cheminSortie));
        fait = null;
    }

    // ---- choices ----
    object survolee;            // what is being dragged over the window, and whether some of it is for the Custom DLCs
    bool survoleeDlc;
    void Survol(object o, DragEventArgs e)
    {
        bool bon = (ou == Page.Choix || ou == Page.Accueil || ouverte == "outils") && e.Data.GetDataPresent(DataFormats.FileDrop);
        if (bon && e.Data != survolee)
            survoleeDlc = PourDlc(o, e.Data.GetData(DataFormats.FileDrop) as string[]).Length > 0;
        survolee = e.Data;
        e.Effect = bon ? DragDropEffects.Copy : DragDropEffects.None;
        Deposer(bon && !survoleeDlc, bon && survoleeDlc);
    }

    void Deposer(bool jeu, bool dlc)
    {
        foreach (Carte c in Jeux(false).Select(delegate(Jeu j) { return j.Carte; }).Concat(new[] {carteDlc}))
            if (c.Depose != (c == carteDlc ? dlc : jeu))
            {
                c.Depose = !c.Depose;
                c.Invalidate();
            }
        if (depot.Depose != dlc)
        {
            depot.Depose = dlc;
            depot.Invalidate();
        }
    }

    // Among files dropped on the window, those for the Custom DLCs: folders, music, the files of a level, and archives unless they are put on the place of the game.
    // On their own page, everything
    string[] PourDlc(object o, string[] f)
    {
        if (f == null)
            return new string[0];
        return ouverte == "dlc" ? f : f.Where(delegate(string x)
        {
            string nom = Path.GetFileName(x).ToLowerInvariant();
            return Pack(x) || nom.EndsWith(".mp3") || nom == "secure.bin" || nom == "param.sfo" || !Jeux(false).Any(delegate(Jeu j) { return j.Carte == o; }) && new[] {".zip", ".7z", ".rar"}.Any(nom.EndsWith) || Directory.Exists(x);
        }).ToArray();
    }

    void Depot(object o, DragEventArgs e)
    {
        Deposer(false, false);
        string[] f = e.Data.GetData(DataFormats.FileDrop) as string[];
        if (f != null && f.Length > 0 && ouverte == "outils")       // on the header, above the page
        {
            BeginInvoke((Action)delegate { gestionnaire.Prendre(f); });
            return;
        }
        if (f == null || f.Length == 0 || ou != Page.Choix && ou != Page.Accueil)
            return;
        if (ouverte == "runtime" && !witLa && f[0].EndsWith(".zip", StringComparison.OrdinalIgnoreCase))
        {
            BeginInvoke((Action)delegate { PrendreWit(f[0]); });
            return;
        }
        string[] dlc = PourDlc(o, f);
        f = f.Except(dlc).ToArray();
        ouverte = "";
        if (ou == Page.Accueil)
            wii = rangee.Choix == 1;
        if (dlc.Length > 0)
            BeginInvoke((Action)delegate { PrendreDlc(dlc); });
        if (f.Length == 0)
            return;
        BeginInvoke((Action)delegate
        {
            if (!wii && (o == logo || o == importer))
                PrendreLogo(f[0]);
            else if (!wii)
                PrendreDump(ps2, f[0]);
            else if (f.Length > 1)
            {
                PrendreDump(deux, f[0]);        // each goes to its own place once recognized
                PrendreDump(ext, f[1]);
            }
            else
                PrendreDump(o == ext.Carte || o != deux.Carte && deux.Pret ? ext : deux, f[0]);
        });
    }

    void Choisir(Jeu j)
    {
        using (OpenFileDialog d = new OpenFileDialog())
        {
            d.Filter = T.De("filtre_dump");
            d.Title = T.De(j.Nom == "" ? "dump" : "dump_" + j.Nom);
            if (d.ShowDialog(this) == DialogResult.OK)
                PrendreDump(j, d.FileName);
        }
    }

    // None is supplied: it is copied from a PS2 game of the person
    void ImporterLogo()
    {
        using (OpenFileDialog d = new OpenFileDialog())
        {
            d.Filter = T.De("filtre_ps2");
            d.Title = T.De("logo_titre");
            if (d.ShowDialog(this) == DialogResult.OK)
                PrendreLogo(d.FileName);
        }
    }

    void PrendreLogo(string x)
    {
        panne = "";
        logo.Checked = true;
        importer.Enabled = false;
        string[] reponse = {"erreur", "inattendue"};
        Travail t = new Travail(atelier, "outils\\convertir.py", new[] {"-", "-", "logo=" + x, "verifier"});
        t.Ligne += delegate(string[] l) { reponse = l; };
        t.Fini += delegate
        {
            Dire(delegate
            {
                importer.Enabled = true;
                if (reponse[0] == "logo" && reponse.Length > 1)
                {
                    cheminLogo = x;
                    region = reponse[1];
                    Ecrire();
                    return;
                }
                dernier = Dit(reponse) + "\r\n" + t.Erreurs;
                Refuser(reponse.Length > 1 ? reponse[1] : "inattendue");
            });
        };
        ThreadPool.QueueUserWorkItem(delegate
        {
            try { atelier.Lancer(t); }
            catch (Exception e) { Dire(delegate { importer.Enabled = true; Casse(e); }); }
        });
    }

    // ---- Custom DLCs
    void ChoisirDlc()
    {
        using (OpenFileDialog d = new OpenFileDialog())
        {
            d.Filter = T.De("dlc_filtre");
            d.Title = T.De("dlc_fichiers_titre");
            d.Multiselect = true;
            if (d.ShowDialog(this) == DialogResult.OK)
                PrendreDlc(d.FileNames);
        }
    }

    void PrendreDlc(string[] x)
    {
        if (x.Length == 0)
            return;
        ou = Page.Choix;
        ouverte = "dlc";
        panne = "";
        Dlc.Chercher(x);
        Ecrire();
    }

    // From the files that were found, those with a name like the title first, or from anywhere else
    void ChoisirMusique(Control ici, Point p)
    {
        Niveau n = liste.Lignes.Choix;
        if (n == null || !n.Possible)
            return;
        string[] sons = Dlc.Proches(n, 20);
        if (sons.Length == 0)
        {
            ParcourirMusique(n);
            return;
        }
        Deroulant m = new Deroulant();
        foreach (string x in sons)
        {
            string son = x;
            m.Ajouter(Distinguer(x, sons), Duree(Dlc.Sons[x]), x == n.Musique, delegate { Dlc.Donner(n, son); Ecrire(); });
        }
        if (Dlc.Sons.Count > sons.Length)
            m.Dire(T.Nombre("dlc_autres", Dlc.Sons.Count - sons.Length));
        m.Items.Add(new ToolStripSeparator());
        m.Ajouter(T.De("dlc_parcourir"), "", false, delegate { ParcourirMusique(n); });
        m.Closed += delegate { BeginInvoke((Action)m.Dispose); };
        m.Show(ici, p);
        if (Style.Clavier)
            m.Items[0].Select();
    }

    // The name of this file among these; those with the same name also have their folder, and as many of the folders before it as it takes
    static string Distinguer(string x, string[] tous)
    {
        string nom = Path.GetFileNameWithoutExtension(x);
        string[] ici = Path.GetDirectoryName(x).Split('\\');
        string[][] autres = tous.Where(delegate(string y) { return y != x && string.Equals(nom, Path.GetFileNameWithoutExtension(y), StringComparison.OrdinalIgnoreCase); })
            .Select(delegate(string y) { return Path.GetDirectoryName(y).Split('\\'); }).ToArray();
        Func<string[], int, string> bout = delegate(string[] d, int k) { return string.Join("\\", d.Skip(d.Length - k)); };
        int combien = Enumerable.Range(1, ici.Length).FirstOrDefault(delegate(int k) { return !autres.Any(delegate(string[] d) { return string.Equals(bout(d, k), bout(ici, k), StringComparison.OrdinalIgnoreCase); }); });
        return autres.Length == 0 ? nom : nom + "  (" + bout(ici, combien == 0 ? ici.Length : combien) + ")";
    }

    void ParcourirMusique(Niveau n)
    {
        using (OpenFileDialog d = new OpenFileDialog())
        {
            d.Filter = T.De("dlc_filtre_son");
            d.Title = T.De("dlc_musique", n.EnClair);
            if (n.Musique != "" && File.Exists(n.Musique))
                d.InitialDirectory = Path.GetDirectoryName(n.Musique);
            if (d.ShowDialog(this) != DialogResult.OK)
                return;
            Dlc.Donner(n, d.FileName);
            Ecrire();
        }
    }

    void Deplacer(int de)
    {
        Dlc.Deplacer(liste.Lignes.Choix, de);
        Ecrire();
        liste.Lignes.Montrer();
    }

    void Retirer()
    {
        Dlc.Retirer(liste.Lignes.Choix);
        Ecrire();
        if (Dlc.Liste.Count > 0)
            liste.Lignes.Montrer();
    }

    // The card of a port: what will be on its disc, and what will not
    static void DireDlc(Niveaux d, Carte c)
    {
        int n = d.Choisis.Length, muets = d.SansMusique, hors = d.Refuses, reste = d.EnTrop;
        bool vide = d.Liste.Count == 0;
        c.Etat = d.Montre ? Etat.Attente : vide ? Etat.Vide : n > 0 && muets + reste == 0 ? Etat.Bon : Etat.Reserve;
        c.Part = .3;
        c.Titre = d.Montre ? T.De("dlc_cherche") : vide ? "" : n > 0 ? T.Nombre("dlc_mis", n) : muets > 0 ? T.De("dlc_mis_0") : T.Nombre("dlc_mis_rien", hors);
        c.Detail = vide ? T.De("dlc_vide") : hors == d.Liste.Count ? T.De("dlc_pourquoi") : string.Join(" ", new[] {muets == 0 ? "" : T.Nombre("dlc_muets", muets), reste == 0 ? "" : T.Nombre("dlc_reste", reste, Niveaux.Max), hors == 0 ? "" : T.Nombre("dlc_hors", hors)}
            .Where(delegate(string x) { return x != ""; }));
        c.Etiquette = T.De(vide ? "dlc_ajouter" : "changer");
        c.Text = T.De("dlc_ajouter");
    }

    void ChoisirSortie()
    {
        if (wii)
        {
            using (FolderBrowserDialog d = new FolderBrowserDialog())
            {
                d.Description = T.De("sortie_wii_aide");
                d.SelectedPath = Directory.Exists(dossierWii) ? dossierWii : Path.GetDirectoryName(dossierWii);
                if (d.ShowDialog(this) != DialogResult.OK)
                    return;
                dossierWii = d.SelectedPath;
                panne = "";
                Ecrire();
            }
            return;
        }
        using (SaveFileDialog d = new SaveFileDialog())
        {
            d.Filter = T.De("filtre_sortie");
            d.Title = T.De("sortie");
            d.DefaultExt = "iso";
            d.InitialDirectory = Path.GetDirectoryName(cheminSortie);
            d.FileName = Path.GetFileName(cheminSortie);
            if (d.ShowDialog(this) != DialogResult.OK)
                return;
            if (string.Equals(d.FileName, ps2.Chemin, StringComparison.OrdinalIgnoreCase))
            {
                MessageBox.Show(this, T.De("memes"), Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            cheminSortie = d.FileName;
            remplace = File.Exists(cheminSortie) ? cheminSortie : null;         // the dialog has just asked
            panne = "";
            Ecrire();
        }
    }

    // Those of the port being made, or all of them
    Jeu[] Jeux(bool tous) { return tous ? new[] {ps2, deux, ext} : wii ? new[] {deux, ext} : new[] {ps2}; }

    // A refusal, in the words of the port being made if it has its own
    string Phrase(string code, string[] champs) { return T.De(wii && T.Existe("w_" + code) ? "w_" + code : "e_" + code, champs); }

    // The refusal in an answer of convertir.py ("erreur", code, details), for the log: the words of the window, for the codes are French ones
    string Dit(string[] l)
    {
        string s = Phrase(l.Length > 1 ? l[1] : "inattendue", new[] {l.Length > 2 ? l[2] : ""}).Replace("\n", " "), plus = string.Join(" ", l.Skip(2));
        return s.Contains(plus) ? s : s + " " + plus;
    }

    // The image of one of the two official packs of levels for the first game (NPJH-00039 and 00040): its number is at a fixed place of the disc
    static bool Pack(string x)
    {
        try
        {
            using (FileStream f = new FileStream(x, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
            {
                byte[] b = new byte[10];
                f.Position = 0x8373;
                string s = f.Read(b, 0, 10) == 10 ? Encoding.ASCII.GetString(b) : "";
                return s == "NPJH-00039" || s == "NPJH-00040";
            }
        }
        catch (Exception) { return false; }
    }

    void PrendreDump(Jeu j, string x)
    {
        if (Pack(x))         // given at the place of a game: it goes where it belongs
        {
            wii = j != ps2;
            PrendreDlc(new[] {x});
            return;
        }
        ou = Page.Choix;
        ouverte = "";
        wii = j != ps2;
        if (fait == wii)
            Oublier();
        panne = "";
        Regarder(j, x);
    }

    void Regarder(Jeu j, string x)
    {
        int n = ++j.Essai;
        j.Chemin = x;
        j.Erreur = "";
        j.Regarde = true;
        j.Controle = 0;
        Ecrire();
        string[] reponse = {"erreur", "inattendue"};
        if (j.Controleur != null)
            j.Controleur.Arreter();
        Travail t = j.Controleur = j == ps2 ? new Travail(atelier, "outils\\convertir.py", new[] {j.Chemin, "-", "verifier"}) : new Travail(atelier, Travail.Wii, new[] {"verifier", j.Chemin});
        t.Ligne += delegate(string[] l)
        {
            if (l[0] == "etape" && l.Length > 2)
                Dire(delegate { if (n == j.Essai) { j.Controle = (int)(100 * Nombre(l[2])); Ecrire(); } });
            else
                reponse = l;
        };
        t.Fini += delegate { Dire(delegate { if (n == j.Essai) Repondre(j, reponse, t.Erreurs); }); };
        ThreadPool.QueueUserWorkItem(delegate
        {
            try { atelier.Lancer(t); }
            catch (Exception e) { Dire(delegate { if (n == j.Essai) Repondre(j, Erreur(e), e.ToString()); }); }
        });
    }

    void Repondre(Jeu j, string[] l, string erreurs)
    {
        j.Regarde = false;
        j.Controleur = null;
        j.Erreur = "";
        bool bon = l[0] == "bon" && l.Length > 1;
        if (bon && j != ps2 && l[1] != j.Nom)       // the other of the two games: to its own place, and this one keeps what the other may have held
        {
            Jeu k = j == deux ? ext : deux;
            string x = j.Chemin;
            j.Chemin = null;
            if (k.Chemin != null && !string.Equals(k.Chemin, x, StringComparison.OrdinalIgnoreCase) && (k.Regarde || k.Erreur != ""))
                Regarder(j, k.Chemin);
            Regarder(k, x);
            return;
        }
        j.Exacte = bon && l[l.Length - 1] == "exacte";
        if (!bon)
        {
            j.Erreur = l.Length > 1 ? l[1] : "inattendue";
            j.Champs = new[] {l.Length > 2 ? l[2] : ""};
            if (j.Erreur == "inattendue" && ou == Page.Choix && Jeux(false).Contains(j))
            {
                panne = j.Erreur;
                dernier = Dit(l) + "\r\n" + erreurs;
            }
        }
        Ecrire();
    }

    static double Nombre(string s) { return double.Parse(s, CultureInfo.InvariantCulture); }
    static string Virgule(double x) { return x.ToString("0.0", CultureInfo.InvariantCulture); }

    static void Montrer(string quoi)
    {
        Process.Start(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "explorer.exe"), quoi);
    }

    // ---- build ----
    void Agir()
    {
        if (ou == Page.Accueil)
        {
            Aller(Page.Choix, rangee.Choix == 1);
            ActiveControl = wii ? deux.Carte : ps2.Carte;
            return;
        }
        if (ou == Page.Fini)
        {
            Montrer(wii ? "\"" + dossierWii.TrimEnd('\\') + "\\.\"" : "/select,\"" + cheminSortie + "\"");
            return;
        }
        if (wii && !witLa)
        {
            Ouvrir("runtime");
            return;
        }
        if (!wii && string.Equals(Path.GetFullPath(ps2.Chemin), Path.GetFullPath(cheminSortie), StringComparison.OrdinalIgnoreCase))
        {
            MessageBox.Show(this, T.De("memes"), Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        string deja = wii ? Path.Combine(dossierWii, "wbfs", T.De("p2") + " [XPEP00]", "XPEP00.wbfs") : cheminSortie;           // as convertir_wii.py names it
        if (File.Exists(deja) && !string.Equals(remplace, deja, StringComparison.OrdinalIgnoreCase))
        {
            if (MessageBox.Show(this, T.De(wii ? "ecraser_wii" : "ecraser", Path.GetFileName(wii ? dossierWii.TrimEnd('\\') : cheminSortie)), Text, MessageBoxButtons.YesNo, MessageBoxIcon.Warning, MessageBoxDefaultButton.Button2) != DialogResult.Yes)
                return;
            remplace = deja;
        }
        string temp = Path.GetPathRoot(atelier.Dossier), but = Path.GetPathRoot(Path.GetFullPath(wii ? dossierWii : cheminSortie));
        bool meme = string.Equals(temp, but, StringComparison.OrdinalIgnoreCase);
        double chansons = Dlc.Taille;
        foreach (string x in meme ? new[] {temp} : new[] {temp, but})
        {
            double faut = (x == temp ? (wii ? 7 + 2 * chansons : 3.2 + 1.5 * chansons) : 0) + ((x == but || meme) && !(wii && meme) ? (wii ? 2.8 : 1.3) + chansons : 0);
            try
            {
                if (new DriveInfo(x).AvailableFreeSpace >= faut * GO)
                    continue;
            }
            catch (ArgumentException) { continue; }     // network folder: we will find out
            catch (IOException) { continue; }
            Refuser("juste", x.TrimEnd('\\'), Virgule(faut));
            return;
        }
        Oublier();
        panne = "";
        part = 0;
        reste = -1;
        quoi = "";
        ou = Page.Travail;
        depuis.Restart();
        SetThreadExecutionState(0x80000001);            // no sleep mode during this time
        string[] fin = {"erreur", "inattendue"};
        int combien = Processus();
        string[] choisis = Dlc.Lignes(), avec = choisis.Length > 0 ? new[] {"dlc=" + atelier.Chemin("dlc.txt")} : new string[0];
        graves = 0;
        travail = wii ? new Travail(atelier, Travail.Wii, new[] {deux.Chemin, ext.Chemin, dossierWii, "wit=" + Wit.Chemin, "travail=" + atelier.Chemin("travail"),
                                              "programme=" + atelier.Chemin("wii\\sys"), "processus=" + combien}.Concat(avec))
                      : new Travail(atelier, "outils\\convertir.py", new[] {ps2.Chemin, cheminSortie, "verifiee=" + (ps2.Exacte ? "exacte" : "autre"), "travail=" + atelier.Chemin("travail"),
                                              "programme=" + atelier.Chemin("portage.elf"), "processus=" + combien}
                                              .Concat(discret.Checked ? new[] {"discret"} : new string[0]).Concat(logo.Checked ? new[] {"logo=" + cheminLogo} : new string[0])
                                              .Concat(avec));
        lock (arrive) arrive.Clear();
        pieces.Clear();
        log.Length = 0;
        etapeDite = "";
        journal.Vider();
        Noter(T.Nom + " " + Assembly.GetExecutingAssembly().GetName().Version + ", " + Environment.OSVersion + (Vin() ? " (Wine)" : ""));
        Noter((wii ? "Wii" : "PS2") + " version, " + (choisis.Length > 0 ? choisis.Length + (choisis.Length == 1 ? " Custom DLC, " : " Custom DLCs, ") : "") + Environment.ProcessorCount + " logical processors, " + Virgule(MemoireLibre() / GO) + " GB of memory free");
        travail.Alerte += delegate(string x) { lock (arrive) arrive.Enqueue(new[] {"alerte", x}); };
        travail.Ligne += delegate(string[] l)
        {
            lock (arrive) arrive.Enqueue(l);
            if (l[0] == "debut" || l[0] == "fait" || l[0] == "rate" || l[0] == "note")
                return;
            if (l[0] == "etape" && l.Length > 2)
                Dire(delegate { quoi = l[1]; part = Math.Max(part, Nombre(l[2])); if (Avancement()) Disposer(); Progres(); });
            else if (l[0] == "niveaux" && l.Length > 1)
                Dire(delegate { graves = (int)Nombre(l[1]); });
            else
                fin = l;
        };
        travail.Fini += delegate(int code) { atelier.Vider(); Dire(delegate { Finir(fin, code); }); };
        try
        {
            if (choisis.Length > 0)
                File.WriteAllLines(atelier.Chemin("dlc.txt"), choisis);
            atelier.Lancer(travail);
        }
        catch (Exception e)
        {
            SetThreadExecutionState(0x80000000);
            travail = null;
            ou = Page.Choix;
            Casse(e);
        }
        ActiveControl = wii ? versWii : versPs2;        // not on "Stop", which takes the place of "Create"
        Ecrire();
    }

    static double MemoireLibre()
    {
        MEMOIRE m = new MEMOIRE();
        m.Taille = Marshal.SizeOf(m);
        return GlobalMemoryStatusEx(ref m) ? m.Libre : 2 * GO;
    }

    // One processor stays free, and memory too (a process takes at most 200 MB), for the rest of the computer
    static int Processus()
    {
        return Math.Max(1, Math.Min(Math.Min(Environment.ProcessorCount - 1, 24), (int)((MemoireLibre() / GO - .7) / .22)));
    }

    static bool Vin()
    {
        try { return GetProcAddress(GetModuleHandle("ntdll.dll"), "wine_get_version") != IntPtr.Zero; }
        catch (Exception) { return false; }
    }

    // ---- the log ----
    void Noter(string s) { Noter(new[] {s}); }
    void Noter(IEnumerable<string> lignes)
    {
        string quand = ((int)depuis.Elapsed.TotalMinutes).ToString("00") + ":" + depuis.Elapsed.Seconds.ToString("00") + "  ";
        StringBuilder t = new StringBuilder();
        foreach (string x in lignes)
            t.Append(quand).Append(Anonyme(x)).Append("\r\n");
        if (t.Length == 0)
            return;
        log.Append(t);
        journal.Ajouter(t.ToString());
    }

    void Journaliser()
    {
        string[][] recu;
        lock (arrive)
        {
            recu = arrive.ToArray();
            arrive.Clear();
        }
        double t = depuis.Elapsed.TotalSeconds;
        List<string> n = new List<string>();
        foreach (string[] l in recu)
        {
            string x = l.Length > 1 ? l[1] : "";
            if (l[0] == "debut")
                pieces[x] = new[] {t, t + 5};
            else if (l[0] == "fait" || l[0] == "rate")
            {
                pieces.Remove(x);
                n.Add(l[0] == "fait" ? "done  " + x + "  " + l[2] + " s" : "WARNING  could not make " + x + " (after " + l[2] + " s)");
            }
            else if (l[0] == "note")
                n.Add(x);
            else if (l[0] == "niveaux")
                n.Add(x + (x == "1" ? " Custom DLC on the disc" : " Custom DLCs on the disc"));
            else if (l[0] == "alerte")
                n.Add("> " + x);
            else if (l[0] == "etape" && x != etapeDite && l.Length > 2)
            {
                etapeDite = x;
                n.Add("----  " + T.De(wii && x != "donnees" ? x + "_wii" : x) + "  (" + (int)(100 * Nombre(l[2])) + "%)");
            }
        }
        foreach (KeyValuePair<string, double[]> p in pieces)
            if (t >= p.Value[1])
            {
                n.Add("still working on " + p.Key + "  (" + (int)(t - p.Value[0]) + " s)");
                p.Value[1] = t + 15;
            }
        Noter(n);
        if (journal.EnCours.Visible)
        {
            string plus = pieces.Count == 0 ? "" : pieces.OrderBy(delegate(KeyValuePair<string, double[]> p) { return p.Value[0]; }).First().Key;     // the oldest
            Mettre(journal.EnCours, pieces.Count == 0 ? T.De("log_attente") : pieces.Count == 1 ? T.De("log_maintenant", plus) : T.De("log_autres", plus, pieces.Count - 1));
        }
    }

    void CopierLog()
    {
        try
        {
            Clipboard.SetText(log.ToString());
            journal.Copier.Text = T.De("log_copie");
        }
        catch (ExternalException) { }       // another program holds the clipboard: click again
    }

    void GarderLog()
    {
        using (SaveFileDialog d = new SaveFileDialog())
        {
            d.FileName = T.Nom + " log.txt";
            d.Filter = "Text|*.txt";
            d.InitialDirectory = Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory);
            if (d.ShowDialog(this) != DialogResult.OK)
                return;
            try
            {
                File.WriteAllText(d.FileName, log.ToString(), new UTF8Encoding(false));
                journal.Garder.Text = T.De("log_enregistre");
            }
            catch (Exception e)
            {
                if (!(e is IOException) && !(e is UnauthorizedAccessException))
                    throw;
                MessageBox.Show(this, T.De("log_refus"), Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }
        }
    }

    void Finir(string[] l, int code)
    {
        SetThreadExecutionState(0x80000000);
        depuis.Stop();
        bool bon = l[0] == "fini", arrete = travail.Arrete && !bon;          // even if "Stop" came just after: the disc is there, complete
        Journaliser();
        pieces.Clear();
        Noter(bon ? "finished" : arrete ? "stopped" : "FAILED: " + Dit(l) + " (" + code + ")");
        string suite = log.ToString();
        dernier = Dit(l) + " (" + code + ")\r\n" + travail.Erreurs + "\r\n" + (suite.Length > 4000 ? suite.Substring(suite.Length - 4000) : suite);
        travail = null;
        if (bon)
        {
            octets = long.Parse(l[2]);
            muet = !wii && l.Length > 3;
            remplace = null;
            fait = wii;
            ou = Page.Fini;
        }
        else
        {
            ou = Page.Choix;
            panne = arrete ? "arrete" : l.Length < 2 ? "inattendue" : l[1];
            champsPanne = new[] {l.Length > 2 ? l[2] : ""};
            if (panne == "dlc")
                Dlc.Chercher();         // a file is gone: the list says which, and the rest can be made without it
        }
        Progres();
        Ecrire();
        if (ActiveControl is Onglet && agir.Enabled)
            ActiveControl = agir;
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
            Oublier();
            Ecrire();
        }
        else
        {
            try
            {
                Clipboard.SetText(T.Nom + " " + Assembly.GetExecutingAssembly().GetName().Version + ", " + Environment.OSVersion + "\r\n" + Anonyme(dernier));
                second.Text = T.De("copie");
            }
            catch (ExternalException) { }       // another program holds the clipboard: click again
        }
    }

    // The log without anything personal: no name, no folders
    string Anonyme(string s)
    {
        string[] quoi = {atelier.Dossier, ps2.Chemin, deux.Chemin, ext.Chemin, cheminSortie, dossierWii, Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), Environment.UserName, Environment.MachineName};
        string[] mis = {"(work folder)", "(game image)", "(2nd image)", "(Extend image)", "(PS2 disc)", "(Wii folder)", "~", "(user)", "(computer)"};
        foreach (KeyValuePair<string, string> x in Dlc.Noms())
            s = Cacher(s, x.Key, x.Value);
        for (int i = 0; i < quoi.Length; i++)
            s = Cacher(s, quoi[i], mis[i]);
        return s;
    }

    static string Cacher(string s, string quoi, string mis)
    {
        foreach (string x in new[] {quoi, (quoi ?? "").Replace("\\", "\\\\"), (quoi ?? "").Replace('\\', '/')})
            if (!string.IsNullOrEmpty(x) && s.IndexOf(x, StringComparison.OrdinalIgnoreCase) >= 0)
                s = System.Text.RegularExpressions.Regex.Replace(s, x.Length > 3 ? System.Text.RegularExpressions.Regex.Escape(x) : @"(?<!\w)" + System.Text.RegularExpressions.Regex.Escape(x) + @"(?!\w)", mis, System.Text.RegularExpressions.RegexOptions.IgnoreCase);
        return s;
    }

    void ImporterWit()
    {
        using (OpenFileDialog d = new OpenFileDialog())
        {
            d.Filter = T.De("filtre_wit");
            d.Title = T.De("importer_titre");
            if (d.ShowDialog(this) == DialogResult.OK)
                PrendreWit(d.FileName);
        }
    }

    // "fichier": the file chosen; null: from its site
    void PrendreWit(string fichier)
    {
        if (witPris || witLa)
            return;
        witPris = true;
        witFichier = fichier != null;
        witPart = 0;
        witErreur = "";
        Ecrire();
        int dit = -1;
        Thread t = new Thread((ThreadStart)delegate
        {
            string r = Wit.Prendre(fichier, atelier.Chemin("wit.zip"), delegate(double p)
            {
                if ((int)(100 * p) != dit)
                {
                    dit = (int)(100 * p);
                    Dire(delegate { witPart = p; Ecrire(); });
                }
                return !ferme;
            });
            Dire(delegate { witPris = false; witErreur = r; witLa = r == ""; Ecrire(); });
        });
        t.IsBackground = true;
        t.Start();
    }

    void Dire(Action a)
    {
        try { BeginInvoke(a); }
        catch (InvalidOperationException) { }           // the window has just been closed
    }

    protected override void OnFormClosing(FormClosingEventArgs e)
    {
        if (travail != null && !onFerme && e.CloseReason == CloseReason.UserClosing)
            e.Cancel = MessageBox.Show(this, T.De("quitter"), Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes;
        if (!e.Cancel && gestionnaire != null && !gestionnaire.PeutFermer() && e.CloseReason == CloseReason.UserClosing)
            e.Cancel = onFerme = true;      // it finishes what it was writing, then the window closes
        base.OnFormClosing(e);
    }

    // Everything stops here and not before: Windows can ask all programs to close, then give up
    protected override void OnFormClosed(FormClosedEventArgs e)
    {
        ferme = true;
        horloge.Stop();
        Hide();
        if (gestionnaire != null)
            gestionnaire.Fermer();
        Dlc.Arreter();
        atelier.Fermer();
        base.OnFormClosed(e);
    }

    // An error nobody expected: say so in the window, with its details to copy, rather than in a box from Windows
    internal void Casse(Exception e)
    {
        dernier = e.ToString() + "\r\n" + dernier;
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
    [StructLayout(LayoutKind.Sequential)] struct RECT { public int Gauche, Haut, Droite, Bas; }
    [StructLayout(LayoutKind.Sequential)] struct MEMOIRE { public int Taille, Charge; public ulong Total, Libre, A, B, C, D, E; }
    [DllImport("user32.dll")] static extern bool FlashWindowEx(ref FLASH f);
    [DllImport("user32.dll")] static extern int GetDpiForWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr apres, int x, int y, int large, int haut, uint comment);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr GetModuleHandle(string nom);
    [DllImport("kernel32.dll", CharSet = CharSet.Ansi)] static extern IntPtr GetProcAddress(IntPtr m, string nom);
    [DllImport("kernel32.dll")] static extern bool GlobalMemoryStatusEx(ref MEMOIRE m);
    [DllImport("kernel32.dll")] static extern uint SetThreadExecutionState(uint e);
    [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int quoi, ref int valeur, int taille);
}
}
