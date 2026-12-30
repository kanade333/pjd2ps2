// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using PspSaveManager.Core;

namespace PspSaveManager.App
{
    public sealed class SaveRow
    {
        public SaveEntry Save { get; set; }
        public string Name { get; set; }
        public string Subtitle { get; set; }
        public string StatusText { get; set; }
        public string StatusIcon { get; set; }
        public Brush StatusBrush { get; set; }
        /// <summary>Read when the line is shown: there may be thousands of them.</summary>
        public Func<ImageSource> Picture;
        public ImageSource Icon { get { return Picture(); } }
        public string Spoken { get { return Name + ", " + StatusText; } }
        public override string ToString() { return Spoken; }
    }

    public sealed class ProgramRow
    {
        public string Name { get; set; }
        public string Game { get; set; }
    }

    public sealed class FileRow
    {
        public string Name { get; set; }
        public string Source { get; set; }
        public string Size { get; set; }
        public string State { get; set; }
        public Brush StateBrush { get; set; }
        public string Check { get; set; }
        public Brush CheckBrush { get; set; }
    }

    /// <summary>The program that shows this one as one of its pages.</summary>
    public sealed class Host
    {
        /// <summary>Where levels can be sent.</summary>
        public IDisc Disc;
        /// <summary>The library, when the other program reads it too.</summary>
        public Shelf Shelf;
        /// <summary>The work that kept the page from closing is over.</summary>
        public Action Close = () => { };
        /// <summary>The window that holds the page, for the windows of Windows.</summary>
        public Func<IntPtr> Handle = () => IntPtr.Zero;
        /// <summary>Its colours: the content of the THEME part of MainWindow.xaml, and others in place of those written elsewhere ("#111214", "#0B1214").</summary>
        public string Theme;
        public Dictionary<string, string> Colours = new Dictionary<string, string>();
    }

    /// <summary>The window, or the page of another program. It shows the library and starts the work of the core; it decides nothing about the saves.</summary>
    public sealed class MainWindow
    {
        const int NarrowBelow = 860, MaxConsoleLines = 3000;

        /// <summary>Holds the names and the resources. It is only shown when there is no other program around.</summary>
        public readonly Window Window;
        /// <summary>What is on the screen: the window itself, or what the other program shows.</summary>
        public readonly FrameworkElement Shell;
        readonly Host host;
        /// <summary>Reads and decrypts what is added at once, so that the levels show their names. Everything stays in memory.</summary>
        public bool Automatic = true;
        public readonly Library Library = new Library();
        public readonly Shelf Shelf;
        public readonly FilesView Files;
        public readonly ShelfView Entries;
        public readonly LevelsView Levels;
        readonly List<Message> history = new List<Message>();
        readonly List<Message> waiting = new List<Message>();
        readonly DispatcherTimer flush;
        readonly Dictionary<SaveEntry, ImageSource> icons = new Dictionary<SaveEntry, ImageSource>();
        double progress;
        bool filling, stopping, closing;
        string activity = "ready";
        // What has changed since each view was drawn
        readonly HashSet<string> stale = new HashSet<string>();

        // The windows of Windows; the tests put their own answers here
        public Func<string[]> AskFiles;
        public Func<string> AskFolder, AskTarget, AskWhere;
        public Func<string, bool> AskRemove;
        public Action<string> Recycle;

        /// <summary>The work in progress, or the last one.</summary>
        public Task Work = Task.FromResult(0);
        public bool Busy { get; private set; }

        readonly Button addFiles, addFolder, analyze, decrypt, export, clear, copyLog, copyKey;
        readonly ListBox saves;
        readonly TextBox key;
        readonly RichTextBox console;
        readonly ProgressBar bar;

        public IDisc Disc { get { return host == null ? null : host.Disc; } }
        public bool OnDisc(Track t) { return Disc != null && t.Digest.Length > 0 && Disc.Digests.Contains(t.Digest); }

        public T Get<T>(string name) where T : class { return (T)Window.FindName(name); }
        public TextBlock Label(string name) { return Get<TextBlock>(name); }
        public Brush Color(string name) { return (Brush)Window.FindResource(name); }

        string LanguageFile { get { return Path.Combine(Shelf.Root, "language.txt"); } }

        static Window LoadWindow(Host host)
        {
            string x;
            using (var s = new StreamReader(Assembly.GetExecutingAssembly().GetManifestResourceStream("MainWindow.xaml"))) x = s.ReadToEnd();
            if (host != null)
            {
                int from = x.IndexOf("<!--THEME-->", StringComparison.Ordinal), to = x.IndexOf("<!--/THEME-->", StringComparison.Ordinal);
                if (host.Theme != null) x = x.Substring(0, from) + host.Theme + x.Substring(to);
                foreach (var c in host.Colours) x = x.Replace(c.Key, c.Value);
            }
            return (Window)XamlReader.Parse(x);
        }

