// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// What a page is made of: sections that follow each other, in one column or two, and scroll when the window is too small for them.
// One more section: one of the classes below, or a new one, which only has to say how tall it is at a given width (Remplir); then its name in
// pagePs2 or pageWii (Fenetre.cs). When what it holds changes, a list that grows for instance, Fenetre.Ecrire() lays the page out again.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace PrimaPort
{

abstract class Section : Control
{
    public string Numero = "", Titre = "";      // Numero: only for the steps, one after the other
    public bool Elastique;                      // can use the room left in its column
    protected int apres;                        // pixels taken at the right of the title, by the buttons put there
    public const int Bord = 8;                  // room around it for the shadows and the focus rings
    protected bool mesure;                      // only the height is wanted: nothing moves

    protected Section()
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.ResizeRedraw | ControlStyles.SupportsTransparentBackColor, true);
        SetStyle(ControlStyles.Selectable, false);
        BackColor = Color.Transparent;
        TabStop = false;
        AccessibleRole = AccessibleRole.Grouping;
    }

    // Places what the section holds with Poser, from this point and in this width, and returns its height. "plus": pixels it may add, if it is elastic
    protected abstract int Remplir(int x, int y, int large, int plus);

    // The height it needs in this width, without the Bord around it
    public int Mesurer(int large)
    {
        mesure = true;
        int h = Ranger(large, 0);
        mesure = false;
        return h;
    }

    // Takes this width, and at most so many pixels more than it needs; returns its height
    public int Ranger(int large, int plus)
    {
        int b = Style.P(Bord), x = Numero == "" ? 0 : Style.P(40), tete = Titre == "" ? 0 : Style.P(Style.Serre ? 35 : 40);
        int h = tete + Remplir(b + x, b + tete, large - x, Elastique ? plus : 0);
        if (mesure)
            return h;
        AccessibleName = Titre;
        Size = new Size(large + 2 * b, h + 2 * b);
        Invalidate();
        return h;
    }

    protected void Poser(Control c, int x, int y, int large, int haut)
    {
        if (!mesure)
            Placer(c, x, y, large, haut);
    }

    // For a button, this is where its plate goes: the control also has its shadow around it
    public static void Placer(Control c, int x, int y, int large, int haut)
    {
        int b = c is Bouton && !(c is Onglet) ? Style.P(Bouton.Bord) : 0;
        c.Bounds = new Rectangle(x - b, y - b, large + 2 * b, haut + 2 * b);
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        if (Titre == "")
            return;
        Graphics g = e.Graphics;
        Style.Soigner(g);
        int b = Style.P(Bord), x = b, h = Style.P(28);
        if (Numero != "")
        {
            Style.Signe(g, new RectangleF(x, b + Style.P(1), Style.P(26), Style.P(26)), Numero, Etat.Vide, 0);
            x += Style.P(40);
        }
        Style.Texte(g, Titre, Style.Police(18, true), new Rectangle(x, b, Width - x - b - apres, h), Style.Clair, Style.Gauche | TextFormatFlags.VerticalCenter | TextFormatFlags.SingleLine | TextFormatFlags.EndEllipsis);
    }
}

// Plates to fill in, side by side when there is room for it, and under them what explains them
sealed class SectionCartes : Section
{
    readonly Carte[] cartes;
    readonly Mots aide = new Mots(13, false, Style.Doux) {Egal = true};

    public SectionCartes(params Carte[] c)
    {
        cartes = c;
        aide.Visible = false;
        Controls.AddRange(c);
        Controls.Add(aide);
        for (int i = 0; i < c.Length; i++)
            c[i].TabIndex = i;
    }

    public string Aide { set { aide.Text = value; aide.Visible = value != ""; } }

    protected override int Remplir(int x, int y, int large, int plus)
    {
        int n = cartes.Length, entre = Style.P(14), part = (large - (n - 1) * entre) / n;
        bool cote = part >= Style.P(290);
        int l = cote ? part : large, haut = cartes.Max(delegate(Carte c) { return c.Haut(l); }) + Math.Min(Style.P(56), cote ? plus : (plus - n + 1) / n), debut = y;
        for (int i = 0; i < n; i++)
        {
            Poser(cartes[i], cote ? x + i * (l + entre) : x, y, l, haut);
            if (!cote || i == n - 1)
                y += haut + (i == n - 1 ? 0 : entre);
        }
        if (aide.Text != "")
        {
            int h = aide.Haut(large);
            y += Style.P(Style.Serre ? 6 : 10);
            Poser(aide, x, y, large, h);
            y += h;
        }
        return y - debut;
    }
}

// Checkboxes, each with what explains it, and beside it the button it needs, if any
sealed class SectionOptions : Section
{
    readonly List<KeyValuePair<Case, Bouton>> options = new List<KeyValuePair<Case, Bouton>>();

