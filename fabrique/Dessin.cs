// pjd2ps2 (c) 2026 the pjd2ps2 authors; license GPL-3.0-or-later, with the additional permission in licenses/pjd2ps2.txt
// The look of the window, drawn entirely here: a workshop at night, and a disc being burned.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.Windows.Forms;

static class Style
{
    public static float E = 1;      // screen scaling (1 = 96 dots per inch)
    public static readonly Color Haut = Color.FromArgb(38, 24, 66), Bas = Color.FromArgb(14, 11, 30), Lampe = Color.FromArgb(255, 184, 84);
    public static readonly Color Clair = Color.FromArgb(246, 240, 255), Doux = Color.FromArgb(190, 178, 216), Vert = Color.FromArgb(142, 222, 150);
    public static readonly Color Rouge = Color.FromArgb(255, 138, 128);

    public static int P(double x) { return (int)Math.Round(x * E); }
    public static Font Police(double taille, bool gras)
    {
        return new Font(gras ? "Segoe UI Semibold" : "Segoe UI", (float)(taille * E), FontStyle.Regular, GraphicsUnit.Pixel);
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
            p.AddEllipse(taille.Width - P(330), -P(260), P(560), P(470));
            using (PathGradientBrush b = new PathGradientBrush(p))
            {
                b.CenterColor = Color.FromArgb(70, Lampe);
                b.SurroundColors = new[] {Color.FromArgb(0, Lampe)};
                g.FillPath(b, p);
            }
        }
        Random h = new Random(5);
        for (int i = 0; i < 70; i++)
        {
            float x = (float)h.NextDouble() * taille.Width, y = (float)Math.Pow(h.NextDouble(), 1.4) * taille.Height, r = P(.5 + h.NextDouble());
            using (SolidBrush b = new SolidBrush(Color.FromArgb(20 + h.Next(70), Clair)))
                g.FillEllipse(b, x, y, r, r);
        }
    }

    // Glass plate: shadow, gradient, reflection at the top, light edge
    public static void Plaque(Graphics g, RectangleF r, float rayon, Color haut, Color bas, Color bord)
    {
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
            RectangleF moitie = new RectangleF(r.X, r.Y, r.Width, r.Height * .48f);
            using (LinearGradientBrush b = new LinearGradientBrush(new RectangleF(moitie.X, moitie.Y - 1, moitie.Width, moitie.Height + 2), Color.FromArgb(46, 255, 255, 255), Color.FromArgb(8, 255, 255, 255), 90f))
                g.FillRectangle(b, moitie);
            g.Restore(etat);
            using (Pen s = new Pen(bord, E))
                g.DrawPath(s, p);
        }
    }

    public static readonly TextFormatFlags Gauche = TextFormatFlags.Left | TextFormatFlags.NoPrefix | TextFormatFlags.NoPadding;

    public static void Texte(Graphics g, string s, Font f, Rectangle r, Color c, TextFormatFlags comment)
    {
        TextRenderer.DrawText(g, s, f, r, c, comment);
    }
}

// Button: a plate; solid for the main action, subtle for the others
class Bouton : Button
{
    public bool Principal;
    protected bool survol, appui;