        public MainWindow(string[] paths = null, string shelf = null, Host host = null)
        {
            this.host = host;
            Shelf = host != null && host.Shelf != null ? host.Shelf : new Shelf(shelf ?? Shelf.DefaultRoot());
            // The other program has its own language
            try { Texts.InFrench = host == null && File.Exists(LanguageFile) && File.ReadAllText(LanguageFile).Trim() == "fr"; }
            catch (Exception e) { if (!Paths.IsDiskError(e)) throw; }
            Assembly a = Assembly.GetExecutingAssembly();
            Window = LoadWindow(host);
            Shell = Window;
            if (host != null)
            {
                var content = (FrameworkElement)Window.Content;
                Window.Content = null;
                Shell = new ContentControl { Resources = Window.Resources, Content = content, Background = Window.Background, Foreground = Window.Foreground, FontFamily = Window.FontFamily, FontSize = Window.FontSize, AllowDrop = true,
                    UseLayoutRounding = true, HorizontalContentAlignment = HorizontalAlignment.Stretch, VerticalContentAlignment = VerticalAlignment.Stretch, Focusable = false };
                foreach (string n in new[] { "Logo", "LanguageButton" }) Get<UIElement>(n).Visibility = Visibility.Collapsed;
            }
            using (Stream s = a.GetManifestResourceStream("icon.png"))
            {
                Get<Image>("Logo").Source = Picture(ReadAll(s), 0);
                Window.Icon = Get<Image>("Logo").Source;
            }
            addFiles = Get<Button>("AddFiles");
            addFolder = Get<Button>("AddFolder");
            analyze = Get<Button>("Analyze");
            decrypt = Get<Button>("Decrypt");
            export = Get<Button>("Export");
            clear = Get<Button>("Clear");
            copyLog = Get<Button>("CopyLog");
            copyKey = Get<Button>("CopyKey");
            saves = Get<ListBox>("Saves");
            key = Get<TextBox>("Key");
            console = Get<RichTextBox>("Console");
            bar = Get<ProgressBar>("Progress");

            AskFiles = () =>
            {
                var d = new Microsoft.Win32.OpenFileDialog { Multiselect = true, Title = Texts.Get("add.files"), Filter = Texts.Get("files.filter") + "|*.*" };
                return Ask(d) ? d.FileNames : null;
            };
            AskFolder = () => FolderPicker.Ask(Owner, Texts.Get("add.folder"));
            AskTarget = () =>
            {
                var d = new Microsoft.Win32.SaveFileDialog { Title = Texts.Get("export"), Filter = Texts.Get("zip.filter") + "|*.zip", DefaultExt = ".zip", FileName = zipName };
                return Ask(d) ? d.FileName : null;
            };

            AskWhere = () => FolderPicker.Ask(Owner, Texts.Get("extract.where"));
            AskRemove = name => Question(string.Format(Texts.Get("entry.remove.ask"), name));
            Recycle = p => Microsoft.VisualBasic.FileIO.FileSystem.DeleteDirectory(p, Microsoft.VisualBasic.FileIO.UIOption.OnlyErrorDialogs, Microsoft.VisualBasic.FileIO.RecycleOption.SendToRecycleBin);
            Files = new FilesView(this);
            Entries = new ShelfView(this);
            Levels = new LevelsView(this);
            if (Disc != null) Disc.Changed += () => Levels.DiscChanged();

            foreach (string t in new[] { "TabLevels", "TabSaves", "TabFiles", "TabShelf" }) Get<RadioButton>(t).Checked += (s, e) => ShowView();
            Get<Button>("LanguageButton").Click += (s, e) => SwitchLanguage();
            On("ExtractSelection", () => Extract(SelectedItems()));
            On("ExtractAudio", () => Extract(Item.Tree(Library.Sources, IsAudio)));
            On("ExtractCustom", () => Extract(Item.Tree(Library.Sources, f => f.IsCustom)));
            On("ExtractAll", () => Extract(Item.Tree(Library.Sources, f => true)));
            On("ExportAll", () => AskExport());
            On("Keep", () => Keep(Library.Sources.ToArray()));
            On("Stop", () => { stopping = true; Get<Button>("Stop").IsEnabled = false; });
            On("DecryptHere", () => Decrypt());
            On("EntryOpen", () => OpenEntry(Entries.Selected));
            On("EntryExtract", () => Extract(Shelf.ItemsOf(Entries.Selected)));
            On("EntryZip", () => ExportEntry(Entries.Selected));
            On("EntryCheck", () => { ShelfEntry x = Entries.Selected; Start("busy.check", () => Shelf.Check(x, Log, Advance)); });
            On("EntryFolder", () => ShelfView.OpenFolder(Entries.Selected.Folder));
            On("EntryRemove", () =>
            {
                ShelfEntry x = Entries.Selected;
                if (!AskRemove(x.Name)) return;
                Shelf.Remove(x, Recycle, Log);
                Entries.Refresh();
            });

            addFiles.Click += (s, e) => { string[] f = AskFiles(); if (f != null) Import(f); };
            addFolder.Click += (s, e) => { string f = AskFolder(); if (f != null) Import(new[] { f }); };
            analyze.Click += (s, e) => Analyze();
            decrypt.Click += (s, e) => Decrypt();
            export.Click += (s, e) => AskExport();
            clear.Click += (s, e) => Clear();
            copyLog.Click += (s, e) => Copy(LogText());
            copyKey.Click += (s, e) => Copy(Get<TextBox>("FoundKey").Text);
            saves.SelectionChanged += (s, e) => { if (!filling) ShowDetail(true); };
            key.TextChanged += (s, e) => Label("KeyHint").Visibility = key.Text.Length == 0 ? Visibility.Visible : Visibility.Collapsed;
            key.KeyDown += (s, e) => { if (e.Key == Key.Enter && analyze.IsEnabled) Analyze(); };
            Shell.PreviewKeyDown += (s, e) =>
            {
                if (e.Key != Key.O || (Keyboard.Modifiers & ModifierKeys.Control) == 0 || Busy) return;
                e.Handled = true;
                ((Keyboard.Modifiers & ModifierKeys.Shift) != 0 ? addFolder : addFiles).RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
            };
            // Text fields take drops for themselves: catch them on the way down
            Shell.PreviewDragEnter += Over;
            Shell.PreviewDragOver += Over;
            Shell.PreviewDragLeave += (s, e) => Highlight(false);
            Shell.PreviewDrop += (s, e) =>
            {
                Highlight(false);
                e.Handled = true;
                if (!Busy && e.Data.GetDataPresent(DataFormats.FileDrop)) Import((string[])e.Data.GetData(DataFormats.FileDrop));
            };
            Shell.SizeChanged += (s, e) => Arrange(e.NewSize.Width, e.NewSize.Height);
            Window.SourceInitialized += (s, e) => DarkTitleBar();
            Window.Loaded += (s, e) => { if (paths != null && paths.Length > 0) Import(paths); };
            Window.Closing += (s, e) => { if (!CanClose()) e.Cancel = true; };
            Window.Closed += (s, e) => Shut();
            Window.Dispatcher.UnhandledException += (s, e) =>
            {
                e.Handled = true;
                Log(new Message(Level.Error, Code.Unexpected, e.Exception.Message));
            };

            console.Document = new FlowDocument { PagePadding = new Thickness(0) };
            flush = new DispatcherTimer(TimeSpan.FromMilliseconds(50), DispatcherPriority.Background, (s, e) => Flush(), Window.Dispatcher);
            flush.Stop();
            WriteLabels();
            ShowView();
            Refresh();
            // Thousands of entries take some seconds to read
            if (Directory.Exists(Shelf.Root)) Start("busy.library", () => Shelf.Load(Log, Advance));
        }

