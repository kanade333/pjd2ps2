// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using PspSaveManager.Core;

namespace PspSaveManager.App
{
    /// <summary>A line of the list. Its texts are only made for the lines that are on the screen.</summary>
    public sealed class LevelRow
    {
        readonly MainWindow main;
        public readonly Track Track;

        public LevelRow(MainWindow main, Track track)
        {
            this.main = main;
            Track = track;
        }

        bool Twice { get { return Track.SameLevel != null; } }
        public string Icon { get { return Track.State == TrackState.Ready ? Twice ? "\uE8C8" : main.OnDisc(Track) ? "\uE958" : "\uE73E" : Track.State == TrackState.NeedsMusic ? "\uE8D6" : Track.State == TrackState.Locked ? "\uE72E" : "\uEA39"; } }
        public Brush IconBrush { get { return main.Color(Track.State == TrackState.Ready ? Twice ? "Warn" : main.OnDisc(Track) ? "Lamp" : "Good" : Track.State == TrackState.NeedsMusic || Track.State == TrackState.Locked ? "Warn" : "Bad"); } }
        public string Title { get { return Track.Shown; } }
        public string Under { get { return Track.Renamed ? Track.Original : Track.EditName; } }
        public string Music { get { return Track.Music != null ? Track.Music.Name : Texts.Get(Track.State == TrackState.NeedsMusic ? "level.pick" : "level." + Track.State); } }
        public Brush MusicBrush { get { return main.Color(Track.Music != null ? "Text" : Track.State == TrackState.Damaged ? "Bad" : "Warn"); } }
        public string Pack { get { return Track.Pack; } }
        public string Length { get { return Track.Seconds > 0 ? Formats.Clock(Track.Seconds) : ""; } }
        public string Notes { get { return Track.Chart == null ? "" : Track.Notes.ToString(Texts.Culture); } }
        public string Tip { get { return Track.Shown + (Track.Renamed ? "\r\n" + Track.Original : "") + "\r\n" + Track.PackOrigin; } }
        public string Spoken { get { return Title + ", " + Texts.Get("state.track." + Track.State) + ", " + Music; } }
        public override string ToString() { return Spoken; }
    }

    public sealed class SoundRow
    {
        public ContentFile File;
        public string Name { get; set; }
        public string Length { get; set; }
        public string Tip { get; set; }
        public string Spoken { get { return Name + ", " + Length; } }
        public override string ToString() { return Spoken; }
    }

    /// <summary>A name in the table: the one it has, the one it will have, and what to check.</summary>
    public sealed class NameRow : INotifyPropertyChanged
    {
        readonly MainWindow main;
        public readonly Track Track;
        string name;
        public Doubt Level;
        /// <summary>The user wrote it: it is not a guess any more.</summary>
        public bool Checked;
        public event PropertyChangedEventHandler PropertyChanged;

        public NameRow(MainWindow main, Track track)
        {
            this.main = main;
            Track = track;
            name = track.Title;
        }

        public string Now { get { return Track.Title; } }
        public string Under { get { return Track.Renamed ? Track.Original : Track.EditName; } }
        public string Spoken { get { return Texts.Get("col.new") + ", " + Now; } }
        public bool Changes { get { return Renaming.Clean(name) != Track.Title; } }

        /// <summary>What is in the field. Only the user writes through it.</summary>
        public string New
        {
            get { return name; }
            set
            {
                if (name == value) return;
                name = value;
                Checked = true;
                Say();
            }
        }

        public void Set(string value, Doubt doubt)
        {
            name = value;
            Level = doubt;
            Checked = false;
            Say();
        }

        public void Say()
        {
            if (PropertyChanged != null) foreach (string p in new[] { "New", "Doubt", "DoubtBrush" }) PropertyChanged(this, new PropertyChangedEventArgs(p));
        }

