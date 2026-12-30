// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Xml;
using System.Xml.Linq;

namespace PspSaveManager.Core
{
    public sealed class ShelfFile
    {
        /// <summary>Path inside the entry, starting with files/ or decrypted/.</summary>
        public string Path = "", Sha256 = "", Format = "";
        public long Size;
        public Category Category;
        public bool Corrupt;
        /// <summary>Of the sound of an MP3, without its tags.</summary>
        public string Sound = "";
        public readonly List<KeyValuePair<string, string>> Details = new List<KeyValuePair<string, string>>();

        public bool Derived { get { return Path.StartsWith(Shelf.Decrypted, StringComparison.Ordinal); } }
    }

    /// <summary>A level of an entry: its names, and its music.</summary>
    public sealed class ShelfLevel
    {
        /// <summary>Paths in the entry: its folder, and its sound file, empty as long as nobody has said which one it is.</summary>
        public string Folder = "", Music = "";
        /// <summary>The name the user gave it, and the one it has. The second one never changes.</summary>
        public string Title = "", Original = "";
        public string EditName = "", Digest = "", Sound = "";
        public double Seconds;
        public int Notes;
        /// <summary>The user chose this music: nothing else changes it.</summary>
        public bool Chosen;
    }

    /// <summary>A file of the pack as it was added. It is not kept itself, only what tells it from another.</summary>
    public sealed class ShelfOrigin
    {
        public string Path = "", Sha256 = "";
        public long Size;
        public bool Kept;
    }

    /// <summary>One thing kept in the Custom Content Library.</summary>
    public sealed class ShelfEntry
    {
        /// <summary>Its folder on the disk.</summary>
        public string Folder;
        public string Name = "", Source = "", Notes = "";
        public DateTime Imported;
        public List<string> Games = new List<string>(), Collections = new List<string>();
        public readonly List<ShelfFile> Files = new List<ShelfFile>();
        public readonly List<Credit> Credits = new List<Credit>();
        /// <summary>1: everything as it was added, and what was decrypted from it (up to 0.2.2). 2: only what is worth keeping, with its levels.</summary>
        public int Version = 2;
        public readonly List<ShelfLevel> Levels = new List<ShelfLevel>();
        public readonly List<ShelfOrigin> Origins = new List<ShelfOrigin>();
        string plain;

        /// <summary>To call after a change to its names or notes.</summary>
        public void Touch() { plain = null; }

        public long Size { get { return Files.Sum(f => f.Size); } }
        public string FilesFolder { get { return Path.Combine(Folder, "files"); } }

        /// <summary>The same for two entries that hold exactly the same files.</summary>
        public string Fingerprint
        {
            get
            {
                return Shelf.FingerprintOf(Version == 1 ? Files.Where(f => !f.Derived).Select(f => f.Path + "|" + f.Sha256) : Origins.Select(o => Shelf.Originals + Paths.CleanPath(o.Path) + "|" + o.Sha256));
            }
        }

        /// <summary>Every word must be somewhere: names, titles, authors, notes, collections, formats, SHA-256.</summary>
        public bool Matches(string search)
        {
            if (plain == null)
                plain = Plain(string.Join("\n", new[] { Name, Source, Notes }.Concat(Games).Concat(Collections).Concat(Credits.Select(c => c.Value)).Concat(Levels.SelectMany(l => new[] { l.Title, l.Original, l.EditName }))
                    .Concat(Files.SelectMany(f => new[] { f.Path, f.Format, f.Sha256 }.Concat(f.Details.Select(d => d.Value)))).Concat(Origins.SelectMany(o => new[] { o.Path, o.Sha256 }))));
            return Plain(search).Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries).All(plain.Contains);
        }

