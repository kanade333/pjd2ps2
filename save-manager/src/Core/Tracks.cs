// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading.Tasks;

namespace PspSaveManager.Core
{
    public enum TrackState
    {
        /// <summary>The level can be read and its music is known: it can go on a disc.</summary>
        Ready,
        /// <summary>The user has to say which sound file is its music.</summary>
        NeedsMusic,
        /// <summary>Encrypted, and nothing proves a key.</summary>
        Locked,
        /// <summary>Changed, cut short, or without its PARAM.SFO.</summary>
        Damaged
    }

    /// <summary>What links a level to its music: the game itself does not record it.</summary>
    public enum MusicLink { None, Title, Only, Chosen }

    /// <summary>One custom level with its music and its name, among what was just added or in the library.</summary>
    public sealed class Track
    {
        /// <summary>What it was added with: the pack.</summary>
        public string Pack = "", PackOrigin = "";
        public ContentSource Source;
        public SaveEntry Save;
        /// <summary>For a level of the library.</summary>
        public ShelfEntry Entry;
        public ShelfLevel Kept;

        /// <summary>The level itself, readable. Null if it is not.</summary>
        public ContentFile Chart;
        DivaLevel level;
        /// <summary>Read when it is needed for a level of the library.</summary>
        public DivaLevel Level
        {
            get { return level ?? (Chart == null ? null : level = DivaLevel.Parse(Chart.ReadAll())); }
            set
            {
                level = value;
                Seconds = value.Seconds;
                Notes = value.Notes.Count;
            }
        }
        public double Seconds;
        public int Notes;
        /// <summary>The same for the same level, wherever it is.</summary>
        public string Digest = "";
        /// <summary>As the author of the level wrote it. It never changes.</summary>
        public string Original = "";
        public string EditName = "";
        /// <summary>The name the user gave it, or its own.</summary>
        public string Title = "";

        public ContentFile Music;
        public MusicLink Link;
        /// <summary>The sound files that may be its music, when the user has to choose.</summary>
        public List<ContentFile> Candidates = new List<ContentFile>();
        public TrackState State;
        /// <summary>Other levels of the list with the same content, or with the same sound.</summary>
        public Track SameLevel, SameMusic;

        public bool Renamed { get { return Title != Original; } }
        /// <summary>To call it something, even without a title.</summary>
        public string Shown { get { return Title.Length > 0 ? Title : Save != null ? Save.Name : Kept != null ? Kept.Folder : Pack; } }

        /// <summary>The seconds of the level when its music is there, and the other way round: a level may start in the middle of a song, or before it.</summary>
        public double LevelTime(double music) { return music - (Level == null ? 0 : Level.MusicStart); }
        public double MusicTime(double level) { return level + (Level == null ? 0 : Level.MusicStart); }

        public void Judge()
        {
            State = Chart == null ? (State == TrackState.Damaged ? TrackState.Damaged : TrackState.Locked) : Music == null ? TrackState.NeedsMusic : TrackState.Ready;
        }
    }

    /// <summary>Finds the levels of what was added, their music, and those that are there twice.</summary>
    public static class Tracks
    {
        /// <summary>The levels of one thing that was added.</summary>
        /// <param name="choices">What the user decided before for the same levels.</param>
        public static List<Track> Of(ContentSource source, Choices choices)
        {
            var r = new List<Track>();
            foreach (ContentFile f in source.Files.Where(x => x.Identity.Level != null && x.Identity.Format != "JSON"))
            {
                var t = new Track { Pack = source.Name, PackOrigin = source.Origin, Source = source, Save = f.Save, Chart = f, Level = f.Identity.Level, Digest = f.Identity.Level.Digest,
                    EditName = f.Identity.Level.EditName, Original = f.Identity.Level.Title };
                r.Add(t);
            }
            // Those that cannot be read are shown too, with what PARAM.SFO says of them
            foreach (SaveEntry s in source.Saves.Where(x => x.Analyzed && !r.Any(t => t.Save == x)))
            {
                SaveFile f = s.Find("SECURE.BIN");
                if (f == null ? !(s.Sfo != null && Analyzer.ShouldBeLevel(s, "SECURE.BIN")) : !Analyzer.ShouldBeLevel(s, f.Name)) continue;
                r.Add(new Track { Pack = source.Name, PackOrigin = source.Origin, Source = source, Save = s,
                    State = f == null || f.Integrity == Integrity.Failed || f.State == FileState.TooShort || f.Decrypted != null || f.State != FileState.Encrypted ? TrackState.Damaged : TrackState.Locked });
            }
            foreach (Track t in r)
            {
                string title, edit;
                if (t.Save != null && Names(t.Save.Sfo, out title, out edit))
                {
                    if (t.Original.Length == 0) t.Original = title;
                    if (t.EditName.Length == 0) t.EditName = edit;
                }
            }
            LinkAll(r, source.Files.Where(f => f.Identity.Format == "MP3" && f.Identity.Sound.Length > 0 && !f.Corrupt).ToList(), choices);
            foreach (Track t in r)
            {
                string name = choices == null || t.Digest.Length == 0 ? null : choices.TitleOf(t.Digest);
                t.Title = name ?? t.Original;
                t.Judge();
            }
            return r;
        }

        /// <summary>The editor of the game writes four lines in PARAM.SFO: a heading, the title, a heading, the name given to the level.</summary>
        public static bool Names(ParamSfo sfo, out string title, out string edit)
        {
            title = edit = "";
            string[] l = sfo == null ? new string[0] : sfo.Detail.Split('\n').Select(x => x.Trim()).ToArray();
            if (l.Length < 4) return false;
            title = l[1];
            edit = l[3];
            return true;
        }