    public Bouton(double taille)
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.SupportsTransparentBackColor, true);
        FlatStyle = FlatStyle.Flat;
        FlatAppearance.BorderSize = 0;
        BackColor = Color.Transparent;
        Cursor = Cursors.Hand;
        Font = Style.Police(taille, true);
    }
    protected override void OnMouseEnter(EventArgs e) { survol = true; Invalidate(); base.OnMouseEnter(e); }
    protected override void OnMouseLeave(EventArgs e) { survol = appui = false; Invalidate(); base.OnMouseLeave(e); }
    protected override void OnMouseDown(MouseEventArgs e) { appui = true; Invalidate(); base.OnMouseDown(e); }
    protected override void OnMouseUp(MouseEventArgs e) { appui = false; Invalidate(); base.OnMouseUp(e); }

    protected RectangleF Cadre { get { float m = Style.P(4); return new RectangleF(m, m, Width - 2 * m, Height - 2 * m - Style.P(1)); } }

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
            Color h = Color.FromArgb(255, 206, 116), b = Color.FromArgb(240, 128, 62);
            if (survol) { h = Style.Melange(h, Color.White, .25); b = Style.Melange(b, Color.White, .12); }
            if (!Enabled) { h = Color.FromArgb(84, 74, 108); b = Color.FromArgb(62, 54, 86); }
            Style.Plaque(e.Graphics, r, r.Height / 2, h, b, Color.FromArgb(Enabled ? 150 : 40, 255, 244, 214));
            encre = Enabled ? Color.FromArgb(62, 26, 8) : Color.FromArgb(150, 140, 176);
        }
        else
            Style.Plaque(e.Graphics, r, r.Height / 2, Color.FromArgb(survol ? 120 : 84, 120, 96, 170), Color.FromArgb(survol ? 120 : 84, 70, 54, 116), Color.FromArgb(70, 230, 214, 255));
        Style.Texte(e.Graphics, Text, Font, Rectangle.Round(r), encre, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix | TextFormatFlags.EndEllipsis);
        Viseur(e.Graphics, r, r.Height / 2);
    }

    protected void Viseur(Graphics g, RectangleF r, float rayon)
    {
        if (!Focused || !ShowFocusCues)
            return;
        r.Inflate(Style.P(2), Style.P(2));
        using (GraphicsPath p = Style.Arrondi(r, rayon + Style.P(2)))
        using (Pen s = new Pen(Style.Lampe, Style.P(2)))
            g.DrawPath(s, p);
    }
}

enum Etat { Vide, Attente, Bon, Reserve, Mauvais }     // Reserve: it may work, without guarantee

// A step to fill in: number, title, what was put in it
sealed class Carte : Bouton
{
    public string Numero = "", Titre = "", Detail = "", Etiquette = "";
    public Etat Etat;
    public bool Depose;             // a file is being dragged over it
    public bool Chemin;             // the detail is a path: one line, cut in the middle

    public Carte() : base(15) { }

    protected override void OnPaint(PaintEventArgs e)
    {
        InvokePaintBackground(this, e);
        Graphics g = e.Graphics;
        Style.Soigner(g);
        RectangleF r = Cadre;
        Color bord = Etat == Etat.Mauvais ? Color.FromArgb(150, Style.Rouge) : Etat == Etat.Bon ? Color.FromArgb(110, Style.Vert) : Etat == Etat.Reserve ? Color.FromArgb(130, Style.Lampe) : Color.FromArgb(survol && Enabled ? 130 : 60, 230, 214, 255);
        if (Depose)
            bord = Style.Lampe;
        int plein = Depose || survol && Enabled ? 108 : 78;
        Style.Plaque(g, r, Style.P(14), Color.FromArgb(plein, 128, 104, 182), Color.FromArgb(plein, 66, 50, 112), bord);

        // badge: the number, then a sign
        float d = Style.P(30);
        RectangleF p = new RectangleF(r.X + Style.P(16), r.Y + (r.Height - d) / 2, d, d);
        Color c = Etat == Etat.Bon ? Style.Vert : Etat == Etat.Mauvais ? Style.Rouge : Style.Lampe;
        using (LinearGradientBrush b = new LinearGradientBrush(new RectangleF(p.X, p.Y - 1, p.Width, p.Height + 2), Style.Melange(c, Color.White, .35), Style.Melange(c, Color.Black, .18), 90f))
            g.FillEllipse(b, p);
        using (Pen s = new Pen(Color.FromArgb(44, 22, 40), Style.P(3)))
        {
            s.StartCap = s.EndCap = LineCap.Round;
            s.LineJoin = LineJoin.Round;
            float x = p.X + d / 2, y = p.Y + d / 2, k = Style.E;
            if (Etat == Etat.Bon)
                g.DrawLines(s, new[] {new PointF(x - 6.5f * k, y + .5f * k), new PointF(x - 2 * k, y + 5 * k), new PointF(x + 6.5f * k, y - 5 * k)});
            else if (Etat == Etat.Mauvais || Etat == Etat.Reserve)
            {
                g.DrawLine(s, x, y - 7 * k, x, y + 1.5f * k);
                g.DrawLine(s, x, y + 7 * k, x, y + 7.2f * k);
            }
            else
                using (Font f = Style.Police(16, true))
                    Style.Texte(g, Numero, f, Rectangle.Round(p), s.Color, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding);
        }
        int gauche = (int)p.Right + Style.P(14), large = (int)r.Right - gauche - Style.P(16);
        using (Font f = Style.Police(12.5, false))
        {
            TextFormatFlags comment = Style.Gauche | (Chemin ? TextFormatFlags.PathEllipsis | TextFormatFlags.SingleLine : TextFormatFlags.WordBreak | TextFormatFlags.EndEllipsis);
            Size t = TextRenderer.MeasureText(g, Detail, f, new Size(large, 999), comment);
            int haut = Style.P(21), h = Math.Min(t.Height, 3 * TextRenderer.MeasureText(g, "X", f).Height);
            int y = (int)(r.Y + (r.Height - haut - h) / 2);
            Style.Texte(g, Titre, Font, new Rectangle(gauche, y, large, haut), Style.Clair, Style.Gauche | TextFormatFlags.EndEllipsis);
            if (Etiquette != "")
                Style.Texte(g, Etiquette, f, new Rectangle(gauche, y + Style.P(2), large, haut), Color.FromArgb(150, 138, 180), TextFormatFlags.Right | TextFormatFlags.NoPadding);
            // too long for three lines: one pixel less, because the "..." goes to the first line that does not fit entirely
            Rectangle place = new Rectangle(gauche, y + haut, large, h < t.Height ? h - 1 : h + Style.P(2));
            Style.Texte(g, Detail, f, place, Etat == Etat.Mauvais ? Color.FromArgb(255, 196, 188) : Style.Doux, comment);
        }
        Viseur(g, r, Style.P(14));
    }
}

