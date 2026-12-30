// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Globalization;
using System.Linq;
using System.Windows;
using System.Windows.Media;
using PspSaveManager.Core;

namespace PspSaveManager.App
{
    /// <summary>The notes of a level over time: one line for each button of the PSP, half a minute per row.</summary>
    public sealed class ChartView : FrameworkElement
    {
        const double RowSeconds = 30, Lane = 11, Gap = 20, Left = 40;
        // The colours of the buttons on the console
        static readonly Brush[] Colors = new[] { "#4CC38A", "#FF7B74", "#74A8FF", "#F08BD0" }.Select(c => Frozen(c)).ToArray();
        static readonly Brush Line = Frozen("#2C3035"), Muted = Frozen("#A3A9B1"), Row = Frozen("#0B0C0D"), Here = Frozen("#FFFFFF");
        static readonly Pen Ring = new Pen(Here, 1.6);

        public const double RowHeight = 4 * Lane + Gap;

        readonly DivaLevel level;
        /// <summary>Drawn apart: the notes are not drawn again each time it moves.</summary>
        readonly DrawingVisual cursor = new DrawingVisual();
        double time;

        /// <summary>Where the level is, in seconds.</summary>
        public double Cursor_
        {
            get { return time; }
            set
            {
                time = value;
                DrawCursor();
            }
        }

        double Scale { get { return Math.Max(50, ActualWidth - Left - 8) / RowSeconds; } }

        void DrawCursor()
        {
            double t = Math.Max(0, Math.Min(level.Seconds, time)), x = Left + (t - Math.Floor(t / RowSeconds) * RowSeconds) * Scale, top = RowOf(t);
            using (DrawingContext c = cursor.RenderOpen())
            {
                if (ActualWidth <= 0) return;
                c.DrawRectangle(Here, null, new Rect(x - 1, top - 3, 2, 4 * Lane + 6));
                // The notes light up as they are played
                foreach (DivaNote n in level.Notes)
                    if (n.Seconds <= t && t - n.Seconds < 0.16 && RowOf(n.Seconds) == top) c.DrawEllipse(null, Ring, new Point(Left + (n.Seconds - Math.Floor(n.Seconds / RowSeconds) * RowSeconds) * Scale, top + n.Button * Lane + Lane / 2), 7, 7);
            }
        }

        /// <summary>The top of the row that holds this moment.</summary>
        public double RowOf(double seconds) { return Math.Floor(seconds / RowSeconds) * RowHeight; }

        /// <summary>The moment that is under a point, or -1.</summary>
        public double TimeAt(Point p)
        {
            double t = Math.Floor(p.Y / RowHeight) * RowSeconds + Math.Max(0, (p.X - Left) / Scale);
            return p.X < Left - 6 || t > level.Seconds ? -1 : t;
        }

        protected override int VisualChildrenCount { get { return 1; } }
        protected override Visual GetVisualChild(int index) { return cursor; }

        public ChartView(DivaLevel level)
        {
            this.level = level;
            AddVisualChild(cursor);
            SizeChanged += (s, e) => DrawCursor();
            Height = Math.Ceiling(Math.Max(1, level.Seconds) / RowSeconds) * (4 * Lane + Gap);
        }

        static Brush Frozen(string colour)
        {
            var b = new SolidColorBrush((Color)ColorConverter.ConvertFromString(colour));
            b.Freeze();
            return b;
        }

        protected override void OnRender(DrawingContext c)
        {
            double scale = Scale;
            // So that a click between two notes counts too
            c.DrawRectangle(Brushes.Transparent, null, new Rect(RenderSize));
            var pen = new Pen(Line, 1);
            var face = new Typeface("Segoe UI");
            for (int r = 0; r * RowSeconds < level.Seconds; r++)
            {
                double top = r * (4 * Lane + Gap), length = Math.Min(RowSeconds, level.Seconds - r * RowSeconds) * scale;
                c.DrawRectangle(Row, null, new Rect(Left, top, length, 4 * Lane));
                for (double t = 0; t * scale <= length; t += 5) c.DrawLine(pen, new Point(Left + t * scale, top), new Point(Left + t * scale, top + 4 * Lane));
                c.DrawText(new FormattedText(Formats.Clock(r * RowSeconds), CultureInfo.InvariantCulture, FlowDirection.LeftToRight, face, 12, Muted, VisualTreeHelper.GetDpi(this).PixelsPerDip), new Point(2, top + 2 * Lane - 8));
            }
            foreach (DivaNote n in level.Notes)
            {
                int r = (int)(n.Seconds / RowSeconds);
                double x = Left + (n.Seconds - r * RowSeconds) * scale, y = r * (4 * Lane + Gap) + n.Button * Lane + Lane / 2;
                Shape(c, n.Button, x, y);
            }
        }

        static void Shape(DrawingContext c, int button, double x, double y)
        {
            Brush b = Colors[button];
            var pen = new Pen(b, 1.6);
            const double S = 3.4;
            if (button == 0)
            {
                var g = new StreamGeometry();
                using (StreamGeometryContext s = g.Open())
                {
                    s.BeginFigure(new Point(x, y - S - 0.5), true, true);
                    s.LineTo(new Point(x + S + 0.6, y + S), true, false);
                    s.LineTo(new Point(x - S - 0.6, y + S), true, false);
                }
                c.DrawGeometry(b, null, g);
            }
            else if (button == 1) c.DrawEllipse(null, pen, new Point(x, y), S, S);
            else if (button == 2)
            {
                c.DrawLine(pen, new Point(x - S, y - S), new Point(x + S, y + S));
                c.DrawLine(pen, new Point(x - S, y + S), new Point(x + S, y - S));
            }
            else c.DrawRectangle(b, null, new Rect(x - S, y - S, 2 * S, 2 * S));
        }
    }
}