        bool Empty { get { return Renaming.Clean(name).Length == 0; } }
        public bool ToCheck { get { return Changes && !Checked && Level != Core.Doubt.None; } }
        public string Doubt { get { return Empty ? Texts.Get("doubt.empty") : !Changes ? "" : Checked ? Texts.Get("doubt.yours") : Texts.Get("doubt." + Level); } }
        public Brush DoubtBrush { get { return main.Color(Empty ? "Bad" : ToCheck ? Level == Core.Doubt.Kana || Level == Core.Doubt.Kanji ? "Warn" : "Bad" : "Good"); } }
        public override string ToString() { return Spoken; }
    }

    /// <summary>The levels, of what was just added or of the library: their music, their names, listening to them, and sending them to a disc.</summary>
    public sealed class LevelsView
    {
        enum Show { All, Music, Twice, Locked }

        readonly MainWindow main;
        readonly ListBox list;
        readonly TextBox search;
        readonly Dictionary<ContentSource, List<Track>> added = new Dictionary<ContentSource, List<Track>>();
        readonly Dictionary<ShelfEntry, List<Track>> kept = new Dictionary<ShelfEntry, List<Track>>();
        /// <summary>The entries of earlier versions, opened again to find their levels.</summary>
        readonly Library old = new Library();
        List<Track> all = new List<Track>();
        bool shelf, filling;
        Show show = Show.All;
        public readonly LevelPlayer Player;

        // The table of names
        List<NameRow> names;
        readonly Stack<KeyValuePair<string, Doubt>[]> undo = new Stack<KeyValuePair<string, Doubt>[]>();

        public Func<string> AskMusic;

        public LevelsView(MainWindow main)
        {
            this.main = main;
            list = main.Get<ListBox>("Levels");
            search = main.Get<TextBox>("LevelSearch");
            Player = new LevelPlayer(main);
            AskMusic = () =>
            {
                var d = new Microsoft.Win32.OpenFileDialog { Title = Texts.Get("music.browse"), Filter = "MP3|*.mp3|" + Texts.Get("files.filter") + "|*.*" };
                return main.Ask(d) ? d.FileName : null;
            };
            list.SelectionChanged += (s, e) => { if (!filling) ShowSelection(); };
            search.TextChanged += (s, e) =>
            {
                main.Label("LevelSearchHint").Visibility = search.Text.Length == 0 ? Visibility.Visible : Visibility.Collapsed;
                Refill();
            };
            main.On("LevelFiles", () => { string[] f = main.AskFiles(); if (f != null) main.Import(f); });
            main.On("LevelFolder", () => { string f = main.AskFolder(); if (f != null) main.Import(new[] { f }); });
            main.On("ToDisc", () => ToDisc());
            main.On("KeepFirst", KeepFirst);
            main.On("Rename", OpenNames);
            main.On("KeepLevels", () => main.Keep(Picked().Where(t => t.Source != null && t.Entry == null).Select(t => t.Source).Distinct().ToArray()));
            main.On("ExportLevels", () => main.AskExport(shelf ? null : Picked().Select(t => t.Source).Distinct().ToArray(), shelf ? Picked().Select(t => t.Entry).Distinct().ToArray() : null));
            main.On("TakeOff", TakeOff);
            main.On("ChooseMusic", () => OpenMusic(main.Get<UIElement>("MusicPanel").Visibility != Visibility.Visible));
            main.On("BrowseMusic", BrowseMusic);
            main.On("FindMusic", () => { Track t = One; if (t != null) FindAgain(t); });
            main.Get<ListBox>("MusicChoices").SelectionChanged += (s, e) =>
            {
                var row = (SoundRow)main.Get<ListBox>("MusicChoices").SelectedItem;
                if (!filling && row != null && One != null) SetMusic(One, row.File);
            };
            main.On("NameRomaji", Romanize);
            main.On("NameCapitals", () => Change(Text(Renaming.Capitals)));
            main.On("NameOriginal", () => Change(n => new KeyValuePair<string, Doubt>(n.Track.Original, Doubt.None)));
            main.On("NameUndo", Undo);
            main.On("NameReplace", () => { string a = Field("FindText"), b = Field("WithText"); Change(Text(x => Renaming.Replace(x, a, b))); });
            main.On("NameAddStart", () => Edge(Renaming.AddStart));
            main.On("NameAddEnd", () => Edge(Renaming.AddEnd));
            main.On("NameCutStart", () => Edge(Renaming.RemoveStart));
            main.On("NameCutEnd", () => Edge(Renaming.RemoveEnd));
            main.On("NameSave", SaveNames);
            main.On("NameCancel", CloseNames);
        }

