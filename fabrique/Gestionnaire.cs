// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The Tools tab: PSP Save Manager (save-manager/), the same code as the program of that name, shown as a page of this window. It is made with WPF, the other
// way to make windows with .NET, which is only loaded when the tab is opened for the first time.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Threading;
using System.Windows.Forms;
using System.Windows.Forms.Integration;
using PspSaveManager.Core;
using Controles = System.Windows.Controls;
using Medias = System.Windows.Media;
using Outil = PspSaveManager.App;

namespace PrimaPort
{

// What the person decided for good about their levels: the name of each, and which file is its music. It goes with what a level holds, whatever its files are called,
// and it is kept in the library of the Tools page
sealed class Memoire
{
    public readonly Shelf Bibliotheque = new Shelf(Shelf.DefaultRoot());
    readonly Dictionary<string, string> marques = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
    bool charge;

    public Choices Choix { get { return Bibliotheque.Choices; } }

    public void Charger()
    {
        if (charge)
            return;
        charge = true;
        Choix.Load(delegate { });           // the Tools page says it if this file is damaged
    }

    public string Nom(string empreinte) { return Choix.TitleOf(empreinte) ?? ""; }
    public string Musique(string empreinte) { return Choix.MusicOf(empreinte) ?? ""; }

    // What tells this music from any other, whatever its name and its tags. "" if it cannot be read here
    public string Marque(string son)
    {
        string r;
        lock (marques)
            if (marques.TryGetValue(son, out r))
                return r;
        r = Opener.SoundOf(son);
        lock (marques)
            marques[son] = r;
        return r;
    }

    // The person says that this file is the music of this level: it will be found again another time
    public void Garder(Niveau n, string son)
    {
        string empreinte = n.Empreinte, titre = n.Titre;
        ThreadPool.QueueUserWorkItem(delegate
        {
            try
            {
                string marque = Marque(son);
                if (marque == "" || empreinte == "" || Choix.Unreadable)
                    return;
                Choix.SetMusic(empreinte, titre, marque, Path.GetFileName(son));
                Choix.Save();
            }
            catch (IOException) { }                     // it stays true until the program closes
            catch (UnauthorizedAccessException) { }
        });
    }
}

// What this window lends to the Tools page: the list of the levels of the disc, the same for both ports, and room for their files
sealed class Partage : IDisc
{
    readonly Niveaux liste;
    readonly Atelier atelier;
    readonly Action<Action> ici;            // does it in the thread of the window
    readonly Action montrer;
    HashSet<string> marques = new HashSet<string>();
    bool ouvert = true;

    public event Action Changed;

    public Partage(Niveaux l, Atelier a, Action<Action> dire, Action ecrire)
    {
        liste = l;
        atelier = a;
        ici = dire;
        montrer = ecrire;
    }

    public bool Open { get { return ouvert; } }
    public int Places { get { return Niveaux.Max; } }
    public int Taken { get { return liste.Choisis.Length; } }
    public ICollection<string> Digests { get { return marques; } }
    public string NewFolder() { return atelier.Nouveau(); }

    public void Add(IList<DiscLevel> l)
    {
        liste.Ajouter(l);
        montrer();
    }

    public void Rename(string empreinte, string titre)
    {
        ici(delegate
        {
            liste.Renommer(empreinte);
            montrer();
        });
    }

    // From the window, each time it is drawn again: "libre" if no disc is being made
    public void Prevenir(bool libre)
    {
        HashSet<string> l = new HashSet<string>(liste.Liste.Where(delegate(Niveau n) { return n.Etat == "pret"; }).Select(delegate(Niveau n) { return n.Empreinte; }));
        if (libre == ouvert && l.SetEquals(marques))
            return;
        marques = l;
        ouvert = libre;
        if (Changed != null)
            Changed();
    }
}

// The page itself, in the colours of this window
sealed class Gestionnaire
{
    readonly ElementHost hote = new ElementHost();
    readonly Outil.MainWindow page;
    readonly Controles.Grid fond = new Controles.Grid();
    readonly Controles.Grid marge;
    readonly Medias.ScaleTransform echelle = new Medias.ScaleTransform(1, 1);
    Bitmap decor;               // what its background was made from
    Rectangle place;

