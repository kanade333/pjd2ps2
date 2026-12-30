// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace PspSaveManager.Core
{
    /// <summary>One file of what was added, whatever it is. Its content stays on the disk and is only read when it is needed.</summary>
    public sealed class ContentFile
    {
        /// <summary>Path inside the source, with "/", exactly as it was written there.</summary>
        public readonly string Path;
        /// <summary>For the user: the path on the disk, going on inside the archive if it is in one.</summary>
        public readonly string Origin;
        /// <summary>Where the bytes are: the original file, or the copy taken out of an archive. Null if they are in a ZIP or in memory.</summary>
        public readonly string LocalPath;
        readonly Packed part;
        readonly Func<byte[]> make;
        long size;
        public readonly DateTime Modified;
        /// <summary>Made by this program from another file: decrypted data, or a level written as JSON.</summary>
        public readonly bool Derived;
        byte[] memory;

        public Identity Identity = new Identity();
        /// <summary>The save it belongs to, or null.</summary>
        public SaveEntry Save;
        /// <summary>The archive says that these bytes are not the right ones.</summary>
        public bool Corrupt;
        string sha;

        public ContentFile(string path, string origin, string localPath, long size, DateTime modified)
        {
            Path = path;
            Origin = origin;
            LocalPath = localPath;
            this.size = size;
            Modified = modified;
        }

        /// <summary>A file of a ZIP: it is read there each time.</summary>
        public ContentFile(string path, string origin, Packed part, DateTime modified) : this(path, origin, (string)null, part.Size, modified) { this.part = part; }

        ContentFile(string path, ContentFile from)
        {
            Path = path;
            Origin = from.Origin;
            Modified = from.Modified;
            Save = from.Save;
            Derived = true;
        }

        public ContentFile(string path, ContentFile from, byte[] content) : this(path, from)
        {
            memory = content;
            size = content.Length;
        }

        /// <summary>Something that is only made when somebody needs it: a level as JSON takes much more room than the level.</summary>
        public ContentFile(string path, ContentFile from, Func<byte[]> make) : this(path, from)
        {
            this.make = make;
            size = -1;
        }

        public long Size { get { return size >= 0 ? size : size = make().Length; } }
        public bool InMemory { get { return memory != null; } }
        /// <summary>A file of the user, as it is on the disk.</summary>
        public bool OnDisk { get { return LocalPath != null && LocalPath == Origin; } }

        /// <summary>Reads it once and keeps it: the files of a save, so that what is exported is what was analyzed.</summary>
        public byte[] Load() { return memory ?? (memory = ReadAll()); }

        public string Name { get { return Path.Substring(Path.LastIndexOf('/') + 1); } }
        public string Folder { get { return Path.Contains("/") ? Path.Substring(0, Path.LastIndexOf('/')) : ""; } }
        public bool IsProgram { get { return Identity.Format == "PSP program"; } }

        /// <summary>What makes up a custom level: sound, pictures, levels, the saves that hold them, and the texts that explain them.</summary>
        public bool IsCustom
        {
            get
            {
                Category c = Identity.Category;
                return !IsProgram && (Save != null || c == Category.Audio || c == Category.Music || c == Category.Charts || c == Category.Textures || c == Category.Images
                    || Identity.Format == "Text" || Identity.Format == "HTML");
            }
        }

        const long MostInMemory = 64L << 20;

        /// <summary>Finds out what it is. A file of a ZIP is read whole, once, and compared with its checksum.</summary>
        public void Identify()
        {
            if (part == null || part.Size > MostInMemory)
            {
                Func<Stream> open = Open;
                if (part != null && !part.Stored) open = () => new Forward(part.Open());
                Identity = Formats.Identify(open, Size, Name);
                return;
            }
            bool good;
            byte[] all;
            try { all = part.ReadAll(out good); }
            catch (InvalidDataException)
            {
                Corrupt = true;
                throw;
            }
            Corrupt = !good;
            Identity = Formats.Identify(() => new MemoryStream(all, false), all.Length, Name);
            // The files of a save are needed again at once
            if (all.Length <= SaveFile.Kept && Identity.Category != Category.Images) memory = all;
        }

        public Stream Open()
        {
            bool good;
            if (memory != null) return new MemoryStream(memory, false);
            if (make != null) return new MemoryStream(make(), false);
            if (part != null) return part.Stored || part.Size > MostInMemory ? part.Open() : new MemoryStream(part.ReadAll(out good), false);
            return new FileStream(Paths.Long(LocalPath), FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
        }

        public byte[] ReadAll(int most = int.MaxValue)
        {
            using (Stream s = Open())
            {
                var d = new byte[Math.Min(Size, most)];
                int n = 0, r;
                while (n < d.Length && (r = s.Read(d, n, d.Length - n)) > 0) n += r;
                if (n < d.Length) throw new EndOfStreamException();
                return d;
            }
        }

        public string Sha256()
        {
            if (sha == null) using (Stream s = Open()) using (var h = new SHA256CryptoServiceProvider()) sha = Bytes.Hex(h.ComputeHash(s));
            return sha;
        }
    }

    /// <summary>Who made what, word for word as a file says it.</summary>
    public sealed class Credit
    {
        public readonly string Field, Value, From;

        public Credit(string field, string value, string from)
        {
            Field = field;
            Value = value;
            From = from;
        }
    }

    /// <summary>One thing the user added: a folder, an archive, or files chosen together.</summary>
    public sealed class ContentSource
    {
        public readonly string Name, Origin;
        public readonly DateTime Added = DateTime.Now;
        public readonly List<ContentFile> Files = new List<ContentFile>();

        public ContentSource(string name, string origin)
        {
            Name = name;
            Origin = origin;
        }

        public IEnumerable<SaveEntry> Saves { get { return Files.Select(f => f.Save).Where(s => s != null).Distinct(); } }

        /// <summary>Adds what decrypting gave, next to the files it comes from. The files of the user do not change.</summary>
        public void Derive()
        {
            Files.RemoveAll(f => f.Derived);
            foreach (ContentFile f in Files.ToList())
            {
                Identity level = f.Identity;
                string path = f.Path;
                SaveFile s = f.Save == null ? null : f.Save.Files.FirstOrDefault(x => x.Content == f);
                if (s != null && s.Decrypted != null)
                {
                    byte[] d = s.Decrypted;
                    path += ".decrypted";
                    var made = new ContentFile(path, f, d) { Identity = Formats.Identify(() => new MemoryStream(d, false), d.Length, f.Name) };
                    Files.Add(made);
                    level = made.Identity;
                }
                if (level.Level == null) continue;
                var chart = new Identity { Category = Category.Charts, Format = "JSON", Level = level.Level, Seconds = level.Seconds };
                chart.Details.AddRange(level.Details);
                ContentFile chartOf = path == f.Path ? f : Files[Files.Count - 1];
                Files.Add(new ContentFile(path + ".chart.json", f, () => new UTF8Encoding(false).GetBytes(DivaLevel.Parse(chartOf.ReadAll(), true).ToJson())) { Identity = chart });
            }
        }

        // ---- who made it

        static readonly Dictionary<string, string> Labels = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase) {
            { "曲目", "song" }, { "曲名", "song" }, { "楽曲名", "song" }, { "曲作者", "music" }, { "作曲", "music" }, { "作詞", "lyrics" }, { "作詞作曲", "music" }, { "編曲", "arrangement" },
            { "EDIT作者", "level" }, { "エディット作者", "level" }, { "譜面作者", "level" }, { "譜面", "level" }, { "作者", "author" }, { "製作者", "author" }, { "制作者", "author" }, { "制作", "author" },
            { "Song", "song" }, { "Song title", "song" }, { "Music by", "music" }, { "Composer", "music" }, { "Lyrics", "lyrics" }, { "Edit by", "level" }, { "Editor", "level" }, { "Chart by", "level" },
            { "Charter", "level" }, { "Author", "author" }, { "Made by", "author" }, { "Created by", "author" } };

        /// <summary>What the files themselves say; nothing is guessed. The same name may come from several places.</summary>
        public List<Credit> Credits()
        {
            var r = new List<Credit>();
            Action<string, string, string> add = (field, value, from) =>
            {
                value = value.Trim();
                if (value.Length > 0 && !r.Any(c => c.Field == field && c.Value == value)) r.Add(new Credit(field, value, from));
            };
            foreach (ContentFile f in Files.Where(x => x.Identity.Format == "Text" && x.Size <= 1 << 20))
            {
                string encoding, text = TextReading.Decode(f.ReadAll(), false, out encoding);
                foreach (string line in (text ?? "").Split('\n').Take(500))
                {
                    Match m = Regex.Match(line.Trim(), @"^(?:【([^】]{1,20})】|([^:：=]{1,20})[:：])\s*(\S.{0,200})$");
                    string field;
                    if (m.Success && Labels.TryGetValue((m.Groups[1].Value + m.Groups[2].Value).Trim(), out field)) add(field, m.Groups[3].Value, f.Path);
                }
            }
            foreach (SaveEntry s in Saves.Where(x => x.Sfo != null))
            {
                // The editor of the game writes four lines: a heading, the title, a heading, the name given to the edit
                string[] l = s.Sfo.Detail.Split('\n').Select(x => x.Trim()).ToArray();
                if (l.Length < 4 || !Regex.IsMatch(s.Sfo.Directory, "EDIT[0-9]{2}$")) continue;
                add("song", l[1], s.Name + "/PARAM.SFO");
                add("edit", l[3], s.Name + "/PARAM.SFO");
            }
            foreach (ContentFile f in Files)
                foreach (var d in f.Identity.Details)
                    if (f.Identity.Format == "MP3" && (d.Key == "title" || d.Key == "artist" || d.Key == "composer" || d.Key == "lyricist"))
                        add(d.Key == "title" ? "song" : d.Key == "lyricist" ? "lyrics" : d.Key == "composer" ? "music" : "artist", d.Value, f.Path);
            return r;
        }

        /// <summary>
        /// The sound files that may be the music of a level. The game itself does not record which one goes with it, so this only looks for
        /// one that has its title, starting with the nearest folders, or for the only one there is in the same pack.
        /// </summary>
        public List<ContentFile> MusicOf(ContentFile chart, out bool byTitle)
        {
            return MusicOf(Files.Where(f => f.Identity.Category == Category.Music).Select(f => new Item(f, f.Path)).ToList(), chart.Path, chart.Identity.Level, out byTitle).Select(i => i.File).ToList();
        }

        public static List<Item> MusicOf(List<Item> sounds, string chart, DivaLevel level, out bool byTitle)
        {
            byTitle = true;
            string folder = chart;
            do
            {
                folder = folder.Contains("/") ? folder.Substring(0, folder.LastIndexOf('/')) : "";
                var near = sounds.Where(i => folder.Length == 0 || i.Path.StartsWith(folder + "/", StringComparison.OrdinalIgnoreCase)).ToList();
                // The whole title first: "Song (short)" and "Song (full)" are not the same music
                var found = near.Select(i => new { Item = i, Close = Titles.Closeness(level.Title, i.File) }).Where(x => x.Close > 0).ToList();
                if (found.Count > 0) return found.Where(x => x.Close == found.Max(y => y.Close)).Select(x => x.Item).ToList();
                if (near.Count == 1)
                {
                    byTitle = false;
                    return near;
                }
            } while (folder.Length > 0);
            return new List<Item>();
        }
    }

    /// <summary>A PNG or a sound inside a ZIP that is too big to be held: read from its beginning only.</summary>
    sealed class Forward : Stream
    {
        readonly Stream inner;
        public Forward(Stream inner) { this.inner = inner; }
        public override bool CanRead { get { return true; } }
        public override bool CanSeek { get { return false; } }
        public override bool CanWrite { get { return false; } }
        public override long Length { get { throw new NotSupportedException(); } }
        public override long Position { get { throw new NotSupportedException(); } set { throw new NotSupportedException(); } }
        public override int Read(byte[] b, int offset, int count) { return inner.Read(b, offset, count); }
        public override long Seek(long offset, SeekOrigin origin) { throw new NotSupportedException(); }
        public override void Flush() { }
        public override void SetLength(long value) { throw new NotSupportedException(); }
        public override void Write(byte[] b, int offset, int count) { throw new NotSupportedException(); }
        protected override void Dispose(bool all)
        {
            if (all) inner.Dispose();
            base.Dispose(all);
        }
    }

    /// <summary>How the title of a level and the name of a file say the same thing.</summary>
    public static class Titles
    {
        /// <summary>
        /// 5 the same text, 4 without what Windows refuses in a name, 3 the same letters, 2 the same letters outside brackets, or without what tells a version
        /// from another ("Title / HARD"), 1 the title is a part of the name ("Artist - Title.mp3"), 0 nothing in common. The title written inside the music
        /// counts as its letters.
        /// </summary>
        public static int Closeness(string title, ContentFile sound)
        {
            string name = System.IO.Path.GetFileNameWithoutExtension(sound.Name);
            int r = Closeness(title, name);
            if (r >= 3) return r;
            foreach (var d in sound.Identity.Details) if (d.Key == "title") r = Math.Max(r, Math.Min(3, Closeness(title, d.Value)));
            return r;
        }

        public static int Closeness(string title, string name)
        {
            string a = Plain(title), b = Plain(name);
            if (a.Length == 0) return 0;
            if (a == b) return 5;
            if (Loose(a) == Loose(b)) return 4;
            string x = Letters(a), y = Letters(b);
            if (x.Length == 0) return 0;
            if (x == y) return 3;
            string p = Letters(Outside(a)), q = Letters(Outside(b));
            // "(short)" and "(full)" are not the same music: only one of the two may say something between brackets
            if (p.Length > 0 && p == q && (p == x || q == y)) return 2;
            string without = Letters(Version.Replace(a, ""));
            if (without.Length > 0 && without != x && (without == y || without == q)) return 2;
            // "Saihate" for サイハテ: kana are always read the same way
            if (title.Any(Romaji.IsKana) && !title.Any(Romaji.IsKanji) && y.Length >= 3 && y[0] < 0x80)
            {
                Doubt doubt;
                if (Short(Letters(Romaji.Of(title, out doubt))) == Short(y)) return 2;
            }
            // A title of one or two letters is a part of too many names
            return x.Length >= 3 && y.Contains(x) || p.Length >= 3 && p == x && q.Contains(p) ? 1 : 0;
        }

        /// <summary>At the end of a title: "/ HARD", "-TV size-", "Normal", "short ver."</summary>
        static readonly Regex Version = new Regex(@" *[/~:\-] *[^/~:\-]*[~\-]?$| +(easy|normal|hard|very hard|extreme|short|full|long|tv size|(\S+ )?ver\.?)$", RegexOptions.CultureInvariant);

        static string Plain(string t) { return string.Join(" ", t.Normalize(NormalizationForm.FormKC).ToLowerInvariant().Split(new[] { ' ', '\u3000', '\t' }, StringSplitOptions.RemoveEmptyEntries)); }
        static string Loose(string t) { return Regex.Replace(t, "[\\\\/:*?\"<>|_ ]+", ""); }
        static string Outside(string t) { return Regex.Replace(t, @"[(\[【].*?([)\]】]|$)", ""); }

        /// <summary>Long vowels are written in many ways.</summary>
        static string Short(string t) { return Regex.Replace(Regex.Replace(t, "([aiueo])\\1+", "$1"), "ou", "o"); }

        /// <summary>Only the letters and figures, without case or width.</summary>
        public static string Letters(string t) { return new string(t.Normalize(NormalizationForm.FormKC).ToLowerInvariant().Where(char.IsLetterOrDigit).ToArray()); }
    }

    public static class Paths
    {
        static readonly HashSet<string> Reserved = new HashSet<string>(new[] { "CON", "PRN", "AUX", "NUL" }.Concat(Enumerable.Range(1, 9).SelectMany(i => new[] { "COM" + i, "LPT" + i })), StringComparer.OrdinalIgnoreCase);

        /// <summary>With this prefix, Windows accepts more than 260 characters.</summary>
        public static string Long(string path)
        {
            if (path.StartsWith(@"\\?\")) return path;
            path = System.IO.Path.GetFullPath(path);
            return path.StartsWith(@"\\") ? @"\\?\UNC" + path.Substring(1) : @"\\?\" + path;
        }

        /// <summary>A name that Windows accepts, as close as possible to the original.</summary>
        public static string Clean(string name)
        {
            char[] bad = System.IO.Path.GetInvalidFileNameChars();
            string r = new string(name.Select(c => bad.Contains(c) ? '_' : c).ToArray()).TrimEnd(' ', '.');
            if (r.Length == 0) return "_";
            return Reserved.Contains(r.Split('.')[0].TrimEnd()) ? "_" + r : r;
        }

        /// <summary>
        /// A title as the name of a file: ordinary letters instead of the wide ones of the game, and wide signs instead of those that Windows
        /// refuses. Other tools take both for the same.
        /// </summary>
        public static string TitleAsName(string title)
        {
            string t = new string(title.Normalize(NormalizationForm.FormKC).Select(c => "\\/:*?\"<>|".IndexOf(c) >= 0 ? (char)(c + 0xFEE0) : c).ToArray()).Trim(' ', '.');
            return t.Length == 0 ? "" : Clean(t);
        }

        /// <summary>Some programs write "#U3010" in a name for a character that they cannot write there.</summary>
        public static string Unescape(string name)
        {
            if (name.IndexOf('#') < 0) return name;
            return Regex.Replace(name, "(?:#U([0-9a-fA-F]{4}))|(?:#L([0-9a-fA-F]{6}))", m =>
            {
                int c = Convert.ToInt32(m.Groups[1].Value + m.Groups[2].Value, 16);
                return c < 0xA0 || c >= 0xD800 && c < 0xE000 || c > 0x10FFFF ? m.Value : char.ConvertFromUtf32(c);
            });
        }

        public static string CleanPath(string path) { return string.Join("/", path.Split('/').Select(Clean)); }

        public static bool Inside(string path, string folder)
        {
            string p = System.IO.Path.GetFullPath(path).TrimEnd('\\') + "\\", f = System.IO.Path.GetFullPath(folder).TrimEnd('\\') + "\\";
            return p.StartsWith(f, StringComparison.OrdinalIgnoreCase);
        }

        public static bool IsDiskError(Exception e)
        {
            return e is IOException || e is UnauthorizedAccessException || e is NotSupportedException || e is System.Security.SecurityException || e is InvalidDataException;
        }
    }
}