        string Field(string name) { return main.Get<TextBox>(name).Text; }

        // ---- the levels

        /// <summary>Called from the thread that works, after files were added, decrypted or removed.</summary>
        public void Build(Action<double> progress = null)
        {
            ContentSource[] sources;
            lock (added)
            {
                sources = main.Library.Sources.ToArray();
                foreach (ContentSource s in added.Keys.Except(sources).ToArray()) added.Remove(s);
            }
            for (int i = 0; i < sources.Length; i++)
            {
                Of(sources[i]);
                if (progress != null) progress((i + 1.0) / sources.Length);
            }
        }

        /// <summary>A source whose files have changed since: its levels are looked for again. What the user chose is in the library.</summary>
        public void Forget(ContentSource s) { lock (added) added.Remove(s); }
        public void ForgetAll() { lock (added) added.Clear(); }

        /// <summary>The levels of a pack, with their music and their names.</summary>
        public List<Track> Of(ContentSource s)
        {
            List<Track> r;
            lock (added) if (added.TryGetValue(s, out r) && r.All(t => t.Chart == null || s.Files.Contains(t.Chart))) return r;
            r = Tracks.Of(s, main.Shelf.Choices);
            lock (added) added[s] = r;
            return r;
        }

        /// <summary>The levels of an entry. Those of earlier versions have to be read again, which is done by BuildShelf.</summary>
        List<Track> Of(ShelfEntry e)
        {
            List<Track> r;
            if (kept.TryGetValue(e, out r)) return r;
            return e.Version == 1 ? new List<Track>() : kept[e] = Shelf.TracksOf(e);
        }

        IEnumerable<ShelfEntry> Unread { get { return main.Shelf.Entries.Where(e => e.Version == 1 && !kept.ContainsKey(e)); } }

        void BuildShelf()
        {
            foreach (ShelfEntry e in Unread.ToArray())
            {
                var found = new List<Track>();
                ContentSource s = null;
                try { s = Shelf.Reopen(e, old, main.Log); }
                catch (SaveException x) { main.Log(new Message(Level.Error, x.Code, x.Args)); }
                if (s != null) found = Tracks.Of(s, main.Shelf.Choices);
                foreach (Track t in found)
                {
                    t.Entry = e;
                    t.Pack = e.Name;
                    t.PackOrigin = e.Source;
                }
                kept[e] = found;
            }
        }

        public IEnumerable<Track> Added { get { return main.Library.Sources.SelectMany(Of); } }
        public IEnumerable<Track> Kept { get { return main.Shelf.Entries.SelectMany(Of); } }

        // ---- the list

        public void Refresh()
        {
            // An entry that is gone, or that was read from the disk again
            foreach (ShelfEntry e in kept.Keys.Except(main.Shelf.Entries).ToArray()) kept.Remove(e);
            List<Track> mine = Added.ToList(), theirs = Kept.ToList();
            // The library first: what was just added is the copy
            Tracks.Compare(theirs.Concat(mine));
            all = shelf ? theirs : mine;
            Choices("LevelPlace", new[] { Tuple.Create(Texts.Get("place.new"), mine.Count, !shelf, new Action(() => Place(false))), Tuple.Create(Texts.Get("place.shelf"), theirs.Count, shelf, new Action(() => Place(true))) });
            Refill();
        }

        void Place(bool library)
        {
            shelf = library;
            if (shelf && Unread.Any() && !main.Busy) main.Start("busy.library", BuildShelf);
            else Refresh();
        }

        public void ShowShelf(bool library)
        {
            show = Show.All;
            search.Text = "";
            Place(library);
        }

