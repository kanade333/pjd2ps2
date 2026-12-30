// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;

namespace PspSaveManager.Core
{
    /// <summary>A folder of our own in the temporary files, deleted at the end.</summary>
    public sealed class TemporaryFolder : IDisposable
    {
        const string Prefix = "PSPSaveManager-", Mark = "in-use";
        public readonly string Path;
        readonly FileStream inUse;

        public TemporaryFolder()
        {
            RemoveForgotten();
            Path = System.IO.Path.Combine(System.IO.Path.GetTempPath(), Prefix + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(Path);
            // Held for as long as the folder is in use; Windows removes it by itself if the program stops short
            inUse = new FileStream(System.IO.Path.Combine(Path, Mark), FileMode.CreateNew, FileAccess.Write, FileShare.None);
        }

        public void Dispose()
        {
            // The mark goes last: if a file is still held, the next start finds the folder and deletes it
            bool empty = false;
            for (int i = 0; i < 10 && !empty; i++)
            {
                if (i > 0) System.Threading.Thread.Sleep(50);
                empty = Empty(Path);
            }
            inUse.Dispose();
            // Windows may hold a folder for a moment after its last file is gone
            for (int i = 0; empty && i < 10 && !Delete(Path); i++) System.Threading.Thread.Sleep(50);
        }

        static bool Empty(string path)
        {
            bool all = true;
            foreach (FileSystemInfo f in new DirectoryInfo(path).GetFileSystemInfos())
                if (f.Name != Mark) all &= Delete(f.FullName);
            return all;
        }

        /// <summary>What a program that was stopped short has left. A folder still in use has a mark that cannot be deleted.</summary>
        static void RemoveForgotten()
        {
            foreach (string d in Directory.GetDirectories(System.IO.Path.GetTempPath(), Prefix + "*"))
            {
                string mark = System.IO.Path.Combine(d, Mark);
                if (!File.Exists(mark))
                {
                    // Being made at this very moment, not one of ours, or an empty one that Windows was still holding
                    if (Directory.GetCreationTime(d) < DateTime.Now.AddMinutes(-1) && Directory.GetFileSystemEntries(d).Length == 0) Delete(d);
                    continue;
                }
                try { using (new FileStream(mark, FileMode.Open, FileAccess.Write, FileShare.None)) { } }
                catch (IOException) { continue; }
                catch (UnauthorizedAccessException) { continue; }
                if (Empty(d)) Delete(d);
            }
        }

        static bool Delete(string path)
        {
            // What an archive held may have a very long path
            path = Paths.Long(path);
            try
            {
                if (File.Exists(path))
                {
                    File.SetAttributes(path, FileAttributes.Normal);
                    File.Delete(path);
                    return true;
                }
                // An archive can hold read-only files, which Windows refuses to delete
                MakeWritable(new DirectoryInfo(path));
                Directory.Delete(path, true);
                return true;
            }
            catch (IOException) { return false; }
            catch (UnauthorizedAccessException) { return false; }
        }

        static void MakeWritable(DirectoryInfo folder)
        {
            foreach (FileSystemInfo f in folder.GetFileSystemInfos())
            {
                // Never through a link: it could lead to the user's files
                if ((f.Attributes & FileAttributes.ReparsePoint) != 0) continue;
                if (f is DirectoryInfo) MakeWritable((DirectoryInfo)f);
                f.Attributes = f is DirectoryInfo ? FileAttributes.Directory : FileAttributes.Normal;
            }
        }
    }

    /// <summary>A part of a stream, as a stream of its own.</summary>
    sealed class Slice : Stream
    {
        readonly Stream inner;
        readonly long start, length;
        long at;

        public Slice(Stream inner, long start, long length)
        {
            if (start < 0 || length < 0 || start > inner.Length - length) throw new InvalidDataException();
            this.inner = inner;
            this.start = start;
            this.length = length;
        }

        public override bool CanRead { get { return true; } }
        public override bool CanSeek { get { return true; } }
        public override bool CanWrite { get { return false; } }
        public override long Length { get { return length; } }
        public override long Position { get { return at; } set { at = value; } }