        /// <summary>False while something is being done: it is told to stop, and the window closes by itself as soon as it has.</summary>
        public bool CanClose()
        {
            Entries.Keep();
            if (!Busy) return true;
            stopping = closing = true;
            RefreshActions();
            return false;
        }

        public void Shut()
        {
            Files.Player.Choose(null);
            Levels.Shut();
            Library.Dispose();
        }

        // ---- the windows of Windows

        IntPtr Owner { get { return host != null ? host.Handle() : new WindowInteropHelper(Window).Handle; } }

        public bool Ask(Microsoft.Win32.CommonDialog d) { return (host == null ? d.ShowDialog(Window) : d.ShowDialog()) == true; }

        bool Question(string text)
        {
            return (host == null ? MessageBox.Show(Window, text, Window.Title, MessageBoxButton.OKCancel, MessageBoxImage.Question, MessageBoxResult.Cancel)
                : MessageBox.Show(text, Window.Title, MessageBoxButton.OKCancel, MessageBoxImage.Question, MessageBoxResult.Cancel)) == MessageBoxResult.OK;
        }

        // ---- the work

        public Task Import(IEnumerable<string> paths)
        {
            string[] list = paths.ToArray();
            var before = new HashSet<ContentSource>(Library.Sources);
            return Start("busy.import", () =>
            {
                try { new Importer(Library, Log, x => Advance(x < 0 || !Automatic ? x : 0.7 * x)).Import(list); }
                // What was read before the user said stop stays, whole
                finally { if (Automatic) Open(); }
            }, () =>
            {
                List<ContentSource> news = Library.Sources.Where(s => !before.Contains(s)).ToList();
                if (Automatic && news.Any(s => Levels.Of(s).Count > 0))
                {
                    Levels.ShowShelf(false);
                    Go("TabLevels");
                }
                // Without a level nor a save, there is nothing to see there
                else if (Library.Saves.Count == 0 && Library.Sources.Count > 0 || Current == "TabShelf" || Current == "TabLevels") Go(Library.Saves.Count > 0 && Current == "TabLevels" ? "TabSaves" : "TabFiles");
            });
        }

        /// <summary>Decrypts, in memory, what can be, and finds the levels.</summary>
        void Open()
        {
            // It goes on after Stop: what was read is of no use without it
            new Analyzer(Library, Log, x => progress = 0.7 + 0.15 * x).RunOnNew();
            Decryptor.Run(Library, Log, x => progress = 0.85 + 0.05 * x, true);
            Levels.Build(x => progress = 0.9 + 0.1 * x);
            int levels = Levels.Added.Count();
            if (levels > 0) Log(new Message(Level.Good, Code.LevelsFound, levels, Levels.Added.Count(t => t.State == TrackState.Ready), Levels.Added.Count(t => t.State == TrackState.NeedsMusic)));
        }

        public Task Analyze()
        {
            string typed = key.Text;
            return Start("busy.analyze", () =>
            {
                Levels.ForgetAll();
                new Analyzer(Library, Log, Advance).Run(typed);
                Levels.Build();
            });
        }

        public Task Decrypt()
        {
            string typed = key.Text;
            return Start("busy.decrypt", () =>
            {
                if (Library.Saves.Any(s => !s.Analyzed)) new Analyzer(Library, Log).Run(typed);
                Decryptor.Run(Library, Log, Advance);
                Levels.ForgetAll();
                Levels.Build();
            });
        }

        /// <param name="only">Null for everything that was added.</param>
        public Task Export(string target, ContentSource[] only = null)
        {
            return Start("busy.export", () =>
            {
                ZipExporter.Export(Library, only ?? Library.Sources.ToArray(), Levels.Of, target, Log, Advance);
                Originals.Check(Library, Log);
            });
        }

        // ---- extraction and library

        /// <summary>The work of a button, with its expected failures written in the console.</summary>
        public void On(string button, Action work)
        {
            Get<Button>(button).Click += (s, e) =>
            {
                try { work(); }
                catch (SaveException x) { Log(new Message(Level.Error, x.Code, x.Args)); }
                catch (Exception x)
                {
                    if (!Paths.IsDiskError(x) && !(x is OperationCanceledException || x is System.ComponentModel.Win32Exception)) throw;
                    Log(new Message(Level.Error, Code.Unexpected, x.Message));
                }
            };
        }

        static bool IsAudio(ContentFile f) { return f.Identity.Category == Category.Audio || f.Identity.Category == Category.Music; }

        /// <summary>A file by itself, or a folder with what is shown in it, under its own name.</summary>
        List<Item> SelectedItems()
        {
            Node n = Files.Selected;
            if (n == null) return new List<Item>();
            return n.Files.Select(f => new Item(f, n.File != null ? f.Name : Paths.Clean(n.Name) + "/" + f.Path.Substring(n.Folder.Length))).ToList();
        }

