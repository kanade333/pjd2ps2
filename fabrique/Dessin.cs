// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The look of the window, drawn entirely here: black, turquoise and pink, and a disc being burned.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.Linq;
using System.Windows.Forms;

namespace PrimaPort
{

static class Style
{
    public static float Ecran = 1;  // screen scaling (1 = 96 dots per inch)
    public static float E = 1;      // pixels in one unit of the sizes written in the code: the screen scaling, and more in a large window
    public static bool Serre;       // everything closer together, for a page that would not fit otherwise
    public static bool Clavier;     // the keyboard is being used: a ring says where it is. Windows Forms has its own answer, but forgets it when the page changes
    public static readonly Color Haut = Color.FromArgb(20, 28, 31), Bas = Color.FromArgb(6, 9, 10), Lampe = Color.FromArgb(57, 197, 187), Rose = Color.FromArgb(255, 79, 154);
    public static readonly Color Clair = Color.FromArgb(240, 249, 249), Doux = Color.FromArgb(169, 188, 190), Vert = Color.FromArgb(142, 222, 150);
    public static readonly Color Rouge = Color.FromArgb(255, 138, 128), Alerte = Color.FromArgb(255, 196, 188), Filet = Color.FromArgb(46, 176, 240, 234);

    public static int P(double x) { return (int)Math.Round(x * E); }

    static readonly Dictionary<int, Font> polices = new Dictionary<int, Font>();

    // The same one for everybody: never to be disposed of. "texte": what it is for. In Japanese, Segoe UI borrows its letters, and they are ugly when they are small
    public static Font Police(double taille, bool gras, string texte = "")
    {
        bool japonais = japonaise && texte.Any(delegate(char c) { return c >= 0x2E80; });
        int cle = (int)Math.Round(taille * E * 4) * 4 + (japonais ? 2 : 0) + (gras ? 1 : 0);
        Font f;
        if (!polices.TryGetValue(cle, out f))
            polices[cle] = f = new Font((japonais ? Japonaise : "Segoe UI") + (gras ? " Semibold" : ""), cle / 4 / 4f, FontStyle.Regular, GraphicsUnit.Pixel);
        return f;
    }

    const string Japonaise = "Yu Gothic UI";
    static readonly bool japonaise = Existe(Japonaise);
    static bool Existe(string police)
    {
        using (Font f = new Font(police, 9))
            return f.Name == police;            // otherwise, another one took its place
    }

    public static Color Melange(Color a, Color b, double t)
    {
        t = Math.Max(0, Math.Min(1, t));
        return Color.FromArgb((int)(a.A + (b.A - a.A) * t), (int)(a.R + (b.R - a.R) * t), (int)(a.G + (b.G - a.G) * t), (int)(a.B + (b.B - a.B) * t));
    }

    public static GraphicsPath Arrondi(RectangleF r, float rayon)
    {
        GraphicsPath p = new GraphicsPath();
        float d = Math.Max(1, 2 * rayon);
        p.AddArc(r.X, r.Y, d, d, 180, 90);
        p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
        p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
        p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
        p.CloseFigure();
        return p;
    }

    public static void Soigner(Graphics g)
    {
        g.SmoothingMode = SmoothingMode.AntiAlias;
        g.PixelOffsetMode = PixelOffsetMode.HighQuality;
        g.TextRenderingHint = TextRenderingHint.ClearTypeGridFit;
    }

    // Background: the night, the glow of the lamp at the top right, a few stars
    public static void Fond(Graphics g, Size taille)
    {
        using (LinearGradientBrush b = new LinearGradientBrush(new Rectangle(Point.Empty, taille), Haut, Bas, 70f))
            g.FillRectangle(b, 0, 0, taille.Width, taille.Height);
        using (GraphicsPath p = new GraphicsPath())
        {
            p.AddEllipse(taille.Width - P(430), -P(300), P(760), P(620));
            using (PathGradientBrush b = new PathGradientBrush(p))
            {
                b.CenterColor = Color.FromArgb(48, Lampe);
                b.SurroundColors = new[] {Color.FromArgb(0, Lampe)};
                g.FillPath(b, p);
            }
        }
        Random h = new Random(5);
        for (int i = (int)Math.Min(240, 70 * (taille.Width / E) * (taille.Height / E) / (900 * 560)); i > 0; i--)
        {
            float x = (float)h.NextDouble() * taille.Width, y = (float)Math.Pow(h.NextDouble(), 1.4) * taille.Height, r = P(.5 + h.NextDouble());
            using (SolidBrush b = new SolidBrush(Color.FromArgb(12 + h.Next(44), Clair)))
                g.FillEllipse(b, x, y, r, r);
        }
    }

