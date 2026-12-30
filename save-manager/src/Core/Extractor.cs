// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;

namespace PspSaveManager.Core
{
    /// <summary>A file to write, and the path to give it, with "/".</summary>
    public sealed class Item
    {
        public readonly ContentFile File;
        public string Path;

        public Item(ContentFile file, string path)
        {
            File = file;
            Path = path;
        }

        /// <summary>All these files with their folders, under the name of what they come from.</summary>
        public static List<Item> Tree(IEnumerable<ContentSource> sources, Func<ContentFile, bool> wanted)
        {
            var r = new List<Item>();
            var used = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (ContentSource s in sources)
            {
                var files = s.Files.Where(wanted).ToList();
                if (files.Count == 0) continue;
                // Two sources often have the same name
                string name = Paths.Clean(s.Name), folder = name;
                for (int i = 2; !used.Add(folder); i++) folder = name + " (" + i + ")";
                r.AddRange(files.Select(f => new Item(f, folder + "/" + f.Path)));
            }
            return r;
        }
    }

    public sealed class Extraction
    {
        /// <summary>Written and read back, or already there and identical.</summary>
        public int Done;
        public int Same, Failed;
        /// <summary>Path on the disk of each file that is there.</summary>
        public readonly Dictionary<Item, string> Written = new Dictionary<Item, string>();
    }

    /// <summary>
    /// Copies files out, with their names, folders and dates. Each one is written under a temporary name, read back from the disk and
    /// compared by SHA-256, and only then given its name. A file that is already there is never replaced.
    /// </summary>
    public static class Extractor
    {
        const int Detailed = 300;

        public static Extraction Extract(Library library, List<Item> items, string folder, Action<Message> log, Action<double> progress = null)
        {
            if (items.Count == 0) throw new SaveException(Code.ExtractNothing);
            folder = Path.GetFullPath(folder);
            // Writing there would change the folder of the user
            ContentSource owner = library.Sources.FirstOrDefault(s => Directory.Exists(s.Origin) && Paths.Inside(folder, s.Origin));
            if (owner != null) throw new SaveException(Code.ExtractInsideSource, owner.Origin);
            log(new Message(Level.Info, Code.ExtractStart, items.Count, folder));
            Extraction r = Run(items, folder, log, progress);
            log(new Message(r.Failed == 0 ? Level.Good : Level.Error, Code.ExtractDone, r.Done, items.Count, folder));
            return r;
        }

        public static Extraction Run(List<Item> items, string folder, Action<Message> log, Action<double> progress)
        {
            var r = new Extraction();
            int n = 0;
            foreach (Item i in items)
            {
                if (progress != null) progress((double)n++ / items.Count);
                string shown = i.Path, path = Paths.CleanPath(i.Path);
                try
                {
                    string target = Path.Combine(folder, path.Replace('/', '\\')), got;
                    if (!Paths.Inside(target, folder)) throw new IOException(shown);
                    if (path != i.Path) log(new Message(Level.Warning, Code.FileRenamed, shown, path));
                    bool same = Write(i.File, target, out got);
                    r.Done++;
                    r.Written[i] = got;
                    if (same) r.Same++;
                    if (i.File.Corrupt) log(new Message(Level.Warning, Code.FileExtractedCorrupt, shown));
                    else if (same) log(new Message(Level.Info, Code.FileSame, shown));
                    else if (got != target) log(new Message(Level.Warning, Code.FileExtractedAs, shown, Path.GetFileName(got)));
                    else if (items.Count <= Detailed) log(new Message(Level.Info, Code.FileExtracted, shown));
                }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e)) throw;
                    r.Failed++;
                    log(new Message(Level.Error, Code.FileNotExtracted, shown, e.Message));
                }
            }
            if (progress != null) progress(1);
            return r;
        }

        /// <returns>True if the same file was already there.</returns>
        static bool Write(ContentFile file, string target, out string got)
        {
            string wanted = file.Sha256();
            // The first name that is free, unless one of them already holds this very file
            string name = Path.GetFileNameWithoutExtension(target), ext = Path.GetExtension(target), dir = Path.GetDirectoryName(target);
            got = target;
            for (int i = 2; File.Exists(Paths.Long(got)) || Directory.Exists(Paths.Long(got)); i++)
            {
                if (File.Exists(Paths.Long(got)) && new FileInfo(Paths.Long(got)).Length == file.Size && HashOf(got) == wanted) return true;
                got = Path.Combine(dir, name + " (" + i + ")" + ext);
            }
            Directory.CreateDirectory(Paths.Long(dir));
            string temporary = Paths.Long(Path.Combine(dir, Guid.NewGuid().ToString("N").Substring(0, 12) + ".tmp"));
            try
            {
                using (Stream from = file.Open())
                using (var to = new FileStream(temporary, FileMode.CreateNew, FileAccess.Write)) from.CopyTo(to);
                if (HashOf(temporary) != wanted) throw new IOException("SHA-256");
                File.SetLastWriteTime(temporary, file.Modified.Year < 1980 ? new DateTime(1980, 1, 1) : file.Modified);
                // Fails if a file of that name has appeared in the meantime
                File.Move(temporary, Paths.Long(got));
            }
            finally
            {
                if (File.Exists(temporary)) File.Delete(temporary);
            }
            return false;
        }

        public static string HashOf(string path)
        {
            using (var s = new FileStream(Paths.Long(path), FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            using (var h = new SHA256CryptoServiceProvider()) return Bytes.Hex(h.ComputeHash(s));
        }
    }
}