        public override int Read(byte[] b, int offset, int count)
        {
            if (at >= length) return 0;
            inner.Position = start + at;
            int n = inner.Read(b, offset, (int)Math.Min(count, length - at));
            at += n;
            return n;
        }

        public override long Seek(long offset, SeekOrigin origin) { return at = origin == SeekOrigin.Begin ? offset : origin == SeekOrigin.Current ? at + offset : length + offset; }
        public override void Flush() { }
        public override void SetLength(long value) { throw new NotSupportedException(); }
        public override void Write(byte[] b, int offset, int count) { throw new NotSupportedException(); }

        protected override void Dispose(bool all)
        {
            if (all) inner.Dispose();
            base.Dispose(all);
        }
    }

    /// <summary>One file of a ZIP, read where it is each time it is needed. The archive is only open while it is read.</summary>
    public sealed class Packed
    {
        readonly Func<Stream> archive;
        readonly long header, packed;
        readonly bool stored;
        public readonly long Size;
        public readonly uint Crc;

        public Packed(Func<Stream> archive, long header, long packed, long size, uint crc, bool stored)
        {
            this.archive = archive;
            this.header = header;
            this.packed = packed;
            this.stored = stored;
            Size = size;
            Crc = crc;
        }

        /// <summary>Not compressed: its bytes can be read in any order.</summary>
        public bool Stored { get { return stored; } }

        public Stream Open()
        {
            Stream s = archive();
            try
            {
                var h = new byte[30];
                s.Position = header;
                for (int n = 0, r; n < 30; n += r) if ((r = s.Read(h, n, 30 - n)) <= 0) throw new InvalidDataException();
                if (BitConverter.ToUInt32(h, 0) != 0x04034B50) throw new InvalidDataException();
                var part = new Slice(s, header + 30 + BitConverter.ToUInt16(h, 26) + BitConverter.ToUInt16(h, 28), packed);
                return stored ? (Stream)part : new DeflateStream(part, CompressionMode.Decompress);
            }
            catch
            {
                s.Dispose();
                throw;
            }
        }

        /// <param name="good">False if these are not the bytes that were put in the archive.</param>
        public byte[] ReadAll(out bool good)
        {
            var d = new byte[Size];
            using (Stream s = Open())
            {
                int n = 0, r;
                while (n < d.Length && (r = s.Read(d, n, d.Length - n)) > 0) n += r;
                // The size that an entry announces may be a lie: never read more
                if (n < d.Length || s.ReadByte() >= 0) throw new InvalidDataException();
            }
            good = Crc32.Of(d, 0, d.Length) == Crc;
            return d;
        }

        /// <returns>False if these are not the bytes that were put in the archive.</returns>
        public bool CopyTo(string path)
        {
            using (Stream from = Open()) using (var to = new FileStream(path, FileMode.CreateNew, FileAccess.Write)) return Archives.CopyAtMost(from, to, Size) == Crc;
        }
    }

    /// <summary>A file found in an archive: where to read it in a ZIP, or its copy for the other kinds.</summary>
    public sealed class ArchivedFile
    {
        public string Path, Copy;
        public Packed Part;
        public long Size;
        public DateTime Modified;
    }

    /// <summary>What one thing added by the user may hold in all, whatever the archives inside it say: some are made to fill a disk.</summary>
    public sealed class Allowance
    {
        long bytes = 32L << 30;
        int files = 200000;

        public void Take(int n, long size, string name)
        {
            if ((files -= n) < 0 || (bytes -= size) < 0) throw new SaveException(Code.ArchiveTooBig, name);
        }
    }

    /// <summary>ZIP by itself; 7z, RAR and TAR with the library that Windows 10 and 11 use for them (see OtherArchive). The archive itself is only read.</summary>
    public static class Archives
    {
        const long MaxTotal = 4L << 30;
        const int MaxEntries = 20000, Method0 = 0, Deflate = 8;
        static readonly string[] Others = { ".7z", ".rar", ".tar", ".tgz", ".gz", ".xz", ".bz2" };

        public static bool IsArchiveName(string path)
        {
            string e = Path.GetExtension(path).ToLowerInvariant();
            return e == ".zip" || Others.Contains(e);
        }