    // Glass plate: shadow, gradient, reflection at the top, light edge
    public static void Plaque(Graphics g, RectangleF r, float rayon, Color haut, Color bas, Color bord)
    {
        if (r.Width < 2 || r.Height < 2)
            return;
        for (int i = 3; i > 0; i--)
            using (GraphicsPath p = Arrondi(new RectangleF(r.X - i * E * .6f, r.Y + i * E * .8f, r.Width + i * E * 1.2f, r.Height + i * E * .5f), rayon + i * E * .6f))
            using (SolidBrush b = new SolidBrush(Color.FromArgb(26, 0, 0, 0)))
                g.FillPath(b, p);
        using (GraphicsPath p = Arrondi(r, rayon))
        {
            using (LinearGradientBrush b = new LinearGradientBrush(new RectangleF(r.X, r.Y - 1, r.Width, r.Height + 2), haut, bas, 90f))
                g.FillPath(b, p);
            GraphicsState etat = g.Save();
            g.SetClip(p, CombineMode.Intersect);
            // it stops in the middle of a button; on something taller, it fades away
            bool bouton = r.Height < P(66);
            RectangleF reflet = new RectangleF(r.X, r.Y, r.Width, bouton ? r.Height * .48f : Math.Min(r.Height, P(70)));
            using (LinearGradientBrush b = new LinearGradientBrush(new RectangleF(reflet.X, reflet.Y - 1, reflet.Width, reflet.Height + 2),
                                                                   Color.FromArgb(bouton ? 46 : 26, 255, 255, 255), Color.FromArgb(bouton ? 8 : 0, 255, 255, 255), 90f))
                g.FillRectangle(b, reflet);
            g.Restore(etat);
            using (Pen s = new Pen(bord, E))
                g.DrawPath(s, p);
        }
    }

    public const TextFormatFlags Gauche = TextFormatFlags.Left | TextFormatFlags.NoPrefix | TextFormatFlags.NoPadding;
    public const TextFormatFlags Milieu = TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix | TextFormatFlags.NoPadding | TextFormatFlags.SingleLine;
    public const TextFormatFlags Lignes = TextFormatFlags.WordBreak | TextFormatFlags.TextBoxControl;       // goes to the next line, even inside a long name of file

    public static void Texte(Graphics g, string s, Font f, Rectangle r, Color c, TextFormatFlags comment)
    {
        TextRenderer.DrawText(g, s, f, r, c, comment);
    }

    // This turn of the wheel was for this control: otherwise what holds it would count it once more. Mono has nothing to say it with
    public static void Prendre(MouseEventArgs e)
    {
        HandledMouseEventArgs h = e as HandledMouseEventArgs;
        if (h != null)
            h.Handled = true;
    }

    // Without something to draw on, TextRenderer measures a margin around the text, even when it is asked not to
    static readonly Graphics mesure = Mesure();
    static Graphics Mesure()
    {
        Graphics g = Graphics.FromImage(new Bitmap(1, 1));
        Soigner(g);
        return g;
    }

    // Of a text on one line, and of one that wraps in this width; the height of a line
    public static Size Taille(string s, Font f) { return TextRenderer.MeasureText(mesure, s, f, new Size(int.MaxValue, int.MaxValue), Gauche | TextFormatFlags.SingleLine); }
    public static int Hauteur(string s, Font f, int large)
    {
        return s == "" ? 0 : TextRenderer.MeasureText(mesure, s, f, new Size(Math.Max(1, large), int.MaxValue), Gauche | Lignes).Height;
    }
    public static int Ligne(Font f) { return Taille("X", f).Height; }

    // The narrowest width that does not take one more line: its lines are then as long as each other, without a word alone on the last one
    public static int Egaliser(string s, Font f, int large)
    {
        int h = Hauteur(s, f, large), bas = large / 3, haut = large;
        if (h < 2 * Ligne(f) || s.IndexOf('\n') >= 0)
            return large;
        while (haut - bas > 4)
        {
            int m = (bas + haut) / 2;
            if (Hauteur(s, f, m) > h)
                bas = m;
            else
                haut = m;
        }
        return haut;
    }

    // A path on one line: the end of its folders goes first, then the middle of its name. Windows would only cut what is after a long name
    public static string Chemin(string s, Font f, int large)
    {
        if (Taille(s, f).Width <= large)
            return s;
        s = s.TrimEnd('\\');
        int i = s.LastIndexOf('\\');
        string nom = s.Substring(i + 1);
        if (i > 0 && Taille("…\\" + nom, f).Width <= large)
            return Garder(i, f, large, delegate(int n) { return s.Substring(0, n) + "…\\" + nom; });
        return Garder(nom.Length - 1, f, large, delegate(int n) { return nom.Substring(0, (n + 1) / 2) + "…" + nom.Substring(nom.Length - n / 2); });
    }

    // With as many letters as this width holds
    static string Garder(int lettres, Font f, int large, Func<int, string> avec)
    {
        int bas = 0, haut = Math.Max(0, lettres);
        while (bas < haut)
        {
            int m = (bas + haut + 1) / 2;
            if (Taille(avec(m), f).Width <= large)
                bas = m;
            else
                haut = m - 1;
        }
        return avec(bas);
    }

