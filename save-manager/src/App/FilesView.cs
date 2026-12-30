// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using PspSaveManager.Core;

namespace PspSaveManager.App
{
    /// <summary>A line of the tree: something added, a folder in it, or a file.</summary>
    public sealed class Node
    {
        public string Name { get; set; }
        public string Icon { get; set; }
        public string Size { get; set; }
        public Brush IconBrush { get; set; }
        public Brush NameBrush { get; set; }
        public List<Node> Children { get; set; }
        public bool IsExpanded { get; set; }
        public bool IsSelected { get; set; }

        public ContentSource Source;
        public ContentFile File;
        /// <summary>Path of the folder in the source, ending with "/", or empty.</summary>
        public string Folder = "";
        public string Key { get { return Source.Origin + "|" + (File == null ? Folder : File.Path); } }

        /// <summary>The files under it, as shown.</summary>
        public IEnumerable<ContentFile> Files { get { return File != null ? new[] { File } : Children.SelectMany(c => c.Files); } }
        public override string ToString() { return Name; }
    }

    public sealed class InfoRow
    {
        public string Label { get; set; }
        public string Value { get; set; }
        public Brush Brush { get; set; }
    }

    /// <summary>The explorer: the tree with its categories, the preview and what is known about a file.</summary>
    public sealed class FilesView
    {
        const int TextLimit = 1 << 20, HexLimit = 4096, PictureLimit = 64 << 20, OpenAllBelow = 200;

        readonly MainWindow main;
        readonly TreeView tree;
        readonly Slider position;
        readonly Dictionary<string, bool> expanded = new Dictionary<string, bool>();
        public readonly Player Player;
        Category? filter;
        string selected = "";
        bool moving, filling;

        public FilesView(MainWindow main)
        {
            this.main = main;
            tree = main.Get<TreeView>("Tree");
            position = main.Get<Slider>("Position");
            Player = new Player(main.Library.NewCopy);
            Player.Changed += ShowPlayer;
            tree.SelectedItemChanged += (s, e) =>
            {
                if (filling || main.Busy || tree.SelectedItem == null) return;
                selected = Selected.Key;
                Show();
            };
            main.Get<Button>("Play").Click += (s, e) =>
            {
                try { Player.Toggle(); }
                catch (Exception x)
                {
                    if (!Paths.IsDiskError(x)) throw;
                    main.Log(new Message(Level.Error, Code.FileUnreadable, Player.File.Path, x.Message));
                }
            };
            position.ValueChanged += (s, e) => { if (!moving) Player.Seek(position.Value); };
            main.Get<Slider>("Volume").ValueChanged += (s, e) => Player.Volume = e.NewValue;
        }

        public Node Selected { get { return (Node)tree.SelectedItem; } }

        // ---- the tree

        public void Refresh()
        {
            var files = main.Library.Sources.SelectMany(s => s.Files).ToList();
            if (filter != null && !files.Any(f => f.Identity.Category == filter)) filter = null;
            ShowCategories(files);
            Remember(tree.Items.Cast<Node>());
            bool open = files.Count <= OpenAllBelow;
            var roots = main.Library.Sources.Select(s => Build(s, open)).Where(n => n != null).ToList();
            Node chosen = All(roots).FirstOrDefault(n => n.Key == selected) ?? roots.FirstOrDefault();
            if (chosen != null)
            {
                chosen.IsSelected = true;
                selected = chosen.Key;
                foreach (Node n in All(roots)) if (n != chosen && n.File == null && n.Source == chosen.Source && chosen.Key.StartsWith(n.Key, StringComparison.Ordinal)) n.IsExpanded = true;
            }
            filling = true;
            tree.ItemsSource = roots;
            tree.UpdateLayout();
            filling = false;
            Show(chosen);
        }

        void Remember(IEnumerable<Node> nodes)
        {
            foreach (Node n in nodes.Where(x => x.File == null))
            {
                expanded[n.Key] = n.IsExpanded;
                Remember(n.Children);
            }
        }

        static IEnumerable<Node> All(IEnumerable<Node> nodes) { return nodes.SelectMany(n => new[] { n }.Concat(All(n.Children))); }

