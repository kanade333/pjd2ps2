// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;

namespace PspSaveManager.Core
{
    /// <summary>
    /// Lists files, folders and archives, says what each file is, and finds the saves and game programs among them. Files are opened for
    /// reading only, and shared, so that an emulator can keep using them. What an archive holds is copied to the temporary files.
    /// </summary>
    public sealed class Importer
    {
        /// <summary>No file of a PSP save comes close.</summary>
        public const long MaxFile = 64L << 20;
        const int MaxFilesInSave = 500, MaxFiles = 200000, MaxDepth = 6, Window = 64;
        /// <summary>With more things than that at once, only what goes wrong is worth a line for each.</summary>
        public const int Many = 20;

        static readonly string[] CompanionNames = { "ICON0.PNG", "ICON1.PMF", "PIC1.PNG", "SND0.AT3" };
        static readonly string[] ProgramNames = { "EBOOT.BIN", "BOOT.BIN", "EBOOT.PBP" };

        readonly Library library;
        readonly Action<Message> log;
        readonly Action<double> progress;
        bool quiet;

        /// <param name="progress">It stops everything by throwing: what was added so far stays.</param>
        public Importer(Library library, Action<Message> log, Action<double> progress = null)
        {
            this.library = library;
            this.log = log;
            this.progress = progress ?? (x => { });
        }

        void Say(Level level, Code code, params object[] args) { Tell(new Message(level, code, args)); }

        void Tell(Message m)
        {
            if (!quiet || m.Level == Level.Warning || m.Level == Level.Error) log(m);
        }

        /// <summary>One thing to read: an archive, a folder without its archives, or files chosen together. Several are read at the same time.</summary>
        sealed class Job
        {
            public string Archive, Name, Origin;
            public ContentSource Files;
            public bool Chosen;
            // What reading it gave
            public readonly List<ContentSource> Sources = new List<ContentSource>();
            public readonly List<Message> Said = new List<Message>();

            public void Say(Level level, Code code, params object[] args) { Said.Add(new Message(level, code, args)); }
        }