    // Sign in a circle: a number, or what a state looks like. "tour": degrees, for a ring that turns
    public static void Signe(Graphics g, RectangleF p, string numero, Etat etat, double part, double tour = 0)
    {
        float k = p.Width / 30, x = p.X + p.Width / 2, y = p.Y + p.Height / 2;
        if (etat == Etat.Attente)
        {
            p.Inflate(-2 * k, -2 * k);
            using (Pen s = new Pen(Color.FromArgb(70, 134, 158, 160), 4 * k))
                g.DrawEllipse(s, p);
            if (part > .005)
                using (Pen s = new Pen(Lampe, 4 * k))
                    g.DrawArc(s, p, (float)tour - 90, (float)(360 * Math.Min(1, part)));
            return;
        }
        Color c = etat == Etat.Bon ? Vert : etat == Etat.Mauvais ? Rouge : Lampe;
        using (LinearGradientBrush b = new LinearGradientBrush(new RectangleF(p.X, p.Y - 1, p.Width, p.Height + 2), Melange(c, Color.White, .35), Melange(c, Color.Black, .18), 90f))
            g.FillEllipse(b, p);
        using (Pen s = new Pen(Color.FromArgb(4, 32, 31), 3 * k))
        {
            s.StartCap = s.EndCap = LineCap.Round;
            s.LineJoin = LineJoin.Round;
            if (etat == Etat.Bon)
                g.DrawLines(s, new[] {new PointF(x - 6.5f * k, y + .5f * k), new PointF(x - 2 * k, y + 5 * k), new PointF(x + 6.5f * k, y - 5 * k)});
            else if (etat == Etat.Mauvais || etat == Etat.Reserve)
            {
                g.DrawLine(s, x, y - 7 * k, x, y + 1.5f * k);
                g.DrawLine(s, x, y + 7 * k, x, y + 7.2f * k);
            }
            else
                Texte(g, numero, Police(16 * k / E, true), Rectangle.Round(p), s.Color, Milieu);
        }
    }
}

// A text, which goes to the next line when it has to
sealed class Mots : Control
{
    public double Taille;
    public bool Gras, Centre, Egal;             // Egal: its lines are as long as each other
    Color teinte;

    public Mots(double taille, bool gras, Color couleur)
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.ResizeRedraw | ControlStyles.SupportsTransparentBackColor, true);
        SetStyle(ControlStyles.Selectable, false);
        BackColor = Color.Transparent;
        TabStop = false;
        Taille = taille;
        Gras = gras;
        teinte = couleur;
        AccessibleRole = AccessibleRole.StaticText;
    }

    public Color Teinte
    {
        get { return teinte; }
        set
        {
            if (teinte != value)
                Invalidate();
            teinte = value;
        }
    }

    public Font Police { get { return Style.Police(Taille, Gras, Text); } }
    public int Haut(int large) { return Style.Hauteur(Text, Police, large); }
    protected override void OnTextChanged(EventArgs e) { Invalidate(); base.OnTextChanged(e); }
    protected override void OnPaint(PaintEventArgs e)
    {
        int l = Egal ? Style.Egaliser(Text, Police, Width) : Width;
        Style.Soigner(e.Graphics);
        Style.Texte(e.Graphics, Text, Police, new Rectangle(Centre ? (Width - l) / 2 : 0, 0, l, Height), Teinte, (Style.Gauche | Style.Lignes) | (Centre ? TextFormatFlags.HorizontalCenter : 0));
    }
}

// Button: a plate; solid for the main action, subtle for the others
class Bouton : Button
{
    public bool Principal;
    public double Taille;
    protected bool survol, appui;

    public Bouton(double taille)
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.ResizeRedraw | ControlStyles.SupportsTransparentBackColor, true);
        FlatStyle = FlatStyle.Flat;
        FlatAppearance.BorderSize = 0;
        BackColor = Color.Transparent;
        Cursor = Cursors.Hand;
        Taille = taille;
    }
    protected override void OnMouseEnter(EventArgs e) { survol = true; Invalidate(); base.OnMouseEnter(e); }
    protected override void OnMouseLeave(EventArgs e) { survol = appui = false; Invalidate(); base.OnMouseLeave(e); }
    protected override void OnMouseDown(MouseEventArgs e) { appui = true; Invalidate(); base.OnMouseDown(e); }
    protected override void OnMouseUp(MouseEventArgs e) { appui = false; Invalidate(); base.OnMouseUp(e); }

    public Font Police { get { return Style.Police(Taille, true); } }
    public int Large { get { return Style.Taille(Text, Police).Width + Style.P(2.6 * Taille); } }      // what its text needs

    // What is around the plate, inside the control: its shadow, and the ring that says where the keyboard is
    public const int Bord = 5;
    protected RectangleF Cadre { get { float m = Style.P(Bord); return new RectangleF(m, m, Width - 2 * m, Height - 2 * m); } }

    protected override void OnPaint(PaintEventArgs e)
    {
        InvokePaintBackground(this, e);
        Style.Soigner(e.Graphics);
        RectangleF r = Cadre;
        if (appui)
            r.Offset(0, Style.P(1));
        Color encre = Style.Clair;
        if (Principal)
        {
            Color h = Color.FromArgb(96, 222, 212), b = Color.FromArgb(38, 172, 163);
            if (survol) { h = Style.Melange(h, Color.White, .25); b = Style.Melange(b, Color.White, .12); }
            if (!Enabled) { h = Color.FromArgb(56, 68, 71); b = Color.FromArgb(40, 50, 53); }
            Style.Plaque(e.Graphics, r, r.Height / 2, h, b, Color.FromArgb(Enabled ? 150 : 40, 224, 255, 252));
            encre = Enabled ? Color.FromArgb(2, 34, 32) : Color.FromArgb(150, 168, 170);
        }
        else
        {
            Pastille(e.Graphics, r, survol && Enabled);
            if (!Enabled)
                encre = Color.FromArgb(134, 152, 154);
        }
        Style.Texte(e.Graphics, Text, Police, Rectangle.Round(r), encre, Style.Milieu | TextFormatFlags.EndEllipsis);
        Viseur(e.Graphics, r, r.Height / 2);
    }

    public static void Pastille(Graphics g, RectangleF r, bool vive)
    {
        Style.Plaque(g, r, r.Height / 2, Color.FromArgb(vive ? 130 : 88, 58, 92, 98), Color.FromArgb(vive ? 130 : 88, 26, 42, 46), Color.FromArgb(vive ? 120 : 70, 176, 240, 234));
    }

    protected void Viseur(Graphics g, RectangleF r, float rayon)
    {
        if (!Focused || !Style.Clavier)
            return;
        r.Inflate(Style.P(3), Style.P(3));
        using (GraphicsPath p = Style.Arrondi(r, rayon + Style.P(3)))
        using (Pen s = new Pen(Principal ? Style.Clair : Style.Lampe, Style.P(2)))
            g.DrawPath(s, p);
    }
}