        Node Build(ContentSource s, bool open)
        {
            var folders = new Dictionary<string, Node>(StringComparer.OrdinalIgnoreCase);
            Func<string, string, Node> folder = (path, name) =>
            {
                bool was;
                var n = new Node { Name = name, Icon = path.Length == 0 && File.Exists(s.Origin) ? "\uE7B8" : "\uE8B7", IconBrush = main.Color("Muted"), NameBrush = main.Color("Text"), Children = new List<Node>(), Source = s, Folder = path };
                n.IsExpanded = expanded.TryGetValue(n.Key, out was) ? was : open || path.Length == 0;
                return folders[path] = n;
            };
            Node root = folder("", s.Name);
            foreach (ContentFile f in s.Files.Where(x => filter == null || x.Identity.Category == filter).OrderBy(x => x.Path, StringComparer.OrdinalIgnoreCase))
            {
                Node at = root;
                string[] parts = f.Path.Split('/');
                string path = "";
                foreach (string p in parts.Take(parts.Length - 1))
                {
                    path += p + "/";
                    Node next;
                    if (!folders.TryGetValue(path, out next)) at.Children.Add(next = folder(path, p));
                    at = next;
                }
                at.Children.Add(new Node { Name = f.Name, Icon = Glyph(f.Identity.Category), IconBrush = main.Color(f.Identity.Problem != null ? "Warn" : f.Derived ? "Good" : "Muted"), NameBrush = main.Color("Text"),
                    Size = Texts.Size(f.Size), Children = new List<Node>(), Source = s, File = f });
            }
            foreach (Node n in folders.Values) n.Children = n.Children.OrderBy(c => c.File != null).ToList();
            return root.Children.Count == 0 ? null : root;
        }

        public static string Glyph(Category c)
        {
            switch (c)
            {
                case Category.Audio: return "\uE767";
                case Category.Music: return "\uE8D6";
                case Category.Charts: return "\uE7FC";
                case Category.Textures: return "\uE80A";
                case Category.Images: return "\uE8B9";
                case Category.Config: return "\uE713";
                case Category.Data: return "\uE7C3";
                default: return "\uE9CE";
            }
        }

        void ShowCategories(List<ContentFile> files)
        {
            var panel = main.Get<WrapPanel>("Categories");
            panel.Children.Clear();
            AddChoice(panel, Texts.Get("cat.All"), files.Count, "", filter == null, () => Filter(null));
            foreach (Category c in Enum.GetValues(typeof(Category)))
            {
                int n = files.Count(f => f.Identity.Category == c);
                Category mine = c;
                AddChoice(panel, Texts.Get("cat." + c), n, Glyph(c), filter == c, () => Filter(mine));
            }
        }

        void AddChoice(WrapPanel panel, string name, int count, string icon, bool on, Action click)
        {
            var t = new TextBlock { FontSize = 12 };
            if (icon.Length > 0) t.Inlines.Add(new System.Windows.Documents.Run(icon + " ") { FontFamily = (FontFamily)main.Window.FindResource("Icons") });
            t.Inlines.Add(name + " " + count);
            var b = new RadioButton { Style = (Style)main.Window.FindResource("Choice"), Content = t, IsChecked = on, Padding = new Thickness(8, 4, 8, 4), IsEnabled = count > 0 || on, GroupName = "Category" };
            AutomationProperties.SetName(b, name + " " + count);
            b.Click += (s, e) => click();
            panel.Children.Add(b);
        }

        public void Filter(Category? c)
        {
            if (main.Busy) return;
            filter = c;
            Refresh();
        }

        // ---- the preview

        void Show() { Show(Selected); }

