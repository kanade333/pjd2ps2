// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The page of the Custom DLCs: where to drop them or pick them, and the list of those that were found. The same for every port that takes levels.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace PrimaPort
{

// Where levels are given, and under it what came out of it
sealed class SectionDepot : Section
{
    public readonly Bouton Dossiers = new Bouton(13), Fichiers = new Bouton(13), Arreter = new Bouton(13);
    public bool Vaste;                      // alone on its page: all in the middle, one under the other
    public bool Depose;                     // something is being dragged over the window
    readonly Mots quoi = new Mots(16, true, Style.Clair), aide = new Mots(13, false, Style.Doux) {Egal = true}, dit = new Mots(13.5, false, Style.Doux) {Egal = true}, souci = new Mots(13.5, false, Style.Alerte) {Egal = true};
    bool cherche;
    int recherche = -1;                     // the one that these sentences are about:
    string[] tenu = new string[0];          // their place is kept until the next one, so that the list under them stays where it is
    double angle;
    Rectangle plaque, rond;

    public SectionDepot()
    {
        Dossiers.Text = T.De("dlc_dossiers");
        Fichiers.Text = T.De("dlc_fichiers");
        Arreter.Text = T.De("arreter");
        Arreter.Visible = false;
        Controls.AddRange(new Control[] {quoi, aide, Arreter, Dossiers, Fichiers, dit, souci});
        for (int i = 0; i < Controls.Count; i++)
            Controls[i].TabIndex = i;
    }

    public void Mettre(Niveaux d)
    {
        cherche = d.Montre;
        Vaste = Elastique = d.Liste.Count == 0;
        Arreter.Visible = cherche;
        quoi.Text = cherche && d.Ouvre >= 0 ? T.De("dlc_ouvre", d.Ouvre) : T.De(cherche ? "dlc_cherche" : Vaste ? "dlc_deposer" : "dlc_encore");
        aide.Text = cherche && !Vaste ? "" : T.De("dlc_deposer_aide");
        dit.Text = cherche ? "" : d.Message;            // those of the search before
        souci.Text = cherche ? "" : d.Souci;
        if (recherche != d.Recherches)
            tenu = new[] {d.Message, d.Souci};
        recherche = d.Recherches;
        dit.Visible = dit.Text != "";
        souci.Visible = souci.Text != "";
    }

    // What sentences take under the plate
    static int Haut(int large, params string[] l)
    {
        int h = 0;
        foreach (string s in l)
            if (s != "")
                h += Style.P(h > 0 ? 2 : Style.Serre ? 7 : 10) + Style.Hauteur(s, Style.Police(13.5, false, s), large);
        return h;
    }

    protected override int Remplir(int x, int y, int large, int plus)
    {
        Bouton[] b = cherche ? new[] {Arreter, Dossiers, Fichiers} : new[] {Dossiers, Fichiers};
        int m = Style.P(20), entre = Style.P(12), hb = Style.P(34), r = cherche ? Style.P(30) : 0, fin = y;
        int[] lb = b.Select(delegate(Bouton z) { return Math.Max(Style.P(z == Arreter ? 84 : 118), z.Large); }).ToArray();
        int boutons = lb.Sum() + (b.Length - 1) * entre, texte = large - 2 * m - (r == 0 ? 0 : r + Style.P(14)), hq, ha, haut, xb, yb;
        bool court = Style.Serre && !Vaste;             // there are levels already: when there is little room, it is for them
        quoi.Centre = aide.Centre = Vaste;
        if (!mesure)
            aide.Visible = !court;
        if (Vaste)
        {
            texte = Math.Min(large - 2 * m, Style.P(620));
            hq = quoi.Haut(texte);
            ha = aide.Haut(texte);
            int tout = (r == 0 ? 0 : r + Style.P(10)) + hq + Style.P(4) + ha + Style.P(18) + hb;
            haut = tout + 2 * Style.P(Style.Serre ? 18 : 26) + Math.Min(plus, Style.P(90));
            int yt = y + (haut - tout) / 2, xt = x + (large - texte) / 2;
            rond = new Rectangle(x + (large - r) / 2, yt, r, r);
            yt += r == 0 ? 0 : r + Style.P(10);
            Poser(quoi, xt, yt, texte, hq);
            Poser(aide, xt, yt + hq + Style.P(4), texte, ha);
            xb = x + (large - boutons) / 2;
            yb = yt + hq + ha + Style.P(22);
        }
        else
        {
            texte -= boutons + Style.P(18);
            hq = quoi.Haut(texte);
            ha = court ? 0 : aide.Haut(texte);
            haut = Math.Max(Style.P(Style.Serre ? 58 : 68), hq + ha + Style.P(Style.Serre ? 20 : 28));
            rond = new Rectangle(x + m, y + (haut - r) / 2, r, r);
            int xt = x + m + (r == 0 ? 0 : r + Style.P(14)), yt = y + (haut - hq - ha) / 2;
            Poser(quoi, xt, yt, texte, hq);
            Poser(aide, xt, yt + hq, texte, ha);
            xb = x + large - m + Style.P(2) - boutons;
            yb = y + (haut - hb) / 2;
        }
        for (int i = 0; i < b.Length; i++)
        {
            Poser(b[i], xb, yb, lb[i], hb);
            xb += lb[i] + entre;
        }
        if (!mesure)
            plaque = new Rectangle(x, y, large, haut);
        fin += haut;
        foreach (Mots t in new[] {dit, souci})
            if (t.Text != "")
            {
                int h = t.Haut(large);
                Poser(t, x, fin + Haut(large, dit.Text, t == souci ? souci.Text : "") - h, large, h);
            }
        return fin - y + Math.Max(Haut(large, dit.Text, souci.Text), Vaste ? 0 : Haut(large, tenu));
    }

    // The ring that turns during a search
    public void Tourner(double dt)
    {
        if (!cherche)
            return;
        angle = (angle + 300 * dt) % 360;
        Invalidate(Rectangle.Inflate(rond, 2, 2));
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        base.OnPaint(e);
        Graphics g = e.Graphics;
        Style.Soigner(g);
        RectangleF r = plaque;
        int plein = Depose ? 108 : 78;
        Style.Plaque(g, r, Style.P(14), Color.FromArgb(plein, 58, 92, 98), Color.FromArgb(plein, 26, 42, 46), Color.Transparent);
        using (GraphicsPath p = Style.Arrondi(r, Style.P(14)))
        using (Pen s = new Pen(Depose ? Style.Lampe : Color.FromArgb(150, Style.Lampe), Style.E * (Depose ? 2.4f : 1.4f)))
        {
            if (!Depose)
                s.DashPattern = new[] {5f, 4f};
            g.DrawPath(s, p);
        }
        if (cherche)
            Style.Signe(g, rond, "", Etat.Attente, .3, angle);
    }
}

// One line of the list: what is written of a level
sealed class Rang
{
    public Niveau Niveau;
    public string Numero = "", Titre = "", Nom = "", Musique = "", Dit = "";        // Numero: its place on the disc; Dit: its state, in a sentence
    public Color Teinte;                // of this sentence
    public Etat Etat;
    public bool EnChemin;               // Nom is a path: on one line, cut in the middle
    public string Bouton = "";          // in the place of the music it does not have yet
    public Rectangle Place;             // in the whole list, not in what is seen of it
    public int Haut1, Haut2;            // of its two columns
}

// The levels, one under the other: the title and the edit name, then the music and the state. The mouse picks one or moves it, the keyboard too
sealed class Liste : Ascenseur
{
    public readonly List<Rang> Rangs = new List<Rang>();
    public event Action Change;             // another one is picked
    public event Action Demande;            // music for the one that is picked: its button, a double click, or Enter
    public event Action Retire;             // Delete
    public event Action<int> Deplace;       // it goes so many rows down, or up if it is negative
    int choix = -1, survole = -1, appui = -1, tenu = -1, vers = -1;                 // appui: whose button is held down; tenu: taken by the mouse, to go to vers
    Niveau tete;                            // the first row that was seen before they moved, and how much of it was hidden
    int cache;
    bool range, vu = true;                  // range: they are where they will be seen; vu: the picked one was seen
    Point depart;                           // where the mouse went down
    bool bouton;                            // the mouse is on the button of the row

    public Liste()
    {
        SetStyle(ControlStyles.Selectable, true);
        BackColor = Color.FromArgb(12, 18, 20);
        AccessibleRole = AccessibleRole.List;
        Text = AccessibleName = T.De("dlc");
    }

    static Font Grasse(string s) { return Style.Police(14.5, true, s); }
    static Font Fine(string s) { return Style.Police(13, false, s); }
    static int HautGrasse(string s, int large) { return Style.Hauteur(s, Grasse(s), large); }
    static int HautFine(string s, int large) { return Style.Hauteur(s, Fine(s), large); }
    static Font Marque { get { return Style.Police(12.5, true); } }
    static int Marge { get { return Style.P(56); } }

    public Niveau Choix { get { return choix < 0 ? null : Rangs[choix].Niveau; } }

    // New rows, and which one is picked: the same level as before if it is still there, or what took its place
    public void Mettre(IEnumerable<Rang> r)
    {
        Niveau avant = Choix;
        Retenir();
        Rangs.Clear();
        Rangs.AddRange(r);
        int i = Rangs.FindIndex(delegate(Rang x) { return x.Niveau == avant; });
        choix = i >= 0 ? i : Math.Min(Math.Max(0, choix), Rangs.Count - 1);
        Invalidate();
    }

    public void Choisir(Niveau n)
    {
        int i = Rangs.FindIndex(delegate(Rang x) { return x.Niveau == n; });
        if (i >= 0)
            Choisir(i);
    }

    void Choisir(int i)
    {
        i = Math.Max(0, Math.Min(Rangs.Count - 1, i));
        bool autre = i != choix;
        choix = i;
        Montrer();
        Invalidate();
        if (autre && Change != null)
            Change();
        if (autre)
            AccessibilityNotifyClients(AccessibleEvents.Focus, i);
    }

    // Picks the last one of these levels, with the others in sight as far as possible
    public void Amener(IEnumerable<Niveau> l)
    {
        foreach (Niveau n in l)
        {
            Montrer(Rangs.FindIndex(delegate(Rang x) { return x.Niveau == n; }));
            if (n == l.Last())
                Choisir(n);
        }
    }

    // The one that is picked must be seen
    public void Montrer() { Montrer(choix); }

    void Montrer(int i)
    {
        if (i < 0 || Rangs[i].Place.Height == 0)
            return;
        Rectangle p = Rangs[i].Place;
        if (p.Top - place < 0 || p.Height > Height)
            Defiler(p.Top - place);
        else if (p.Bottom - place > Height)
            Defiler(p.Bottom - place - Height);
    }

    // Before the rows change, or their places: what is seen, to find it again afterwards
    void Retenir()
    {
        if (!range)
            return;
        range = false;
        Rang t = Rangs.Find(delegate(Rang x) { return x.Place.Bottom > place; });
        tete = t == null ? null : t.Niveau;
        cache = t == null ? 0 : place - t.Place.Top;
        vu = choix < 0 || Rangs[choix].Place.Bottom > place && Rangs[choix].Place.Top < place + Height;
    }

    // The rows are in their places, in a list of this size
    public void Caler(int hauteur)
    {
        Etendre(hauteur);
        Rang t = range ? null : Rangs.Find(delegate(Rang x) { return x.Niveau == tete; });
        if (t != null)
            Defiler(t.Place.Top + Math.Min(cache, t.Place.Height - 1) - place);
        if (!range && vu)
            Montrer();
        range = true;
    }

    // Their places in this width -> the height of all of them
    public int Ranger(int large)
    {
        Retenir();
        int y = 0;
        foreach (Rang r in Rangs)
        {
            int[] c = Colonnes(large);
            r.Haut1 = HautGrasse(r.Titre, c[0]) + (r.EnChemin ? Style.Ligne(Fine(r.Nom)) : HautFine(r.Nom, c[0]));
            r.Haut2 = (r.Bouton != "" ? Style.P(28 + 4) : HautFine(r.Musique, c[1])) + HautFine(r.Dit, c[1]);
            r.Place = new Rectangle(0, y, large, Math.Max(Style.P(30), Math.Max(r.Haut1, r.Haut2)) + 2 * Style.P(Style.Serre ? 7 : 9));
            y = r.Place.Bottom;
        }
        return y;
    }

    // The widths of both columns, for a list that has its bar
    static int[] Colonnes(int large)
    {
        int l = large - Marge - Style.P(28 + 20), a = l * 45 / 100;
        return new[] {a, l - a};
    }

    Rectangle PlaceBouton(Rang r)
    {
        if (r.Bouton == "")
            return Rectangle.Empty;
        return new Rectangle(Marge + Colonnes(Width)[0] + Style.P(20), r.Place.Top - place + (r.Place.Height - r.Haut2) / 2, Style.Taille(r.Bouton, Marque).Width + Style.P(28), Style.P(28));
    }

    // Where a menu about the one that is picked opens
    public Point Coin
    {
        get
        {
            Rang r = Rangs[choix];
            Rectangle b = PlaceBouton(r);
            return b.IsEmpty ? new Point(Marge + Colonnes(Width)[0] + Style.P(20), Math.Min(Height, r.Place.Bottom - place)) : new Point(b.Left, b.Bottom + Style.P(3));
        }
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        Graphics g = e.Graphics;
        Style.Soigner(g);
        int[] c = Colonnes(Width);
        int x1 = Marge, x2 = x1 + c[0] + Style.P(20), possibles = 0;
        for (int i = 0; i < Rangs.Count; i++)
        {
            Rang r = Rangs[i];
            possibles += r.Niveau.Possible ? 1 : 0;
            Rectangle p = r.Place;
            p.Y -= place;
            if (p.Bottom < e.ClipRectangle.Top || p.Top > e.ClipRectangle.Bottom)
                continue;
            RectangleF f = new RectangleF(Style.P(4), p.Y + Style.P(1), p.Width - Style.P(4 + 16), p.Height - Style.P(2));
            if (i == choix || i == survole)
                using (GraphicsPath a = Style.Arrondi(f, Style.P(9)))
                using (SolidBrush b = new SolidBrush(i == choix ? Color.FromArgb(Focused ? 62 : 40, Style.Lampe) : Color.FromArgb(16, 255, 255, 255)))
                    g.FillPath(b, a);
            else if (i > 0 && i - 1 != choix && i - 1 != survole)
                using (Pen s = new Pen(Style.Filet, Math.Max(1, Style.P(1))))
                    g.DrawLine(s, x1, p.Y, f.Right, p.Y);
            if (i == choix && Focused && Style.Clavier)
                using (GraphicsPath a = Style.Arrondi(RectangleF.Inflate(f, -Style.E, -Style.E), Style.P(8)))
                using (Pen s = new Pen(Style.Lampe, Style.P(2)))
                    g.DrawPath(s, a);

            int d = Style.P(26);
            Rectangle signe = new Rectangle(Style.P(17), p.Y + (p.Height - d) / 2, d, d);
            if (r.Numero != "")
                Style.Texte(g, r.Numero, Grasse(""), Rectangle.Inflate(signe, Style.P(8), 0), i == choix ? Style.Clair : Style.Doux, Style.Milieu);
            else
                Style.Signe(g, signe, "", r.Etat, 0);

            int y = p.Y + (p.Height - r.Haut1) / 2, h = HautGrasse(r.Titre, c[0]);
            Style.Texte(g, r.Titre, Grasse(r.Titre), new Rectangle(x1, y, c[0], h), r.Niveau.Possible ? Style.Clair : Style.Doux, Style.Gauche | Style.Lignes);
            Style.Texte(g, r.EnChemin ? Style.Chemin(r.Nom, Fine(r.Nom), c[0]) : r.Nom, Fine(r.Nom), new Rectangle(x1, y + h, c[0], r.Haut1 - h), Style.Doux, Style.Gauche | (r.EnChemin ? TextFormatFlags.SingleLine : Style.Lignes));

            y = p.Y + (p.Height - r.Haut2) / 2;
            if (r.Bouton != "")
            {
                Rectangle b = PlaceBouton(r);
                if (i == appui && bouton)
                    b.Offset(0, Style.P(1));
                Bouton.Pastille(g, b, i == survole && bouton);
                Style.Texte(g, r.Bouton, Marque, b, Style.Clair, Style.Milieu);
                h = Style.P(28 + 4);
            }
            else
            {
                h = HautFine(r.Musique, c[1]);
                Style.Texte(g, r.Musique, Fine(r.Musique), new Rectangle(x2, y, c[1], h), Style.Clair, Style.Gauche | Style.Lignes);
            }
            Style.Texte(g, r.Dit, Fine(r.Dit), new Rectangle(x2, y + h, c[1], r.Haut2 - h), r.Teinte, Style.Gauche | Style.Lignes);
        }
        if (tenu >= 0 && vers >= 0)             // where the one held by the mouse would go
        {
            int y = Math.Max(Style.P(1), Math.Min(Height - Style.P(2), (vers < possibles ? Rangs[vers].Place.Top : Rangs[possibles - 1].Place.Bottom) - place));
            using (Pen s = new Pen(Style.Rose, Style.P(3)))
                g.DrawLine(s, Style.P(8), y, Width - Style.P(20), y);
        }
        base.OnPaint(e);
    }

    // ---- the mouse
    int Sous(int y) { return Rangs.FindIndex(delegate(Rang r) { return y + place >= r.Place.Top && y + place < r.Place.Bottom; }); }
    bool SurBouton(int i, Point p) { return i >= 0 && PlaceBouton(Rangs[i]).Contains(p); }
    bool Bouge(Point p) { return Math.Max(Math.Abs(p.X - depart.X), Math.Abs(p.Y - depart.Y)) > Style.P(6); }

    protected override void OnMouseDown(MouseEventArgs e)
    {
        base.OnMouseDown(e);
        Focus();
        int i = Sous(e.Y);
        if (i < 0 || SurBarre(e.X))
            return;
        bool b = SurBouton(i, e.Location);              // before a row that is half hidden moves into view
        Choisir(i);
        if (e.Button != MouseButtons.Left)
            return;
        depart = e.Location;
        if (b)
            appui = i;
        else if (Rangs[i].Niveau.Possible)
            tenu = i;
        Invalidate();
    }

    protected override void OnMouseMove(MouseEventArgs e)
    {
        base.OnMouseMove(e);
        if (Prise)
            return;
        if (tenu >= 0 && (vers >= 0 || Bouge(e.Location)))
        {
            if (e.Y < 0 || e.Y > Height)            // further than what is seen
                Defiler(e.Y < 0 ? e.Y : e.Y - Height);
            vers = Rangs.Count(delegate(Rang r) { return r.Niveau.Possible && r.Place.Top + r.Place.Height / 2 < e.Y + place; });
            Cursor = Cursors.SizeNS;
            Invalidate();
            return;
        }
        int i = SurBarre(e.X) ? -1 : Sous(e.Y);
        bool b = SurBouton(i, e.Location);
        if (i != survole || b != bouton)
            Invalidate();
        survole = i;
        bouton = b;
        Cursor = b ? Cursors.Hand : Cursors.Default;
    }

    protected override void OnMouseUp(MouseEventArgs e)
    {
        base.OnMouseUp(e);
        int de = tenu, a = vers;
        bool clic = appui >= 0 && (!Bouge(e.Location) || SurBouton(appui, e.Location));
        appui = tenu = vers = -1;
        Cursor = Cursors.Default;
        Invalidate();
        if (a >= 0 && Deplace != null)
            Deplace(a > de ? a - 1 - de : a - de);
        else if (clic && Demande != null)
            Demande();
    }

    protected override void OnMouseLeave(EventArgs e)
    {
        base.OnMouseLeave(e);
        survole = -1;
        bouton = false;
    }

    protected override void OnMouseCaptureChanged(EventArgs e)
    {
        base.OnMouseCaptureChanged(e);
        if (!Capture && tenu >= 0 && MouseButtons == MouseButtons.None)       // something else took the mouse: it stays where it was
            tenu = vers = -1;
    }

    protected override void OnMouseWheel(MouseEventArgs e)
    {
        if (e.Delta > 0 ? place > 0 : place < total - Height)       // at its end, the wheel is for the page
            base.OnMouseWheel(e);
    }

    protected override void OnMouseDoubleClick(MouseEventArgs e)
    {
        base.OnMouseDoubleClick(e);
        if (e.Button == MouseButtons.Left && !SurBarre(e.X) && !bouton && Choix != null && Sous(e.Y) == choix && Choix.Possible && Demande != null)
            Demande();
    }

    // ---- the keyboard
    protected override bool IsInputKey(Keys k)
    {
        switch (k & Keys.KeyCode)
        {
            case Keys.Up: case Keys.Down: case Keys.PageUp: case Keys.PageDown: case Keys.Home: case Keys.End: case Keys.Delete: case Keys.Enter: return true;
        }
        return base.IsInputKey(k);
    }

    protected override void OnKeyDown(KeyEventArgs e)
    {
        base.OnKeyDown(e);
        if (choix < 0)
            return;
        e.Handled = true;
        int sens = e.KeyCode == Keys.Up || e.KeyCode == Keys.PageUp ? -1 : 1;
        if (e.KeyCode == Keys.Up || e.KeyCode == Keys.Down)
        {
            if (!e.Alt && !e.Control)
                Choisir(choix + sens);
            else if (Deplace != null && Choix.Possible)
                Deplace(sens);
        }
        else if (e.KeyCode == Keys.PageUp || e.KeyCode == Keys.PageDown)
        {
            int i = Sous(Math.Max(0, Math.Min(total - 1, Rangs[choix].Place.Top + sens * Height)) - place);
            Choisir(i == choix || i < 0 ? choix + sens : i);
        }
        else if (e.KeyCode == Keys.Home || e.KeyCode == Keys.End)
            Choisir(e.KeyCode == Keys.Home ? 0 : Rangs.Count - 1);
        else if (e.KeyCode == Keys.Delete && Retire != null)
            Retire();
        else if (e.KeyCode == Keys.Enter && Choix.Possible && Demande != null)
            Demande();
        else
            e.Handled = false;
    }

    protected override void OnGotFocus(EventArgs e)
    {
        base.OnGotFocus(e);
        Invalidate();
        if (choix >= 0)
            AccessibilityNotifyClients(AccessibleEvents.Focus, choix);
    }
    protected override void OnLostFocus(EventArgs e) { base.OnLostFocus(e); Invalidate(); }

    // ---- for the programs that read the screen aloud: each row is an item of the list
    protected override AccessibleObject CreateAccessibilityInstance() { return new Acces(this); }

    sealed class Acces : ControlAccessibleObject
    {
        readonly Liste l;
        public Acces(Liste x) : base(x) { l = x; }
        public override int GetChildCount() { return l.Rangs.Count; }
        public override AccessibleObject GetChild(int i) { return i >= 0 && i < l.Rangs.Count ? new Un(l, i) : null; }
        public override AccessibleObject GetFocused() { return l.Focused ? GetChild(l.choix) : null; }
        public override AccessibleObject GetSelected() { return GetChild(l.choix); }
        public override AccessibleObject HitTest(int x, int y) { return GetChild(l.Sous(l.PointToClient(new Point(x, y)).Y)) ?? this; }
    }

    sealed class Un : AccessibleObject
    {
        readonly Liste l;
        readonly int i;
        public Un(Liste x, int n) { l = x; i = n; }
        Rang R { get { return l.Rangs[Math.Min(i, l.Rangs.Count - 1)]; } }
        public override AccessibleObject Parent { get { return l.AccessibilityObject; } }
        public override AccessibleRole Role { get { return AccessibleRole.ListItem; } }
        public override string Name { get { return string.Join(", ", new[] {R.Numero, R.Titre, R.Nom, R.Musique, R.Dit}.Where(delegate(string x) { return x != ""; })); } }
        public override AccessibleStates State { get { return AccessibleStates.Selectable | AccessibleStates.Focusable | (i != l.choix ? 0 : AccessibleStates.Selected | (l.Focused ? AccessibleStates.Focused : 0)); } }
        public override Rectangle Bounds { get { Rectangle p = R.Place; p.Y -= l.place; return l.RectangleToScreen(Rectangle.Intersect(p, l.ClientRectangle)); } }
        public override void Select(AccessibleSelection f) { l.Choisir(i); }
    }
}

// The list with its buttons, on the line of its title, for the level that is picked
sealed class SectionListe : Section
{
    public readonly Liste Lignes = new Liste();
    public readonly Bouton Musique = new Bouton(12.5), Monter = new Bouton(12.5), Descendre = new Bouton(12.5), Retirer = new Bouton(12.5), Vider = new Bouton(12.5);
    Rectangle plaque;

    public SectionListe()
    {
        Elastique = true;
        Controls.AddRange(new Control[] {Lignes, Musique, Monter, Descendre, Retirer, Vider});
        for (int i = 0; i < Controls.Count; i++)
            Controls[i].TabIndex = i;
        Monter.Text = T.De("dlc_haut");
        Descendre.Text = T.De("dlc_bas");
        Monter.AccessibleName = T.De("dlc_monter");
        Descendre.AccessibleName = T.De("dlc_descendre");
        Retirer.Text = T.De("dlc_retirer");
        Vider.Text = T.De("dlc_vider");
    }

    public void Mettre(Niveaux d)
    {
        int prets = d.Choisis.Length;
        Titre = T.Nombre("dlc_liste", d.Liste.Count) + (prets == d.Liste.Count ? "" : T.De("dlc_liste_prets", prets));
        Lignes.Mettre(d.Liste.Select(delegate(Niveau n) { return Decrire(n, d.Numero(n)); }).ToArray());
        Regler(d);
    }

    // What can be done with the level that is picked
    public void Regler(Niveaux d)
    {
        Niveau n = Lignes.Choix;
        int i = n == null ? -1 : d.Liste.IndexOf(n);
        Musique.Text = T.De(n != null && n.Musique != "" ? "dlc_changer" : "dlc_choisir");
        Musique.Enabled = n != null && n.Possible;
        Monter.Enabled = n != null && n.Possible && i > 0;
        Descendre.Enabled = n != null && n.Possible && i < d.Possibles - 1;
        Retirer.Enabled = Vider.Enabled = n != null;
    }

    const string Point = "  \u00b7\u00a0\u00a0";                // it stays with what comes after it: never alone at the end of a line

    static string Majuscule(string s) { return s == "" ? "" : char.ToUpperInvariant(s[0]) + s.Substring(1); }

    // What the list says of a level. "numero": its place on the disc, 0 if it is not on it
    static Rang Decrire(Niveau n, int numero)
    {
        Rang r = new Rang {Niveau = n, Titre = n.EnClair, EnChemin = n.SansNom};
        r.Nom = n.SansNom ? Path.GetDirectoryName(n.Chemin) ?? "" : string.Join(Point, new[] {n.Nouveau == "" ? "" : n.Titre, n.Nom, n.Place < 0 ? "" : "EDIT" + n.Place.ToString("00")}.Where(delegate(string x) { return x != ""; }));
        r.Musique = n.Musique == "" || !n.Possible ? "" : T.De("dlc_musique", Path.GetFileName(n.Musique));
        r.Etat = n.Possible ? Etat.Reserve : Etat.Mauvais;
        r.Teinte = n.Possible ? Style.Lampe : Style.Alerte;
        if (n.Etat == "pret" && numero > 0)
        {
            r.Numero = numero.ToString();
            r.Dit = T.De("dlc_pret") + Point + (int)n.Secondes / 60 + ":" + ((int)n.Secondes % 60).ToString("00") + Point + T.Nombre("dlc_notes", n.Notes) + (n.Detail == "" ? "" : "\n" + Majuscule(n.Detail) + ".");
            r.Teinte = n.Detail == "" ? Style.Vert : Style.Lampe;
        }
        else if (n.Etat == "pret")
        {
            r.Dit = T.De("dlc_en_trop", Niveaux.Max);
            r.Teinte = Style.Alerte;
        }
        else if (n.Etat == "musique")
        {
            r.Bouton = T.De("dlc_choisir");
            r.Dit = T.De("dlc_muet", n.Detail);
        }
        else
            r.Dit = n.Etat == "chiffre" ? T.De("dlc_chiffre") : T.De("dlc_refus", Majuscule(n.Detail));
        return r;
    }

    protected override int Remplir(int x, int y, int large, int plus)
    {
        Bouton[] boutons = {Vider, Retirer, Descendre, Monter, Musique};
        int entre = Style.P(10), tous = boutons.Sum(delegate(Bouton b) { return Math.Max(Style.P(68), b.Large) + entre; }), xb = x + large;
        // the longest title that it can have: the buttons do not move when a level is removed
        int bas = Style.Taille(T.Nombre("dlc_liste", 88) + T.De("dlc_liste_prets", 88), Style.Police(18, true)).Width + tous > large ? Style.P(38) : 0;
        apres = bas > 0 ? 0 : tous;
        foreach (Bouton b in boutons)
        {
            int l = Math.Max(Style.P(68), b.Large);
            xb -= l;
            Poser(b, xb, y - (bas > 0 ? 0 : Style.P(Style.Serre ? 36 : 41)), l, Style.P(30));       // on the line of the title, as for the log, or else under it
            xb -= entre;
        }
        int m = Style.P(6), rangs = Lignes.Ranger(large - 2 * m), haut = Math.Min(rangs + 2 * m, Style.P(Style.Serre ? 130 : 200) + plus);
        if (mesure)
            return bas + haut;
        y += bas;
        plaque = new Rectangle(x, y, large, haut);
        Poser(Lignes, x + m, y + m, large - 2 * m, haut - 2 * m);
        Lignes.Caler(rangs);
        return bas + haut;
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        base.OnPaint(e);
        using (GraphicsPath p = Style.Arrondi(plaque, Style.P(12)))
        using (SolidBrush b = new SolidBrush(Lignes.BackColor))
        using (Pen s = new Pen(Style.Filet, Style.E))
        {
            e.Graphics.FillPath(b, p);
            e.Graphics.DrawPath(s, p);
        }
    }
}

// A menu in the colors of the window
sealed class Deroulant : ContextMenuStrip
{
    sealed class Couleurs : ProfessionalColorTable
    {
        static readonly Color Fond = Color.FromArgb(28, 40, 44), Vif = Color.FromArgb(38, 92, 92);
        public override Color ToolStripDropDownBackground { get { return Fond; } }
        public override Color ImageMarginGradientBegin { get { return Fond; } }
        public override Color ImageMarginGradientMiddle { get { return Fond; } }
        public override Color ImageMarginGradientEnd { get { return Fond; } }
        public override Color MenuBorder { get { return Color.FromArgb(70, 104, 108); } }
        public override Color MenuItemBorder { get { return Style.Lampe; } }
        public override Color MenuItemSelected { get { return Vif; } }
        public override Color MenuItemSelectedGradientBegin { get { return Vif; } }
        public override Color MenuItemSelectedGradientEnd { get { return Vif; } }
        public override Color SeparatorDark { get { return Color.FromArgb(70, 104, 108); } }
        public override Color SeparatorLight { get { return Fond; } }
    }

    public Deroulant()
    {
        Renderer = new ToolStripProfessionalRenderer(new Couleurs()) {RoundedEdges = false};
        ShowImageMargin = false;
        Font = Style.Police(13.5, false);
        ForeColor = Style.Clair;
    }

    // "droite": written at the right of the item; "ici": it is the one in use
    public void Ajouter(string quoi, string droite, bool ici, Action faire)
    {
        ToolStripMenuItem i = new ToolStripMenuItem(quoi.Replace("&", "&&")) {Font = Style.Police(13.5, false, quoi), ForeColor = ici ? Style.Lampe : Style.Clair, ShortcutKeyDisplayString = droite, Padding = new Padding(Style.P(4))};
        i.Click += delegate { faire(); };
        Items.Add(i);
    }

    // Only to be read
    public void Dire(string quoi) { Items.Add(new ToolStripLabel(quoi) {Font = Style.Police(13.5, false, quoi), ForeColor = Style.Doux, Padding = new Padding(Style.P(4))}); }
}

// The window of Windows that picks folders, several at once: Windows Forms only has the old one, which picks a single one
static class Dossiers
{
    public static string[] Choisir(Form f, string titre)
    {
        try { return Moderne(f.Handle, titre); }
        catch (Exception) { }                   // Wine, or a Windows without it
        using (FolderBrowserDialog d = new FolderBrowserDialog())
        {
            d.Description = titre;
            d.ShowNewFolderButton = false;
            return d.ShowDialog(f) == DialogResult.OK ? new[] {d.SelectedPath} : new string[0];
        }
    }

    static string[] Moderne(IntPtr fenetre, string titre)
    {
        IFileOpenDialog d = (IFileOpenDialog)new FileOpenDialog();
        try
        {
            Guid soi = new Guid("6f1b2c0e-5d5a-4a0e-9a53-0d1c5e2b7a64");
            d.SetClientGuid(ref soi);           // it remembers its last folder on its own, apart from the windows that pick an image
            d.SetOptions(0x20 | 0x40 | 0x200 | 0x800);          // folders, that have a path, several of them, that exist
            d.SetTitle(titre);
            if (d.Show(fenetre) != 0)
                return new string[0];           // cancelled
            IShellItemArray l;
            d.GetResults(out l);
            uint n;
            l.GetCount(out n);
            string[] r = new string[n];
            for (uint i = 0; i < n; i++)
            {
                IShellItem x;
                l.GetItemAt(i, out x);
                x.GetDisplayName(0x80058000, out r[i]);
            }
            return r;
        }
        finally { Marshal.ReleaseComObject(d); }
    }

    [ComImport, Guid("DC1C5A9C-E88A-4dde-A5A1-60F82A20AEF7")] class FileOpenDialog { }
    [ComImport, Guid("d57c7288-d4ad-4768-be02-9d969532d960"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IFileOpenDialog
    {
        [PreserveSig] int Show(IntPtr h);
        void SetFileTypes(uint n, IntPtr t); void SetFileTypeIndex(uint i); void GetFileTypeIndex(out uint i); void Advise(IntPtr e, out uint c); void Unadvise(uint c);
        void SetOptions(uint o); void GetOptions(out uint o); void SetDefaultFolder(IShellItem i); void SetFolder(IShellItem i); void GetFolder(out IShellItem i);
        void GetCurrentSelection(out IShellItem i); void SetFileName([MarshalAs(UnmanagedType.LPWStr)] string n); void GetFileName(out IntPtr n);
        void SetTitle([MarshalAs(UnmanagedType.LPWStr)] string t); void SetOkButtonLabel([MarshalAs(UnmanagedType.LPWStr)] string t);
        void SetFileNameLabel([MarshalAs(UnmanagedType.LPWStr)] string t); void GetResult(out IShellItem i); void AddPlace(IShellItem i, int ou);
        void SetDefaultExtension([MarshalAs(UnmanagedType.LPWStr)] string e); void Close(int r); void SetClientGuid(ref Guid g); void ClearClientData(); void SetFilter(IntPtr f);
        void GetResults(out IShellItemArray l); void GetSelectedItems(out IShellItemArray l);
    }
    [ComImport, Guid("43826D1E-E718-42EE-BC55-A1E261C37BFE"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IShellItem
    {
        void BindToHandler(IntPtr b, ref Guid h, ref Guid r, out IntPtr o); void GetParent(out IShellItem p); void GetDisplayName(uint quoi, [MarshalAs(UnmanagedType.LPWStr)] out string nom);
        void GetAttributes(uint m, out uint a); void Compare(IShellItem i, uint o, out int r);
    }
    [ComImport, Guid("b63ea76d-1f85-456f-a19c-48159efa858b"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IShellItemArray
    {
        void BindToHandler(IntPtr b, ref Guid h, ref Guid r, out IntPtr o); void GetPropertyStore(int f, ref Guid r, out IntPtr o); void GetPropertyDescriptionList(IntPtr k, ref Guid r, out IntPtr o);
        void GetAttributes(int f, uint m, out uint a); void GetCount(out uint n); void GetItemAt(uint i, out IShellItem s); void EnumItems(out IntPtr e);
    }
}
}