// A page of the window, in its header: pink under the one that is shown
sealed class Onglet : Bouton
{
    public bool Choisi;
    public string Compte = "";      // "45%": what is being made there, when another page hides it

    public Onglet() : base(15) { AccessibleRole = AccessibleRole.PageTab; }

    public new int Large { get { return Style.Taille(Text + (Compte == "" ? "" : "  100%"), Police).Width + Style.P(32); } }

    protected override void OnPaint(PaintEventArgs e)
    {
        InvokePaintBackground(this, e);
        Graphics g = e.Graphics;
        Style.Soigner(g);
        Rectangle r = new Rectangle(Style.P(16), 0, Width - Style.P(32), Height);
        Style.Texte(g, Text, Police, r, !Enabled ? Color.FromArgb(104, 121, 123) : Choisi || survol ? Style.Clair : Style.Doux, Style.Gauche | TextFormatFlags.VerticalCenter);
        if (Compte != "")
            Style.Texte(g, Compte, Police, r, Style.Lampe, TextFormatFlags.Right | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding);
        if (Choisi)
            using (SolidBrush b = new SolidBrush(Style.Rose))
                g.FillRectangle(b, r.X, Height - Style.P(4), r.Width, Style.P(4));
        if (Focused && Style.Clavier)
            using (GraphicsPath p = Style.Arrondi(new RectangleF(Style.P(5), Height / 2 - Style.P(17), Width - Style.P(10), Style.P(34)), Style.P(9)))
            using (Pen s = new Pen(Style.Lampe, Style.P(2)))
                g.DrawPath(s, p);
    }
}

enum Etat { Vide, Attente, Bon, Reserve, Mauvais }     // Reserve: it may work, without guarantee

// Something to fill in: what was put in it, its state, and what a click does
sealed class Carte : Bouton
{
    public string Titre = "", Detail = "", Chemin = "", Etiquette = "";     // Chemin: a path, on one line, cut in the middle
    public Etat Etat;
    public double Part, Tour;       // Part: of the image that is already checked; Tour: where this ring starts, for one that turns
    public bool Receveur;           // a file can be dropped on it
    public bool Depose;             // one is being dragged over it

    public Carte() : base(15) { }

    const double Marge = 20, Ecart = 14, Rond = 30;
    static Font Fine { get { return Style.Police(13, false); } }
    Font Mince { get { return Style.Police(12.5, false, Chemin); } }
    static Font Grasse { get { return Style.Police(12.5, true); } }
    int Pastille_ { get { return Etiquette == "" ? 0 : Style.Taille(Etiquette, Grasse).Width + Style.P(32); } }
    bool Signe_ { get { return Etat != Etat.Vide; } }

    // The texts in this width, between the sign and what a click does -> their heights
    int[] Lignes(int large)
    {
        return new[] {Titre == "" ? 0 : Style.Hauteur(Titre, Police, large) + Style.P(2), Style.Hauteur(Detail, Fine, large), Chemin == "" ? 0 : Style.Ligne(Mince) + (Titre + Detail == "" ? 0 : Style.P(3))};
    }

    int Place(int large) { return large - Style.P(2 * Marge + (Signe_ ? Rond + Ecart : 0) + (Etiquette == "" ? 0 : 18)) - Pastille_; }