        void Choices(string panel, IEnumerable<Tuple<string, int, bool, Action>> choices)
        {
            var p = main.Get<WrapPanel>(panel);
            p.Children.Clear();
            foreach (var c in choices)
            {
                var b = new RadioButton { Style = (Style)main.Window.FindResource("Choice"), Content = new TextBlock { FontSize = 12, Text = c.Item1 + " " + c.Item2 }, IsChecked = c.Item3, Padding = new Thickness(8, 4, 8, 4), GroupName = panel, IsEnabled = c.Item2 > 0 || c.Item3 || panel == "LevelPlace" };
                AutomationProperties.SetName(b, c.Item1 + " " + c.Item2);
                Action go = c.Item4;
                b.Click += (s, e) => { if (!main.Busy) go(); else b.IsChecked = false; };
                p.Children.Add(b);
            }
        }

        static bool Is(Track t, Show s)
        {
            return s == Show.All || (s == Show.Music ? t.State == TrackState.NeedsMusic : s == Show.Twice ? t.SameLevel != null || t.SameMusic != null : t.State == TrackState.Locked || t.State == TrackState.Damaged);
        }

        void Refill()
        {
            if (show != Show.All && !all.Any(t => Is(t, show))) show = Show.All;
            Choices("LevelChoice", new[] { Show.All, Show.Music, Show.Twice, Show.Locked }.Select(s => Tuple.Create(Texts.Get("show." + s), all.Count(t => Is(t, s)), show == s, new Action(() => { show = s; Refill(); }))));
            string[] words = Plain(search.Text).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            var before = new HashSet<Track>(Picked());
            var rows = all.Where(t => Is(t, show) && (words.Length == 0 || words.All(Plain(t.Title + "\n" + t.Original + "\n" + t.EditName + "\n" + t.Pack + "\n" + (t.Music == null ? "" : t.Music.Name) + "\n" + t.Digest).Contains))).Select(t => new LevelRow(main, t)).ToList();
            // Those that are there twice go together
            if (show == Show.Twice) rows = rows.OrderBy(r => (r.Track.SameLevel ?? r.Track.SameMusic).Shown, StringComparer.CurrentCultureIgnoreCase).ToList();
            filling = true;
            list.ItemsSource = rows;
            foreach (LevelRow r in rows.Where(x => before.Contains(x.Track))) list.SelectedItems.Add(r);
            if (list.SelectedItems.Count == 0 && rows.Count > 0) list.SelectedIndex = 0;
            filling = false;
            main.Get<UIElement>("LevelsEmpty").Visibility = rows.Count == 0 ? Visibility.Visible : Visibility.Collapsed;
            string empty = all.Count > 0 ? "levels.nothing" : shelf ? "levels.shelf" : "levels.empty";
            main.Label("LevelsEmptyTitle").Text = Texts.Get(empty);
            main.Label("LevelsEmptyText").Text = Texts.Get(empty + ".text");
            ShowSelection();
        }

        static string Plain(string t) { return t.Normalize(NormalizationForm.FormKC).ToLowerInvariant(); }

        /// <summary>In the order of the list, whatever the order they were clicked in.</summary>
        public List<Track> Picked()
        {
            var picked = new HashSet<object>(list.SelectedItems.Cast<object>());
            return list.Items.Cast<LevelRow>().Where(picked.Contains).Select(r => r.Track).ToList();
        }
        /// <summary>The level of the detail: the only one that is selected.</summary>
        public Track One { get { return list.SelectedItems.Count == 1 ? ((LevelRow)list.SelectedItem).Track : null; } }

        public void Select(IEnumerable<Track> tracks)
        {
            var wanted = new HashSet<Track>(tracks);
            filling = true;
            list.SelectedItems.Clear();
            foreach (LevelRow r in list.Items) if (wanted.Contains(r.Track)) list.SelectedItems.Add(r);
            filling = false;
            ShowSelection();
        }

        /// <summary>The same lines, with their new texts.</summary>
        void Redraw() { list.Items.Refresh(); }

