// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace PspSaveManager.Core
{
    public enum Category { Audio, Music, Charts, Textures, Images, Config, Data, Unknown }

    /// <summary>What a file is, from its content. Its name is only used to say when it does not match.</summary>
    public sealed class Identity
    {
        public Category Category = Category.Unknown;
        /// <summary>Technical name of the format; empty when it is not known.</summary>
        public string Format = "";
        /// <summary>Name of a detail (the interface translates it) and its value, as found in the file.</summary>
        public readonly List<KeyValuePair<string, string>> Details = new List<KeyValuePair<string, string>>();
        /// <summary>What is wrong with it. The first argument of the message is left for the name of the file.</summary>
        public Code? Problem;
        public object ProblemDetail = "";
        public double Seconds;
        public DivaLevel Level;
        /// <summary>Of the sound of an MP3, whatever its tags say. Empty for anything else.</summary>
        public string Sound = "";

        public bool Known { get { return Format.Length > 0; } }

        public Identity Add(string name, object value)
        {
            string v = Convert.ToString(value, System.Globalization.CultureInfo.InvariantCulture);
            if (v.Length > 0) Details.Add(new KeyValuePair<string, string>(name, v));
            return this;
        }

        public Identity Bad(Code problem, object detail = null)
        {
            Problem = problem;
            ProblemDetail = detail ?? "";
            return this;
        }
    }

    public static class Formats
    {
        const int Head = 65536;
        /// <summary>Audio and pictures are read whole, to find out whether they are damaged.</summary>
        const long MaxWhole = 256L << 20;
        /// <summary>From this length on, a sound is called music.</summary>
        public const double MusicSeconds = 30;

        public static Identity Identify(Func<Stream> open, long size, string name)
        {
            if (size == 0) return new Identity().Bad(Code.FileEmpty);
            byte[] head = Read(open, (int)Math.Min(size, Head));
            Func<byte[]> whole = () => size <= head.Length ? head : size <= MaxWhole ? Read(open, (int)size) : head;
            Identity id = Binary(head, whole, size) ?? Text(head, size > head.Length, whole) ?? Nothing(head, size);
            if ((id.Category == Category.Audio) && id.Seconds >= MusicSeconds) id.Category = Category.Music;
            string[] said;
            string ext = Path.GetExtension(name).ToLowerInvariant();
            if (id.Problem == null && Extensions.TryGetValue(ext, out said) && !said.Any(f => id.Format.StartsWith(f, StringComparison.Ordinal)))
                id.Bad(Code.NameMismatch, ext);
            return id;
        }

        static byte[] Read(Func<Stream> open, int size)
        {
            using (Stream s = open())
            {
                var d = new byte[size];
                int n = 0, r;
                while (n < size && (r = s.Read(d, n, size - n)) > 0) n += r;
                if (n < size) throw new EndOfStreamException();
                return d;
            }
        }

        // Only formats that this file can recognize
        static readonly Dictionary<string, string[]> Extensions = new Dictionary<string, string[]> {
            { ".mp3", new[] { "MP3" } }, { ".wav", new[] { "WAV" } }, { ".ogg", new[] { "Ogg" } }, { ".flac", new[] { "FLAC" } }, { ".at3", new[] { "ATRAC3", "WAV", "OpenMG" } },
            { ".wma", new[] { "Windows Media" } }, { ".m4a", new[] { "MPEG-4" } }, { ".mid", new[] { "MIDI" } }, { ".adx", new[] { "CRI ADX" } }, { ".vag", new[] { "VAG" } },
            { ".png", new[] { "PNG" } }, { ".jpg", new[] { "JPEG" } }, { ".jpeg", new[] { "JPEG" } }, { ".gif", new[] { "GIF" } }, { ".bmp", new[] { "BMP" } }, { ".gim", new[] { "GIM" } },
            { ".dds", new[] { "DDS" } }, { ".tm2", new[] { "TIM2" } }, { ".json", new[] { "JSON" } }, { ".xml", new[] { "XML", "HTML" } }, { ".zip", new[] { "ZIP" } }, { ".7z", new[] { "7-Zip" } },
            { ".rar", new[] { "RAR" } }, { ".sfo", new[] { "PARAM.SFO" } }, { ".pmf", new[] { "PSMF" } }, { ".txt", new[] { "Text", "HTML", "XML", "JSON", "INI" } } };

        static bool Is(byte[] d, int at, string magic)
        {
            if (at < 0 || d.Length < at + magic.Length) return false;
            for (int i = 0; i < magic.Length; i++) if (d[at + i] != magic[i]) return false;
            return true;
        }

        static uint U32(byte[] d, int p) { return p + 4 <= d.Length ? BitConverter.ToUInt32(d, p) : 0; }
        static int U16(byte[] d, int p) { return p + 2 <= d.Length ? BitConverter.ToUInt16(d, p) : 0; }
        static long Big(byte[] d, int p, int n)
        {
            long r = 0;
            for (int i = 0; i < n && p + i < d.Length; i++) r = r << 8 | d[p + i];
            return r;
        }

        static Identity Make(Category c, string format) { return new Identity { Category = c, Format = format }; }

        static Identity Binary(byte[] d, Func<byte[]> whole, long size)
        {
            // Pictures
            if (Is(d, 0, "\x89PNG\r\n\x1a\n")) return Png(whole());
            if (Is(d, 0, "\xFF\xD8\xFF")) return Jpeg(whole());
            if (Is(d, 0, "GIF87a") || Is(d, 0, "GIF89a")) return Make(Category.Images, "GIF").Add("dimensions", U16(d, 6) + " × " + U16(d, 8));
            if (Is(d, 0, "BM") && U32(d, 2) == size && U32(d, 14) >= 12 && U32(d, 14) < 200)
                return Make(Category.Images, "BMP").Add("dimensions", U32(d, 18) + " × " + Math.Abs((int)U32(d, 22)));
            if (Is(d, 0, "RIFF") && Is(d, 8, "WEBP")) return Make(Category.Images, "WebP");
            // Textures
            if (Is(d, 0, "MIG.00.1PSP") || Is(d, 0, ".GIM1.00\0PSP")) return Make(Category.Textures, "GIM (PSP)");
            if (Is(d, 0, "DDS ") && U32(d, 4) == 124) return Make(Category.Textures, "DDS").Add("dimensions", U32(d, 16) + " × " + U32(d, 12));
            if (Is(d, 0, "TIM2") || Is(d, 0, "CLT2")) return Make(Category.Textures, "TIM2");
            // Sound
            if (Is(d, 0, "RIFF") && Is(d, 8, "WAVE")) return Wave(d, size);
            if (Is(d, 0, "OggS")) return Ogg(whole());
            if (Is(d, 0, "fLaC"))
            {
                long rate = Big(d, 18, 3) >> 4, samples = Big(d, 21, 5) & 0xFFFFFFFFF;
                return Sound("FLAC", rate, ((d.Length > 20 ? d[20] : 0) >> 1 & 7) + 1, rate == 0 ? 0 : (double)samples / rate);
            }
            if (Is(d, 0, "ea3") || Is(d, 0, "EA3")) return Make(Category.Audio, "OpenMG (OMA)");
            if (Is(d, 0, "VAGp")) return Sound("VAG (PlayStation)", Big(d, 16, 4), 1, Big(d, 16, 4) == 0 ? 0 : Big(d, 12, 4) / 16 * 28.0 / Big(d, 16, 4));
            if (d.Length > 32 && d[0] == 0x80 && d[1] == 0 && Is(d, (int)Big(d, 2, 2) - 2, "(c)CRI")) return Sound("CRI ADX", Big(d, 8, 4), d[7], Big(d, 8, 4) == 0 ? 0 : (double)Big(d, 12, 4) / Big(d, 8, 4));
            if (Is(d, 0, "HCA\0")) return Make(Category.Audio, "CRI HCA");
            if (Is(d, 0, "FORM") && (Is(d, 8, "AIFF") || Is(d, 8, "AIFC"))) return Make(Category.Audio, "AIFF");
            if (Is(d, 0, "MThd") && Big(d, 4, 4) == 6) return Make(Category.Audio, "MIDI").Add("tracks", Big(d, 10, 2));
            if (Is(d, 0, "\x30\x26\xB2\x75\x8E\x66\xCF\x11")) return Make(Category.Audio, "Windows Media");
            if (Is(d, 4, "ftypM4A")) return Make(Category.Audio, "MPEG-4 audio");
            if (Is(d, 4, "ftyp")) return Make(Category.Data, "MPEG-4 video");
            // PSP
            if (ParamSfo.HasMagic(d)) return Sfo(whole());
            if (Is(d, 0, "\x7F" + "ELF") || Is(d, 0, "~PSP") || Is(d, 0, "\0PBP")) return Make(Category.Data, "PSP program");
            if (Is(d, 0, "\0PGD")) return Make(Category.Data, "PGD (protected, left alone)");
            if (Is(d, 0, "PSMF")) return Make(Category.Data, "PSMF video");
            if (U32(d, 40) == 0xFADA) return Make(Category.Data, "Alchemy IGB (3D model or scene)");
            if (Is(d, 0, "AFS\0")) return Make(Category.Data, "AFS archive");
            if (Is(d, 0, "CPK ")) return Make(Category.Data, "CRI CPK archive");
            // Others
            if (Is(d, 0, "PK\x03\x04") || Is(d, 0, "PK\x05\x06")) return Make(Category.Data, "ZIP archive");
            if (Is(d, 0, "7z\xBC\xAF\x27\x1C")) return Make(Category.Data, "7-Zip archive");
            if (Is(d, 0, "Rar!\x1A\x07")) return Make(Category.Data, "RAR archive");
            if (Is(d, 0, "\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1")) return Make(Category.Data, "OLE (old Office, Windows thumbnails)");
            if (Is(d, 0, "%PDF-")) return Make(Category.Data, "PDF");
            if (size == DivaLevel.Size)
            {
                DivaLevel level = DivaLevel.Parse(d);
                if (level != null) return Level(level);
            }
            return Mpeg(d, whole, size);
        }

        static Identity Level(DivaLevel l)
        {
            var id = Make(Category.Charts, "Project DIVA level (PSP editor)");
            id.Level = l;
            id.Seconds = l.Seconds;
            return id.Add("title", l.Title).Add("editname", l.EditName).Add("duration", Clock(l.Seconds)).Add("tempo", l.Tempo).Add("notes", l.Notes.Count);
        }

        public static string Clock(double seconds)
        {
            int s = (int)Math.Round(seconds);
            return s / 60 + ":" + (s % 60).ToString("00");
        }

        static Identity Sound(string format, long rate, int channels, double seconds)
        {
            var id = Make(Category.Audio, format);
            id.Seconds = seconds;
            if (seconds > 0) id.Add("duration", Clock(seconds));
            if (rate > 0) id.Add("rate", rate + " Hz");
            return id.Add("channels", channels);
        }

        static Identity Mpeg(byte[] head, Func<byte[]> whole, long size)
        {
            bool tag = Mp3.HasTag(head);
            // Without a tag, the beginning is enough to rule out most files
            if (!tag && Mp3.Parse(head) == null) return null;
            Mp3 m = Mp3.Parse(whole());
            if (m == null) return tag ? Make(Category.Audio, "MP3").Bad(Code.AudioNoSound) : null;
            Identity id = Sound("MP3", m.Rate, m.Channels, size > MaxWhole ? 0 : m.Seconds);
            id.Add("bitrate", m.LowBits == m.HighBits ? m.LowBits + " kbit/s" : m.LowBits + "–" + m.HighBits + " kbit/s (VBR)");
            id.Details.AddRange(m.Tags);
            id.Sound = m.Digest;
            if (m.Lost > 0) id.Bad(Code.AudioDamaged, m.Lost);
            else if (m.Cut && size <= MaxWhole) id.Add("note.cut", " ");
            return id;
        }

        static Identity Wave(byte[] d, long size)
        {
            int p = 12, channels = 0, tag = 0;
            long rate = 0, perSecond = 0, data = -1, at = 0;
            while (p + 8 <= d.Length)
            {
                long n = U32(d, p + 4);
                if (Is(d, p, "fmt "))
                {
                    tag = U16(d, p + 8);
                    channels = U16(d, p + 10);
                    rate = U32(d, p + 12);
                    perSecond = U32(d, p + 16);
                    if (tag == 0xFFFE && U32(d, p + 32) == 0xE923AABF) tag = 0x271;
                }
                else if (Is(d, p, "data"))
                {
                    data = n;
                    at = p + 8;
                    break;
                }
                if (p + 8 + n + (n & 1) > d.Length) break;
                p += (int)(8 + n + (n & 1));
            }
            if (perSecond == 0) return Make(Category.Audio, "WAV").Bad(Code.AudioNoSound);
            string format = tag == 0x270 ? "ATRAC3" : tag == 0x271 ? "ATRAC3+" : tag == 1 || tag == 3 || tag == 0xFFFE ? "WAV" : "WAV (codec 0x" + tag.ToString("X") + ")";
            Identity id = Sound(format, rate, channels, data < 0 ? 0 : (double)data / perSecond);
            if (data > size - at) id.Bad(Code.FileCut, data - (size - at));
            return id;
        }

        static Identity Ogg(byte[] d)
        {
            bool opus = Is(d, 28, "OpusHead");
            long rate = opus ? 48000 : Is(d, 28, "\x01vorbis") ? U32(d, 40) : 0, last = 0;
            for (int p = d.Length - 27; p >= 0; p--)
                if (Is(d, p, "OggS"))
                {
                    last = BitConverter.ToInt64(d, p + 6);
                    break;
                }
            return Sound(opus ? "Ogg Opus" : rate > 0 ? "Ogg Vorbis" : "Ogg", rate, rate == 0 ? 0 : opus ? d[37] : d[39], rate == 0 || last < 0 ? 0 : (double)last / rate);
        }

        static Identity Png(byte[] d)
        {
            Identity id = Make(Category.Images, "PNG").Add("dimensions", Big(d, 16, 4) + " × " + Big(d, 20, 4));
            int p = 8;
            while (p + 12 <= d.Length)
            {
                long n = Big(d, p, 4);
                if (n > d.Length - p - 12) return id.Bad(Code.FileCut, n - (d.Length - p - 12));
                if (Crc32.Of(d, p + 4, (int)n + 4) != (uint)Big(d, p + 8 + (int)n, 4)) return id.Bad(Code.PictureDamaged);
                if (Is(d, p + 4, "IEND")) return id;
                p += (int)n + 12;
            }
            return id.Bad(Code.PictureDamaged);
        }

        static Identity Jpeg(byte[] d)
        {
            Identity id = Make(Category.Images, "JPEG");
            int p = 2;
            while (p + 9 < d.Length && d[p] == 0xFF)
            {
                int m = d[p + 1];
                if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) id.Add("dimensions", Big(d, p + 7, 2) + " × " + Big(d, p + 5, 2));
                if (m == 0xDA) break;
                p += 2 + (int)Big(d, p + 2, 2);
            }
            // The end mark, or nothing but zeros after it
            int e = d.Length - 1;
            while (e > 1 && d[e] == 0) e--;
            return id.Details.Count > 0 && d[e] == 0xD9 && d[e - 1] == 0xFF ? id : id.Bad(Code.PictureDamaged);
        }

        static Identity Sfo(byte[] d)
        {
            Identity id = Make(Category.Config, "PARAM.SFO");
            try
            {
                ParamSfo s = ParamSfo.Parse(d);
                return id.Add("game", s.Title).Add("savetitle", s.SaveTitle).Add("savedetail", s.Detail);
            }
            catch (SaveException) { return id.Bad(Code.FileDamagedInside); }
        }

        static Identity Text(byte[] head, bool cut, Func<byte[]> whole)
        {
            string encoding, t = TextReading.Decode(head, cut, out encoding);
            if (t == null) return null;
            string s = t.TrimStart();
            Func<string> all = () => { string e; return cut ? TextReading.Decode(whole(), false, out e) ?? "" : t; };
            if (s.StartsWith("{") || s.StartsWith("["))
                if (TextReading.Json(all()) != null) return Make(Category.Config, "JSON").Add("encoding", encoding);
            if (Regex.IsMatch(s, @"\A(<!DOCTYPE\s+html|<html)|<html[\s>]", RegexOptions.IgnoreCase)) return Make(Category.Data, "HTML").Add("encoding", encoding);
            if (s.StartsWith("<") && TextReading.Xml(all()) != null) return Make(Category.Config, "XML").Add("encoding", encoding);
            string[] lines = s.Split('\n').Select(l => l.Trim()).Where(l => l.Length > 0 && l[0] != ';' && l[0] != '#').Take(200).ToArray();
            if (lines.Length > 1 && Regex.IsMatch(lines[0], @"^\[[^\]]+\]$") && lines.Skip(1).All(l => l[0] == '[' || l.IndexOf('=') > 0)) return Make(Category.Config, "INI").Add("encoding", encoding);
            return Make(Category.Data, "Text").Add("encoding", encoding);
        }

        static Identity Nothing(byte[] head, long size)
        {
            var id = new Identity().Add("firstbytes", string.Join(" ", head.Take(16).Select(b => b.ToString("X2"))));
            return Randomness.Judge(head) == Look.Random ? id.Add("note.random", " ") : id;
        }

        /// <summary>Lines of figures for a file that cannot be shown any other way.</summary>
        public static string Dump(byte[] d, int width = 16)
        {
            var s = new StringBuilder();
            for (int o = 0; o < d.Length; o += width)
            {
                byte[] l = Bytes.Slice(d, o, Math.Min(width, d.Length - o));
                s.Append(o.ToString("X6")).Append("  ").Append(string.Join(" ", l.Select(b => b.ToString("X2"))).PadRight(3 * width - 1)).Append("  ")
                    .Append(new string(l.Select(b => b >= 32 && b < 127 ? (char)b : '.').ToArray())).Append("\r\n");
            }
            return s.ToString();
        }
    }

    public static class Crc32
    {
        static readonly uint[] Table = Enumerable.Range(0, 256).Select(n =>
        {
            uint c = (uint)n;
            for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xEDB88320 ^ (c >> 1) : c >> 1;
            return c;
        }).ToArray();

        public static uint Update(uint crc, byte[] d, int start, int length)
        {
            crc = ~crc;
            for (int i = start; i < start + length; i++) crc = Table[(crc ^ d[i]) & 255] ^ (crc >> 8);
            return ~crc;
        }

        public static uint Of(byte[] d, int start, int length) { return Update(0, d, start, length); }
    }
}