        public Task Extract(List<Item> items)
        {
            if (items.Count == 0) throw new SaveException(Code.ExtractNothing);
            string folder = AskWhere();
            return folder == null ? Work : Start("busy.extract", () => Extractor.Extract(Library, items, folder, Log, Advance));
        }

        /// <summary>Copies packs into the library, several at a time. One that fails does not stop the others.</summary>
        public Task Keep(ContentSource[] some)
        {
            // A game program added by itself has nothing to keep
            ContentSource[] sources = some.Where(s => s.Files.Any(f => !f.IsProgram)).ToArray();
            if (sources.Length == 0) throw new SaveException(Code.ExtractNothing);
            ShelfEntry last = null;
            bool quiet = sources.Length > Importer.Many;
            Action<Message> log = m => { if (!quiet || m.Level == Level.Warning || m.Level == Level.Error) Log(m); };
            int done = 0, failed = 0;
            return Start("busy.keep", () =>
            {
                try
                {
                    Parallel.ForEach(sources, new ParallelOptions { MaxDegreeOfParallelism = Math.Max(1, Math.Min(6, Environment.ProcessorCount / 2)) }, s =>
                    {
                        try { last = Shelf.Add(s, Levels.Of(s), log, x => Advance(sources.Length == 1 ? x : -1)); }
                        catch (SaveException e)
                        {
                            System.Threading.Interlocked.Increment(ref failed);
                            Log(new Message(Level.Error, e.Code, e.Args));
                        }
                        Advance((double)System.Threading.Interlocked.Increment(ref done) / sources.Length);
                    });
                }
                catch (AggregateException e)
                {
                    foreach (Exception x in e.Flatten().InnerExceptions) if (x is OperationCanceledException) throw new OperationCanceledException();
                    throw e.Flatten().InnerExceptions[0];
                }
                finally { if (quiet) Log(new Message(failed == 0 ? Level.Good : Level.Warning, Code.ShelfAddedMany, done - failed, sources.Length)); }
            }, () =>
            {
                if (last == null) return;
                Go("TabShelf");
                Entries.Select(last);
            });
        }

        void OpenEntry(ShelfEntry e)
        {
            Start("busy.import", () =>
            {
                new Importer(Library, Log, Advance).Import(new[] { e.Version == 1 ? e.FilesFolder : e.Folder }, e.Name);
                if (Automatic) Open();
            }, () => Go("TabFiles"));
        }

        string zipName;

        /// <summary>One ZIP with some of what was added, or with some entries of the library.</summary>
        public void AskExport(ContentSource[] some = null, ShelfEntry[] entries = null)
        {
            if (entries == null) some = some ?? Library.Sources.ToArray();
            string only = entries != null ? entries.Length == 1 ? entries[0].Name : null : some.Length == 1 ? some[0].Name : null;
            zipName = only != null ? Paths.Clean(only) + ".zip" : Texts.Get("zip.name");
            string f = AskTarget();
            if (f == null) return;
            if (entries == null) Export(f, some);
            else Start("busy.export", () => ZipExporter.Export(Shelf, entries, f, Log, Advance));
        }

        void ExportEntry(ShelfEntry e) { AskExport(null, new[] { e }); }

        // ---- the three views

        public string Current { get { return new[] { "TabSaves", "TabFiles", "TabShelf" }.FirstOrDefault(t => Get<RadioButton>(t).IsChecked == true) ?? "TabLevels"; } }

        public void Go(string tab) { Get<RadioButton>(tab).IsChecked = true; }

        void ShowView()
        {
            string v = Current;
            Get<UIElement>("Body").Visibility = Get<UIElement>("ActionBar").Visibility = v == "TabSaves" ? Visibility.Visible : Visibility.Collapsed;
            Get<UIElement>("FilesView").Visibility = v == "TabFiles" ? Visibility.Visible : Visibility.Collapsed;
            Get<UIElement>("ShelfView").Visibility = v == "TabShelf" ? Visibility.Visible : Visibility.Collapsed;
            Get<UIElement>("LevelsView").Visibility = v == "TabLevels" ? Visibility.Visible : Visibility.Collapsed;
            if (v != "TabLevels") Levels.Player.Pause();
            if (v != "TabFiles") Files.Player.Pause();
            Draw();
            RefreshActions();
            Arrange(Shell.ActualWidth, Shell.ActualHeight);
            // The console has another height now
            Window.Dispatcher.BeginInvoke(DispatcherPriority.Background, new Action(console.ScrollToEnd));
        }

        void SwitchLanguage()
        {
            Texts.InFrench = !Texts.InFrench;
            console.Document.Blocks.Clear();
            foreach (Message m in history.Skip(Math.Max(0, history.Count - MaxConsoleLines))) Print(m);
            console.ScrollToEnd();
            WriteLabels();
            Refresh();
            try
            {
                Directory.CreateDirectory(Shelf.Root);
                File.WriteAllText(LanguageFile, Texts.InFrench ? "fr" : "en");
            }
            catch (Exception e)
            {
                if (!Paths.IsDiskError(e)) throw;
                Log(new Message(Level.Warning, Code.Unexpected, e.Message));
            }
        }

        void Clear()
        {
            Files.Player.Choose(null);
            Levels.Player.Choose(null);
            Levels.ForgetAll();
            Library.Clear();
            icons.Clear();
            history.Clear();
            console.Document.Blocks.Clear();
            progress = 0;
            Log(new Message(Level.Info, Code.Cleared));
            Refresh();
        }

        /// <param name="then">What to show afterwards; it runs in the window, before it is refreshed.</param>
        public Task Start(string what, Action work, Action then = null)
        {
            if (Busy) return Work;
            Busy = true;
            stopping = false;
            progress = 0;
            activity = what;
            RefreshActions();
            return Work = Run(work, then);
        }