        public void RefreshActions()
        {
            int n = list.SelectedItems.Count;
            bool free = !main.Busy;
            var picked = Picked();
            foreach (string b in new[] { "NameRomaji", "NameCapitals", "NameOriginal", "NameReplace", "NameAddStart", "NameAddEnd", "NameCutStart", "NameCutEnd", "NameCancel" }) main.Get<Button>(b).IsEnabled = free;
            SumUp();
            foreach (string b in new[] { "LevelFiles", "LevelFolder" }) main.Get<Button>(b).IsEnabled = free;
            main.Get<Button>("Rename").IsEnabled = free && picked.Any(t => t.Chart != null);
            main.Get<Button>("KeepLevels").IsEnabled = free && !shelf && n > 0;
            main.Get<Button>("ExportLevels").IsEnabled = free && n > 0;
            main.Get<Button>("TakeOff").IsEnabled = free && !shelf && n > 0;
            main.Get<UIElement>("TakeOff").Visibility = main.Get<UIElement>("KeepLevels").Visibility = shelf ? Visibility.Collapsed : Visibility.Visible;
            IDisc disc = main.Disc;
            main.Get<UIElement>("ToDisc").Visibility = main.Get<UIElement>("DiscRoom").Visibility = disc == null ? Visibility.Collapsed : Visibility.Visible;
            var able = new List<Track>();
            int left = 0;
            if (disc != null)
            {
                able = Able(picked);
                left = disc.Open ? Math.Max(0, disc.Places - disc.Taken) : 0;
                string room = string.Format(Texts.Get(left == 1 ? "disc.room.1" : "disc.room"), left, disc.Taken, disc.Places);
                main.Label("DiscRoomText").Text = !disc.Open ? Texts.Get("disc.closed") : able.Count > left ? room + " " + string.Format(Texts.Get("disc.over"), able.Count, able.Count - left) : room;
                main.Get<UIElement>("KeepFirst").Visibility = able.Count > left && left > 0 ? Visibility.Visible : Visibility.Collapsed;
                main.Label("KeepFirstText").Text = string.Format(Texts.Get("disc.first"), left);
                main.Get<Button>("KeepFirst").IsEnabled = free;
            }
            var to = main.Get<Button>("ToDisc");
            to.IsEnabled = free && able.Count > 0 && able.Count <= left;
            to.Style = (Style)main.Window.FindResource(to.IsEnabled ? (object)"Next" : typeof(Button));
            main.Label("ToDiscText").Text = able.Count > 1 ? string.Format(Texts.Get("disc.add.n"), able.Count) : Texts.Get("disc.add");
            foreach (string b in new[] { "ChooseMusic", "BrowseMusic", "FindMusic" }) main.Get<Button>(b).IsEnabled = free;
        }

        // ---- the detail of one level

        void ShowSelection()
        {
            Track t = One;
            main.Get<UIElement>("LevelNone").Visibility = t == null ? Visibility.Visible : Visibility.Collapsed;
            main.Get<UIElement>("LevelDetail").Visibility = t == null ? Visibility.Collapsed : Visibility.Visible;
            int n = list.SelectedItems.Count;
            main.Label("LevelNone").Text = n > 1 ? string.Format(Texts.Get("levels.many"), n, Formats.Clock(Picked().Sum(x => x.Seconds))) : Texts.Get("levels.none");
            main.RefreshActions();
            if (Player.Track != t) Player.Choose(t);
            if (t == null) return;
            main.Label("LevelTitle").Text = t.Shown;
            main.Put("LevelOriginal", t.Renamed ? string.Format(Texts.Get("level.original"), t.Original) : "");
            main.Put("LevelLine", string.Join(" · ", new[] { t.EditName, t.Seconds > 0 ? Formats.Clock(t.Seconds) : "", t.Chart == null ? "" : string.Format(Texts.Get("level.notes"), t.Notes), t.Pack }.Where(x => x.Length > 0)));
            var notes = new List<string>();
            if (t.State == TrackState.Locked || t.State == TrackState.Damaged) notes.Add(Texts.Get("explain.track." + t.State));
            if (t.SameLevel != null) notes.Add(string.Format(Texts.Get("level.twice"), t.SameLevel.Shown, t.SameLevel.Pack));
            else if (t.SameMusic != null) notes.Add(string.Format(Texts.Get("level.sound"), t.SameMusic.Shown, t.SameMusic.Pack));
            if (main.OnDisc(t)) notes.Add(Texts.Get("level.ondisc"));
            main.Put("LevelNote", string.Join("\r\n", notes));
            main.Label("LevelNote").Foreground = main.Color(t.State == TrackState.Damaged ? "Bad" : t.State == TrackState.Locked || t.SameLevel != null ? "Warn" : "Muted");
            main.Label("MusicName").Text = t.Music != null ? t.Music.Name : Texts.Get(t.Chart == null ? "music.nothing" : t.Candidates.Count > 0 ? "music.which" : "music.nofile");
            main.Label("MusicName").Foreground = main.Color(t.Music != null ? "Text" : "Warn");
            main.Put("MusicHow", t.Music == null ? "" : Texts.Get("link." + t.Link));
            OpenMusic(t.State == TrackState.NeedsMusic);
        }