        void Show(Node n)
        {
            main.Get<UIElement>("PreviewEmpty").Visibility = n == null ? Visibility.Visible : Visibility.Collapsed;
            main.Get<UIElement>("PreviewContent").Visibility = n == null ? Visibility.Collapsed : Visibility.Visible;
            foreach (string p in new[] { "PicturePreview", "PreviewText", "ChartPreview", "AudioPreview", "DecryptHere" }) main.Get<UIElement>(p).Visibility = Visibility.Collapsed;
            main.Get<Image>("PreviewImage").Source = null;
            main.RefreshActions();
            if (n == null || n.File != Player.File) Player.Choose(null);
            if (n == null) return;
            main.Label("FileTitle").Text = n.Name;
            main.Label("FileTitle").ToolTip = n.Name;
            if (n.File == null) ShowFolder(n);
            else
                try { ShowFile(n.File, n.Source); }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e)) throw;
                    ShowText(Texts.Say(new Message(Level.Error, Code.FileUnreadable, n.File.Origin, e.Message)), false);
                }
        }

        void Kind(string text, string brush)
        {
            main.Label("FileKind").Text = text;
            main.Label("FileKind").Foreground = main.Color(brush);
        }

        void Info(IEnumerable<InfoRow> rows) { main.Get<ItemsControl>("Info").ItemsSource = rows.ToList(); }

        public InfoRow Row(string label, string value, string brush = "Text") { return new InfoRow { Label = Texts.Get(label), Value = value, Brush = main.Color(brush) }; }

        void ShowFolder(Node n)
        {
            var files = n.Files.ToList();
            Kind(string.Format(Texts.Get("files.size"), files.Count, Texts.Size(files.Sum(f => f.Size))), "Muted");
            var rows = new List<InfoRow> { Row("info.origin", n.Source.Origin + (n.Folder.Length > 0 ? "\\" + n.Folder.TrimEnd('/').Replace('/', '\\') : "")) };
            List<Credit> credits = n.Source.Credits();
            rows.AddRange(CreditRows(credits));
            Info(rows);
            var lines = files.GroupBy(f => f.Identity.Category).OrderBy(g => g.Key).Select(g => Texts.Get("cat." + g.Key) + ": " + string.Format(Texts.Get("files.size"), g.Count(), Texts.Size(g.Sum(f => f.Size)))
                + "\r\n" + string.Join("\r\n", g.GroupBy(f => Texts.Format(f.Identity.Format)).OrderByDescending(k => k.Count()).Select(k => "    " + k.Key + (k.Count() > 1 ? " × " + k.Count() : ""))));
            ShowText(string.Join("\r\n\r\n", lines), false);
        }

        public IEnumerable<InfoRow> CreditRows(List<Credit> credits)
        {
            // The same field from several places: each one says where it was read
            return credits.Select(c => new InfoRow { Label = Texts.Get("credit." + c.Field) + " (" + Place(c.From) + ")", Value = c.Value, Brush = main.Color("Text") });
        }

        /// <summary>The name of the file, or of the save when it is a PARAM.SFO: they all have the same name.</summary>
        static string Place(string from)
        {
            string[] p = from.Split('/');
            return p.Length > 1 && p[p.Length - 1] == "PARAM.SFO" ? p[p.Length - 2] : p[p.Length - 1];
        }

        void ShowFile(ContentFile f, ContentSource source)
        {
            Identity id = f.Identity;
            string problem = id.Problem == null ? "" : Texts.Say(id.Problem.Value, new[] { f.Name, id.ProblemDetail });
            Kind(Texts.Get("cat." + id.Category) + ", " + Texts.Format(id.Format), "Muted");
            var rows = new List<InfoRow>();
            if (problem.Length > 0) rows.Add(Row("info.problem", problem, "Warn"));
            if (f.Derived) rows.Add(Row("info.made", Texts.Get(id.Format == "JSON" ? "made.chart" : "made.decrypted"), "Good"));
            rows.AddRange(id.Details.Select(d => d.Key.StartsWith("note.") ? Row("info.note", Texts.Get(d.Key)) : Row("detail." + d.Key, d.Value)));
            if (id.Level != null)
            {
                bool byTitle;
                List<ContentFile> music = source.MusicOf(f, out byTitle);
                rows.Add(Row("info.music", music.Count == 0 ? Texts.Get("music.none") : string.Join("\r\n", music.Select(x => x.Name)) + "\r\n" + Texts.Get(byTitle ? "music.title" : "music.only")));
            }
            rows.Add(Row("info.size", Texts.Size(f.Size) + (f.Size >= 1024 ? " (" + f.Size.ToString("N0", Texts.Culture) + ")" : "")));
            rows.Add(Row("info.date", f.Modified.ToString("g", Texts.Culture)));
            rows.Add(Row("info.path", f.Path));
            Info(rows);
            // A big file takes a moment
            string key = selected;
            Task.Run(() =>
            {
                string sha;
                try { sha = f.Sha256(); }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e)) throw;
                    return;
                }
                main.Window.Dispatcher.BeginInvoke(new Action(() => { if (key == selected) Info(rows.Concat(new[] { Row("info.sha", sha) })); }));
            });

            main.Get<UIElement>("DecryptHere").Visibility = f.Save != null && !f.Save.Files.Any(x => x.Content == f && x.Decrypted != null) && id.Format == "Encrypted save file" ? Visibility.Visible : Visibility.Collapsed;
            if (id.Level != null)
            {
                main.Get<ScrollViewer>("ChartPreview").Content = new ChartView(id.Level);
                main.Get<UIElement>("ChartPreview").Visibility = Visibility.Visible;
                return;
            }
            if (id.Category == Category.Audio || id.Category == Category.Music)
            {
                ShowAudio(f);
                return;
            }
            if (id.Category == Category.Images && f.Size <= PictureLimit)
            {
                ImageSource p = MainWindow.Picture(f.ReadAll(), 0);
                if (p != null)
                {
                    main.Get<Image>("PreviewImage").Source = p;
                    main.Get<UIElement>("PicturePreview").Visibility = Visibility.Visible;
                    return;
                }
            }
            string encoding, text = null;
            byte[] head = f.ReadAll(TextLimit);
            if (id.Details.Any(d => d.Key == "encoding"))
            {
                text = TextReading.Decode(head, f.Size > TextLimit, out encoding);
                if (text != null && f.Size <= TextLimit) text = (id.Format == "JSON" ? TextReading.Json(text) : id.Format == "XML" ? TextReading.Xml(text) : null) ?? text;
                if (text != null && f.Size > TextLimit) text += "\r\n\r\n" + string.Format(Texts.Get("preview.cut"), Texts.Size(TextLimit));
            }
            if (text != null) ShowText(text.Replace("\r\n", "\n").Replace("\n", "\r\n"), false);
            else if (id.Format == "PARAM.SFO" && id.Problem == null) ShowText(string.Join("\r\n", ParamSfo.Parse(head).Values().Select(v => v.Key + ": " + v.Value.Replace("\n", "\r\n    "))), false);
            else ShowText(Core.Formats.Dump(Bytes.Slice(head, 0, Math.Min(HexLimit, head.Length)), main.Get<FrameworkElement>("PreviewArea").ActualWidth > 640 ? 16 : 8) + (f.Size > HexLimit ? "\r\n" + string.Format(Texts.Get("preview.cut"), Texts.Size(HexLimit)) : ""), true);
        }

        void ShowText(string text, bool figures)
        {
            var t = main.Get<TextBox>("PreviewText");
            t.FontFamily = figures ? (FontFamily)main.Window.FindResource("Mono") : main.Window.FontFamily;
            t.FontSize = figures ? 12 : 13;
            t.TextWrapping = figures ? TextWrapping.NoWrap : TextWrapping.Wrap;
            t.Text = text;
            t.ScrollToHome();
            t.Visibility = Visibility.Visible;
        }

        void ShowAudio(ContentFile f)
        {
            main.Get<UIElement>("AudioPreview").Visibility = Visibility.Visible;
            ImageSource cover = null;
            if (f.Identity.Format == "MP3" && f.Size <= PictureLimit)
            {
                Mp3 m = Mp3.Parse(f.ReadAll());
                if (m != null && m.Picture != null) cover = MainWindow.Picture(m.Picture, 0);
            }
            main.Get<Image>("Cover").Source = cover;
            main.Get<UIElement>("AudioIcon").Visibility = cover == null ? Visibility.Visible : Visibility.Collapsed;
            if (Player.File != f) Player.Choose(f);
            else ShowPlayer();
        }

        void ShowPlayer()
        {
            ContentFile f = Player.File;
            if (f == null) return;
            bool can = Player.Knows(f) && Player.Error == null && f.Identity.Problem != Code.AudioNoSound;
            main.Get<UIElement>("PlayerControls").Visibility = can ? Visibility.Visible : Visibility.Collapsed;
            main.Label("PlayerNote").Visibility = can ? Visibility.Collapsed : Visibility.Visible;
            main.Label("PlayerNote").Text = Player.Error != null ? string.Format(Texts.Get("player.failed"), Player.Error) : Texts.Get("player.none");
            main.Label("PlayIcon").Text = Player.Playing ? "\uE769" : "\uE768";
            AutomationProperties.SetName(main.Get<Button>("Play"), Texts.Get(Player.Playing ? "pause" : "play"));
            main.Label("PlayTime").Text = Clock(Player.Position);
            main.Label("PlayLength").Text = Player.Seconds > 0 ? Clock(Player.Seconds) : "";
            if (position.IsMouseCaptureWithin) return;
            moving = true;
            position.Maximum = Math.Max(1, Player.Seconds);
            position.Value = Player.Position;
            moving = false;
        }

        static string Clock(double s) { return Core.Formats.Clock(Math.Floor(s)); }
    }
}