        /// <param name="path">The archive on the disk: the one of the user, or the copy of one that was in another.</param>
        /// <param name="name">What to call it.</param>
        /// <param name="copy">Gives the path of each new copy.</param>
        /// <param name="alive">Called now and then: it stops everything by throwing.</param>
        public static List<ArchivedFile> List(string path, string name, Func<string> copy, Allowance allowance, Action<Message> log, Action alive)
        {
            return Path.GetExtension(name).ToLowerInvariant() == ".zip" ? ListZip(path, name, copy, allowance, log, alive) : CopyOthers(path, name, copy, allowance, log, alive);
        }

        /// <summary>Whether it may hold a level. The names say so, and they are read much faster than the rest. True when they cannot be read: opening it will say why.</summary>
        public static bool MayHoldLevels(string path, Action alive)
        {
            IEnumerable<string> names;
            if (Path.GetExtension(path).ToLowerInvariant() == ".zip")
            {
                List<Entry> list;
                using (Stream s = Reading(path)) list = ReadDirectory(s);
                if (list == null) return true;
                names = list.Select(e => e.Name);
            }
            else
            {
                var found = new List<string>();
                try
                {
                    using (var a = new OtherArchive(path)) while (a.Next())
                    {
                        alive();
                        if (a.IsFile) found.Add(a.Name);
                    }
                }
                catch (SaveException) { return true; }
                catch (InvalidDataException) { return true; }
                names = found;
            }
            return names.Select(n => n.Substring(n.LastIndexOfAny(new[] { '/', '\\' }) + 1)).Any(n => string.Equals(n, "SECURE.BIN", StringComparison.OrdinalIgnoreCase) || IsArchiveName(n));
        }

        // ---- ZIP

        struct Entry
        {
            public string Name;
            public uint Crc;
            public bool Locked;
            public int Method;
            public long Packed, Size, Header;
            public DateTime Modified;
        }

        static Stream Reading(string path) { return new FileStream(Paths.Long(path), FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete); }

        static List<ArchivedFile> ListZip(string archive, string name, Func<string> copy, Allowance allowance, Action<Message> log, Action alive)
        {
            var found = new List<ArchivedFile>();
            List<Entry> list;
            using (Stream s = Reading(archive)) list = ReadDirectory(s);
            if (list == null) throw new SaveException(Code.ArchiveUnreadable, name, "directory");
            if (list.Count > MaxEntries || list.Any(e => e.Size < 0 || e.Size > MaxTotal) || list.Sum(e => e.Size) > MaxTotal) throw new SaveException(Code.ArchiveTooBig, name);
            allowance.Take(list.Count, list.Sum(e => e.Size), name);
            foreach (Entry e in list)
            {
                alive();
                string path = e.Name.Replace('\\', '/').TrimStart('/');
                if (path.EndsWith("/") || path.Length == 0) continue;
                if (path.Split('/').Any(x => x == ".." || x == "." || x.Length == 0)) { log(new Message(Level.Warning, Code.ArchiveBadName, name, path)); continue; }
                if (e.Locked) { log(new Message(Level.Error, Code.ArchiveLockedFile, name, path)); continue; }
                var f = new ArchivedFile { Path = path, Modified = e.Modified, Size = e.Size };
                if (e.Method == Method0 || e.Method == Deflate) f.Part = new Packed(() => Reading(archive), e.Header, e.Packed, e.Size, e.Crc, e.Method == Method0);
                else if (!CopyWithNet(archive, list.IndexOf(e), f.Copy = copy(), e)) { log(new Message(Level.Error, Code.ArchiveBadFile, name, path)); continue; }
                found.Add(f);
            }
            return found;
        }

        /// <summary>The rare ways to compress that only the ZIP reader of .NET knows.</summary>
        static bool CopyWithNet(string archive, int index, string copy, Entry e)
        {
            try
            {
                using (var zip = new ZipArchive(Reading(archive), ZipArchiveMode.Read))
                using (Stream from = zip.Entries[index].Open())
                using (var to = new FileStream(copy, FileMode.CreateNew, FileAccess.Write))
                    if (CopyAtMost(from, to, e.Size) != e.Crc) return false;
                File.SetLastWriteTime(copy, e.Modified);
                return true;
            }
            catch (InvalidDataException) { return false; }
            catch (NotSupportedException) { return false; }
            catch (ArgumentException) { return false; }
        }