        async Task Run(Action work, Action then)
        {
            flush.Start();
            try
            {
                await Task.Run(work);
                progress = 1;
            }
            catch (SaveException e) { Log(new Message(Level.Error, e.Code, e.Args)); }
            catch (OperationCanceledException) { Log(new Message(Level.Warning, Code.Cancelled)); }
            catch (Exception e) { Log(new Message(Level.Error, Code.Unexpected, e.Message)); }
            finally
            {
                flush.Stop();
                Busy = false;
                activity = "ready";
                Flush();
                if (!closing)
                {
                    Refresh();
                    if (then != null) then();
                }
                else if (host != null) host.Close();
                else Window.Close();
            }
        }

        // Called from the thread that works
        public void Log(Message m)
        {
            lock (waiting) waiting.Add(m);
            if (!Busy) Window.Dispatcher.BeginInvoke(new Action(Flush));
        }

        /// <summary>Called from the thread that works, as often as possible: this is where it stops when the user asks for it. Below 0: no news.</summary>
        public void Advance(double x)
        {
            if (stopping) throw new OperationCanceledException();
            if (x >= 0) progress = x;
        }

        void Flush()
        {
            Message[] news;
            lock (waiting)
            {
                news = waiting.ToArray();
                waiting.Clear();
            }
            history.AddRange(news);
            foreach (Message m in news.Skip(Math.Max(0, news.Length - MaxConsoleLines))) Print(m);
            while (console.Document.Blocks.Count > MaxConsoleLines) console.Document.Blocks.Remove(console.Document.Blocks.FirstBlock);
            if (news.Length > 0) console.ScrollToEnd();
            bar.Value = progress;
        }

        // ---- the console

        void Print(Message m)
        {
            // A hanging indent: a long line stays under its own text
            var p = new Paragraph { Margin = new Thickness(76, 0, 0, 2), TextIndent = -70 };
            p.Inlines.Add(new Run(m.Time.ToString("HH:mm:ss") + "  ") { Foreground = Color("Muted") });
            p.Inlines.Add(new Run(Texts.Say(m)) { Foreground = m.Level == Level.Info ? (Brush)console.Foreground : Color(m.Level == Level.Good ? "Good" : m.Level == Level.Warning ? "Warn" : "Bad") });
            console.Document.Blocks.Add(p);
        }

        public string LogText() { return string.Join(Environment.NewLine, history.Select(m => m.Time.ToString("HH:mm:ss") + "  " + Texts.Say(m))); }

        void Copy(string text)
        {
            // Another program may be holding the clipboard
            try { Clipboard.SetText(text); }
            catch (ExternalException e) { Log(new Message(Level.Warning, Code.Unexpected, e.Message)); }
        }

        // ---- what the window shows

        void WriteLabels()
        {
            Window.Language = XmlLanguage.GetLanguage(Texts.Culture.IetfLanguageTag);
            foreach (var t in new Dictionary<string, string> {
                { "DropTitle", "drop" }, { "DropHint", "drop.hint" }, { "AddFilesText", "add.files" }, { "AddFolderText", "add.folder" }, { "KeyHint", "key.hint" },
                { "AnalyzeText", "analyze" }, { "DecryptText", "decrypt" }, { "ExportText", "export" }, { "ClearText", "clear" }, { "ConsoleTitle", "console" },
                { "CopyLogText", "copy.log" }, { "ProgramsTitle", "programs" }, { "EmptyTitle", "empty.title" }, { "EmptyText", "empty.text" }, { "ColFile", "col.file" },
                { "ColSize", "col.size" }, { "ColState", "col.state" }, { "ColCheck", "col.check" }, { "FoundKeyLabel", "found.key" },
                { "ExtractCaption", "extract" }, { "PreviewEmpty", "preview.empty" }, { "SearchHint", "search.hint" }, { "StopText", "stop" }, { "LevelSearchHint", "level.search" },
                { "ColLevel", "col.level" }, { "ColMusic", "col.music" }, { "ColLength", "col.length" }, { "ColNotes", "col.notes" }, { "RenameHelp", "names.help" }, { "FindLabel", "names.find" }, { "WithLabel", "names.with" },
                { "EdgeLabel", "names.edge" }, { "ColNow", "col.now" }, { "ColNew", "col.new" }, { "ColDoubt", "col.doubt" } })
                Label(t.Key).Text = Texts.Get(t.Value);
            foreach (var t in new Dictionary<string, string> {
                { "ExtractSelection", "extract.selection" }, { "ExtractAudio", "extract.audio" }, { "ExtractCustom", "extract.custom" }, { "ExtractAll", "extract.all" }, { "ExportAll", "export" }, { "Keep", "keep" },
                { "LevelFiles", "add.files" }, { "LevelFolder", "add.folder" }, { "ToDisc", "disc.add" }, { "Rename", "rename" }, { "KeepLevels", "keep" }, { "ExportLevels", "export" }, { "TakeOff", "takeoff" }, { "ChooseMusic", "music.choose" },
                { "BrowseMusic", "music.browse" }, { "FindMusic", "music.find" }, { "NameRomaji", "names.romaji" }, { "NameCapitals", "names.capitals" }, { "NameOriginal", "names.original" }, { "NameUndo", "names.undo" },
                { "NameReplace", "names.replace" }, { "NameAddStart", "names.addstart" }, { "NameAddEnd", "names.addend" }, { "NameCutStart", "names.cutstart" }, { "NameCutEnd", "names.cutend" }, { "NameSave", "names.save" }, { "NameCancel", "names.cancel" },
                { "DecryptHere", "decrypt" }, { "EntryOpen", "entry.open" }, { "EntryExtract", "entry.extract" }, { "EntryZip", "entry.zip" }, { "EntryCheck", "entry.check" }, { "EntryFolder", "entry.folder" }, { "EntryRemove", "entry.remove" } })
            {
                Label(t.Key + "Text").Text = Texts.Get(t.Value);
                AutomationProperties.SetName(Get<Button>(t.Key), (t.Value.StartsWith("extract.") ? Texts.Get("extract") + " " : "") + Texts.Get(t.Value));
            }
            foreach (var t in new Dictionary<string, string> { { "ToDisc", "disc.help" }, { "NameRomaji", "names.romaji.help" }, { "KeepLevels", "keep.help" }, { "ExtractAudio", "extract.audio.help" }, { "ExtractCustom", "extract.custom.help" }, { "ExtractAll", "extract.all.help" }, { "Keep", "keep.help" }, { "LanguageButton", "language" } })
                Get<Button>(t.Key).ToolTip = Texts.Get(t.Value);
            Get<RadioButton>("TabLevels").Content = Texts.Get("tab.levels");
            Get<RadioButton>("TabSaves").Content = Texts.Get("tab.saves");
            Get<RadioButton>("TabShelf").Content = Texts.Get("tab.shelf");
            Get<Button>("LanguageButton").Content = Texts.InFrench ? "EN" : "FR";
            AutomationProperties.SetName(Get<Button>("LanguageButton"), Texts.Get("language"));
            Get<Label>("CollectionsLabel").Content = Texts.Get("collections");
            Get<Label>("NotesLabel").Content = Texts.Get("notes");
            foreach (var t in new Dictionary<string, string> { { "Tree", "tree" }, { "PreviewText", "preview" }, { "Position", "position" }, { "Volume", "volume" }, { "Search", "search" }, { "Entries", "tab.shelf" } })
                AutomationProperties.SetName(Get<UIElement>(t.Key), Texts.Get(t.Value));
            Get<Label>("KeyLabel").Content = Texts.Get("key");
            key.ToolTip = Texts.Get("key.help");
            clear.ToolTip = Texts.Get("clear.help");
            copyKey.ToolTip = Texts.Get("copy.key");
            addFiles.ToolTip = "Ctrl+O";
            addFolder.ToolTip = "Ctrl+Shift+O";
            // For screen readers
            foreach (var n in new Dictionary<UIElement, string> { { addFiles, "add.files" }, { addFolder, "add.folder" }, { analyze, "analyze" }, { decrypt, "decrypt" }, { export, "export" },
                { clear, "clear" }, { copyLog, "copy.log" }, { copyKey, "copy.key" }, { key, "key" }, { saves, "saves" }, { console, "console" } })
                AutomationProperties.SetName(n.Key, Texts.Get(n.Value));
        }