        static string Plain(string t) { return t.Normalize(NormalizationForm.FormKC).ToLowerInvariant(); }
    }

    /// <summary>
    /// The Custom Content Library: a folder of the user, with one folder per entry.
    ///   [entry]/[save]/...      the readable files of each save, with PARAM.SFO and its pictures
    ///   [entry]/[title].mp3     the music of the levels
    ///   [entry]/readme.txt      the texts that came with them
    ///   [entry]/entry.xml       names, music, notes, collections, and where it comes from: the pack and the SHA-256 of each of its files
    ///   choices.xml             the names and the music that the user chose (see Choices)
    /// Up to version 0.2.2 an entry held everything (files/ and decrypted/): those stay as they are. Everything stays readable without this program.
    /// </summary>
    public sealed class Shelf
    {
        public const string Originals = "files/", Decrypted = "decrypted/";
        const string Manifest = "entry.xml";

        public readonly string Root;
        public readonly List<ShelfEntry> Entries = new List<ShelfEntry>();

        public readonly Choices Choices;
        /// <summary>By their fingerprint and by the content of their levels: with thousands of entries, looking through them takes too long.</summary>
        readonly Dictionary<string, ShelfEntry> prints = new Dictionary<string, ShelfEntry>(StringComparer.Ordinal);

        /// <summary>Next to the program if that folder is there (on a USB stick, for example), in the user's documents otherwise.</summary>
        public static string DefaultRoot()
        {
            const string Name = "PSP Custom Content Library";
            string near = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, Name);
            return Directory.Exists(near) ? near : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), Name);
        }

        public Shelf(string root)
        {
            Root = root;
            Choices = new Choices(root);
        }

        public void Load(Action<Message> log, Action<double> progress = null)
        {
            Entries.Clear();
            prints.Clear();
            Choices.Load(log);
            if (!Directory.Exists(Root)) return;
            string[] all = Directory.GetDirectories(Root);
            int n = 0;
            foreach (string d in all)
            {
                if (progress != null) progress((double)n++ / all.Length);
                if (!File.Exists(Path.Combine(d, Manifest))) continue;
                try { Entries.Add(Read(d)); }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e) && !(e is XmlException || e is FormatException || e is ArgumentException || e is NullReferenceException)) throw;
                    log(new Message(Level.Error, Code.ShelfUnreadable, Path.GetFileName(d), e.Message));
                }
            }
            Entries.Sort((a, b) => b.Imported.CompareTo(a.Imported));
            foreach (ShelfEntry e in Entries) prints[e.Fingerprint] = e;
        }

        /// <summary>Copies what is worth keeping of a pack into the library. Nothing stays of an entry that could not be written whole.</summary>
        /// <param name="tracks">Its levels, with their music and their names.</param>
        public ShelfEntry Add(ContentSource source, List<Track> tracks, Action<Message> log, Action<double> progress = null)
        {
            var files = source.Files.Where(f => !f.IsProgram && !f.Derived).ToList();
            if (files.Count == 0) throw new SaveException(Code.ExtractNothing);
            // The program belongs to the game's publisher and is not custom content
            if (source.Files.Any(f => f.IsProgram)) log(new Message(Level.Info, Code.ShelfNoProgram, source.Files.First(f => f.IsProgram).Name));
            Action<double> part = x => { if (progress != null) progress(x); };
            int n = 0;
            var origins = files.Select(f => { part(0.4 * n++ / files.Count); return new ShelfOrigin { Path = f.Path, Sha256 = f.Sha256(), Size = f.Size }; }).ToList();
            string print = FingerprintOf(origins.Select(o => Originals + Paths.CleanPath(o.Path) + "|" + o.Sha256));
            ShelfEntry e;
            lock (prints)
                if (prints.TryGetValue(print, out e))
                {
                    if (e != null) log(new Message(Level.Info, Code.ShelfAlready, e.Name));
                    return e;
                }
                // Taken: the same pack may be given twice, and read by two threads
                else prints[print] = null;
            bool done = false;
            try
            {
                e = Add(source, tracks, files, origins, print, log, part);
                done = true;
                return e;
            }
            finally
            {
                if (!done) lock (prints) prints.Remove(print);
            }
        }

        ShelfEntry Add(ContentSource source, List<Track> tracks, List<ContentFile> files, List<ShelfOrigin> origins, string print, Action<Message> log, Action<double> part)
        {
            Package p = Package.Of(source, tracks, true, log);
            if (p.Items.Count == 0) throw new SaveException(Code.PackNothing, source.Name);
            var e = new ShelfEntry { Name = source.Name, Source = source.Origin, Imported = DateTime.Now };
            e.Games = source.Saves.Select(s => ((s.Sfo == null ? "" : Line(s.Sfo.Title)) + (s.GameId.Length > 0 ? " [" + s.GameId + "]" : "")).Trim()).Where(g => g.Length > 0).Distinct().ToList();
            e.Credits.AddRange(source.Credits());
            e.Levels.AddRange(p.Levels);
            for (int i = 0; i < files.Count; i++) origins[i].Kept = p.Kept.Contains(files[i]);
            e.Origins.AddRange(origins);
            Directory.CreateDirectory(Root);
            string temporary = Path.Combine(Root, "adding-" + Guid.NewGuid().ToString("N").Substring(0, 8));
            Directory.CreateDirectory(temporary);
            try
            {
                e.Folder = temporary;
                Fill(e, p.Items, temporary, log, x => part(0.4 + 0.6 * x));
                Save(e);
                string name = Paths.Clean(source.Name), folder = Path.Combine(Root, name);
                lock (prints)
                {
                    for (int i = 2; Directory.Exists(folder) || File.Exists(folder); i++) folder = Path.Combine(Root, name + " (" + i + ")");
                    Directory.Move(temporary, folder);
                    e.Folder = folder;
                    Entries.Insert(0, e);
                    prints[print] = e;
                }
            }
            catch (Exception x)
            {
                if (Directory.Exists(temporary)) Directory.Delete(Paths.Long(temporary), true);
                if (!Paths.IsDiskError(x)) throw;
                throw new SaveException(Code.ShelfFailed, source.Name, x.Message);
            }
            log(new Message(Level.Good, Code.ShelfAdded, e.Name, e.Files.Count, e.Size, e.Folder));
            return e;
        }

        /// <summary>The levels of an entry of this version, without opening any of their files.</summary>
        public static List<Track> TracksOf(ShelfEntry e)
        {
            var files = new Dictionary<string, ContentFile>(StringComparer.OrdinalIgnoreCase);
            foreach (ShelfFile f in e.Files) files[f.Path] = Content(e, f);
            var sounds = files.Values.Where(f => f.Identity.Format == "MP3").ToList();
            return e.Levels.Select(l =>
            {
                ContentFile chart, music = null;
                files.TryGetValue(l.Folder + "/SECURE.BIN", out chart);
                if (l.Music.Length > 0) files.TryGetValue(l.Music, out music);
                return new Track { Pack = e.Name, PackOrigin = e.Source, Entry = e, Kept = l, Chart = chart, Digest = l.Digest, Original = l.Original, EditName = l.EditName, Title = l.Title, Music = music, Seconds = l.Seconds, Notes = l.Notes,
                    Link = music == null ? MusicLink.None : l.Chosen ? MusicLink.Chosen : MusicLink.Title, Candidates = sounds, State = chart == null ? TrackState.Damaged : music == null ? TrackState.NeedsMusic : TrackState.Ready };
            }).ToList();
        }

        static ContentFile Content(ShelfEntry e, ShelfFile f)
        {
            string p = PathOf(e, f);
            var r = new ContentFile(f.Path, p, p, f.Size, e.Imported);
            r.Identity = new Identity { Category = f.Category, Format = f.Format, Sound = f.Sound };
            r.Identity.Details.AddRange(f.Details);
            return r;
        }

        /// <summary>The user chose another music for a level of the library. A sound from elsewhere is copied into the entry; nothing is replaced nor removed.</summary>
        public void SetMusic(Track t, ContentFile sound, Action<Message> log)
        {
            ShelfEntry e = t.Entry;
            ShelfFile there = e.Files.FirstOrDefault(f => f.Sound.Length > 0 && f.Sound == sound.Identity.Sound);
            if (there == null)
            {
                string title = Paths.TitleAsName(t.Original);
                var item = new Item(sound, (title.Length > 0 ? title : Paths.Clean(Path.GetFileNameWithoutExtension(sound.Name))) + ".mp3");
                Fill(e, new List<Item> { item }, e.Folder, log, null);
                there = e.Files[e.Files.Count - 1];
            }
            t.Kept.Music = there.Path;
            t.Kept.Sound = there.Sound;
            t.Kept.Chosen = true;
            e.Touch();
            Save(e);
            Tracks.Choose(t, Content(e, there));
        }

        static void Fill(ShelfEntry e, List<Item> items, string folder, Action<Message> log, Action<double> progress)
        {
            // Only what goes wrong is worth a line for each file
            Extraction r = Extractor.Run(items, folder, m => { if (m.Level == Level.Error || m.Level == Level.Warning) log(m); }, progress);
            if (r.Failed > 0) throw new SaveException(Code.ShelfFailed, e.Name, "");
            foreach (Item i in items)
            {
                var f = new ShelfFile { Path = r.Written[i].Substring(folder.Length + 1).Replace('\\', '/'), Sha256 = i.File.Sha256(), Size = i.File.Size, Category = i.File.Identity.Category,
                    Format = i.File.Identity.Format, Sound = i.File.Identity.Sound, Corrupt = i.File.Identity.Problem != null && i.File.Identity.Problem != Code.NameMismatch };
                f.Details.AddRange(i.File.Identity.Details);
                e.Files.Add(f);
            }
        }

        public static string FingerprintOf(IEnumerable<string> lines) { return Bytes.Sha256(Encoding.UTF8.GetBytes(string.Join("\n", lines.OrderBy(l => l, StringComparer.Ordinal)))); }

        static string Line(string s) { return string.Join(" ", s.Split(new[] { '\r', '\n', ' ' }, StringSplitOptions.RemoveEmptyEntries)); }

        /// <summary>Reads every file again and compares it with what was recorded.</summary>
        public static bool Check(ShelfEntry e, Action<Message> log, Action<double> progress = null)
        {
            int n = 0, bad = 0;
            foreach (ShelfFile f in e.Files)
            {
                if (progress != null) progress((double)n++ / e.Files.Count);
                string p = PathOf(e, f);
                try
                {
                    if (!File.Exists(Paths.Long(p))) log(new Message(Level.Error, Code.ShelfFileMissing, e.Name, f.Path));
                    else if (Extractor.HashOf(p) != f.Sha256) log(new Message(Level.Error, Code.ShelfFileChanged, e.Name, f.Path));
                    else continue;
                }
                catch (Exception x)
                {
                    if (!Paths.IsDiskError(x)) throw;
                    log(new Message(Level.Error, Code.FileUnreadable, p, x.Message));
                }
                bad++;
            }
            if (progress != null) progress(1);
            if (bad == 0) log(new Message(Level.Good, Code.ShelfCheckOk, e.Name, e.Files.Count));
            return bad == 0;
        }

        /// <summary>The files of an entry, to extract them or to put them in a ZIP.</summary>
        public static List<Item> ItemsOf(ShelfEntry e)
        {
            return e.Files.Where(f => File.Exists(Paths.Long(PathOf(e, f)))).Select(f =>
            {
                string p = PathOf(e, f);
                return new Item(new ContentFile(f.Path, p, p, new FileInfo(Paths.Long(p)).Length, File.GetLastWriteTime(Paths.Long(p))), Paths.Clean(e.Name) + "/" + f.Path);
            }).ToList();
        }

        /// <summary>
        /// What an entry of an earlier version holds, read as if it had just been added: its originals are there, so its levels are found and decrypted
        /// again, in memory. Nothing changes in the entry.
        /// </summary>
        public static ContentSource Reopen(ShelfEntry e, Library library, Action<Message> log, Action<double> progress = null)
        {
            Action<Message> bad = m => { if (m.Level == Level.Error) log(m); };
            new Importer(library, bad, progress).Import(new[] { e.FilesFolder }, e.Name);
            new Analyzer(library, bad).RunOnNew();
            Decryptor.Run(library, bad, null, true);
            return library.Sources.FirstOrDefault(s => string.Equals(s.Origin, Path.GetFullPath(e.FilesFolder), StringComparison.OrdinalIgnoreCase));
        }

        static string PathOf(ShelfEntry e, ShelfFile f)
        {
            string p = Path.Combine(e.Folder, f.Path.Replace('/', '\\'));
            // The list is a file that anyone can edit
            if (!Paths.Inside(p, e.Folder)) throw new SaveException(Code.ShelfUnreadable, e.Name, f.Path);
            return p;
        }

        public void Remove(ShelfEntry e, Action<string> delete, Action<Message> log)
        {
            delete(e.Folder);
            if (Directory.Exists(e.Folder)) return;         // the user said no, or Windows did
            Entries.Remove(e);
            prints.Remove(e.Fingerprint);
            log(new Message(Level.Info, Code.ShelfRemoved, e.Name));
        }

        // ---- entry.xml

        const string Time = "yyyy-MM-ddTHH:mm:ss";

        public static void Save(ShelfEntry e)
        {
            var x = new XElement("entry", e.Version == 1 ? null : new XAttribute("version", e.Version), new XAttribute("name", Safe(e.Name)), new XAttribute("imported", e.Imported.ToString(Time, CultureInfo.InvariantCulture)), new XAttribute("source", Safe(e.Source)),
                e.Games.Select(g => new XElement("game", Safe(g))), e.Collections.Select(c => new XElement("collection", Safe(c))), new XElement("notes", new XAttribute(XNamespace.Xml + "space", "preserve"), Safe(e.Notes)),
                e.Credits.Select(c => new XElement("credit", new XAttribute("field", c.Field), new XAttribute("from", Safe(c.From)), Safe(c.Value))),
                e.Files.Select(f => new XElement("file", new XAttribute("path", Safe(f.Path)), new XAttribute("size", f.Size), new XAttribute("sha256", f.Sha256), new XAttribute("category", f.Category),
                    new XAttribute("format", f.Format), f.Sound.Length > 0 && e.Version > 1 ? new XAttribute("sound", f.Sound) : null, f.Corrupt ? new XAttribute("corrupt", true) : null, f.Details.Select(d => new XElement("detail", new XAttribute("name", d.Key), Safe(d.Value))))));
            foreach (ShelfLevel l in e.Levels)
                x.Add(new XElement("level", new XAttribute("folder", l.Folder), new XAttribute("id", l.Digest), new XAttribute("title", Safe(l.Title)), new XAttribute("original", Safe(l.Original)), new XAttribute("edit", Safe(l.EditName)),
                    new XAttribute("seconds", l.Seconds.ToString("0.###", CultureInfo.InvariantCulture)), new XAttribute("notes", l.Notes), new XAttribute("music", Safe(l.Music)), new XAttribute("sound", l.Sound), l.Chosen ? new XAttribute("chosen", true) : null));
            foreach (ShelfOrigin o in e.Origins) x.Add(new XElement("original", new XAttribute("path", Safe(o.Path)), new XAttribute("size", o.Size), new XAttribute("sha256", o.Sha256), o.Kept ? new XAttribute("kept", true) : null));
            Write(x, Path.Combine(e.Folder, Manifest));
        }

        /// <summary>Under another name first: what was there stays whole if anything goes wrong.</summary>
        internal static void Write(XElement x, string path)
        {
            string temporary = path + ".tmp";
            // \r\n inside a text would come back as \n
            using (XmlWriter w = XmlWriter.Create(temporary, new XmlWriterSettings { Indent = true, NewLineHandling = NewLineHandling.Entitize, Encoding = new UTF8Encoding(false) })) new XDocument(x).Save(w);
            if (File.Exists(path)) File.Replace(temporary, path, null);
            else File.Move(temporary, path);
        }

        /// <summary>Without the characters that XML cannot hold, which tags of old files sometimes have.</summary>
        internal static string Safe(string t)
        {
            var b = new StringBuilder();
            for (int i = 0; i < t.Length; i++)
                if (i + 1 < t.Length && char.IsSurrogatePair(t[i], t[i + 1])) b.Append(t[i]).Append(t[++i]);
                else b.Append(XmlConvert.IsXmlChar(t[i]) ? t[i] : '\uFFFD');
            return b.ToString();
        }

        static ShelfEntry Read(string folder)
        {
            XElement x;
            using (XmlReader r = XmlReader.Create(Path.Combine(folder, Manifest), new XmlReaderSettings { DtdProcessing = DtdProcessing.Prohibit, XmlResolver = null })) x = XDocument.Load(r, LoadOptions.PreserveWhitespace).Root;
            var e = new ShelfEntry { Folder = folder, Name = (string)x.Attribute("name"), Source = (string)x.Attribute("source") ?? "", Notes = (string)x.Element("notes") ?? "",
                Imported = DateTime.ParseExact((string)x.Attribute("imported"), Time, CultureInfo.InvariantCulture),
                Games = x.Elements("game").Select(g => g.Value).ToList(), Collections = x.Elements("collection").Select(c => c.Value).ToList() };
            if (e.Name == null) throw new FormatException("name");
            e.Version = (int?)x.Attribute("version") ?? 1;
            if (e.Version > 2) throw new FormatException("version " + e.Version);
            e.Credits.AddRange(x.Elements("credit").Select(c => new Credit((string)c.Attribute("field"), c.Value, (string)c.Attribute("from") ?? "")));
            foreach (XElement f in x.Elements("file"))
            {
                Category category;
                Enum.TryParse((string)f.Attribute("category"), out category);
                var file = new ShelfFile { Path = (string)f.Attribute("path"), Size = (long)f.Attribute("size"), Sha256 = (string)f.Attribute("sha256") ?? "", Format = (string)f.Attribute("format") ?? "",
                    Category = category, Corrupt = (bool?)f.Attribute("corrupt") ?? false, Sound = (string)f.Attribute("sound") ?? "" };
                if (string.IsNullOrEmpty(file.Path)) throw new FormatException("path");
                file.Details.AddRange(f.Elements("detail").Select(d => new KeyValuePair<string, string>((string)d.Attribute("name"), d.Value)));
                e.Files.Add(file);
            }
            Func<XElement, string, string> text = (f, a) => (string)f.Attribute(a) ?? "";
            foreach (XElement l in x.Elements("level"))
                e.Levels.Add(new ShelfLevel { Folder = text(l, "folder"), Digest = text(l, "id"), Title = text(l, "title"), Original = text(l, "original"), EditName = text(l, "edit"), Music = text(l, "music"), Sound = text(l, "sound"),
                    Seconds = (double?)l.Attribute("seconds") ?? 0, Notes = (int?)l.Attribute("notes") ?? 0, Chosen = (bool?)l.Attribute("chosen") ?? false });
            foreach (XElement o in x.Elements("original")) e.Origins.Add(new ShelfOrigin { Path = text(o, "path"), Sha256 = text(o, "sha256"), Size = (long?)o.Attribute("size") ?? 0, Kept = (bool?)o.Attribute("kept") ?? false });
            return e;
        }
    }
}