    // The height it needs in this width (that of the plate: the control has its Bord around it)
    public int Haut(int large)
    {
        int h = 0;
        foreach (int x in Lignes(Place(large)))
            h += x;
        return Math.Max(Style.P(Style.Serre ? 56 : 66), h + Style.P(Style.Serre ? 22 : 32));
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        InvokePaintBackground(this, e);
        Graphics g = e.Graphics;
        Style.Soigner(g);
        RectangleF r = Cadre;
        float rayon = Style.P(14);
        bool vide = Receveur && Etat == Etat.Vide, vif = Depose || survol && Enabled;
        Color bord = Etat == Etat.Mauvais ? Color.FromArgb(150, Style.Rouge) : Etat == Etat.Bon ? Color.FromArgb(110, Style.Vert) : Etat == Etat.Reserve ? Color.FromArgb(130, Style.Lampe) : Color.FromArgb(survol && Enabled ? 130 : 60, 176, 240, 234);
        int plein = vif ? 108 : 78;
        Style.Plaque(g, r, rayon, Color.FromArgb(plein, 58, 92, 98), Color.FromArgb(plein, 26, 42, 46), vide || Depose ? Color.Transparent : bord);
        if (vide || Depose)
            using (GraphicsPath p = Style.Arrondi(r, rayon))
            using (Pen s = new Pen(vif ? Style.Lampe : Color.FromArgb(150, Style.Lampe), Style.E * (Depose ? 2.4f : 1.4f)))
            {
                if (!Depose)
                    s.DashPattern = new[] {5f, 4f};
                g.DrawPath(s, p);
            }

        int px = (int)r.X + Style.P(Marge), large = Place((int)r.Width), pl = Pastille_, ph = Style.P(30);
        Color fine = Etat == Etat.Mauvais ? Style.Alerte : Style.Doux;
        // tall and empty: all in the middle, one under the other
        if (vide && Titre == "")
        {
            int seul = Style.Egaliser(Detail, Fine, Math.Min((int)r.Width - Style.P(2 * Marge), Style.P(620))), ht = Style.Hauteur(Detail, Fine, seul), tout = ht + Style.P(14) + ph;
            if (r.Height >= tout + Style.P(30))
            {
                int haut = (int)(r.Y + (r.Height - tout) / 2);
                Style.Texte(g, Detail, Fine, new Rectangle((int)(r.X + (r.Width - seul) / 2), haut, seul, ht), Style.Doux, Style.Gauche | Style.Lignes | TextFormatFlags.HorizontalCenter);
                Etiqueter(g, new RectangleF(r.X + (r.Width - pl) / 2, haut + ht + Style.P(14), pl, ph));
                Viseur(g, r, rayon);
                return;
            }
        }
        if (Signe_)
        {
            Style.Signe(g, new RectangleF(px, r.Y + (r.Height - Style.P(Rond)) / 2, Style.P(Rond), Style.P(Rond)), "", Etat, Part, Tour);
            px += Style.P(Rond + Ecart);
        }
        int[] h = Lignes(large);
        int y = (int)(r.Y + (r.Height - h[0] - h[1] - h[2]) / 2);
        if (h[0] > 0)
            Style.Texte(g, Titre, Police, new Rectangle(px, y, Style.Egaliser(Titre, Police, large), h[0]), Style.Clair, Style.Gauche | Style.Lignes);
        if (h[1] > 0)
            Style.Texte(g, Detail, Fine, new Rectangle(px, y + h[0], Style.Egaliser(Detail, Fine, large), h[1] + 1), fine, Style.Gauche | Style.Lignes);
        if (h[2] > 0)
            Style.Texte(g, Style.Chemin(Chemin, Mince, large), Mince, new Rectangle(px, y + h[0] + h[1] + h[2] - Style.Ligne(Mince), large, Style.Ligne(Mince)), Titre + Detail == "" ? Style.Clair : Style.Doux, Style.Gauche | TextFormatFlags.SingleLine);
        if (pl > 0)
            Etiqueter(g, new RectangleF(r.Right - Style.P(Marge - 2) - pl, r.Y + (r.Height - ph) / 2, pl, ph));
        Viseur(g, r, rayon);
    }

    void Etiqueter(Graphics g, RectangleF p)
    {
        Pastille(g, p, survol && Enabled);
        Style.Texte(g, Etiquette, Grasse, Rectangle.Round(p), Style.Clair, Style.Milieu);
    }
}

// Checkbox: its sentence, and under it what explains it
sealed class Case : CheckBox
{
    public string Aide = "";
    public Color Teinte = Style.Doux;       // of the explanation
    public double Taille = 14.5;
    bool survol;