        /// <summary>
        /// The list at the end of a ZIP. .NET reads it too, but not the names that Info-ZIP writes apart (it puts "#U3010" for a Japanese
        /// character in the ordinary name), nor those in Shift-JIS, and it does not compare the checksums.
        /// </summary>
        static List<Entry> ReadDirectory(Stream s)
        {
            var end = new byte[Math.Min(s.Length, 65557)];
            Read(s, s.Length - end.Length, end);
            int e = end.Length - 22;
            while (e >= 0 && BitConverter.ToUInt32(end, e) != 0x06054B50) e--;
            if (e < 0) return null;
            int count = BitConverter.ToUInt16(end, e + 10);
            long size = BitConverter.ToUInt32(end, e + 12), at = BitConverter.ToUInt32(end, e + 16);
            bool big = false;
            if (at == 0xFFFFFFFF || size == 0xFFFFFFFF || count == 0xFFFF)
            {
                // ZIP64
                if (e < 20 || BitConverter.ToUInt32(end, e - 20) != 0x07064B50) return null;
                var more = new byte[56];
                if (!Read(s, BitConverter.ToInt64(end, e - 12), more)) return null;
                size = BitConverter.ToInt64(more, 40);
                at = BitConverter.ToInt64(more, 48);
                big = true;
            }
            if (size < 0 || size > 64 << 20) return null;
            var d = new byte[size];
            if (!Read(s, at, d)) return null;
            var r = new List<Entry>();
            for (int p = 0; p + 46 <= d.Length && BitConverter.ToUInt32(d, p) == 0x02014B50;)
            {
                int flags = BitConverter.ToUInt16(d, p + 8), name = BitConverter.ToUInt16(d, p + 28), extra = BitConverter.ToUInt16(d, p + 30), comment = BitConverter.ToUInt16(d, p + 32);
                if (p + 46 + name + extra > d.Length) return null;
                var x = new Entry { Name = Name(d, p + 46, name, extra, (flags & 0x800) != 0), Crc = BitConverter.ToUInt32(d, p + 16), Locked = (flags & 1) != 0, Method = BitConverter.ToUInt16(d, p + 10),
                    Packed = BitConverter.ToUInt32(d, p + 20), Size = BitConverter.ToUInt32(d, p + 24), Header = BitConverter.ToUInt32(d, p + 42), Modified = Date(BitConverter.ToUInt32(d, p + 12)) };
                if (!Widen(ref x, d, p + 46 + name, extra)) return null;
                r.Add(x);
                p += 46 + name + extra + comment;
            }
            return big || r.Count == count ? r : null;
        }

        /// <summary>The sizes that do not fit in 32 bits are written further on.</summary>
        static bool Widen(ref Entry e, byte[] d, int p, int extra)
        {
            if (e.Size != 0xFFFFFFFF && e.Packed != 0xFFFFFFFF && e.Header != 0xFFFFFFFF) return true;
            for (int x = p; x + 4 <= p + extra;)
            {
                int id = BitConverter.ToUInt16(d, x), n = BitConverter.ToUInt16(d, x + 2), at = x + 4, stop = Math.Min(x + 4 + n, p + extra);
                if (id == 1)
                {
                    if (e.Size == 0xFFFFFFFF) { if (at + 8 > stop) return false; e.Size = BitConverter.ToInt64(d, at); at += 8; }
                    if (e.Packed == 0xFFFFFFFF) { if (at + 8 > stop) return false; e.Packed = BitConverter.ToInt64(d, at); at += 8; }
                    if (e.Header == 0xFFFFFFFF) { if (at + 8 > stop) return false; e.Header = BitConverter.ToInt64(d, at); }
                    return true;
                }
                x += 4 + n;
            }
            return false;
        }