    public Control Hote { get { return hote; } }

    // "fermer": the work that kept it from closing is over
    public Gestionnaire(Form f, Partage p, Shelf bibliotheque, Action fermer)
    {
        // drawn without the graphics card, for computers where it goes wrong and for the tests, which take pictures of a window that is not on the screen
        if (Environment.GetEnvironmentVariable("PRIMAPORT_SOFTWARE") == "1")
            Medias.RenderOptions.ProcessRenderMode = System.Windows.Interop.RenderMode.SoftwareOnly;
        Outil.Host h = new Outil.Host {Disc = p, Shelf = bibliotheque, Close = fermer, Theme = Theme};
        h.Handle = delegate { return f.Handle; };
        foreach (string[] x in Teintes)
            h.Colours[x[0]] = x[1];
        page = new Outil.MainWindow(null, null, h);
        fond.Children.Add(new Controles.ScrollViewer {Content = page.Shell, VerticalScrollBarVisibility = Controles.ScrollBarVisibility.Auto, Focusable = false, LayoutTransform = echelle, Resources = page.Shell.Resources});
        marge = page.Get<Controles.Grid>("Root");
        page.Label("AppTitle").FontSize = 28;
        hote.BackColor = Style.Bas;
        hote.Child = fond;
        hote.AccessibleName = T.De("outils");
    }

