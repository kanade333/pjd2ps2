// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace PspSaveManager.Core
{
    /// <summary>
    /// Writes a new ZIP: [pack]/ with what is worth keeping of each pack (see Package). It is written under a temporary name, read back and compared, and
    /// only then given its name.
    /// </summary>
    public static class ZipExporter
    {
        /// <param name="tracks">The levels of a pack, with their music.</param>
        public static void Export(Library library, IList<ContentSource> sources, Func<ContentSource, List<Track>> tracks, string target, Action<Message> log, Action<double> progress = null)
        {
            target = Path.GetFullPath(target);
            Func<string, bool> isTarget = p => string.Equals(p, target, StringComparison.OrdinalIgnoreCase);
            if (library.Sources.Any(s => isTarget(s.Origin) || s.Files.Any(f => isTarget(f.LocalPath)))) throw new SaveException(Code.ExportOverSource, Path.GetFileName(target));
            var items = new List<Item>();
            var used = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (ContentSource s in sources) Put(items, used, s.Name, Package.Of(s, tracks(s), false, log).Items);
            Write(items, target, log, progress);
            if (library.Programs.Count > 0) log(new Message(Level.Info, Code.ExportWithoutPrograms, library.Programs[0].Name));
        }

        /// <summary>Entries of the library.</summary>
        public static void Export(Shelf shelf, IList<ShelfEntry> entries, string target, Action<Message> log, Action<double> progress = null)
        {
            var items = new List<Item>();
            var used = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            using (var old = new Library())
            {
                foreach (ShelfEntry e in entries)
                {
                    if (progress != null) progress(-1);
                    if (e.Version == 1)
                    {
                        ContentSource s = Shelf.Reopen(e, old, log);
                        if (s != null) Put(items, used, e.Name, Package.Of(s, Tracks.Of(s, shelf.Choices), false, log).Items);
                        continue;
                    }
                    string own = Paths.Clean(e.Name) + "/";
                    List<Item> mine = Shelf.ItemsOf(e);
                    foreach (Item i in mine) i.Path = i.Path.Substring(own.Length);
                    // Other tools only find a music by its title: a level that shares the one of another needs its own copy
                    foreach (ShelfLevel l in e.Levels.Where(x => x.Music.Length > 0))
                    {
                        string name = Paths.TitleAsName(l.Original) + ".mp3";
                        Item music = mine.FirstOrDefault(i => i.Path == l.Music);
                        if (name.Length > 4 && music != null && !mine.Any(i => string.Equals(i.Path, name, StringComparison.OrdinalIgnoreCase))) mine.Add(new Item(music.File, name));
                    }
                    Put(items, used, e.Name, mine);
                }
                Write(items, target, log, progress);
            }
        }

        /// <summary>In a folder of its own: two packs often have the same name.</summary>
        static void Put(List<Item> items, HashSet<string> used, string name, List<Item> pack)
        {
            if (pack.Count == 0) return;
            string first = Paths.Clean(name), folder = first;
            for (int i = 2; !used.Add(folder); i++) folder = first + " (" + i + ")";
            items.AddRange(pack.Select(i => new Item(i.File, folder + "/" + i.Path)));
        }

        public static void Write(List<Item> items, string target, Action<Message> log, Action<double> progress = null)
        {
            if (items.Count == 0) throw new SaveException(Code.ExportNothing);
            log(new Message(Level.Info, Code.ExportStart, target));
            string temporary = target + "." + Guid.NewGuid().ToString("N").Substring(0, 8) + ".tmp";
            try
            {
                Dictionary<Item, string> sums = Fill(items, temporary, x => { if (progress != null) progress(x * 0.7); });
                Check(items, sums, temporary, x => { if (progress != null) progress(0.7 + x * 0.3); });
                if (File.Exists(target)) File.Replace(temporary, target, null);
                else File.Move(temporary, target);
            }
            catch (Exception e)
            {
                if (!Paths.IsDiskError(e)) throw;
                throw new SaveException(Code.ExportFailed, Path.GetFileName(target), e.Message);
            }
            finally
            {
                if (File.Exists(temporary)) File.Delete(temporary);
            }
            int decrypted = items.Count(i => i.File.Derived);
            foreach (Item i in items.Where(x => x.File.Corrupt).GroupBy(x => x.File).Select(g => g.First())) log(new Message(Level.Warning, Code.FileExtractedCorrupt, i.File.Path));
            log(new Message(Level.Good, Code.ExportDone, target, items.Where(i => !i.File.Derived).Select(i => i.File).Distinct().Count(), decrypted, new FileInfo(target).Length));
        }

        static Dictionary<Item, string> Fill(List<Item> items, string path, Action<double> progress)
        {
            var sums = new Dictionary<Item, string>();
            using (var s = new FileStream(path, FileMode.CreateNew, FileAccess.Write))
            using (var zip = new ZipArchive(s, ZipArchiveMode.Create, false, Encoding.UTF8))
            {
                int n = 0;
                foreach (Item i in items)
                {
                    // An MP3 is compressed already
                    ZipArchiveEntry e = zip.CreateEntry(i.Path, i.File.Identity.Format == "MP3" ? CompressionLevel.NoCompression : CompressionLevel.Optimal);
                    // The format holds the years 1980 to 2107 only
                    DateTime t = i.File.Modified;
                    e.LastWriteTime = t.Year < 1980 || t.Year > 2107 ? new DateTime(1980, 1, 1) : t;
                    // The sum of the bytes that really go in, not of an earlier reading
                    using (var h = new SHA256CryptoServiceProvider())
                    {
                        using (Stream from = i.File.Open())
                        using (Stream o = e.Open())
                        using (var both = new CryptoStream(o, h, CryptoStreamMode.Write)) from.CopyTo(both);
                        sums[i] = Bytes.Hex(h.Hash);
                    }
                    progress((double)++n / items.Count);
                }
            }
            return sums;
        }

        static void Check(List<Item> items, Dictionary<Item, string> sums, string path, Action<double> progress)
        {
            using (ZipArchive zip = new ZipArchive(new FileStream(path, FileMode.Open, FileAccess.Read), ZipArchiveMode.Read))
            {
                if (zip.Entries.Count != items.Count) throw new SaveException(Code.ExportCheckFailed, Path.GetFileName(path));
                for (int n = 0; n < items.Count; n++)
                {
                    using (var h = new SHA256CryptoServiceProvider())
                    using (Stream s = zip.Entries[n].Open())
                        if (zip.Entries[n].FullName != items[n].Path || Bytes.Hex(h.ComputeHash(s)) != sums[items[n]]) throw new SaveException(Code.ExportCheckFailed, items[n].Path);
                    progress((double)(n + 1) / items.Count);
                }
            }
        }
    }

    /// <summary>Compares the files on the disk with what was read at import.</summary>
    public static class Originals
    {
        /// <returns>True if every file is still there and the same.</returns>
        public static bool Check(Library library, Action<Message> log)
        {
            bool all = true;
            int count = 0;
            foreach (ContentFile f in library.Sources.SelectMany(s => s.Files).Where(x => !x.Derived && x.OnDisk))
            {
                try
                {
                    count++;
                    var i = new FileInfo(Paths.Long(f.LocalPath));
                    if (i.Exists && i.Length == f.Size && i.LastWriteTime == f.Modified && (!f.InMemory || Extractor.HashOf(f.LocalPath) == f.Sha256())) continue;
                    log(new Message(Level.Warning, i.Exists ? Code.OriginalChanged : Code.OriginalGone, f.Origin));
                }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e)) throw;
                    log(new Message(Level.Warning, Code.OriginalGone, f.Origin));
                }
                all = false;
            }
            if (all && count > 0) log(new Message(Level.Good, Code.OriginalsIntact, count));
            return all;
        }
    }
}
