// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.Text;

namespace PspSaveManager.Core
{
    /// <summary>How the PSP protected a save. The numbers are those of the console's own save functions.</summary>
    public enum CryptMode { None = 0, Mode1 = 1, Mode3 = 3, Mode5 = 5 }

    public enum SfoIntegrity { Unknown, Intact, Altered, NoHash }

    /// <summary>A file that PARAM.SFO declares, with the hash the console wrote for it.</summary>
    public sealed class SfoFile
    {
        public readonly string Name;
        public readonly byte[] Hash;

        public SfoFile(string name, byte[] hash)
        {
            Name = name;
            Hash = hash;
        }

        public bool HasHash { get { return !Bytes.IsZero(Hash); } }
    }

    /// <summary>Reads PARAM.SFO, the description that goes with every PSP save. Every offset is checked: the file may be damaged.</summary>
    public sealed class ParamSfo
    {
        const int HeaderSize = 20, EntrySize = 16, FileEntrySize = 32, ParamsSize = 128;

        readonly Dictionary<string, byte[]> values = new Dictionary<string, byte[]>(StringComparer.Ordinal);
        readonly HashSet<string> numbers = new HashSet<string>();
        readonly byte[] raw;
        int paramsOffset = -1;

        public readonly List<SfoFile> Files = new List<SfoFile>();
        public CryptMode Mode { get; private set; }

        ParamSfo(byte[] data) { raw = data; }

        public static bool HasMagic(byte[] d)
        {
            return d.Length >= 4 && d[0] == 0 && d[1] == (byte)'P' && d[2] == (byte)'S' && d[3] == (byte)'F';
        }

        public static ParamSfo Parse(byte[] d)
        {
            if (!HasMagic(d)) throw new SaveException(Code.SfoNotSfo);
            if (d.Length < HeaderSize) throw new SaveException(Code.SfoTruncated);
            var sfo = new ParamSfo(d);
            long keys = BitConverter.ToUInt32(d, 8), data = BitConverter.ToUInt32(d, 12), count = BitConverter.ToUInt32(d, 16);
            if (HeaderSize + count * EntrySize > d.Length) throw new SaveException(Code.SfoTruncated);
            for (int i = 0; i < count; i++)
            {
                int e = HeaderSize + i * EntrySize;
                long name = keys + BitConverter.ToUInt16(d, e), length = BitConverter.ToUInt32(d, e + 4), start = data + BitConverter.ToUInt32(d, e + 12);
                if (name >= d.Length || start + length > d.Length) throw new SaveException(Code.SfoTruncated);
                string key = Text(d, (int)name, d.Length - (int)name);
                var value = new byte[length];
                Buffer.BlockCopy(d, (int)start, value, 0, (int)length);
                sfo.values[key] = value;
                if (d[e + 3] == 4 && length == 4) sfo.numbers.Add(key);
                if (key == "SAVEDATA_PARAMS" && length >= ParamsSize) sfo.paramsOffset = (int)start;
            }
            sfo.ReadSaveFields();
            return sfo;
        }

        void ReadSaveFields()
        {
            byte flags = paramsOffset >= 0 ? raw[paramsOffset] : (byte)0;
            Mode = (flags & 0x40) != 0 ? CryptMode.Mode5 : (flags & 0x20) != 0 ? CryptMode.Mode3 : (flags & 1) != 0 ? CryptMode.Mode1 : CryptMode.None;
            byte[] list;
            if (!values.TryGetValue("SAVEDATA_FILE_LIST", out list)) return;
            for (int o = 0; o + FileEntrySize <= list.Length; o += FileEntrySize)
            {
                if (list[o] == 0) continue;
                var hash = new byte[16];
                Buffer.BlockCopy(list, o + 13, hash, 0, 16);
                Files.Add(new SfoFile(Text(list, o, 13), hash));
            }
        }

        static string Text(byte[] d, int start, int max)
        {
            int n = 0;
            while (n < max && d[start + n] != 0) n++;
            return Encoding.UTF8.GetString(d, start, n);
        }

        public string Get(string key)
        {
            byte[] v;
            return values.TryGetValue(key, out v) ? Text(v, 0, v.Length).Trim() : "";
        }

        /// <summary>Every field, to show it.</summary>
        public List<KeyValuePair<string, string>> Values()
        {
            var r = new List<KeyValuePair<string, string>>();
            foreach (var v in values)
                r.Add(new KeyValuePair<string, string>(v.Key, numbers.Contains(v.Key) ? BitConverter.ToInt32(v.Value, 0).ToString()
                    : v.Key == "SAVEDATA_FILE_LIST" ? string.Join(", ", Files.ConvertAll(f => f.Name))
                    : v.Key == "SAVEDATA_PARAMS" ? Bytes.Hex(v.Value) : Get(v.Key)));
            return r;
        }

        public string Title { get { return Get("TITLE"); } }
        public string SaveTitle { get { return Get("SAVEDATA_TITLE"); } }
        public string Detail { get { return Get("SAVEDATA_DETAIL"); } }
        public string Directory { get { return Get("SAVEDATA_DIRECTORY"); } }

        /// <summary>A game's own PARAM.SFO (PSP_GAME) has the same format but describes no save.</summary>
        public bool IsSave { get { return Get("CATEGORY") == "MS" || values.ContainsKey("SAVEDATA_DIRECTORY") || values.ContainsKey("SAVEDATA_FILE_LIST"); } }

        /// <summary>
        /// Checks the hashes that PARAM.SFO holds about itself; no game key is needed. A third one, at 0x20, depends on the console that
        /// wrote the save and cannot be checked here.
        /// </summary>
        public SfoIntegrity CheckIntegrity()
        {
            if (paramsOffset < 0 || Mode == CryptMode.None) return SfoIntegrity.NoHash;
            byte[] whole = Bytes.Slice(raw, paramsOffset + 0x10, 16);
            if (Bytes.IsZero(whole)) return SfoIntegrity.NoHash;
            // The console hashed the file before writing each hash in: put those bytes back to zero first
            var d = (byte[])raw.Clone();
            Array.Clear(d, paramsOffset + 0x10, 16);
            if (!Bytes.Same(SaveCrypto.Hash(d, CryptMode.Mode1, null), whole)) return SfoIntegrity.Altered;
            if (Mode == CryptMode.Mode1) return SfoIntegrity.Intact;
            byte[] second = Bytes.Slice(raw, paramsOffset + 0x70, 16);
            Array.Clear(d, paramsOffset + 0x70, 16);
            return Bytes.Same(SaveCrypto.Hash(d, Mode, null), second) ? SfoIntegrity.Intact : SfoIntegrity.Altered;
        }
    }
}