// Checkbox, with its sentence
sealed class Case : CheckBox
{
    bool survol;

    public Case()
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.SupportsTransparentBackColor, true);
        BackColor = Color.Transparent;
        Cursor = Cursors.Hand;
        Font = Style.Police(13.5, false);
    }
    protected override void OnMouseEnter(EventArgs e) { survol = true; Invalidate(); base.OnMouseEnter(e); }
    protected override void OnMouseLeave(EventArgs e) { survol = false; Invalidate(); base.OnMouseLeave(e); }

    protected override void OnPaint(PaintEventArgs e)
    {
        InvokePaintBackground(this, e);
        Graphics g = e.Graphics;
        Style.Soigner(g);
        float d = Style.P(24), k = Style.E;
        RectangleF r = new RectangleF(Style.P(23), (Height - d) / 2, d, d);
        Color haut = Checked ? Style.Melange(Style.Vert, Color.White, .3) : Color.FromArgb(survol ? 130 : 90, 128, 104, 182);
        Color bas = Checked ? Style.Melange(Style.Vert, Color.Black, .15) : Color.FromArgb(survol ? 130 : 90, 66, 50, 112);
        Style.Plaque(g, r, Style.P(7), haut, bas, Checked ? Color.FromArgb(120, 230, 255, 230) : survol ? Style.Lampe : Color.FromArgb(120, 230, 214, 255));
        if (Checked)
            using (Pen s = new Pen(Color.FromArgb(24, 40, 34), Style.P(3)))
            {
                s.StartCap = s.EndCap = LineCap.Round;
                s.LineJoin = LineJoin.Round;
                float x = r.X + d / 2, y = r.Y + d / 2;
                g.DrawLines(s, new[] {new PointF(x - 6 * k, y + .5f * k), new PointF(x - 2 * k, y + 4.5f * k), new PointF(x + 6 * k, y - 4.5f * k)});
            }
        int gauche = (int)r.Right + Style.P(16), large = Width - gauche - Style.P(8);
        int h = TextRenderer.MeasureText(g, Text, Font, new Size(large, 999), Style.Gauche | TextFormatFlags.WordBreak).Height;
        Style.Texte(g, Text, Font, new Rectangle(gauche, (Height - h) / 2, large, h), Style.Clair, Style.Gauche | TextFormatFlags.WordBreak);
        if (Focused && ShowFocusCues)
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
    double angle, montre, eclat;

    public Disque()
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.UserPaint | ControlStyles.SupportsTransparentBackColor, true);
        BackColor = Color.Transparent;
        TabStop = false;
    }

    // dt in seconds; tells whether a redraw is needed
    public bool Avancer(double dt)
    {
        angle = (angle + dt * (Tourne ? 150 : 9)) % 360;
        montre += (Part - montre) * Math.Min(1, dt * 5);
        eclat = Math.Max(0, Math.Min(1, eclat + (Fini ? dt : -dt)));
        Invalidate();
        return true;
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        Graphics g = e.Graphics;
        Style.Soigner(g);
        float cx = Width / 2f, cy = Height / 2f, R = Math.Min(Width, Height) / 2f - Style.P(14), trou = R * .30f, zone = R * .40f, bord = R * .95f;

        // shadow and halo
        for (int i = 6; i > 0; i--)
            Rond(g, cx, cy + Style.P(3), R + i * Style.E * 1.8f, Color.FromArgb(16, 0, 0, 0));
        if (eclat > 0 || Tourne)
            for (int i = 7; i > 0; i--)
                Rond(g, cx, cy, R + i * Style.E * 1.6f, Color.FromArgb((int)(13 * (Tourne ? .6 : eclat)), Style.Lampe));

        using (GraphicsPath rond = new GraphicsPath())
        {
            rond.AddEllipse(cx - R, cy - R, 2 * R, 2 * R);
            using (LinearGradientBrush b = new LinearGradientBrush(new RectangleF(cx - R, cy - R, 2 * R, 2 * R), Color.FromArgb(206, 200, 226), Color.FromArgb(112, 102, 144), 55f))
                g.FillPath(b, rond);
        }
        // burned part: darker and golden, with a glowing edge
        float r = zone + (bord - zone) * (float)montre;
        if (montre > .002)
        {
            using (GraphicsPath a = Anneau(cx, cy, zone, r))
            using (LinearGradientBrush b = new LinearGradientBrush(new RectangleF(cx - R, cy - R, 2 * R, 2 * R), Color.FromArgb(214, 126, 66, 118), Color.FromArgb(226, 74, 34, 84), 60f))
                g.FillPath(b, a);
            if (Tourne)
                for (int i = 0; i < 3; i++)
                    using (Pen s = new Pen(Color.FromArgb(i == 2 ? 255 : 60, i == 2 ? Color.FromArgb(255, 232, 178) : Style.Lampe), Style.E * (i == 0 ? 8 : i == 1 ? 4.5f : 1.8f)))
                        g.DrawEllipse(s, cx - r, cy - r, 2 * r, 2 * r);
        }
        // grooves
        using (Pen s = new Pen(Color.FromArgb(20, 20, 10, 40), 1))
            for (float x = zone; x < bord; x += Style.P(5))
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
        using (Pen s = new Pen(Color.FromArgb(120, 255, 255, 255), Style.E))
            g.DrawEllipse(s, cx - R, cy - R, 2 * R, 2 * R);
        // middle: transparent hub, where the progress is written
        Rond(g, cx, cy, zone, Color.FromArgb(226, 208, 200, 230));
        Rond(g, cx, cy, zone - Style.P(3), Color.FromArgb(255, 34, 24, 58));
        using (Pen s = new Pen(Color.FromArgb(80, 255, 255, 255), Style.E))
            g.DrawEllipse(s, cx - trou, cy - trou, 2 * trou, 2 * trou);
        if (Milieu != "")
            using (Font f = Style.Police(R / Style.E * .20, true))
                Style.Texte(g, Milieu, f, Rectangle.Round(new RectangleF(cx - zone, cy - zone, 2 * zone, 2 * zone)), Fini ? Style.Lampe : Style.Clair,
                            TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding | TextFormatFlags.NoClipping);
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