        void OpenMusic(bool open)
        {
            Track t = One;
            open &= t != null && t.Chart != null;
            main.Get<UIElement>("ChooseMusic").Visibility = t != null && t.Chart != null ? Visibility.Visible : Visibility.Collapsed;
            main.Get<UIElement>("MusicPanel").Visibility = open ? Visibility.Visible : Visibility.Collapsed;
            if (!open) return;
            var rows = t.Candidates.Select(f => new SoundRow { File = f, Name = f.Name, Tip = f.Origin, Length = f.Identity.Seconds > 0 ? Formats.Clock(f.Identity.Seconds) : f.Identity.Details.Where(d => d.Key == "duration").Select(d => d.Value).FirstOrDefault() ?? "" }).ToList();
            filling = true;
            var choices = main.Get<ListBox>("MusicChoices");
            choices.ItemsSource = rows;
            choices.SelectedItem = t.Music == null ? null : rows.FirstOrDefault(r => r.File.Identity.Sound == t.Music.Identity.Sound);
            choices.Visibility = rows.Count > 0 ? Visibility.Visible : Visibility.Collapsed;
            main.Get<UIElement>("FindMusic").Visibility = t.Link == MusicLink.Chosen && t.Kept == null ? Visibility.Visible : Visibility.Collapsed;
            filling = false;
        }

        /// <summary>The choice of the user: it is written in the library at once, and nothing else changes it.</summary>
        public void SetMusic(Track t, ContentFile sound)
        {
            main.Shelf.Choices.SetMusic(t.Digest, t.Original, sound.Identity.Sound, sound.Name);
            main.Shelf.Choices.Save();
            if (t.Kept != null) main.Shelf.SetMusic(t, sound, main.Log);
            else
            {
                Tracks.Choose(t, sound);
                if (!t.Candidates.Contains(sound)) t.Candidates.Insert(0, sound);
            }
            main.Log(new Message(Level.Good, Code.MusicChosen, t.Shown, sound.Name));
            Player.Choose(null);
            Refresh();
        }

        void BrowseMusic()
        {
            Track t = One;
            string path = t == null ? null : AskMusic();
            if (path == null) return;
            var i = new FileInfo(path);
            var f = new ContentFile(i.Name, i.FullName, i.FullName, i.Length, i.LastWriteTime);
            f.Identify();
            if (f.Identity.Sound.Length == 0) throw new SaveException(Code.MusicNotMp3, i.Name);
            SetMusic(t, f);
        }

        /// <summary>Back to what the titles say.</summary>
        void FindAgain(Track t)
        {
            main.Shelf.Choices.SetMusic(t.Digest, t.Original, null, "");
            main.Shelf.Choices.Save();
            if (t.Entry == null) Forget(t.Source);
            else kept.Remove(t.Entry);
            Player.Choose(null);
            if (t.Entry != null && !main.Busy) main.Start("busy.library", BuildShelf);
            else Refresh();
        }