    public void Ajouter(Case c, Bouton b)
    {
        options.Add(new KeyValuePair<Case, Bouton>(c, b));
        foreach (Control x in new Control[] {c, b})
            if (x != null)
            {
                x.TabIndex = Controls.Count;
                Controls.Add(x);
            }
    }

    protected override int Remplir(int x, int y, int large, int plus)
    {
        int debut = y;
        foreach (KeyValuePair<Case, Bouton> o in options)
        {
            if (y != debut)
                y += Style.P(Style.Serre ? 4 : 10);
            int b = o.Value == null ? 0 : Math.Max(Style.P(96), o.Value.Large), l = large - (b == 0 ? 0 : b + Style.P(18)), h = o.Key.Haut(l);
            Poser(o.Key, x - Style.P(4), y, l + Style.P(4), h);         // its box is 4 units inside
            if (b > 0)
                Poser(o.Value, x + large - b, y + Style.P(3), b, Style.P(32));
            y += h;
        }
        return y - debut;
    }
}

// Paragraphs, those of Notice: their title on their left if there is room for it, otherwise above them. EnColonnes: side by side in a wide window
sealed class SectionTexte : Section
{
    sealed class Bout { public string Texte; public Font Police; public Color Couleur; public Rectangle Place; }
    readonly List<Bout> bouts = new List<Bout>();
    readonly bool enColonnes;

    public SectionTexte(bool colonnes)
    {
        enColonnes = colonnes;
        AccessibleRole = AccessibleRole.StaticText;
    }

    int Mettre(string s, double taille, bool gras, Color c, int x, int y, int large)
    {
        Font f = Style.Police(taille, gras);
        int h = Style.Hauteur(s, f, large), mot = s.LastIndexOf(' ');
        if (h < 3 * Style.Ligne(f))         // no word alone on the last line
            large = Style.Egaliser(s, f, large);
        else
            for (int l = large; mot > 0 && l > large * 3 / 4 && Style.Hauteur(s, f, l) == h; l -= Style.P(6))
                if (Style.Hauteur(s.Substring(0, mot), f, l) == h)
                {
                    large = l;
                    break;
                }
        bouts.Add(new Bout {Texte = s, Police = f, Couleur = c, Place = new Rectangle(x, y, large, h + 1)});
        return h;
    }

    protected override int Remplir(int x, int y, int large, int plus)
    {
        bouts.Clear();
        string[] p = Text.Split(new[] {"\n\n"}, StringSplitOptions.None);
        int n = Math.Max(1, p.Length), entre = Style.P(44), l = (large - (n - 1) * entre) / n, bas = 0, lignes = Style.P(740);
        int titre = p.Max(delegate(string s) { return s.IndexOf('\n') < 0 ? 0 : Style.Taille(s.Substring(0, s.IndexOf('\n')), Style.Police(14.5, true)).Width; }) + Style.P(32);
        bool colonnes = enColonnes && l >= Style.P(280), gauche = !colonnes && titre > Style.P(32) && large >= titre + Style.P(380);
        for (int i = 0; i < p.Length; i++)
        {
            int k = p[i].IndexOf('\n'), xi = colonnes ? x + i * (l + entre) : x, li = colonnes ? l : Math.Min(large, lignes), yi = colonnes || i == 0 ? y : bas + Style.P(gauche ? 16 : 14);
            string t = k < 0 ? "" : p[i].Substring(0, k), s = p[i].Substring(k + 1);
            if (gauche)
            {
                int a = t == "" ? 0 : Mettre(t, 14.5, true, Style.Clair, xi, yi, titre);
                bas = yi + Math.Max(a, Mettre(s, 14, false, Style.Doux, xi + titre, yi, Math.Min(large - titre, lignes)));
                continue;
            }
            if (t != "")
                yi += Mettre(t, colonnes ? 17 : 14.5, true, Style.Clair, xi, yi, li) + Style.P(colonnes ? 8 : 2);
            bas = Math.Max(colonnes ? bas : 0, yi + Mettre(s, 14, false, Style.Doux, xi, yi, li));
        }
        return Math.Max(0, bas - y);
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        base.OnPaint(e);
        Style.Soigner(e.Graphics);
        foreach (Bout b in bouts)
            Style.Texte(e.Graphics, b.Texte, b.Police, b.Place, b.Couleur, Style.Gauche | Style.Lignes);
    }
}

// The log: what is being made at the moment, then a line for everything that happened. It takes all the room there is
sealed class SectionJournal : Section
{
    public readonly TextBox Lignes = new TextBox();
    public readonly Mots EnCours = new Mots(13, false, Style.Lampe);
    public readonly Bouton Voir = new Bouton(12.5), Copier = new Bouton(12.5), Garder = new Bouton(12.5);
    public bool Ouvert = true, Actif;           // Actif: something is being made
    Rectangle plaque;
    float echelle;
    int ligne = 1;              // height of a line
    bool suivait;               // it was showing its end, before its lines changed size