    public Case()
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.ResizeRedraw | ControlStyles.SupportsTransparentBackColor, true);
        BackColor = Color.Transparent;
        Cursor = Cursors.Hand;
    }
    protected override void OnMouseEnter(EventArgs e) { survol = true; Invalidate(); base.OnMouseEnter(e); }
    protected override void OnMouseLeave(EventArgs e) { survol = false; Invalidate(); base.OnMouseLeave(e); }

    const double Bord = 4, Cote = 24, Ecart = 14;
    Font Police { get { return Style.Police(Taille, false); } }
    static Font Fine { get { return Style.Police(13, false); } }

    // The height it needs in this width, its edges included
    public int Haut(int large)
    {
        large -= Style.P(Bord + Cote + Ecart + 2);
        int h = Style.Hauteur(Text, Police, large);
        if (Aide != "")
            h += Style.P(2) + Style.Hauteur(Aide, Fine, large);
        return Math.Max(Style.P(Cote), h) + 2 * Style.P(Bord);
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        InvokePaintBackground(this, e);
        Graphics g = e.Graphics;
        Style.Soigner(g);
        float d = Style.P(Cote), k = Style.E;
        int x = Style.P(Bord + Cote + Ecart), large = Width - x - Style.P(2), h = Style.Hauteur(Text, Police, large);
        int aide = Aide == "" ? 0 : Style.P(2) + Style.Hauteur(Aide, Fine, large), y = (Height - h - aide) / 2;
        // the box is next to the first line, or in the middle of a sentence without explanation
        RectangleF r = new RectangleF(Style.P(Bord), Aide == "" ? (Height - d) / 2 : Math.Max(Style.P(Bord), y + (Style.Ligne(Police) - d) / 2), d, d);
        Color haut = Checked ? Style.Melange(Style.Vert, Color.White, .3) : Color.FromArgb(survol ? 130 : 90, 58, 92, 98);
        Color bas = Checked ? Style.Melange(Style.Vert, Color.Black, .15) : Color.FromArgb(survol ? 130 : 90, 26, 42, 46);
        Style.Plaque(g, r, Style.P(7), haut, bas, Checked ? Color.FromArgb(120, 230, 255, 230) : survol ? Style.Lampe : Color.FromArgb(150, 176, 240, 234));
        if (Checked)
            using (Pen s = new Pen(Color.FromArgb(24, 40, 34), Style.P(3)))
            {
                s.StartCap = s.EndCap = LineCap.Round;
                s.LineJoin = LineJoin.Round;
                float cx = r.X + d / 2, cy = r.Y + d / 2;
                g.DrawLines(s, new[] {new PointF(cx - 6 * k, cy + .5f * k), new PointF(cx - 2 * k, cy + 4.5f * k), new PointF(cx + 6 * k, cy - 4.5f * k)});
            }
        Style.Texte(g, Text, Police, new Rectangle(x, y, Aide == "" ? Style.Egaliser(Text, Police, large) : large, h + 1), Style.Clair, Style.Gauche | Style.Lignes);
        if (Aide != "")
            Style.Texte(g, Aide, Fine, new Rectangle(x, y + h + Style.P(2), Style.Egaliser(Aide, Fine, large), aide), Teinte, Style.Gauche | Style.Lignes);
        if (Focused && Style.Clavier)
        {
            r.Inflate(Style.P(3), Style.P(3));
            using (GraphicsPath p = Style.Arrondi(r, Style.P(9)))
            using (Pen s = new Pen(Style.Lampe, Style.P(2)))
                g.DrawPath(s, p);
        }
    }
}

// The disc: it is burned from the center to the edge, and spins during the work
sealed class Disque : Control
{
    public double Part;             // 0 to 1; what is burned
    public bool Tourne, Fini;
    public string Milieu = "";
    double angle, montre, eclat, attente, cout;

