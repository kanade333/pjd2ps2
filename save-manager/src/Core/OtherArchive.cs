// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;

namespace PspSaveManager.Core
{
    /// <summary>
    /// Reads a 7z, RAR or TAR file by file with archiveint.dll, the build of libarchive that comes with Windows 10 and 11 for its own tar.exe. That program itself
    /// is of no use here: on a computer that is not Japanese, it refuses Japanese names.
    /// </summary>
    sealed class OtherArchive : IDisposable
    {
        const string Dll = "archiveint.dll";
        const int End = 1, Warning = -20, Regular = 0x8000, Rar = 0xD0000, SevenZip = 0xE0000, Rar5 = 0x100000;

        IntPtr archive, entry;

        public OtherArchive(string path)
        {
            try { archive = archive_read_new(); }
            catch (DllNotFoundException) { throw new SaveException(Code.ArchiveNeedsTar, Path.GetFileName(path)); }
            catch (EntryPointNotFoundException) { throw new SaveException(Code.ArchiveNeedsTar, Path.GetFileName(path)); }
            archive_read_support_filter_all(archive);
            archive_read_support_format_all(archive);
            if (archive_read_open_filename_w(archive, Paths.Long(path), (UIntPtr)65536) >= Warning) return;
            string why = Problem;
            Dispose();
            throw new InvalidDataException(why);
        }

        string Problem { get { return Marshal.PtrToStringAnsi(archive_error_string(archive)) ?? "?"; } }

        /// <returns>False at the end.</returns>
        public bool Next()
        {
            int r = archive_read_next_header(archive, out entry);
            if (r == End) return false;
            if (r < Warning) throw new InvalidDataException(Problem);
            return true;
        }

        /// <summary>A RAR that is cut between two of its files looks whole to the library: only the mark of its end is missing.</summary>
        public bool IsCut(string path)
        {
            if (archive_format(archive) != Rar5) return false;
            using (var s = new FileStream(Paths.Long(path), FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
            {
                var end = new byte[Math.Min(s.Length, 4096)];
                s.Position = s.Length - end.Length;
                int n = 0, r;
                while (n < end.Length && (r = s.Read(end, n, end.Length - n)) > 0) n += r;
                return Bytes.IndexOf(end, new byte[] { 0x1D, 0x77, 0x56, 0x51 }) < 0;
            }
        }

        public bool IsFile { get { return (archive_entry_filetype(entry) & 0xF000) == Regular; } }
        public bool Locked { get { return archive_entry_is_encrypted(entry) != 0; } }
        public DateTime Modified { get { return archive_entry_mtime_is_set(entry) == 0 ? new DateTime(1980, 1, 1) : new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc).AddSeconds(Math.Max(0, Math.Min(1L << 33, archive_entry_mtime(entry)))).ToLocalTime(); } }

        public string Name
        {
            get
            {
                // 7z and RAR hold real characters; a TAR holds bytes, and does not say in which alphabet
                int format = archive_format(archive) & 0xFF0000;
                string wide = Marshal.PtrToStringUni(archive_entry_pathname_w(entry));
                if (wide != null && (format == Rar || format == SevenZip || format == Rar5)) return Paths.Unescape(wide);
                IntPtr p = archive_entry_pathname(entry);
                if (p == IntPtr.Zero) return wide == null ? "" : Paths.Unescape(wide);
                var b = new List<byte>();
                for (byte c; (c = Marshal.ReadByte(p, b.Count)) != 0;) b.Add(c);
                return Paths.Unescape(Archives.Decode(b.ToArray(), 0, b.Count));
            }
        }

        /// <param name="count">Called with the size of each part before it is written.</param>
        /// <returns>False if its content is damaged.</returns>
        public bool CopyTo(string path, Action<int> count)
        {
            var b = new byte[65536];
            using (var to = new FileStream(path, FileMode.CreateNew, FileAccess.Write))
                while (true)
                {
                    long n = (long)archive_read_data(archive, b, (UIntPtr)b.Length);
                    if (n == 0) return true;
                    if (n < 0) return false;
                    count((int)n);
                    to.Write(b, 0, (int)n);
                }
        }

        public void Dispose()
        {
            if (archive != IntPtr.Zero) archive_read_free(archive);
            archive = IntPtr.Zero;
        }

        // Only the one of Windows, never a file of that name beside the program
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern IntPtr archive_read_new();
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern int archive_read_free(IntPtr a);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern int archive_read_support_filter_all(IntPtr a);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern int archive_read_support_format_all(IntPtr a);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Unicode), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern int archive_read_open_filename_w(IntPtr a, string path, UIntPtr block);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern int archive_read_next_header(IntPtr a, out IntPtr entry);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern IntPtr archive_read_data(IntPtr a, byte[] to, UIntPtr size);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern IntPtr archive_error_string(IntPtr a);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern int archive_format(IntPtr a);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern IntPtr archive_entry_pathname_w(IntPtr e);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern IntPtr archive_entry_pathname(IntPtr e);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern ushort archive_entry_filetype(IntPtr e);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern int archive_entry_is_encrypted(IntPtr e);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern long archive_entry_mtime(IntPtr e);
        [DllImport(Dll, CallingConvention = CallingConvention.Cdecl), DefaultDllImportSearchPaths(DllImportSearchPath.System32)] static extern int archive_entry_mtime_is_set(IntPtr e);
    }
}