        /// <summary>Something has changed: the view on the screen is drawn again now, the others when they are shown.</summary>
        public void Refresh()
        {
            foreach (string v in new[] { "TabLevels", "TabSaves", "TabFiles", "TabShelf" }) stale.Add(v);
            int files = Library.Sources.Sum(s => s.Files.Count);
            Get<RadioButton>("TabFiles").Content = Texts.Get("tab.files") + (files > 0 ? " (" + files + ")" : "");
            Draw();
            RefreshActions();
        }

        void Draw()
        {
            if (!stale.Remove(Current)) return;
            if (Current == "TabLevels") Levels.Refresh();
            else if (Current == "TabFiles") Files.Refresh();
            else if (Current == "TabShelf") Entries.Refresh();
            else RefreshSaves();
        }

        void RefreshSaves()
        {
            SaveEntry selected = saves.SelectedItem == null ? null : ((SaveRow)saves.SelectedItem).Save;
            filling = true;
            saves.ItemsSource = Library.Saves.Select(Row).ToList();
            // The same save after a re-import is another object, with the same folder
            int i = selected == null ? -1 : Library.Saves.FindIndex(s => string.Equals(s.Folder, selected.Folder, StringComparison.OrdinalIgnoreCase));
            saves.SelectedIndex = i >= 0 ? i : Library.Saves.Count > 0 ? 0 : -1;
            filling = false;
            Label("SavesTitle").Text = Texts.Get("saves") + (Library.Saves.Count > 0 ? " (" + Library.Saves.Count + ")" : "");
            Get<ItemsControl>("Programs").ItemsSource = Library.Programs.Select(p => new ProgramRow { Name = p.Name, Game = p.GameId }).ToList();
            Get<FrameworkElement>("ProgramsPanel").Visibility = Library.Programs.Count > 0 ? Visibility.Visible : Visibility.Collapsed;
            // Once the user knows how it works, the list needs the room more
            Get<FrameworkElement>("DropIntro").Visibility = Library.IsEmpty ? Visibility.Visible : Visibility.Collapsed;
            ShowDetail(selected == null);
        }

        public void RefreshActions()
        {
            bool any = Library.Saves.Count > 0, content = Library.Sources.Count > 0 && !Busy, entry = Entries.Selected != null && !Busy;
            foreach (string b in new[] { "ExtractAll", "ExtractCustom", "ExportAll", "Keep" }) Get<Button>(b).IsEnabled = content;
            Get<Button>("ExtractAudio").IsEnabled = content && Library.Sources.Any(s => s.Files.Any(IsAudio));
            Get<Button>("ExtractSelection").IsEnabled = content && Files.Selected != null;
            foreach (string b in new[] { "EntryOpen", "EntryExtract", "EntryZip", "EntryCheck", "EntryFolder", "EntryRemove", "LanguageButton", "DecryptHere" })
                Get<Button>(b).IsEnabled = b == "LanguageButton" || b == "DecryptHere" ? !Busy : entry;
            addFiles.IsEnabled = addFolder.IsEnabled = !Busy;
            analyze.IsEnabled = decrypt.IsEnabled = any && !Busy;
            export.IsEnabled = content;
            clear.IsEnabled = !Library.IsEmpty && !Busy;
            Button next = !any ? null : Library.Saves.Any(s => !s.Analyzed) ? analyze
                : Library.Saves.Any(s => s.Files.Any(f => f.CanDecrypt && f.Decrypted == null)) ? decrypt : export;
            foreach (Button b in new[] { analyze, decrypt, export }) b.Style = (Style)Window.FindResource(b == next ? (object)"Next" : typeof(Button));
            Label("Activity").Text = Texts.Get(activity);
            bar.Value = progress;
            bar.Visibility = Busy ? Visibility.Visible : Visibility.Hidden;
            Get<Button>("Stop").Visibility = Busy ? Visibility.Visible : Visibility.Collapsed;
            Get<Button>("Stop").IsEnabled = Busy && !stopping;
            Levels.RefreshActions();
        }