    public SectionJournal()
    {
        Elastique = true;
        Lignes.Multiline = Lignes.ReadOnly = true;
        Lignes.ScrollBars = ScrollBars.Vertical;
        Lignes.BorderStyle = BorderStyle.None;
        Lignes.BackColor = Color.FromArgb(12, 18, 20);
        Lignes.ForeColor = Style.Doux;
        Lignes.MaxLength = 0;
        Lignes.HandleCreated += delegate
        {
            try { SetWindowTheme(Lignes.Handle, "DarkMode_Explorer", null); }       // dark scroll bar, where Windows has one
            catch (Exception) { }
        };
        Controls.AddRange(new Control[] {Lignes, EnCours, Voir, Copier, Garder});
        Control[] ordre = {Voir, Copier, Garder, Lignes};
        for (int i = 0; i < ordre.Length; i++)
            ordre[i].TabIndex = i;
    }

    protected override int Remplir(int x, int y, int large, int plus)
    {
        if (echelle != Style.E)
        {
            Font avant = echelle == 0 ? null : Lignes.Font;
            suivait |= avant != null && EnBas;
            Lignes.Font = new Font("Consolas", (float)Math.Round(12.5 * Style.E), FontStyle.Regular, GraphicsUnit.Pixel);
            if (avant != null)
                avant.Dispose();
            ligne = Hauteur();
            echelle = Style.E;
        }
        Lignes.Visible = Copier.Visible = Garder.Visible = Ouvert;
        EnCours.Visible = Ouvert && Actif;
        apres = 0;
        foreach (Bouton b in new[] {Voir, Garder, Copier})
            if (Ouvert || b == Voir)
            {
                int l = Math.Max(Style.P(92), b.Large);
                Poser(b, x + large - apres - l, y - Style.P(Style.Serre ? 36 : 41), l, Style.P(30));       // on the line of the title
                apres += l + Style.P(10);
            }
        if (!Ouvert)
            return 0;
        plaque = new Rectangle(x, y, large, Style.P(Style.Serre ? 100 : 170) + plus);
        if (mesure)
            return plaque.Height;
        int m = Style.P(14), h = Style.P(Actif ? 22 : 0);
        bool bas = suivait || EnBas;
        suivait = false;
        Poser(EnCours, x + m, y + Style.P(10), large - 2 * m, h);
        Poser(Lignes, x + m, y + Style.P(12) + h, large - m - Style.P(6), Math.Max(1, (plaque.Height - h - Style.P(22)) / ligne) * ligne);      // no line cut in two
        if (bas)
            Descendre();
        return plaque.Height;
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        base.OnPaint(e);
        if (!Ouvert)
            return;
        using (GraphicsPath p = Style.Arrondi(plaque, Style.P(12)))
        using (SolidBrush b = new SolidBrush(Lignes.BackColor))
        using (Pen s = new Pen(Style.Filet, Style.E))
        {
            e.Graphics.FillPath(b, p);
            e.Graphics.DrawPath(s, p);
        }
    }

    public void Vider()
    {
        Lignes.Clear();
        EnCours.Text = "";
    }

    // As the control draws its lines: TextRenderer, which draws all the rest, finds one pixel more on some screens
    int Hauteur()
    {
        IntPtr police = SendMessage(Lignes.Handle, 0x31, IntPtr.Zero, IntPtr.Zero), dc = GetDC(Lignes.Handle), avant = SelectObject(dc, police);
        int[] m = new int[16];              // TEXTMETRIC, which starts with it
        bool su = police != IntPtr.Zero && GetTextMetrics(dc, m) && m[0] > 0;
        SelectObject(dc, avant);
        ReleaseDC(Lignes.Handle, dc);
        return su ? m[0] : Style.Ligne(Lignes.Font);
    }

    int Demander(int message, int b) { return (int)SendMessage(Lignes.Handle, message, IntPtr.Zero, (IntPtr)b); }
    bool EnBas { get { return Demander(0xCE, 0) + Lignes.ClientSize.Height / ligne + 2 >= Demander(0xBA, 0); } }      // first line shown, number of lines

    // Whole lines. Follows the end, unless the person has gone up to read
    public void Ajouter(string t)
    {
        t = (Lignes.TextLength == 0 ? "" : "\r\n") + t.TrimEnd('\r', '\n');       // no empty line at the end
        if (EnBas)
        {
            Lignes.AppendText(t);
            return;
        }
        int haut = Demander(0xCE, 0), debut = Lignes.SelectionStart, choisi = Lignes.SelectionLength;
        SendMessage(Lignes.Handle, 0xB, IntPtr.Zero, IntPtr.Zero);
        Lignes.AppendText(t);
        Lignes.Select(debut, choisi);
        Demander(0xB6, haut - Demander(0xCE, 0));
        SendMessage(Lignes.Handle, 0xB, (IntPtr)1, IntPtr.Zero);
        Lignes.Invalidate();
    }