    public Disque()
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.ResizeRedraw | ControlStyles.SupportsTransparentBackColor, true);
        SetStyle(ControlStyles.Selectable, false);
        BackColor = Color.Transparent;
        TabStop = false;
    }

    // dt in seconds. A large disc takes longer to draw: never more than a quarter of the time of one processor, and less when nothing is being made
    public void Avancer(double dt)
    {
        bool calme = !Tourne && Math.Abs(Part - montre) < .001 && eclat == (Fini ? 1 : 0);
        angle = (angle + dt * (Tourne ? 150 : 9)) % 360;
        montre += (Part - montre) * Math.Min(1, dt * 5);
        eclat = Math.Max(0, Math.Min(1, eclat + (Fini ? dt : -dt)));
        attente += dt;
        if (attente < Math.Max(4 * cout, calme ? .08 : 0))
            return;
        attente = 0;
        Invalidate();
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        Stopwatch temps = Stopwatch.StartNew();
        Graphics g = e.Graphics;
        Style.Soigner(g);
        float cote = Math.Min(Width, Height), marge = Math.Min(Style.P(14), cote * .07f), h = marge / 14;      // h: a unit of the halo
        float cx = Width / 2f, cy = Height / 2f, R = cote / 2 - marge, trou = R * .30f, zone = R * .40f, bord = R * .95f;
        if (R < 4)
            return;

        // shadow and halo
        for (int i = 6; i > 0; i--)
            Rond(g, cx, cy + 3 * h, R + i * h * 1.8f, Color.FromArgb(16, 0, 0, 0));
        if (eclat > 0 || Tourne)
            for (int i = 7; i > 0; i--)
                Rond(g, cx, cy, R + i * h * 1.6f, Color.FromArgb((int)(13 * (Tourne ? .6 : eclat)), Style.Lampe));

        using (GraphicsPath rond = new GraphicsPath())
        {
            rond.AddEllipse(cx - R, cy - R, 2 * R, 2 * R);
            using (LinearGradientBrush b = new LinearGradientBrush(new RectangleF(cx - R, cy - R, 2 * R, 2 * R), Color.FromArgb(206, 216, 218), Color.FromArgb(98, 114, 118), 55f))
                g.FillPath(b, rond);
        }
        // burned part: turquoise, with a glowing pink edge
        float r = zone + (bord - zone) * (float)montre;
        if (montre > .002)
        {
            using (GraphicsPath a = Anneau(cx, cy, zone, r))
            using (LinearGradientBrush b = new LinearGradientBrush(new RectangleF(cx - R, cy - R, 2 * R, 2 * R), Color.FromArgb(214, 30, 140, 134), Color.FromArgb(226, 8, 66, 68), 60f))
                g.FillPath(b, a);
            if (Tourne)
                for (int i = 0; i < 3; i++)
                    using (Pen s = new Pen(Color.FromArgb(i == 2 ? 255 : 60, i == 2 ? Color.FromArgb(255, 206, 228) : Style.Rose), h * (i == 0 ? 8 : i == 1 ? 4.5f : 1.8f)))
                        g.DrawEllipse(s, cx - r, cy - r, 2 * r, 2 * r);
        }
        // grooves
        using (Pen s = new Pen(Color.FromArgb(20, 20, 10, 40), 1))
            for (float x = zone; x < bord; x += Math.Max(3, R / 28))
                g.DrawEllipse(s, cx - x, cy - x, 2 * x, 2 * x);
        // iridescent reflections: four pairs of fans, which rotate
        double[] places = {28, 118, 208, 298};
        for (int k = 0; k < places.Length; k++)
            for (int i = 0; i < 26; i++)
            {
                double u = (i - 12.5) / 12.5, force = (1 - u * u) * (k % 2 == 0 ? 74 : 34);
                using (GraphicsPath a = Part_(cx, cy, zone, bord, (float)(places[k] + angle + i * 1.7 - 22), 2.1f))
                using (SolidBrush b = new SolidBrush(Color.FromArgb((int)force, Teinte(i / 26.0))))
                    g.FillPath(b, a);
            }
        using (Pen s = new Pen(Color.FromArgb(120, 255, 255, 255), h))
            g.DrawEllipse(s, cx - R, cy - R, 2 * R, 2 * R);
        // middle: transparent hub, where the progress is written
        Rond(g, cx, cy, zone, Color.FromArgb(226, 196, 220, 220));
        Rond(g, cx, cy, zone - 3 * h, Color.FromArgb(255, 13, 21, 23));
        using (Pen s = new Pen(Color.FromArgb(80, 255, 255, 255), h))
            g.DrawEllipse(s, cx - trou, cy - trou, 2 * trou, 2 * trou);
        if (Milieu != "" && R > Style.P(56))
            Style.Texte(g, Milieu, Style.Police(R / Style.E * .20, true), Rectangle.Round(new RectangleF(cx - zone, cy - zone, 2 * zone, 2 * zone)), Fini ? Style.Lampe : Style.Clair, Style.Milieu | TextFormatFlags.NoClipping);
        cout = cout * .8 + temps.Elapsed.TotalSeconds * .2;
    }

    static void Rond(Graphics g, float x, float y, float r, Color c)
    {
        using (SolidBrush b = new SolidBrush(c))
            g.FillEllipse(b, x - r, y - r, 2 * r, 2 * r);
    }

    static GraphicsPath Anneau(float x, float y, float r1, float r2)
    {
        GraphicsPath p = new GraphicsPath(FillMode.Alternate);
        p.AddEllipse(x - r2, y - r2, 2 * r2, 2 * r2);
        p.AddEllipse(x - r1, y - r1, 2 * r1, 2 * r1);
        return p;
    }

    static GraphicsPath Part_(float x, float y, float r1, float r2, float debut, float large)
    {
        GraphicsPath p = new GraphicsPath();
        p.AddArc(x - r2, y - r2, 2 * r2, 2 * r2, debut, large);
        p.AddArc(x - r1, y - r1, 2 * r1, 2 * r1, debut + large, -large);
        p.CloseFigure();
        return p;
    }

    static Color Teinte(double t)   // from red to violet, very light
    {
        double[] c = new double[3];
        for (int i = 0; i < 3; i++)
            c[i] = .62 + .38 * Math.Cos(2 * Math.PI * (t * .82 - i / 3.0));
        return Color.FromArgb((int)(255 * c[0]), (int)(255 * c[1]), (int)(255 * c[2]));
    }
}

// A port to choose on the first page: a banner in the color of its console, a title, what it needs
sealed class Port : Bouton
{
    public string Console = "", Titre = "", Detail = "", Besoin = "";
    public bool Blanc, Pret, Choisi;       // white banner; can be built; the one chosen
    public event Action Ouvre;

    public Port() : base(19) { }

    // A button has no event for the double click
    bool deux;
    protected override void OnMouseDown(MouseEventArgs e) { deux = e.Button == MouseButtons.Left && e.Clicks == 2; base.OnMouseDown(e); }
    protected override void OnMouseUp(MouseEventArgs e)
    {
        base.OnMouseUp(e);
        if (deux && Ouvre != null)
            Ouvre();
        deux = false;
    }

    // Enter opens it: the keyboard has already chosen it by coming here
    protected override bool ProcessDialogKey(Keys k)
    {
        if (k != Keys.Return || Ouvre == null)
            return base.ProcessDialogKey(k);
        Ouvre();
        return true;
    }

    // What its texts take at this width, and the least height that shows all of them
    int Textes(int large) { return Style.Hauteur(Titre, Police, large - Style.P(40)) + Style.Hauteur(Detail, Style.Police(14, false), large - Style.P(40)); }
    public int Haut(int large) { return Style.P(84) + Textes(large); }