        /// <summary>
        /// Gives its music to each level of a pack: the one the user chose, the one with its title, then the only one there is. When several could be
        /// the right one, or none, the user chooses.
        /// </summary>
        public static void LinkAll(List<Track> tracks, List<ContentFile> sounds, Choices choices)
        {
            // Several copies of one sound are one music
            var one = sounds.GroupBy(f => f.Identity.Sound).Select(g => g.First()).ToList();
            foreach (Track t in tracks)
            {
                string mine = choices == null || t.Digest.Length == 0 ? null : choices.MusicOf(t.Digest);
                ContentFile chosen = mine == null ? null : one.FirstOrDefault(f => f.Identity.Sound == mine);
                if (chosen != null)
                {
                    t.Music = chosen;
                    t.Link = MusicLink.Chosen;
                    t.Candidates = one;
                    continue;
                }
                // From its own folder up to the whole pack: a folder that holds several packs keeps the music of each one beside its level
                string folder = t.Chart != null ? t.Chart.Path : t.Save != null && t.Save.Files.Count > 0 ? t.Save.Files[0].Content.Path : "";
                List<ContentFile> nearest = null, several = null;
                do
                {
                    folder = folder.Contains("/") ? folder.Substring(0, folder.LastIndexOf('/')) : "";
                    var near = folder.Length == 0 ? one : sounds.Where(f => f.Path.StartsWith(folder + "/", StringComparison.OrdinalIgnoreCase)).GroupBy(f => f.Identity.Sound).Select(g => g.First()).ToList();
                    if (near.Count == 0) continue;
                    nearest = nearest ?? near;
                    ContentFile found = ByTitle(t, near, tracks, ref several);
                    if (found != null) t.Link = MusicLink.Title;
                    else if (near.Count == 1 && several == null && tracks.All(o => o == t || Titles.Closeness(o.Original, near[0]) <= 1))
                    {
                        found = near[0];
                        t.Link = MusicLink.Only;
                    }
                    t.Music = found;
                } while (t.Music == null && folder.Length > 0);
                // What the user chooses from: those that could be the right one, then the nearest, then the rest
                t.Candidates = (several ?? new List<ContentFile>()).Concat(nearest ?? new List<ContentFile>()).Concat(one).GroupBy(f => f.Identity.Sound).Select(g => g.First()).ToList();
            }
        }

        /// <summary>The sound that has the title of this level, if there is only one.</summary>
        static ContentFile ByTitle(Track t, List<ContentFile> near, List<Track> tracks, ref List<ContentFile> several)
        {
            var close = near.Select(f => new { File = f, Close = Titles.Closeness(t.Original, f) }).Where(x => x.Close > 0).ToList();
            if (close.Count == 0) return null;
            int most = close.Max(x => x.Close);
            var good = close.Where(x => x.Close == most).Select(x => x.File).ToList();
            // A name that only holds the title may be the one of another level, whose title says more
            if (most == 1) good.RemoveAll(f => tracks.Any(o => o != t && o.Original != t.Original && (Titles.Closeness(o.Original, f) > 1 || Titles.Closeness(o.Original, f) == 1 && o.Original.Length > t.Original.Length)));
            if (good.Count == 1) return good[0];
            if (good.Count > 1) several = several ?? good;
            return null;
        }

        /// <summary>The user says which one it is.</summary>
        public static void Choose(Track t, ContentFile sound)
        {
            t.Music = sound;
            t.Link = sound == null ? MusicLink.None : MusicLink.Chosen;
            t.Judge();
        }

        /// <summary>Marks the levels that are there twice, and those that have the same sound: tags do not count. Nothing is removed.</summary>
        public static int Compare(IEnumerable<Track> tracks)
        {
            var levels = new Dictionary<string, Track>();
            var sounds = new Dictionary<string, Track>();
            int n = 0;
            foreach (Track t in tracks)
            {
                t.SameLevel = t.SameMusic = null;
                Track other;
                if (t.Digest.Length > 0)
                {
                    if (levels.TryGetValue(t.Digest, out other)) t.SameLevel = other;
                    else levels[t.Digest] = t;
                }
                string sound = t.Music == null ? "" : t.Music.Identity.Sound;
                if (sound.Length > 0)
                {
                    // Two levels of a pack often share one file: there is nothing twice there
                    if (!sounds.TryGetValue(sound, out other)) sounds[sound] = t;
                    else if (other.Music.Origin != t.Music.Origin) t.SameMusic = other;
                }
                if (t.SameLevel != null || t.SameMusic != null) n++;
            }
            return n;
        }
    }

    /// <summary>What can go on a disc: a folder of the disk that holds the level, readable, and the file of its music.</summary>
    public sealed class DiscLevel
    {
        /// <summary>Music: empty if the user still has to say which one it is. Raw: the digest of the level as it was in its pack, encrypted or not.</summary>
        public string Folder = "", Music = "", Digest = "", Title = "", Original = "", Raw = "";
        /// <summary>The user chose this music.</summary>
        public bool Chosen;
    }

    /// <summary>The program that makes the discs, when there is one around this one.</summary>
    public interface IDisc
    {
        /// <summary>False while it cannot take any: a disc is being made.</summary>
        bool Open { get; }
        /// <summary>How many levels a disc holds, and how many are on it already.</summary>
        int Places { get; }
        int Taken { get; }
        /// <summary>The levels that are on it, by their digest.</summary>
        ICollection<string> Digests { get; }
        /// <summary>An empty folder for the files of one level, kept until the program closes.</summary>
        string NewFolder();
        void Add(IList<DiscLevel> levels);
        /// <summary>The user changed the name of a level that may be on it.</summary>
        void Rename(string digest, string title);
        event Action Changed;
    }
}
