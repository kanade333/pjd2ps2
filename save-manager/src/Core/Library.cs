// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace PspSaveManager.Core
{
    public enum FileState
    {
        /// <summary>Not looked at yet.</summary>
        New,
        /// <summary>Encrypted by the console, as PARAM.SFO says.</summary>
        Encrypted,
        /// <summary>PARAM.SFO says encrypted, but the content is readable: it was decrypted in place.</summary>
        AlreadyDecrypted,
        /// <summary>The save was never encrypted.</summary>
        NotEncrypted,
        /// <summary>Icon, picture, sound, PARAM.SFO: never encrypted.</summary>
        Companion,
        /// <summary>Too short to hold anything.</summary>
        TooShort,
        /// <summary>No PARAM.SFO, and nothing recognizable.</summary>
        Unknown
    }

    public enum Integrity
    {
        NotChecked,
        /// <summary>The hash of PARAM.SFO matches, with a proven key.</summary>
        Verified,
        /// <summary>No hash to compare with, but decrypting gives readable data.</summary>
        ReadableOnly,
        /// <summary>The hash does not match: damaged file, or another key.</summary>
        Failed,
        /// <summary>There is a hash, but no proven key to check it with.</summary>
        NeedsKey,
        /// <summary>PARAM.SFO holds no hash for this file.</summary>
        NoHash
    }

    public enum KeyOrigin { None, NotNeeded, Typed, Program, SeveralFiles, Content }

    /// <summary>A game key, and what proves it.</summary>
    public sealed class KeyProof
    {
        public readonly byte[] Key;
        public readonly KeyOrigin Origin;
        /// <summary>Name of the program it was found in, if that is the proof.</summary>
        public readonly string Where;
        public readonly long Offset;

        public KeyProof(byte[] key, KeyOrigin origin, string where = "", long offset = 0)
        {
            Key = key;
            Origin = origin;
            Where = where;
            Offset = offset;
        }
    }

    public sealed class SaveFile
    {
        /// <summary>Name inside the save.</summary>
        public readonly string Name;
        /// <summary>Where it comes from; for a file in an archive, the path of the archive then the path inside.</summary>
        public readonly string Source;
        /// <summary>The file on the disk: the archive itself for a file in an archive.</summary>
        public readonly string DiskPath;
        /// <summary>From this size on, a file is read again each time: pictures would fill the memory.</summary>
        public const int Kept = 65536;
        readonly byte[] data;
        public byte[] Data { get { return data ?? Content.ReadAll(); } }
        public long Size { get { return data != null ? data.Length : Content.Size; } }
        public readonly DateTime Modified;

        public FileState State;
        public Integrity Integrity;
        public CryptMode Mode;
        public KeyProof Key;
        public byte[] Decrypted;
        /// <summary>The same file among everything that was added.</summary>
        public ContentFile Content;

        /// <param name="data">Null: read from Content.</param>
        public SaveFile(string name, string source, string diskPath, byte[] data, DateTime modified)
        {
            Name = name;
            Source = source;
            DiskPath = diskPath;
            this.data = data;
            Modified = modified;
        }

        public bool CanDecrypt
        {
            get { return State == FileState.Encrypted && (Integrity == Integrity.Verified || Integrity == Integrity.ReadableOnly) && (Key != null || Mode == CryptMode.Mode1); }
        }

        public void Forget()
        {
            State = FileState.New;
            Integrity = Integrity.NotChecked;
            Mode = CryptMode.None;
            Key = null;
            Decrypted = null;
        }
    }

    public enum SaveStatus { New, Readable, Ready, NeedsKey, Damaged, Partial, Decrypted, Invalid }

    /// <summary>One save: a folder with its PARAM.SFO, or files added without one.</summary>
    public sealed class SaveEntry
    {
        public readonly string Folder;
        public readonly List<SaveFile> Files = new List<SaveFile>();

        public ParamSfo Sfo;
        public Code? SfoError;
        public SfoIntegrity SfoIntegrity;
        public bool Analyzed;
        /// <summary>Files that PARAM.SFO declares and that are not there.</summary>
        public readonly List<string> Missing = new List<string>();

        public SaveEntry(string folder) { Folder = folder; }

        public SaveFile Find(string name) { return Files.FirstOrDefault(f => string.Equals(f.Name, name, StringComparison.OrdinalIgnoreCase)); }

        public bool HasSfo { get { return Find("PARAM.SFO") != null; } }

        /// <summary>Name to show and to use in the ZIP.</summary>
        public string Name
        {
            get
            {
                if (!HasSfo && Files.Count == 1) return Files[0].Name;
                string n = Folder.TrimEnd('\\', '/');
                int cut = n.LastIndexOfAny(new[] { '\\', '/' });
                n = cut >= 0 ? n.Substring(cut + 1) : n;
                return n.Length > 0 && !n.EndsWith(":") ? n : Sfo != null && Sfo.Directory.Length > 0 ? Sfo.Directory : "PSP";
            }
        }

        /// <summary>The game: "ULJM05472" from the save directory "ULJM05472MAIN00". Empty when it is not known.</summary>
        public string GameId
        {
            get
            {
                string d = Sfo != null && Sfo.Directory.Length >= 9 ? Sfo.Directory : Name;
                Match m = Program.IdPattern.Match(d);
                return m.Success && m.Index == 0 ? m.Value : "";
            }
        }

        public SaveStatus Status
        {
            get
            {
                if (!Analyzed) return SaveStatus.New;
                var data = Files.Where(f => f.State != FileState.Companion).ToList();
                bool damaged = Missing.Count > 0 || SfoIntegrity == SfoIntegrity.Altered || data.Any(f => f.Integrity == Integrity.Failed || f.State == FileState.TooShort);
                int decrypted = data.Count(f => f.Decrypted != null), encrypted = data.Count(f => f.State == FileState.Encrypted);
                if (decrypted > 0) return decrypted == encrypted && !damaged && !(HasSfo && Sfo == null) ? SaveStatus.Decrypted : SaveStatus.Partial;
                if (HasSfo && Sfo == null) return SaveStatus.Invalid;
                if (damaged) return SaveStatus.Damaged;
                if (encrypted > 0) return data.Any(f => f.CanDecrypt) ? SaveStatus.Ready : SaveStatus.NeedsKey;
                return data.Count > 0 && data.All(f => f.State == FileState.Unknown) || data.Count == 0 && !HasSfo ? SaveStatus.Invalid : SaveStatus.Readable;
            }
        }
    }

    public enum ProgramKind { None, Elf, Encrypted, Package }

    /// <summary>A game's program (EBOOT.BIN), used only to look for the key of its saves.</summary>
    public sealed class Program
    {
        public static readonly Regex IdPattern = new Regex("(?:U[CL][AEJKU][BMPSTX]|NP[AEHJKU][A-Z])[0-9]{5}", RegexOptions.CultureInvariant);

        public readonly string Source;
        public readonly ProgramKind Kind;
        public readonly string GameId;
        readonly byte[] data;

        public Program(string source, byte[] data)
        {
            Source = source;
            Kind = KindOf(data);
            this.data = data;
            // Latin-1 keeps one character per byte. The program names its own game more often than any other
            GameId = Kind == ProgramKind.Encrypted ? "" : IdPattern.Matches(Encoding.GetEncoding(28591).GetString(data)).Cast<Match>()
                .GroupBy(m => m.Value).OrderByDescending(g => g.Count()).ThenBy(g => g.Key, StringComparer.Ordinal).Select(g => g.Key).FirstOrDefault() ?? "";
        }

        public string Name { get { return Source.Substring(Source.LastIndexOfAny(new[] { '\\', '/' }) + 1); } }
        public byte[] Data { get { return data; } }

        public static ProgramKind KindOf(byte[] d)
        {
            if (d.Length < 0x34) return ProgramKind.None;
            if (d[0] == 0x7F && d[1] == 'E' && d[2] == 'L' && d[3] == 'F') return ProgramKind.Elf;
            if (d[0] == '~' && d[1] == 'P' && d[2] == 'S' && d[3] == 'P') return ProgramKind.Encrypted;
            if (d[0] != 0 || d[1] != 'P' || d[2] != 'B' || d[3] != 'P') return ProgramKind.None;
            // EBOOT.PBP: its seventh part is the program
            long program = BitConverter.ToUInt32(d, 8 + 6 * 4);
            return program + 4 <= d.Length && d[program] == '~' ? ProgramKind.Encrypted : ProgramKind.Package;
        }

        public int Find(byte[] key) { return Kind == ProgramKind.Elf || Kind == ProgramKind.Package ? Bytes.IndexOf(data, key) : -1; }
    }

    /// <summary>Everything the user added. The files on the disk are only ever read.</summary>
    public sealed class Library : IDisposable
    {
        public readonly List<SaveEntry> Saves = new List<SaveEntry>();
        public readonly List<Program> Programs = new List<Program>();
        /// <summary>Everything, with its folders: what the explorer shows.</summary>
        public readonly List<ContentSource> Sources = new List<ContentSource>();
        /// <summary>Where each save is in the list, by its folder: with thousands of them, looking for it each time would take longer than reading it.</summary>
        readonly Dictionary<string, int> places = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        TemporaryFolder copies;
        int copy;

        /// <summary>Adds a save, or puts it in the place of the one that was read from the same folder before.</summary>
        /// <returns>The place of the one before, or -1.</returns>
        internal int Put(SaveEntry save)
        {
            int at;
            if (places.TryGetValue(save.Folder, out at) && at < Saves.Count && string.Equals(Saves[at].Folder, save.Folder, StringComparison.OrdinalIgnoreCase)) Saves[at] = save;
            else
            {
                at = -1;
                places[save.Folder] = Saves.Count;
                Saves.Add(save);
            }
            return at;
        }

        /// <summary>Takes one thing out of the list. Its files stay where they are.</summary>
        public void Remove(ContentSource source)
        {
            var gone = new HashSet<SaveEntry>(source.Saves);
            Sources.Remove(source);
            Saves.RemoveAll(gone.Contains);
            places.Clear();
            for (int i = 0; i < Saves.Count; i++) places[Saves[i].Folder] = i;
        }

        public bool IsEmpty { get { return Saves.Count == 0 && Programs.Count == 0 && Sources.Count == 0; } }

        /// <summary>A new path for a copy taken out of an archive. All of them go away with the list.</summary>
        public string NewCopy()
        {
            lock (this)
            {
                if (copies == null) copies = new TemporaryFolder();
                return Path.Combine(copies.Path, (++copy).ToString("D6"));
            }
        }

        public void Clear()
        {
            Saves.Clear();
            places.Clear();
            Programs.Clear();
            Sources.Clear();
            if (copies != null) copies.Dispose();
            copies = null;
        }

        public void Dispose() { Clear(); }
    }
}