        /// <summary>Adds what the user chose. One unreadable item never stops the others.</summary>
        /// <param name="name">Name to give to a folder, instead of its own.</param>
        public void Import(IEnumerable<string> paths, string name = null)
        {
            var list = paths.ToList();
            var jobs = new List<Job>();
            var files = new List<string>();
            foreach (string p in list)
            {
                progress(0);
                try
                {
                    if (Directory.Exists(p)) PlanFolder(Path.GetFullPath(p), name, jobs);
                    else if (!File.Exists(p)) Say(Level.Error, Code.FileMissing, p);
                    else if (Archives.IsArchiveName(p)) jobs.Add(ArchiveJob(Path.GetFullPath(p)));
                    else files.Add(Path.GetFullPath(p));
                }
                catch (SaveException e) { Say(Level.Error, e.Code, e.Args); }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e)) throw;
                    Say(Level.Error, Code.FileUnreadable, p, e.Message);
                }
            }
            // Files chosen together in one folder go together
            foreach (var g in files.GroupBy(Path.GetDirectoryName, StringComparer.OrdinalIgnoreCase)) jobs.Add(ChosenJob(g.Key, g.ToList()));
            Say(Level.Info, Code.ImportStart, jobs.Count);
            quiet = jobs.Count > Many;

            int sources = 0, done = 0, failed = 0;
            // A window at a time: what they hold goes into the list in its own order, and not everything waits in memory
            for (int from = 0; from < jobs.Count; from += Window)
            {
                List<Job> some = jobs.Skip(from).Take(Window).ToList();
                try
                {
                    Parallel.ForEach(some, new ParallelOptions { MaxDegreeOfParallelism = Math.Max(1, Math.Min(6, Environment.ProcessorCount / 2)) }, (job, state) =>
                    {
                        if (state.IsStopped) return;
                        Read(job);
                        progress((double)System.Threading.Interlocked.Increment(ref done) / jobs.Count);
                    });
                }
                catch (AggregateException e)
                {
                    // The user said stop
                    foreach (Exception x in e.Flatten().InnerExceptions) if (x is OperationCanceledException) throw new OperationCanceledException();
                    throw e.Flatten().InnerExceptions[0];
                }
                foreach (Job job in some)
                {
                    foreach (Message m in job.Said) Tell(m);
                    foreach (ContentSource s in job.Sources) Take(s, job.Chosen);
                    sources += job.Sources.Count;
                    if (job.Sources.Count == 0) failed++;
                }
            }
            progress(1);
            quiet = false;
            if (sources == 0) Say(Level.Warning, Code.ImportNothing);
            else Say(Level.Good, Code.ImportDone, library.Saves.Count, library.Programs.Count, library.Sources.Sum(s => s.Files.Count(f => !f.Derived)));
            if (failed > 0 && jobs.Count > 1) Say(Level.Warning, Code.ImportFailed, failed, jobs.Count);
        }

        // ---- 1. what there is to read

        static Job ArchiveJob(string path) { return new Job { Archive = path, Name = Path.GetFileNameWithoutExtension(Paths.Unescape(Path.GetFileName(path))), Origin = path }; }

        /// <summary>The files of a folder go together; each archive in it is a pack of its own.</summary>
        void PlanFolder(string folder, string name, List<Job> jobs)
        {
            string root = folder.TrimEnd('\\', '/');
            if (name == null) name = Path.GetFileName(root);
            var source = new ContentSource(name.Length > 0 ? name : root.Trim(':', '\\'), folder);
            var archives = new List<Job>();
            var stack = new Stack<string>();
            stack.Push(folder);
            int count = 0;
            while (stack.Count > 0)
            {
                string d = stack.Pop();
                FileSystemInfo[] items;
                progress(0);
                try { items = new DirectoryInfo(d).GetFileSystemInfos(); }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e)) throw;
                    Say(Level.Warning, Code.FolderUnreadable, d, e.Message);
                    continue;
                }
                foreach (FileSystemInfo i in items)
                {
                    // A link could lead anywhere, or back here
                    if ((i.Attributes & FileAttributes.ReparsePoint) != 0) continue;
                    if (i is DirectoryInfo) stack.Push(i.FullName);
                    else if (count++ >= MaxFiles)
                    {
                        Say(Level.Warning, Code.TooManyFiles, folder, MaxFiles);
                        stack.Clear();
                        break;
                    }
                    else if (Archives.IsArchiveName(i.Name)) archives.Add(ArchiveJob(i.FullName));
                    else source.Files.Add(FromDisk((FileInfo)i, Paths.Unescape(i.FullName.Substring(root.Length).TrimStart('\\').Replace('\\', '/'))));
                }
            }
            if (source.Files.Count > 0) jobs.Add(new Job { Files = source, Name = source.Name, Origin = folder });
            jobs.AddRange(archives.OrderBy(a => a.Archive, StringComparer.OrdinalIgnoreCase));
        }

        static ContentFile FromDisk(FileInfo i, string inside) { return new ContentFile(inside, i.FullName, i.FullName, i.Length, i.LastWriteTime); }
        static ContentFile FromDisk(string path, string inside) { return FromDisk(new FileInfo(path), inside); }

        Job ChosenJob(string folder, List<string> files)
        {
            // SECURE.BIN alone says nothing: take the PARAM.SFO next to it, and the other way round
            string sfoPath = Path.Combine(folder, "PARAM.SFO");
            Func<string, bool> has = n => files.Any(f => string.Equals(Path.GetFileName(f), n, StringComparison.OrdinalIgnoreCase));
            var neighbours = new List<string>();
            if (File.Exists(sfoPath) && new FileInfo(sfoPath).Length <= 1 << 20)
            {
                try { neighbours.AddRange(ParamSfo.Parse(FromDisk(sfoPath, "PARAM.SFO").ReadAll()).Files.Select(x => x.Name)); }
                catch (SaveException) { /* damaged: the analysis will say so */ }
                catch (IOException) { }
                catch (UnauthorizedAccessException) { }
                if (!has("PARAM.SFO") && !neighbours.Any(has)) neighbours.Clear();
                else neighbours.AddRange(new[] { "PARAM.SFO", "ICON0.PNG", "PIC1.PNG" });
            }
            foreach (string n in neighbours)
            {
                // The name comes from a file that may be made up: it must not lead out of the folder
                if (n != Path.GetFileName(n) || n.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0) continue;
                string p = Path.Combine(folder, n);
                if (!File.Exists(p) || has(n)) continue;
                files.Add(p);
                Say(Level.Info, Code.NeighbourAdded, n);
            }
            string root = folder.TrimEnd('\\');
            // The files already chosen from this folder stay
            ContentSource old = library.Sources.FirstOrDefault(s => s.Origin == root + "\\*");
            var source = new ContentSource(Path.GetFileName(root).Length > 0 ? Path.GetFileName(root) : root.Trim(':'), root + "\\*");
            if (old != null) source.Files.AddRange(old.Files.Where(f => !f.Derived && !has(f.Name)));
            foreach (string f in files)
                try { source.Files.Add(FromDisk(f, Path.GetFileName(f))); }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e)) throw;
                    Say(Level.Error, Code.FileUnreadable, f, e.Message);
                }
            return new Job { Files = source, Name = source.Name, Origin = source.Origin, Chosen = true };
        }

        // ---- 2. reading it: several threads, each with its own job; the library is not touched

        void Read(Job job)
        {
            if (job.Files != null)
            {
                Examine(job, job.Files);
                return;
            }
            job.Say(Level.Info, Code.ArchiveOpened, Path.GetFileName(job.Archive));
            ReadArchive(job, job.Archive, job.Origin, job.Name, 1, new Allowance());
        }

        void ReadArchive(Job job, string path, string origin, string name, int depth, Allowance allowance)
        {
            string shown = Paths.Unescape(origin.Substring(origin.LastIndexOf('\\') + 1));
            var source = new ContentSource(name, origin);
            var inner = new List<ArchivedFile>();
            try
            {
                foreach (ArchivedFile f in Archives.List(path, shown, library.NewCopy, allowance, job.Said.Add, () => progress(-1)))
                {
                    if (Archives.IsArchiveName(f.Path)) inner.Add(f);
                    else source.Files.Add(FromArchive(f, origin));
                }
            }
            catch (SaveException e) { job.Say(Level.Error, e.Code, e.Args); }
            catch (Exception e)
            {
                if (!Paths.IsDiskError(e)) throw;
                job.Say(Level.Error, Code.ArchiveUnreadable, shown, e.Message);
            }
            int before = job.Sources.Count;
            if (source.Files.Count > 0) Examine(job, source);
            foreach (ArchivedFile f in inner)
            {
                string there = origin + "\\" + f.Path.Replace('/', '\\');
                if (depth >= MaxDepth)
                {
                    job.Say(Level.Warning, Code.ArchiveTooDeep, f.Path, MaxDepth);
                    continue;
                }
                // An archive can only be read from a file of its own
                string copy = f.Copy;
                try
                {
                    if (copy == null && !f.Part.CopyTo(copy = library.NewCopy())) job.Say(Level.Error, Code.FileCorrupt, f.Path);
                }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e)) throw;
                    job.Say(Level.Error, Code.ArchiveBadFile, shown, f.Path);
                    continue;
                }
                ReadArchive(job, copy, there, Path.GetFileNameWithoutExtension(f.Path.Substring(f.Path.LastIndexOf('/') + 1)), depth + 1, allowance);
            }
            if (job.Sources.Count == before && !job.Said.Any(m => m.Level == Level.Error)) job.Say(Level.Warning, Code.ArchiveEmpty, shown);
        }

        static ContentFile FromArchive(ArchivedFile f, string origin)
        {
            string there = origin + "\\" + f.Path.Replace('/', '\\');
            return f.Part != null ? new ContentFile(f.Path, there, f.Part, f.Modified) : new ContentFile(f.Path, there, f.Copy, f.Size, f.Modified);
        }

        /// <summary>What each file is, by its content.</summary>
        void Examine(Job job, ContentSource source)
        {
            source.Files.Sort((a, b) => string.Compare(a.Path, b.Path, StringComparison.OrdinalIgnoreCase));
            foreach (ContentFile f in source.Files.ToList())
            {
                progress(-1);
                try { f.Identify(); }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e)) throw;
                    if (f.Corrupt) job.Say(Level.Error, Code.ArchiveBadFile, source.Name, f.Path);
                    else job.Say(Level.Error, Code.FileUnreadable, f.Origin, e.Message);
                    source.Files.Remove(f);
                    continue;
                }
                if (f.Corrupt)
                {
                    job.Say(Level.Error, Code.FileCorrupt, f.Path);
                    f.Identity.Bad(Code.FileCorrupt);
                }
                else if (f.Identity.Problem != null) job.Say(Level.Warning, f.Identity.Problem.Value, f.Path, f.Identity.ProblemDetail);
            }
            if (source.Files.Count > 0) job.Sources.Add(source);
        }

        // ---- 3. what they hold

        void Take(ContentSource source, bool chosen)
        {
            library.Sources.RemoveAll(s => string.Equals(s.Origin, source.Origin, StringComparison.OrdinalIgnoreCase));
            library.Sources.Add(source);

            string root = chosen ? source.Origin.Substring(0, source.Origin.Length - 2) : source.Origin;
            foreach (var g in source.Files.GroupBy(f => f.Folder, StringComparer.OrdinalIgnoreCase).ToList())
            {
                string shown = g.Key.Length == 0 ? root : root.TrimEnd('\\') + "\\" + g.Key.Replace('/', '\\');
                ContentFile sfo = g.FirstOrDefault(f => Named(f, "PARAM.SFO"));
                bool save = sfo != null && LooksLikeSave(sfo);
                if (sfo != null && !save) Say(Level.Info, Code.NotASaveFolder, shown);
                var programs = g.Where(f => f.IsProgram && f.Size <= MaxFile && (chosen || ProgramNames.Any(x => Named(f, x)))).ToList();
                foreach (ContentFile f in programs) AddProgram(f);
                if (save) AddSave(shown, g.Where(f => !programs.Contains(f)).ToList());
                else
                    foreach (ContentFile f in g.Where(f => Named(f, "SECURE.BIN") ? f.Identity.Level == null : chosen && !f.Identity.Known && f.Size > 0)) AddSave(shown + "\\" + f.Name, new List<ContentFile> { f });
            }
            source.Derive();
            int others = source.Files.Count(f => !f.Derived && f.Save == null && !f.IsProgram);
            if (others > 0) Say(Level.Info, Code.OthersListed, source.Name, others);
        }

        static bool Named(ContentFile f, string name) { return string.Equals(f.Name, name, StringComparison.OrdinalIgnoreCase); }

        /// <summary>A damaged PARAM.SFO still counts: the user must be told about it, not left to wonder where the save went.</summary>
        static bool LooksLikeSave(ContentFile sfo)
        {
            if (sfo.Size > 1 << 20) return false;
            try { return ParamSfo.Parse(sfo.ReadAll()).IsSave; }
            catch (SaveException) { return true; }
        }

        void AddSave(string key, List<ContentFile> files)
        {
            if (files.Count > MaxFilesInSave) Say(Level.Warning, Code.TooManyFiles, key, MaxFilesInSave);
            var save = new SaveEntry(key);
            foreach (ContentFile f in files.Take(MaxFilesInSave))
            {
                if (f.Size > MaxFile)
                {
                    Say(Level.Warning, Code.FileTooBig, f.Name, f.Size, MaxFile);
                    continue;
                }
                try
                {
                    save.Files.Add(new SaveFile(f.Name, f.Origin, f.OnDisk ? f.LocalPath : ArchiveOf(f), f.Size <= SaveFile.Kept ? f.Load() : null, f.Modified) { Content = f });
                    f.Save = save;
                }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e)) throw;
                    Say(Level.Error, Code.FileUnreadable, f.Origin, e.Message);
                }
            }
            if (save.Files.Count == 0) return;
            SaveFile sfo = save.Find("PARAM.SFO");
            if (sfo != null)
            {
                // For the title and the icon at once; the analysis reads it again and explains what is wrong
                try { save.Sfo = ParamSfo.Parse(sfo.Data); }
                catch (SaveException) { }
                if (save.Sfo != null && save.Sfo.Mode != CryptMode.None)
                    foreach (SaveFile f in save.Files.Where(x => !x.Content.Identity.Known && save.Sfo.Files.Any(d => string.Equals(d.Name, x.Name, StringComparison.OrdinalIgnoreCase)) && Randomness.Judge(x.Data) == Look.Random))
                        f.Content.Identity = new Identity { Category = Category.Data, Format = "Encrypted save file" };
            }
            int old = library.Put(save);
            if (sfo == null) Say(Level.Info, Code.LooseAdded, save.Name);
            else Say(Level.Info, old >= 0 ? Code.SaveReplaced : Code.SaveAdded, save.Name, save.Files.Count);
        }

        static string ArchiveOf(ContentFile f) { return f.Origin.Substring(0, f.Origin.Length - f.Path.Length - 1); }

        void AddProgram(ContentFile f)
        {
            var p = new Program(f.Origin, f.ReadAll());
            library.Programs.RemoveAll(x => string.Equals(x.Source, f.Origin, StringComparison.OrdinalIgnoreCase));
            library.Programs.Add(p);
            if (p.Kind == ProgramKind.Encrypted) Say(Level.Warning, Code.ProgramEncrypted, p.Name);
            else if (p.GameId.Length > 0) Say(Level.Good, Code.ProgramAdded, p.Name, p.GameId);
            else Say(Level.Info, Code.ProgramNoId, p.Name);
        }

        public static bool IsCompanion(string name)
        {
            return string.Equals(name, "PARAM.SFO", StringComparison.OrdinalIgnoreCase) || CompanionNames.Any(n => string.Equals(n, name, StringComparison.OrdinalIgnoreCase));
        }
    }
}