        static DateTime Date(uint d)
        {
            int day = (int)(d >> 16 & 31), month = (int)(d >> 21 & 15), hour = (int)(d >> 11 & 31), minute = (int)(d >> 5 & 63), second = (int)(d & 31) * 2;
            try { return new DateTime(1980 + (int)(d >> 25), month, day, hour, minute, Math.Min(second, 59)); }
            catch (ArgumentException) { return new DateTime(1980, 1, 1); }
        }

        static string Name(byte[] d, int p, int length, int extra, bool utf8)
        {
            for (int x = p + length; x + 4 <= p + length + extra;)
            {
                int id = BitConverter.ToUInt16(d, x), n = BitConverter.ToUInt16(d, x + 2);
                // The real name, if it goes with the ordinary one
                if (id == 0x7075 && n > 5 && x + 4 + n <= p + length + extra && BitConverter.ToUInt32(d, x + 5) == Crc32.Of(d, p, length)) return Encoding.UTF8.GetString(d, x + 9, n - 5);
                x += 4 + n;
            }
            return Paths.Unescape(utf8 ? Encoding.UTF8.GetString(d, p, length) : Decode(d, p, length));
        }

        /// <summary>A name that does not say how it is written.</summary>
        internal static string Decode(byte[] d, int p, int length)
        {
            foreach (Encoding e in new Encoding[] { new UTF8Encoding(false, true), TextReading.Japanese })
                try { return e.GetString(d, p, length); }
                catch (DecoderFallbackException) { }
            return Encoding.GetEncoding(437).GetString(d, p, length);
        }

        static bool Read(Stream s, long at, byte[] d)
        {
            if (at < 0 || at + d.Length > s.Length) return false;
            s.Position = at;
            int n = 0, r;
            while (n < d.Length && (r = s.Read(d, n, d.Length - n)) > 0) n += r;
            return n == d.Length;
        }

        /// <summary>The size an entry announces may be a lie: never write more.</summary>
        internal static uint CopyAtMost(Stream from, Stream to, long max)
        {
            var b = new byte[81920];
            uint crc = 0;
            int n;
            while ((n = from.Read(b, 0, b.Length)) > 0)
            {
                if ((max -= n) < 0) throw new InvalidDataException();
                to.Write(b, 0, n);
                crc = Crc32.Update(crc, b, 0, n);
            }
            return crc;
        }

        // ---- the others

        static List<ArchivedFile> CopyOthers(string archive, string name, Func<string> copy, Allowance allowance, Action<Message> log, Action alive)
        {
            var found = new List<ArchivedFile>();
            long left = MaxTotal;
            try
            {
                using (var a = new OtherArchive(archive))
                {
                    while (a.Next())
                    {
                        alive();
                        if (!a.IsFile) continue;
                        string path = a.Name.Replace('\\', '/').TrimStart('/');
                        if (path.Split('/').Any(x => x == ".." || x == "." || x.Length == 0) || path.Contains(":")) { log(new Message(Level.Warning, Code.ArchiveBadName, name, path)); continue; }
                        if (a.Locked) { log(new Message(Level.Error, Code.ArchiveLockedFile, name, path)); continue; }
                        if (found.Count >= MaxEntries) throw new SaveException(Code.ArchiveTooBig, name);
                        allowance.Take(1, 0, name);
                        var f = new ArchivedFile { Path = path, Copy = copy(), Modified = a.Modified };
                        // What the archive says of its size may be a lie: what comes out is counted
                        bool whole = a.CopyTo(f.Copy, n =>
                        {
                            alive();
                            allowance.Take(0, n, name);
                            if ((left -= n) < 0) throw new SaveException(Code.ArchiveTooBig, name);
                        });
                        if (!whole) { log(new Message(Level.Error, Code.ArchiveBadFile, name, path)); continue; }
                        f.Size = new FileInfo(f.Copy).Length;
                        found.Add(f);
                    }
                    if (a.IsCut(archive)) log(new Message(Level.Error, Code.ArchiveCut, name));
                }
            }
            catch (InvalidDataException e)
            {
                // Cut or damaged: what came before is good, each file has its own sum
                if (found.Count == 0) throw new SaveException(Code.ArchiveUnreadable, name, e.Message);
                log(new Message(Level.Error, Code.ArchiveUnreadable, name, e.Message));
            }
            return found;
        }
    }
}