        SaveRow Row(SaveEntry s)
        {
            return new SaveRow {
                Save = s, Name = s.Name, Picture = () => IconOf(s), Subtitle = s.Sfo == null ? s.Folder : OneLine(s.Sfo.Title),
                StatusText = Texts.Get("status." + s.Status), StatusIcon = Glyph(s.Status), StatusBrush = Tint(s.Status) };
        }

        ImageSource IconOf(SaveEntry s)
        {
            ImageSource icon;
            if (icons.TryGetValue(s, out icon)) return icon;
            SaveFile f = s.Find("ICON0.PNG");
            if (icons.Count > 500) icons.Clear();
            try { return icons[s] = f == null ? null : Picture(f.Data, 144); }
            // The file is gone since it was added
            catch (Exception e)
            {
                if (!Paths.IsDiskError(e)) throw;
                return null;
            }
        }

        static string OneLine(string s) { return string.Join(" ", s.Split(new[] { '\r', '\n', ' ' }, StringSplitOptions.RemoveEmptyEntries)); }

        Brush Tint(SaveStatus s)
        {
            switch (s)
            {
                case SaveStatus.New: return Color("Muted");
                case SaveStatus.Ready: return Color("Lamp");
                case SaveStatus.Readable: case SaveStatus.Decrypted: return Color("Good");
                case SaveStatus.NeedsKey: case SaveStatus.Partial: return Color("Warn");
                default: return Color("Bad");
            }
        }

        static string Glyph(SaveStatus s)
        {
            switch (s)
            {
                case SaveStatus.New: return "\uE9CE";                                    // question mark
                case SaveStatus.Ready: return "\uE72E";                                  // closed lock
                case SaveStatus.Decrypted: return "\uE785";                              // open lock
                case SaveStatus.Readable: return "\uE73E";                               // check mark
                case SaveStatus.NeedsKey: return "\uE8D7";                               // key
                case SaveStatus.Partial: return "\uE7BA";                                // warning
                default: return "\uEA39";                                                // error
            }
        }

        void ShowDetail(bool animate)
        {
            var row = (SaveRow)saves.SelectedItem;
            Get<FrameworkElement>("Empty").Visibility = row == null ? Visibility.Visible : Visibility.Collapsed;
            var detail = Get<ScrollViewer>("Detail");
            detail.Visibility = Get<FrameworkElement>("BackdropPanel").Visibility = row == null ? Visibility.Collapsed : Visibility.Visible;
            if (row == null) return;
            SaveEntry s = row.Save;
            SaveFile back = s.Find("PIC1.PNG");
            Get<ImageBrush>("Backdrop").ImageSource = back == null ? null : Picture(back.Data, 480);
            Get<Image>("SaveIcon").Source = row.Icon;
            Get<FrameworkElement>("IconFrame").Visibility = row.Icon == null ? Visibility.Collapsed : Visibility.Visible;
            Label("GameTitle").Text = s.Sfo != null && s.Sfo.Title.Length > 0 ? OneLine(s.Sfo.Title) : s.Name;
            Put("SaveTitle", s.Sfo == null ? "" : OneLine(s.Sfo.SaveTitle));
            Put("SaveDetail", s.Sfo == null ? "" : s.Sfo.Detail);
            Label("SaveFolder").Text = s.Folder;
            Label("SaveFolder").ToolTip = s.Folder;
            Label("StatusIcon").Text = row.StatusIcon;
            Label("StatusIcon").Foreground = Label("StatusTitle").Foreground = row.StatusBrush;
            Label("StatusTitle").Text = row.StatusText;
            Label("StatusText").Text = Texts.Get("explain." + s.Status);

            KeyProof k = s.Files.Where(f => f.Key != null).Select(f => f.Key).FirstOrDefault();
            Get<FrameworkElement>("KeyPanel").Visibility = k == null ? Visibility.Collapsed : Visibility.Visible;
            if (k != null)
            {
                Get<TextBox>("FoundKey").Text = Bytes.Hex(k.Key);
                string origin = Texts.Origin(k);
                Label("KeyOrigin").Text = char.ToUpper(origin[0], Texts.Culture) + origin.Substring(1);
            }
            Get<ItemsControl>("Files").ItemsSource = s.Files.OrderBy(f => f.State == FileState.Companion).Select(Row)
                .Concat(s.Missing.Select(m => new FileRow { Name = m, State = Texts.Get("state.Missing"), StateBrush = Color("Bad"), Check = "–", CheckBrush = Color("Muted") })).ToList();
            if (animate && SystemParameters.ClientAreaAnimation)
                detail.BeginAnimation(UIElement.OpacityProperty, new DoubleAnimation(0.3, 1, TimeSpan.FromMilliseconds(160)));
        }

        public void Put(string name, string text)
        {
            Label(name).Text = text;
            Label(name).Visibility = text.Length == 0 ? Visibility.Collapsed : Visibility.Visible;
        }