    protected override void OnPaint(PaintEventArgs e)
    {
        InvokePaintBackground(this, e);
        Graphics g = e.Graphics;
        Style.Soigner(g);
        RectangleF r = Cadre;
        int plein = Choisi || survol ? 130 : 84;
        bool serre = r.Height < Math.Max(Style.P(196), Style.P(122) + Textes((int)r.Width));
        Style.Plaque(g, r, Style.P(14), Color.FromArgb(plein, 58, 92, 98), Color.FromArgb(plein, 26, 42, 46), Color.FromArgb(survol ? 130 : 60, 176, 240, 234));
        int x = (int)r.X + Style.P(20), large = (int)r.Width - Style.P(40), haut = Style.P(serre ? 34 : 42);
        GraphicsState etat = g.Save();
        using (GraphicsPath p = Style.Arrondi(r, Style.P(14)))
            g.SetClip(p, CombineMode.Intersect);
        using (SolidBrush b = new SolidBrush(Console == "" ? Color.FromArgb(70, 134, 158, 160) : Blanc ? Color.FromArgb(246, 249, 249) : Color.Black))
            g.FillRectangle(b, r.X, r.Y, r.Width, haut);
        using (SolidBrush b = new SolidBrush(Console == "" ? Color.FromArgb(90, 134, 158, 160) : Style.Lampe))
            g.FillRectangle(b, r.X, r.Y + haut, r.Width, Style.P(2));
        g.Restore(etat);
        Rectangle bande = new Rectangle(x, (int)r.Y, large, haut);
        Style.Texte(g, Console == "" ? T.De("plus_tard") : Console, Style.Police(15.5, true), bande, Blanc ? Color.FromArgb(13, 20, 22) : Style.Clair, Style.Gauche | TextFormatFlags.VerticalCenter);
        if (Console != "" && !Pret)
            Style.Texte(g, T.De("bientot"), Style.Police(12, true), bande, Blanc ? Color.FromArgb(200, 30, 100) : Style.Rose, TextFormatFlags.Right | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding);
        int y = (int)r.Y + haut + Style.P(serre ? 12 : 20), ht = Style.Hauteur(Titre, Police, large), bas = (int)r.Bottom - Style.P(serre ? 32 : 40);
        Style.Texte(g, Titre, Police, new Rectangle(x, y, large, ht), Console == "" ? Style.Doux : Style.Clair, Style.Gauche | Style.Lignes);
        y += ht + Style.P(serre ? 2 : 6);
        Style.Texte(g, Detail, Style.Police(14, false), new Rectangle(x, y, Style.Egaliser(Detail, Style.Police(14, false), large), Math.Max(0, (Besoin == "" ? (int)r.Bottom - Style.P(8) : bas) - y)), Style.Doux, Style.Gauche | TextFormatFlags.WordBreak | TextFormatFlags.EndEllipsis);
        Style.Texte(g, Besoin, Style.Police(14, false), new Rectangle(x, bas, large, Style.P(22)), Style.Lampe, Style.Gauche);
        if (Choisi)
            using (GraphicsPath p = Style.Arrondi(r, Style.P(14)))
            using (Pen s = new Pen(Style.Lampe, Style.P(2.4)))
                g.DrawPath(s, p);
        Viseur(g, r, Style.P(14));
    }
}

// The row of ports, which slides when they do not all fit: arrows, wheel, keyboard. One more port: one more line in Fenetre
sealed class Rangee : Control
{
    public readonly List<Port> Ports = new List<Port>();
    public int Choix;
    public event Action Change, Ouvre;
    int unite, ecart;               // width of a port, and what is between two of them
    double place;

    public Rangee()
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.ResizeRedraw | ControlStyles.SupportsTransparentBackColor, true);
        BackColor = Color.Transparent;
        TabStop = false;
    }

    int But { get { return Math.Min(Choix * (unite + ecart), Math.Max(0, Ports.Count * (unite + ecart) - ecart - Width)); } }

    public void Ajouter(Port p)
    {
        int n = Ports.Count;
        p.Text = p.AccessibleName = p.Titre + (p.Console == "" ? "" : ", " + p.Console);
        p.AccessibleDescription = p.Detail;
        p.TabIndex = n;
        p.Click += delegate { Choisir(n); };
        p.Enter += delegate { Choisir(n); };
        p.Ouvre += delegate { if (Ouvre != null) Ouvre(); };
        Ports.Add(p);
        Controls.Add(p);
        Choisir(Choix);
    }

    public void Choisir(int n)
    {
        Choix = Math.Max(0, Math.Min(Ports.Count - 1, n));
        for (int i = 0; i < Ports.Count; i++)
            if (Ports[i].Choisi != (i == Choix))
            {
                Ports[i].Choisi = i == Choix;
                Ports[i].Invalidate();
            }
        if (Change != null)
            Change();
    }

    protected override void OnMouseWheel(MouseEventArgs e)
    {
        Choisir(Choix + (e.Delta < 0 ? 1 : -1));
        Style.Prendre(e);
    }

    // The width of a port and the space between two, in pixels, for a row that has just changed its size
    public void Regler(int large, int entre)
    {
        unite = large;
        ecart = entre;
        place = But;
        Placer();
    }

    void Placer()
    {
        for (int i = 0; i < Ports.Count; i++)
            Ports[i].Bounds = new Rectangle(i * (unite + ecart) - (int)Math.Round(place), 0, unite, Height);
    }

    public void Avancer(double dt)
    {
        int but = But;
        if (place == but)
            return;
        place = Math.Abs(but - place) < .5 ? but : place + (but - place) * Math.Min(1, dt * 12);
        Placer();
        Invalidate(true);
    }
}
}
