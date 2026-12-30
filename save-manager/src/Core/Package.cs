// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace PspSaveManager.Core
{
    /// <summary>
    /// What is worth keeping of a pack, and nothing else:
    ///   [save]/SECURE.BIN, PARAM.SFO, pictures     readable
    ///   [title].mp3                                the music of each level, once
    ///   readme.txt                                 whatever its name, for the authors
    /// The files the user added are only read.
    /// </summary>
    public sealed class Package
    {
        const long MaxText = 1 << 20;

        /// <summary>With their path in the folder of the pack.</summary>
        public readonly List<Item> Items = new List<Item>();
        public readonly List<ShelfLevel> Levels = new List<ShelfLevel>();
        /// <summary>The files of the pack that are in it, decrypted or not.</summary>
        public readonly HashSet<ContentFile> Kept = new HashSet<ContentFile>();
        readonly HashSet<string> used = new HashSet<string>(StringComparer.OrdinalIgnoreCase);

        /// <param name="tracks">The levels of this pack, with their music.</param>
        /// <param name="oneSound">The library records which music goes with which level: one copy is enough. Other tools only have the titles.</param>
        public static Package Of(ContentSource source, List<Track> tracks, bool oneSound, Action<Message> log)
        {
            var p = new Package();
            var folders = new Dictionary<SaveEntry, string>();
            foreach (SaveEntry s in source.Saves)
            {
                var data = s.Files.Where(f => f.State != FileState.Companion).ToList();
                var readable = data.Where(f => f.Decrypted != null || f.State != FileState.Encrypted && f.State != FileState.TooShort && f.State != FileState.New).ToList();
                if (readable.Count == 0 || readable.Count < data.Count)
                {
                    log(new Message(Level.Warning, Code.PackLocked, s.Name));
                    if (readable.Count == 0) continue;
                }
                string folder = folders[s] = p.Free(Paths.Clean(s.Name), "");
                foreach (SaveFile f in s.Files.Where(x => x.State == FileState.Companion || readable.Contains(x)))
                {
                    ContentFile made = f.Decrypted == null ? null : source.Files.FirstOrDefault(x => x.Derived && x.Path == f.Content.Path + ".decrypted");
                    p.Add(made ?? f.Content, folder + "/" + Paths.Clean(f.Name));
                    p.Kept.Add(f.Content);
                }
            }
            foreach (Track t in tracks.Where(x => x.Chart != null))
            {
                string folder;
                if (t.Save == null || !folders.TryGetValue(t.Save, out folder))
                {
                    // A level without its PARAM.SFO
                    folder = p.Free(Paths.TitleAsName(t.Original).Length > 0 ? Paths.TitleAsName(t.Original) : "SECURE", "");
                    p.Add(t.Chart, folder + "/SECURE.BIN");
                    p.Kept.Add(t.Chart);
                }
                p.Levels.Add(new ShelfLevel { Folder = folder, Title = t.Title, Original = t.Original, EditName = t.EditName, Digest = t.Digest, Seconds = t.Seconds, Notes = t.Notes, Chosen = t.Link == MusicLink.Chosen,
                    Sound = t.Music == null ? "" : t.Music.Identity.Sound, Music = p.AddMusic(t, oneSound) });
            }
            // While a level waits for its music, every sound it may be stays
            bool waiting = p.Levels.Any(l => l.Music.Length == 0), alone = !source.Saves.Any() && tracks.Count == 0;
            var sounds = new HashSet<string>(p.Items.Select(i => i.File.Identity.Sound).Where(s => s.Length > 0));
            foreach (ContentFile f in source.Files.Where(x => !x.Derived && x.Save == null && !x.IsProgram && !p.Kept.Contains(x)))
            {
                string format = f.Identity.Format;
                bool sound = f.Identity.Category == Category.Music || f.Identity.Category == Category.Audio;
                if ((format == "Text" || format == "HTML") && f.Size <= MaxText || sound && waiting && (f.Identity.Sound.Length == 0 || sounds.Add(f.Identity.Sound)) || alone && f.IsCustom)
                {
                    p.Add(f, alone ? Paths.CleanPath(f.Path) : p.Free(Paths.Clean(Path.GetFileNameWithoutExtension(f.Name)), Path.GetExtension(f.Name)));
                    p.Kept.Add(f);
                }
            }
            int left = source.Files.Count(f => !f.Derived && !p.Kept.Contains(f));
            if (left > 0) log(new Message(Level.Info, Code.PackLeft, source.Name, left));
            return p;
        }

        void Add(ContentFile f, string path)
        {
            used.Add(path);
            Items.Add(new Item(f, path));
        }

        /// <summary>The first name of this kind that nothing has.</summary>
        string Free(string name, string extension)
        {
            string r = name + extension;
            for (int i = 2; !used.Add(r); i++) r = name + " (" + i + ")" + extension;
            return r;
        }

        string AddMusic(Track t, bool oneSound)
        {
            if (t.Music == null) return "";
            Kept.Add(t.Music);
            string title = Paths.TitleAsName(t.Original), name = title.Length > 0 ? title : Paths.Clean(Path.GetFileNameWithoutExtension(t.Music.Name));
            Item same = Items.FirstOrDefault(i => i.File.Identity.Sound == t.Music.Identity.Sound && (oneSound || string.Equals(i.Path, name + ".mp3", StringComparison.OrdinalIgnoreCase)));
            if (same != null) return same.Path;
            string path = Free(name, ".mp3");
            Items.Add(new Item(t.Music, path));
            return path;
        }

        /// <summary>
        /// Puts a level in a folder of the disk, the way the program that makes the discs reads it. Nothing is written for a level of the library, which is
        /// already like this, nor for a sound file of the user, which is read where it is.
        /// </summary>
        /// <param name="sounds">The sounds that were written so far: several levels often have the same music.</param>
        /// <param name="readable">What the other program can read by itself, among the files of archives.</param>
        public static DiscLevel Prepare(Track t, string folder, Action<Message> log, IDictionary<string, string> sounds = null, Func<string, bool> readable = null)
        {
            if (t.Chart == null) throw new SaveException(Code.PackNotReady, t.Shown);
            var r = new DiscLevel { Digest = t.Digest, Title = t.Title, Original = t.Original, Raw = t.Digest, Chosen = t.Link == MusicLink.Chosen };
            if (t.Kept != null)
            {
                r.Folder = Path.Combine(t.Entry.Folder, t.Kept.Folder.Replace('/', '\\'));
                if (t.Music != null) r.Music = t.Music.LocalPath;
                return r;
            }
            string there = null;
            if (t.Music == null) there = "";
            else if (t.Music.OnDisk || readable != null && readable(t.Music.Origin)) there = t.Music.Origin;
            else if (sounds != null) lock (sounds) sounds.TryGetValue(t.Music.Identity.Sound, out there);
            // As it was in the pack: that is how the other program knows it
            SaveFile raw = t.Save == null || !t.Chart.Derived ? null : t.Save.Files.FirstOrDefault(f => t.Chart.Path == f.Content.Path + ".decrypted");
            if (raw != null) r.Raw = DivaLevel.DigestOf(raw.Data);
            var p = new Package();
            string name = t.Save == null ? "SECURE" : Paths.Clean(t.Save.Name);
            if (t.Save != null)
                foreach (SaveFile f in t.Save.Files.Where(x => x.Content != t.Chart && x.State == FileState.Companion)) p.Add(f.Content, name + "/" + Paths.Clean(f.Name));
            p.Add(t.Chart, name + "/SECURE.BIN");
            // Under its own name: several levels may share it
            if (there == null) p.Add(t.Music, p.Free(Paths.Clean(Path.GetFileNameWithoutExtension(t.Music.Name)), ".mp3"));
            Directory.CreateDirectory(folder);
            Extraction done = Extractor.Run(p.Items, folder, m => { if (m.Level == Level.Error) log(m); }, null);
            if (done.Failed > 0) throw new SaveException(Code.PackNotReady, t.Shown);
            r.Folder = Path.Combine(folder, name);
            r.Music = there ?? done.Written[p.Items[p.Items.Count - 1]];
            if (there == null && sounds != null) lock (sounds) sounds[t.Music.Identity.Sound] = r.Music;
            return r;
        }
    }
}