    // Its place under the header, with the background of the window behind it, and texts as large as the others. "bord": what the pages leave on each side
    public void Placer(Rectangle r, int bord, Bitmap image)
    {
        hote.Bounds = r;
        marge.Margin = new System.Windows.Thickness(bord / Style.E, 16, bord / Style.E, 0);
        // in a window that is lower than that, the page slides rather than being squeezed. Narrow, it has one column instead of two
        page.Shell.Height = Math.Max((r.Width - 2 * bord) / Style.E < 860 ? 780 : 540, Math.Floor(r.Height / Style.E));
        System.Windows.PresentationSource s = System.Windows.PresentationSource.FromVisual(fond);
        double k = Style.E / (s == null ? Style.Ecran : s.CompositionTarget.TransformToDevice.M11);     // WPF counts in its own pixels
        if (Math.Abs(echelle.ScaleX - k) > .001)
            echelle.ScaleX = echelle.ScaleY = k;
        if (image == null || image == decor && place == r || r.Width < 1 || r.Height < 1)
            return;
        decor = image;
        place = r;
        Rectangle dans = Rectangle.Intersect(r, new Rectangle(Point.Empty, image.Size));
        BitmapData d = image.LockBits(dans, ImageLockMode.ReadOnly, System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
        try
        {
            Medias.Imaging.BitmapSource b = Medias.Imaging.BitmapSource.Create(dans.Width, dans.Height, 96, 96, Medias.PixelFormats.Pbgra32, null, d.Scan0, d.Stride * d.Height, d.Stride);
            b.Freeze();
            fond.Background = new Medias.ImageBrush(b) {Stretch = Medias.Stretch.Fill};
        }
        finally { image.UnlockBits(d); }
    }

    public void Prendre(string[] fichiers)
    {
        if (!page.Busy)
            page.Import(fichiers);
    }

    public void Viser() { page.Shell.MoveFocus(new System.Windows.Input.TraversalRequest(System.Windows.Input.FocusNavigationDirection.First)); }
    public bool PeutFermer() { return page.CanClose(); }
    public void Fermer() { page.Shut(); }

    static readonly string[][] Teintes = {
        new[] {"Segoe UI Variable Text, Segoe UI", "Segoe UI, Yu Gothic UI"}, new[] {"Segoe UI Variable Display, Segoe UI", "Segoe UI Semibold, Yu Gothic UI"},
        new[] {"#111214", "#0C1214"}, new[] {"#EDEEF0", "#F0F9F9"}, new[] {"#C4C8CE", "#CFDEDF"},
    };

    // The colours of Dessin.cs. A plate is a gradient that lets the background through
    const string Theme = @"
    <SolidColorBrush x:Key=""Ground"" Color=""#0C1214""/>
    <LinearGradientBrush x:Key=""Panel"" StartPoint=""0,0"" EndPoint=""0,1""><GradientStop Offset=""0"" Color=""#4E3A5C62""/><GradientStop Offset=""1"" Color=""#4E1A2A2E""/></LinearGradientBrush>
    <SolidColorBrush x:Key=""PanelEdge"" Color=""#3CB0F0EA""/>
    <SolidColorBrush x:Key=""Raised"" Color=""#2C39C5BB""/>
    <LinearGradientBrush x:Key=""RaisedMore"" StartPoint=""0,0"" EndPoint=""0,1""><GradientStop Offset=""0"" Color=""#A0466E75""/><GradientStop Offset=""1"" Color=""#A0263C41""/></LinearGradientBrush>
    <SolidColorBrush x:Key=""Over"" Color=""#12FFFFFF""/>
    <SolidColorBrush x:Key=""Deep"" Color=""#0C1214""/>
    <SolidColorBrush x:Key=""Line"" Color=""#2EB0F0EA""/>
    <SolidColorBrush x:Key=""Text"" Color=""#F0F9F9""/>
    <SolidColorBrush x:Key=""Muted"" Color=""#A9BCBE""/>
    <SolidColorBrush x:Key=""Hint"" Color=""#93A9AB""/>
    <SolidColorBrush x:Key=""Lamp"" Color=""#39C5BB""/>
    <SolidColorBrush x:Key=""Good"" Color=""#8EDE96""/>
    <SolidColorBrush x:Key=""Warn"" Color=""#FFC4BC""/>
    <SolidColorBrush x:Key=""Bad"" Color=""#FF8A80""/>
    <SolidColorBrush x:Key=""FieldFace"" Color=""#0C1214""/>
    <SolidColorBrush x:Key=""FieldEdge"" Color=""#5AB0F0EA""/>
    <SolidColorBrush x:Key=""DropFace"" Color=""#1239C5BB""/>
    <SolidColorBrush x:Key=""DropOver"" Color=""#3839C5BB""/>
    <SolidColorBrush x:Key=""Tip"" Color=""#1C282C""/>
    <SolidColorBrush x:Key=""Chosen"" Color=""#4239C5BB""/>
    <SolidColorBrush x:Key=""Bar"" Color=""#6EA9BCBE""/>
    <SolidColorBrush x:Key=""BarOver"" Color=""#BEA9BCBE""/>
    <SolidColorBrush x:Key=""Faint"" Color=""#5F7679""/>
    <LinearGradientBrush x:Key=""ButtonFace"" StartPoint=""0,0"" EndPoint=""0,1""><GradientStop Offset=""0"" Color=""#783A5C62""/><GradientStop Offset=""1"" Color=""#781A2A2E""/></LinearGradientBrush>
    <SolidColorBrush x:Key=""ButtonEdge"" Color=""#46B0F0EA""/>
    <LinearGradientBrush x:Key=""NextFace"" StartPoint=""0,0"" EndPoint=""0,1""><GradientStop Offset=""0"" Color=""#60DED4""/><GradientStop Offset=""1"" Color=""#26ACA3""/></LinearGradientBrush>
    <LinearGradientBrush x:Key=""NextOver"" StartPoint=""0,0"" EndPoint=""0,1""><GradientStop Offset=""0"" Color=""#88E6DF""/><GradientStop Offset=""1"" Color=""#40B6AE""/></LinearGradientBrush>
    <SolidColorBrush x:Key=""NextText"" Color=""#022220""/>
    <CornerRadius x:Key=""ButtonCorner"">17</CornerRadius>
    <CornerRadius x:Key=""PanelCorner"">14</CornerRadius>
";
}
}