        FileRow Row(SaveFile f)
        {
            bool bad = f.State == FileState.TooShort || f.State == FileState.Unknown;
            Integrity c = f.Integrity;
            return new FileRow {
                Name = f.Name, Source = f.Source, Size = Texts.Size(f.Size),
                State = Texts.Get("state." + (f.Decrypted != null ? "Decrypted" : f.State.ToString())),
                StateBrush = Color(f.Decrypted != null ? "Good" : bad ? "Warn" : f.State == FileState.Encrypted ? "Lamp" : f.State == FileState.AlreadyDecrypted ? "Text" : "Muted"),
                Check = f.State == FileState.Companion && c == Integrity.NotChecked ? "–" : Texts.Get("check." + c),
                CheckBrush = Color(c == Integrity.Verified ? "Good" : c == Integrity.Failed ? "Bad" : c == Integrity.NeedsKey || c == Integrity.ReadableOnly ? "Warn" : "Muted") };
        }

        /// <summary>The picture, or null if the file is not one.</summary>
        public static ImageSource Picture(byte[] data, int width)
        {
            try
            {
                var b = new BitmapImage();
                b.BeginInit();
                b.CacheOption = BitmapCacheOption.OnLoad;
                if (width > 0) b.DecodePixelWidth = width;
                b.StreamSource = new MemoryStream(data);
                b.EndInit();
                b.Freeze();
                return b;
            }
            catch (Exception e)
            {
                // The decoders of Windows have many ways to refuse a damaged picture
                if (e is OutOfMemoryException) throw;
                return null;
            }
        }

        static byte[] ReadAll(Stream s)
        {
            using (var m = new MemoryStream())
            {
                s.CopyTo(m);
                return m.ToArray();
            }
        }

        // ---- window

        void Over(object sender, DragEventArgs e)
        {
            bool files = !Busy && e.Data.GetDataPresent(DataFormats.FileDrop);
            e.Effects = files ? DragDropEffects.Copy : DragDropEffects.None;
            e.Handled = true;
            Highlight(files);
        }

        void Highlight(bool on)
        {
            var r = Get<System.Windows.Shapes.Rectangle>("DropBorder");
            r.Stroke = Color(on ? "Lamp" : "FieldEdge");
            r.Fill = Color(on ? "DropOver" : "DropFace");
        }

        /// <summary>One column instead of two when the window is narrow, and a shorter console when it is low.</summary>
        void Arrange(double width, double height)
        {
            bool narrow = width < NarrowBelow;
            GridLength star = new GridLength(1, GridUnitType.Star), none = new GridLength(0);
            foreach (string[] n in new[] {
                new[] { "LeftColumn", "GapColumn", "RightColumn", "TopRow", "BottomRow", "RightPanel" },
                new[] { "TreeColumn", "TreeGap", "PreviewColumn", "TreeRow", "PreviewRow", "PreviewPanel" },
                new[] { "ShelfColumn", "ShelfGap", "EntryColumn", "ShelfRowSize", "EntryRow", "EntryPanel" },
                new[] { "LevelsColumn", "LevelsGap", "LevelColumn", "LevelsRow", "LevelRowSize", "LevelPanel" } })
            {
                Get<ColumnDefinition>(n[0]).Width = narrow ? star : new GridLength(340);
                Get<ColumnDefinition>(n[1]).Width = new GridLength(narrow ? 0 : 12);
                Get<ColumnDefinition>(n[2]).Width = narrow ? none : star;
                // The list of levels needs the room more than the detail
                if (n[0] == "LevelsColumn" && !narrow)
                {
                    Get<ColumnDefinition>(n[0]).Width = star;
                    Get<ColumnDefinition>(n[2]).Width = new GridLength(Math.Min(420, width * 0.38));
                }
                Get<RowDefinition>(n[3]).Height = narrow && n[3] == "TopRow" ? GridLength.Auto : narrow ? new GridLength(0.7, GridUnitType.Star) : star;
                Get<RowDefinition>(n[4]).Height = narrow ? star : none;
                var right = Get<FrameworkElement>(n[5]);
                Grid.SetColumn(right, narrow ? 0 : 2);
                Grid.SetRow(right, narrow ? 1 : 0);
                right.Margin = new Thickness(0, narrow ? 12 : 0, 0, 0);
            }
            // What is known about a file goes under the preview when there is no room beside it
            bool under = width < 1020;
            Get<ColumnDefinition>("InfoColumn").Width = under ? none : new GridLength(270);
            Get<RowDefinition>("InfoRow").Height = under ? new GridLength(0.6, GridUnitType.Star) : none;
            var info = Get<FrameworkElement>("InfoPanel");
            Grid.SetColumn(info, under ? 0 : 1);
            Grid.SetRow(info, under ? 2 : 1);
            info.Margin = new Thickness(under ? 14 : 4, 0, 4, 10);
            Label("AppTitle").Visibility = width < 700 ? Visibility.Collapsed : Visibility.Visible;
            saves.MaxHeight = narrow ? Math.Max(76, height * 0.16) : double.PositiveInfinity;
            DockPanel.SetDock(Get<FrameworkElement>("Actions"), width < 1000 ? Dock.Bottom : Dock.Right);
            Get<FrameworkElement>("Actions").Margin = new Thickness(0, width < 1000 ? 10 : 0, 0, 0);
            Get<FrameworkElement>("KeyInput").Margin = new Thickness(0, 0, width < 1000 ? 0 : 16, 0);
            Get<RowDefinition>("ConsoleRow").Height = new GridLength(Current == "TabLevels" ? (height < 620 ? 74 : 92) : height < 700 || narrow || Current != "TabSaves" ? 104 : 168);
        }

        [DllImport("dwmapi.dll")]
        static extern int DwmSetWindowAttribute(IntPtr window, int attribute, ref int value, int size);

        void DarkTitleBar()
        {
            IntPtr h = new WindowInteropHelper(Window).Handle;
            int dark = 1, ground = 0x141211;          // blue, green, red
            DwmSetWindowAttribute(h, 20, ref dark, 4);
            DwmSetWindowAttribute(h, 35, ref ground, 4);        // Windows 11 only, ignored elsewhere
        }
    }
}