    public void Descendre()
    {
        Lignes.Select(Lignes.TextLength, 0);
        Lignes.ScrollToCaret();
    }

    [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h, int m, IntPtr a, IntPtr b);
    [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
    [DllImport("gdi32.dll", CharSet = CharSet.Unicode)] static extern bool GetTextMetrics(IntPtr dc, [Out] int[] m);
    [DllImport("uxtheme.dll", CharSet = CharSet.Unicode)] static extern int SetWindowTheme(IntPtr h, string nom, string classes);
}

// What can be taller than its place: it scrolls with the wheel, the keyboard, or its bar at the right
abstract class Ascenseur : Control
{
    protected int place, total;         // pixels above what is seen; height of everything
    int prise = -1;                     // where the bar was taken, during a drag
    bool survol;

    protected Ascenseur()
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.SupportsTransparentBackColor, true);
    }

    protected virtual void Glisser(int pixels) { }      // what it holds moves by so much

    public bool Deborde { get { return total > Height; } }

    public void Etendre(int hauteur)
    {
        total = hauteur;
        Aller(place);
        Invalidate();
    }

    public void Defiler(int pixels) { Aller(place + pixels); }

    void Aller(int y)
    {
        y = Math.Max(0, Math.Min(total - Height, y));
        if (y == place)
            return;
        int d = place - y;
        place = y;
        Glisser(d);
        Invalidate(true);
    }

    Rectangle Barre
    {
        get
        {
            int l = Style.P(survol || prise >= 0 ? 10 : 6), h = Math.Max(Style.P(36), (int)((long)Height * Height / Math.Max(1, total)));
            return new Rectangle(Width - Style.P(4) - l, (int)((long)(Height - h) * place / Math.Max(1, total - Height)), l, h);
        }
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        if (!Deborde)
            return;
        Style.Soigner(e.Graphics);
        Rectangle b = Barre;
        b.Inflate(0, -Style.P(3));
        using (GraphicsPath p = Style.Arrondi(b, b.Width / 2f))
        using (SolidBrush c = new SolidBrush(Color.FromArgb(survol || prise >= 0 ? 190 : 110, Style.Doux)))
            e.Graphics.FillPath(c, p);
    }

    protected override void OnMouseWheel(MouseEventArgs e)
    {
        if (!Deborde)
            return;
        Defiler(-e.Delta * Style.P(90) / 120);
        Style.Prendre(e);
    }

    protected bool SurBarre(int x) { return Deborde && x >= Width - Style.P(18); }
    protected bool Prise { get { return prise >= 0; } }

    protected override void OnMouseDown(MouseEventArgs e)
    {
        base.OnMouseDown(e);
        Rectangle b = Barre;
        if (e.Button != MouseButtons.Left || !SurBarre(e.X))
            return;
        if (e.Y < b.Top || e.Y >= b.Bottom)             // beside the bar: a page further
            Defiler((e.Y < b.Top ? -1 : 1) * Height * 9 / 10);
        else
            prise = e.Y - b.Top;
        Invalidate();
    }

    protected override void OnMouseMove(MouseEventArgs e)
    {
        base.OnMouseMove(e);
        if (prise >= 0)
            Aller((int)((long)(e.Y - prise) * (total - Height) / Math.Max(1, Height - Barre.Height)));
        bool la = SurBarre(e.X);
        if (la != survol)
            Invalidate();
        survol = la;
    }

    protected override void OnMouseUp(MouseEventArgs e) { base.OnMouseUp(e); prise = -1; Invalidate(); }
    protected override void OnMouseLeave(EventArgs e) { base.OnMouseLeave(e); survol = false; Invalidate(); }
}

// A page, which scrolls when the window is too small for it
sealed class Defile : Ascenseur
{
    public Defile()
    {
        SetStyle(ControlStyles.Selectable, false);
        BackColor = Color.Transparent;
        TabStop = false;
    }

    // From the top of the page, not of what is seen
    public void Poser(Control c, int x, int y, int large, int haut) { Section.Placer(c, x, y - place, large, haut); }

    protected override void Glisser(int pixels)
    {
        SuspendLayout();
        foreach (Control c in Controls)
            c.Top += pixels;
        ResumeLayout(false);
    }

    public void Montrer(Control c)
    {
        Rectangle r = RectangleToClient(c.RectangleToScreen(c.ClientRectangle));
        int m = Style.P(20);
        if (r.Height + 2 * m > Height || r.Top - m < 0)
            Defiler(r.Top - m);
        else if (r.Bottom + m > Height)
            Defiler(r.Bottom + m - Height);
    }
}
}