        void TakeOff()
        {
            Player.Choose(null);
            foreach (ContentSource s in Picked().Select(t => t.Source).Distinct().ToArray())
            {
                main.Library.Remove(s);
                Forget(s);
            }
            main.Refresh();
        }

        // ---- the disc

        List<Track> Able(IEnumerable<Track> picked)
        {
            var there = new HashSet<string>(main.Disc.Digests);
            // The same level twice counts once
            return picked.Where(t => t.State == TrackState.Ready && there.Add(t.Digest)).ToList();
        }

        /// <summary>The list of the other program is not the same any more.</summary>
        public void DiscChanged()
        {
            Redraw();
            if (names == null) ShowSelection();
        }

        void KeepFirst() { Select(Able(Picked()).Take(Math.Max(0, main.Disc.Places - main.Disc.Taken))); }

        public void ToDisc()
        {
            List<Track> picked = Picked(), able = Able(picked);
            int left = main.Disc.Places - main.Disc.Taken;
            foreach (Track t in picked.Where(x => x.State != TrackState.Ready)) main.Log(new Message(Level.Warning, Code.PackNotReady, t.Shown));
            if (!main.Disc.Open) return;
            if (able.Count > left) throw new SaveException(Code.DiscFull, able.Count, left);
            if (able.Count == 0) return;
            var ready = new List<DiscLevel>();
            var sounds = new Dictionary<string, string>();
            main.Start("busy.disc", () =>
            {
                for (int i = 0; i < able.Count; i++)
                {
                    main.Advance((double)i / able.Count);
                    try { ready.Add(Package.Prepare(able[i], main.Disc.NewFolder(), main.Log, sounds)); }
                    catch (SaveException e) { main.Log(new Message(Level.Error, e.Code, e.Args)); }
                }
            }, () =>
            {
                if (ready.Count == 0) return;
                main.Disc.Add(ready);
                main.Log(new Message(Level.Good, Code.DiscAdded, ready.Count, main.Disc.Taken, main.Disc.Places));
                DiscChanged();
            });
        }

        // ---- names

        void OpenNames()
        {
            Player.Pause();
            names = Picked().Where(t => t.Chart != null && t.Digest.Length > 0).Select(t => new NameRow(main, t)).ToList();
            foreach (NameRow n in names) n.PropertyChanged += (s, e) => { if (e.PropertyName == "New") SumUp(); };
            undo.Clear();
            main.Get<ListBox>("Names").ItemsSource = names;
            main.Label("RenameTitle").Text = string.Format(Texts.Get(names.Count == 1 ? "names.title.1" : "names.title"), names.Count);
            ShowNames(true);
            SumUp();
        }

        void CloseNames()
        {
            names = null;
            main.Get<ListBox>("Names").ItemsSource = null;
            ShowNames(false);
        }

        /// <summary>In place of the list: what is behind may be seen through it.</summary>
        void ShowNames(bool on)
        {
            main.Get<UIElement>("RenameView").Visibility = on ? Visibility.Visible : Visibility.Collapsed;
            foreach (string n in new[] { "LevelsTop", "LevelsBody" }) main.Get<UIElement>(n).Visibility = on ? Visibility.Hidden : Visibility.Visible;
        }

        void SumUp()
        {
            if (names == null) return;
            int change = names.Count(n => n.Changes), check = names.Count(n => n.ToCheck);
            bool empty = names.Any(n => Renaming.Clean(n.New).Length == 0);
            main.Label("RenameSum").Text = empty ? Texts.Get("names.empty") : string.Format(Texts.Get("names.sum"), change) + (check > 0 ? " " + string.Format(Texts.Get("names.check"), check) : "");
            main.Label("RenameSum").Foreground = main.Color(empty ? "Bad" : check > 0 ? "Warn" : "Muted");
            main.Get<Button>("NameSave").IsEnabled = change > 0 && !empty && !main.Busy;
            main.Get<Button>("NameUndo").IsEnabled = undo.Count > 0 && !main.Busy;
        }

        /// <summary>A change that keeps what was doubtful doubtful.</summary>
        static Func<NameRow, KeyValuePair<string, Doubt>> Text(Func<string, string> change) { return n => new KeyValuePair<string, Doubt>(change(n.New), n.Level); }

