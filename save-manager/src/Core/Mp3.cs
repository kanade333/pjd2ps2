// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;

namespace PspSaveManager.Core
{
    /// <summary>Follows an MP3 from frame to frame: the only way to know that it is one, how long it lasts, and whether some of it is missing.</summary>
    public sealed class Mp3
    {
        static readonly int[] Rates1 = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 }, Rates2 = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 };
        static readonly int[] Hertz = { 44100, 48000, 32000 };
        const int Enough = 5;

        public int Frames, Rate, Channels, LowBits, HighBits;
        public double Seconds;
        /// <summary>Bytes between two frames that belong to nothing.</summary>
        public long Lost;
        /// <summary>The last frame is not complete.</summary>
        public bool Cut;
        public readonly List<KeyValuePair<string, string>> Tags = new List<KeyValuePair<string, string>>();
        public byte[] Picture;
        /// <summary>SHA-256 of the sound alone: the same for two copies that only differ by their tags.</summary>
        public string Digest;

        struct Frame { public int Size, Rate, Bits, Samples, Channels; }

        static bool Read(byte[] d, int p, out Frame f)
        {
            f = new Frame();
            if (p < 0 || p + 4 > d.Length || d[p] != 0xFF || (d[p + 1] & 0xE0) != 0xE0) return false;
            int version = d[p + 1] >> 3 & 3, layer = d[p + 1] >> 1 & 3, bits = d[p + 2] >> 4, rate = d[p + 2] >> 2 & 3;
            if (version == 1 || layer != 1 || bits == 0 || bits == 15 || rate == 3) return false;
            f.Bits = (version == 3 ? Rates1 : Rates2)[bits];
            f.Rate = Hertz[rate] / (version == 3 ? 1 : version == 2 ? 2 : 4);
            f.Samples = version == 3 ? 1152 : 576;
            f.Size = f.Samples / 8 * f.Bits * 1000 / f.Rate + (d[p + 2] >> 1 & 1);
            f.Channels = d[p + 3] >> 6 == 3 ? 1 : 2;
            return true;
        }

        static bool Chain(byte[] d, int p)
        {
            Frame f;
            for (int i = 0; i < Enough; i++, p += f.Size)
                if (!Read(d, p, out f)) return i > 1 && p >= d.Length;
            return true;
        }

        static int TagSize(byte[] d)
        {
            if (d.Length < 10 || d[0] != 'I' || d[1] != 'D' || d[2] != '3' || ((d[6] | d[7] | d[8] | d[9]) & 0x80) != 0) return 0;
            return 10 + (d[6] << 21 | d[7] << 14 | d[8] << 7 | d[9]) + ((d[5] & 0x10) != 0 ? 10 : 0);
        }

        public static bool HasTag(byte[] d) { return TagSize(d) > 0; }

        /// <summary>Null if there is no MP3 in it.</summary>
        public static Mp3 Parse(byte[] d)
        {
            int tag = TagSize(d), p = tag;
            // Some programs leave zeros after the tag, or a few bytes before the sound
            for (int stop = Math.Min(d.Length, tag + 65536); p < stop && !Chain(d, p); p++) { }
            if (!Chain(d, p)) return null;
            var m = new Mp3 { LowBits = int.MaxValue };
            int end = d.Length;
            if (end >= 128 && d[end - 128] == 'T' && d[end - 127] == 'A' && d[end - 126] == 'G') end -= 128;
            int ape = FindApe(d, end);
            if (ape >= p) end = ape;
            int first = p;
            while (p < end)
            {
                Frame f;
                if (Read(d, p, out f) && (p + f.Size >= end || Read(d, p + f.Size, out f)))
                {
                    Read(d, p, out f);
                    if (p + f.Size > end) { m.Cut = true; break; }
                    m.Frames++;
                    m.Seconds += (double)f.Samples / f.Rate;
                    m.LowBits = Math.Min(m.LowBits, f.Bits);
                    m.HighBits = Math.Max(m.HighBits, f.Bits);
                    if (m.Rate == 0) { m.Rate = f.Rate; m.Channels = f.Channels; }
                    p += f.Size;
                    continue;
                }
                int from = p++;
                while (p < end && !(d[p] == 0xFF && Chain(d, p))) p++;
                // What is left after the last frame is often padding
                if (p < end) m.Lost += p - from;
                else if (Read(d, from, out f)) m.Cut = true;
                else if (Enumerable.Range(from, end - from).Any(i => d[i] != 0)) m.Lost += end - from;
            }
            m.ReadTags(d, tag);
            using (var h = new System.Security.Cryptography.SHA256CryptoServiceProvider()) m.Digest = Bytes.Hex(h.ComputeHash(d, first, end - first));
            return m;
        }

        static int FindApe(byte[] d, int end)
        {
            int f = end - 32;
            if (f < 0 || Encoding.ASCII.GetString(d, f, 8) != "APETAGEX") return -1;
            long size = BitConverter.ToUInt32(d, f + 12) + ((d[f + 23] & 0x80) != 0 ? 32 : 0);
            return size > end ? -1 : (int)(end - size);
        }

        // ---- ID3: title, artist...

        static readonly Dictionary<string, string> Names = new Dictionary<string, string> {
            { "TIT2", "title" }, { "TT2", "title" }, { "TPE1", "artist" }, { "TP1", "artist" }, { "TALB", "album" }, { "TAL", "album" }, { "TCOM", "composer" }, { "TCM", "composer" },
            { "TEXT", "lyricist" }, { "TYER", "date" }, { "TYE", "date" }, { "TDRC", "date" }, { "TDEN", "encoded" }, { "TCON", "genre" }, { "TCO", "genre" }, { "TENC", "encodedby" }, { "TEN", "encodedby" },
            { "TSSE", "encoder" }, { "TSS", "encoder" }, { "TCOP", "copyright" }, { "COMM", "comment" }, { "COM", "comment" } };

        void Add(string name, string value)
        {
            value = value.Replace('\0', ' ').Trim();
            // "(12)" is a number in a list of genres, of no use to anyone
            if (name == "genre" && value.Trim('(', ')').All(char.IsDigit)) return;
            if (value.Length > 0 && !Tags.Any(t => t.Key == name)) Tags.Add(new KeyValuePair<string, string>(name, value.Length > 400 ? value.Substring(0, 400) + "…" : value));
        }

        void ReadTags(byte[] d, int tag)
        {
            if (tag > 0 && tag <= d.Length)
            {
                int version = d[3], id = version == 2 ? 3 : 4, head = version == 2 ? 6 : 10;
                byte[] t = Bytes.Slice(d, 10, tag - 10);
                if ((d[5] & 0x80) != 0) t = Resynchronize(t);
                int p = (d[5] & 0x40) != 0 && t.Length > 4 ? (version == 4 ? Safe(t, 0) : Big(t, 0, 4) + 4) : 0;
                while (p >= 0 && p + head < t.Length && t[p] != 0)
                {
                    string name = Encoding.ASCII.GetString(t, p, id);
                    int size = version == 2 ? Big(t, p + 3, 3) : version == 4 ? Safe(t, p + 4) : Big(t, p + 4, 4);
                    p += head;
                    if (size <= 0 || size > t.Length - p) break;
                    if (name == "APIC" || name == "PIC") ReadPicture(t, p, size);
                    string field;
                    if (Names.TryGetValue(name, out field)) Add(field, Value(t, p, size, field == "comment"));
                    p += size;
                }
            }
            int e = d.Length - 128;
            if (e >= 0 && d[e] == 'T' && d[e + 1] == 'A' && d[e + 2] == 'G')
            {
                Add("title", Old(d, e + 3, 30));
                Add("artist", Old(d, e + 33, 30));
                Add("album", Old(d, e + 63, 30));
                Add("date", Old(d, e + 93, 4));
                Add("comment", Old(d, e + 97, 30));
            }
        }

        static string Old(byte[] d, int p, int max)
        {
            int n = 0;
            while (n < max && d[p + n] != 0) n++;
            return TextReading.Field(d, p, n);
        }

        static int Big(byte[] d, int p, int n)
        {
            int r = 0;
            for (int i = 0; i < n; i++) r = r << 8 | d[p + i];
            return r;
        }

        static int Safe(byte[] d, int p) { return (d[p] & 127) << 21 | (d[p + 1] & 127) << 14 | (d[p + 2] & 127) << 7 | d[p + 3] & 127; }

        static byte[] Resynchronize(byte[] d)
        {
            var r = new List<byte>(d.Length);
            for (int i = 0; i < d.Length; i++)
            {
                r.Add(d[i]);
                if (d[i] == 0xFF && i + 1 < d.Length && d[i + 1] == 0) i++;
            }
            return r.ToArray();
        }

        static string Value(byte[] d, int p, int size, bool comment)
        {
            int kind = d[p++], n = size - 1;
            if (comment)
            {
                // Language, then a short description, then the comment
                p += 3;
                n -= 3;
                int step = kind == 1 || kind == 2 ? 2 : 1, i = 0;
                while (i + step <= n && !(d[p + i] == 0 && (step == 1 || d[p + i + 1] == 0))) i += step;
                p += i + step;
                n -= i + step;
            }
            if (n <= 0) return "";
            if (kind == 1 && n >= 2) return (d[p] == 0xFE ? Encoding.BigEndianUnicode : Encoding.Unicode).GetString(d, p, n / 2 * 2).Trim('\uFEFF', '\uFFFE');
            if (kind == 2) return Encoding.BigEndianUnicode.GetString(d, p, n / 2 * 2);
            return kind == 3 ? Encoding.UTF8.GetString(d, p, n) : TextReading.Field(d, p, n);
        }

        void ReadPicture(byte[] d, int p, int size)
        {
            // Whatever comes before the picture, it starts with its own signature
            for (int i = p; i < p + Math.Min(size - 8, 400); i++)
                if (d[i] == 0xFF && d[i + 1] == 0xD8 && d[i + 2] == 0xFF || d[i] == 0x89 && d[i + 1] == 'P' && d[i + 2] == 'N' && d[i + 3] == 'G')
                {
                    if (Picture == null) Picture = Bytes.Slice(d, i, p + size - i);
                    return;
                }
        }
    }
}
