// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;

namespace PspSaveManager.Core
{
    /// <summary>
    /// For the program that makes the discs: it reads levels and ZIPs by itself, and asks here for what it leaves aside, encrypted levels and the other archives.
    /// They come back readable, in folders of the disk. The files of the user are only read.
    /// </summary>
    public static class Opener
    {
        public sealed class Result
        {
            /// <summary>In the order of the paths. Those whose music has to be chosen have none.</summary>
            public readonly List<DiscLevel> Levels = new List<DiscLevel>();
            /// <summary>Copies of the sound files among which the user has to choose, when the other program cannot read them where they are.</summary>
            public readonly List<string> Sounds = new List<string>();
            /// <summary>The archives that could not be read, or not whole, and those that hold no level.</summary>
            public readonly List<string> Failed = new List<string>(), Empty = new List<string>();
        }

        /// <param name="paths">Archives, and folders that hold one level.</param>
        /// <param name="readable">Whether the other program can read this sound file where it is.</param>
        /// <param name="progress">It stops everything by throwing.</param>
        public static Result Open(IList<string> paths, Choices choices, Func<string> newFolder, Func<string, bool> readable, Action<double> progress)
        {
            var parts = new Result[paths.Count];
            int done = 0;
            try
            {
                Parallel.For(0, paths.Count, new ParallelOptions { MaxDegreeOfParallelism = Math.Max(1, Math.Min(6, Environment.ProcessorCount / 2)) }, (i, state) =>
                {
                    if (state.IsStopped) return;
                    parts[i] = OpenOne(paths[i], choices, newFolder, readable, progress);
                    progress((double)System.Threading.Interlocked.Increment(ref done) / paths.Count);
                });
            }
            catch (AggregateException e)
            {
                foreach (Exception x in e.Flatten().InnerExceptions) if (x is OperationCanceledException) throw new OperationCanceledException();
                throw e.Flatten().InnerExceptions[0];
            }
            var r = new Result();
            foreach (Result p in parts)
            {
                r.Levels.AddRange(p.Levels);
                r.Sounds.AddRange(p.Sounds);
                r.Failed.AddRange(p.Failed);
                r.Empty.AddRange(p.Empty);
            }
            return r;
        }

        static Result OpenOne(string path, Choices choices, Func<string> newFolder, Func<string, bool> readable, Action<double> progress)
        {
            var r = new Result();
            bool archive = !Directory.Exists(path), failed = false;
            Action<Message> log = m => { if (m.Level == Level.Error) failed = true; };
            try
            {
                if (archive && !Archives.MayHoldLevels(path, () => progress(-1)))
                {
                    r.Empty.Add(path);
                    return r;
                }
                using (var library = new Library())
                {
                    new Importer(library, log, x => progress(-1)).Import(new[] { path });
                    // From here on, what goes wrong is said by the state of the level
                    Action<Message> quiet = m => { };
                    new Analyzer(library, quiet).RunOnNew();
                    Decryptor.Run(library, quiet, null, true);
                    var sounds = new Dictionary<string, string>();
                    foreach (ContentSource s in library.Sources)
                        foreach (Track t in Tracks.Of(s, choices).Where(x => x.Chart != null))
                        {
                            progress(-1);
                            r.Levels.Add(Package.Prepare(t, newFolder(), log, sounds, readable));
                            if (t.Music != null) continue;
                            foreach (ContentFile f in t.Candidates.Where(x => !x.OnDisk && !readable(x.Origin) && !sounds.ContainsKey(x.Identity.Sound)))
                            {
                                string folder = newFolder(), copy = Path.Combine(folder, Paths.Clean(f.Name));
                                Directory.CreateDirectory(folder);
                                File.WriteAllBytes(copy, f.ReadAll());
                                sounds[f.Identity.Sound] = copy;
                                r.Sounds.Add(copy);
                            }
                        }
                }
            }
            catch (SaveException) { failed = true; }
            catch (Exception e)
            {
                // The disk is full: nothing else will go better
                if (!Paths.IsDiskError(e) || (e.HResult & 0xFFFF) == 112) throw;
                failed = true;
            }
            if (failed && archive) r.Failed.Add(path);
            else if (archive && r.Levels.Count == 0) r.Empty.Add(path);
            return r;
        }

        /// <summary>The digest of the sound of an MP3, without its tags: a file of the disk, or of a ZIP of the disk ("C:\\x\\pack.zip\\music\\a.mp3"). Empty if it cannot be read.</summary>
        public static string SoundOf(string path)
        {
            try
            {
                ContentFile f = null;
                if (File.Exists(Paths.Long(path)))
                {
                    var i = new FileInfo(Paths.Long(path));
                    f = new ContentFile(Path.GetFileName(path), path, path, i.Length, i.LastWriteTime);
                }
                else
                {
                    string archive = Path.GetDirectoryName(path);
                    while (!string.IsNullOrEmpty(archive) && !File.Exists(archive)) archive = Path.GetDirectoryName(archive);
                    if (string.IsNullOrEmpty(archive) || Path.GetExtension(archive).ToLowerInvariant() != ".zip") return "";
                    string inside = Paths.Unescape(path.Substring(archive.Length + 1).Replace('\\', '/'));
                    ArchivedFile a = Archives.List(archive, archive, () => { throw new InvalidDataException(); }, new Allowance(), m => { }, () => { }).FirstOrDefault(x => x.Path == inside);
                    if (a == null || a.Part == null) return "";
                    f = new ContentFile(a.Path, path, a.Part, a.Modified);
                }
                f.Identify();
                return f.Identity.Sound;
            }
            catch (SaveException) { return ""; }
            catch (Exception e)
            {
                if (!Paths.IsDiskError(e)) throw;
                return "";
            }
        }
    }
}