        void Edge(Func<string, string, string> change)
        {
            string x = Field("EdgeText");
            if (x.Length > 0) Change(Text(n => change(n, x)));
        }

        /// <summary>A thousand titles take about a second, and the table of readings another one the first time.</summary>
        void Romanize()
        {
            List<NameRow> rows = names;
            var made = new KeyValuePair<string, Doubt>[rows.Count];
            int done = 0;
            main.Start("busy.romaji", () =>
            {
                for (; done < rows.Count; done++)
                {
                    main.Advance((double)done / rows.Count);
                    Doubt d;
                    string r = Romaji.Of(rows[done].Track.Original, out d);
                    made[done] = new KeyValuePair<string, Doubt>(r, d);
                }
            }, () => { if (names == rows && done == rows.Count) Change(made); });
        }

        void Change(Func<NameRow, KeyValuePair<string, Doubt>> change) { Change(names.Select(change).ToArray()); }

        void Change(KeyValuePair<string, Doubt>[] after)
        {
            var before = names.Select(n => new KeyValuePair<string, Doubt>(n.New, n.Checked ? Doubt.None : n.Level)).ToArray();
            if (after.Select(x => x.Key).SequenceEqual(before.Select(x => x.Key))) return;
            undo.Push(before);
            for (int i = 0; i < names.Count; i++) if (names[i].New != after[i].Key || names[i].Level != after[i].Value) names[i].Set(after[i].Key, after[i].Value);
            SumUp();
        }

        void Undo()
        {
            if (undo.Count == 0) return;
            KeyValuePair<string, Doubt>[] was = undo.Pop();
            for (int i = 0; i < names.Count; i++) names[i].Set(was[i].Key, was[i].Value);
            SumUp();
        }

        void SaveNames()
        {
            var change = names.Where(n => n.Changes).Select(n => new KeyValuePair<Track, string>(n.Track, Renaming.Clean(n.New))).ToList();
            CloseNames();
            main.Start("busy.names", () => Rename(change, main.Advance), Refresh);
        }

        /// <summary>
        /// Gives these names. The original one stays beside it, and the music does not depend on either. A name goes with the content of the level: it is the
        /// same in the library, in a pack that is added again, and on the disc.
        /// </summary>
        public void Rename(List<KeyValuePair<Track, string>> change, Action<double> progress)
        {
            var given = new Dictionary<string, string>();
            foreach (var c in change)
            {
                c.Key.Title = c.Value;
                given[c.Key.Digest] = c.Value;
                main.Shelf.Choices.SetTitle(c.Key.Digest, c.Key.Original, c.Value);
            }
            // Written first: if the disk refuses, the entries say what they said before
            main.Shelf.Choices.Save();
            var entries = new HashSet<ShelfEntry>();
            foreach (ShelfEntry e in main.Shelf.Entries.ToArray())
                foreach (ShelfLevel l in e.Levels)
                {
                    string name;
                    if (!given.TryGetValue(l.Digest, out name) || l.Title == name) continue;
                    l.Title = name;
                    e.Touch();
                    entries.Add(e);
                }
            List<List<Track>> lists;
            lock (added) lists = added.Values.Concat(kept.Values).ToList();
            foreach (Track t in lists.SelectMany(x => x))
            {
                string name;
                if (t.Digest.Length > 0 && given.TryGetValue(t.Digest, out name)) t.Title = name;
            }
            if (main.Disc != null) foreach (var g in given) main.Disc.Rename(g.Key, g.Value);
            int n = 0;
            foreach (ShelfEntry e in entries)
            {
                Shelf.Save(e);
                progress((double)++n / entries.Count);
            }
            main.Log(change.Count == 1 ? new Message(Level.Good, Code.LevelRenamed, change[0].Key.Original, change[0].Value) : new Message(Level.Good, Code.LevelsRenamed, change.Count));
        }

        public void Shut()
        {
            Player.Choose(null);
            old.Dispose();
        }
    }
}
