// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Xml;
using System.Xml.Linq;

namespace PspSaveManager.Core
{
    /// <summary>Text of 2009 is often Japanese, in Shift-JIS, with nothing to say so.</summary>
    public static class TextReading
    {
        static readonly Encoding Utf8 = new UTF8Encoding(false, true), Latin = Encoding.GetEncoding(28591);
        public static readonly Encoding Japanese = Encoding.GetEncoding(932, EncoderFallback.ReplacementFallback, DecoderFallback.ExceptionFallback);

        static string Try(Encoding e, byte[] d, int start, int length)
        {
            try { return e.GetString(d, start, length); }
            catch (DecoderFallbackException) { return null; }
        }

        /// <summary>The text of a file, or null if it is not text.</summary>
        /// <param name="cut">True if d is only the beginning of the file: its last character may be incomplete.</param>
        public static string Decode(byte[] d, bool cut, out string encoding)
        {
            encoding = "";
            if (d.Length == 0) return null;
            if (d.Length >= 2 && (d[0] == 0xFF && d[1] == 0xFE || d[0] == 0xFE && d[1] == 0xFF))
            {
                encoding = "UTF-16";
                return Clean(Try(d[0] == 0xFF ? Encoding.Unicode : Encoding.BigEndianUnicode, d, 2, (d.Length - 2) / 2 * 2));
            }
            int start = d.Length >= 3 && d[0] == 0xEF && d[1] == 0xBB && d[2] == 0xBF ? 3 : 0;
            for (int less = 0; less < (cut ? 4 : 1); less++)
            {
                string t = Clean(Try(Utf8, d, start, Math.Max(0, d.Length - start - less)));
                if (t == null) continue;
                encoding = t.All(c => c < 128) ? "ASCII" : "UTF-8";
                return t;
            }
            for (int less = 0; less < (cut ? 2 : 1); less++)
            {
                string t = Clean(Try(Japanese, d, 0, d.Length - less));
                if (t == null || !HasJapanese(t)) continue;
                encoding = "Shift-JIS";
                return t;
            }
            // Any byte is a character in Latin-1: only believe it when nearly all of the text is plain
            string l = Clean(Latin.GetString(d));
            if (l == null || l.Count(c => c < 128) < 0.85 * l.Length || l.Any(c => c >= 0x80 && c < 0xA0)) return null;
            encoding = "Latin-1";
            return l;
        }

        /// <summary>Null if there are control characters: it was not text.</summary>
        static string Clean(string t)
        {
            return t == null || t.Length == 0 || t.Any(c => c < 32 && c != '\n' && c != '\r' && c != '\t' && c != '\f' && c != 0x1A || c == 0x7F || c == 0xFFFE) ? null : t;
        }

        static bool HasJapanese(string t) { return t.Any(c => c >= 0x3040 && c <= 0x30FF || c >= 0x4E00 && c <= 0x9FFF || c >= 0xFF01 && c <= 0xFF5E); }

        /// <summary>A field said to be Latin-1, as in music tags, where Japanese programs wrote Shift-JIS.</summary>
        public static string Field(byte[] d, int start, int length)
        {
            string j = Try(Japanese, d, start, length);
            return (j != null && HasJapanese(j) ? j : Latin.GetString(d, start, length)).TrimEnd('\0', ' ').Trim();
        }

        /// <summary>XML laid out, or null. No outside file is ever fetched.</summary>
        public static string Xml(string text)
        {
            try
            {
                using (var r = XmlReader.Create(new StringReader(text.Trim()), new XmlReaderSettings { DtdProcessing = DtdProcessing.Prohibit, XmlResolver = null, MaxCharactersInDocument = 16 << 20 }))
                {
                    XDocument x = XDocument.Load(r);
                    return (x.Declaration == null ? "" : x.Declaration + "\r\n") + x;
                }
            }
            catch (XmlException) { return null; }
        }

        /// <summary>JSON laid out, or null if it is not valid.</summary>
        public static string Json(string text)
        {
            var p = new JsonLayout(text);
            return p.Run() ? p.Result.ToString() : null;
        }

        sealed class JsonLayout
        {
            public readonly StringBuilder Result = new StringBuilder();
            readonly string s;
            int i;

            public JsonLayout(string text) { s = text; }

            public bool Run()
            {
                if (!Value(0)) return false;
                Space();
                return i == s.Length;
            }

            void Space() { while (i < s.Length && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++; }
            void Line(int depth) { Result.Append("\r\n").Append(' ', depth * 2); }

            bool Take(char c)
            {
                Space();
                if (i >= s.Length || s[i] != c) return false;
                i++;
                return true;
            }

            bool Value(int depth)
            {
                Space();
                if (i >= s.Length || depth > 100) return false;
                if (s[i] == '{' || s[i] == '[')
                {
                    bool named = s[i] == '{';
                    char end = named ? '}' : ']';
                    Result.Append(s[i++]);
                    if (Take(end)) { Result.Append(end); return true; }
                    do
                    {
                        Line(depth + 1);
                        if (named)
                        {
                            Space();
                            if (!Text() || !Take(':')) return false;
                            Result.Append(": ");
                        }
                        if (!Value(depth + 1)) return false;
                        if (!Take(',')) break;
                        Result.Append(',');
                    } while (true);
                    if (!Take(end)) return false;
                    Line(depth);
                    Result.Append(end);
                    return true;
                }
                if (s[i] == '"') return Text();
                int start = i;
                while (i < s.Length && ",]} \t\r\n".IndexOf(s[i]) < 0) i++;
                string w = s.Substring(start, i - start);
                double n;
                Result.Append(w);
                return w == "true" || w == "false" || w == "null"
                    || w.Length > 0 && (w[0] == '-' || char.IsDigit(w[0])) && double.TryParse(w, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out n);
            }

            bool Text()
            {
                if (i >= s.Length || s[i] != '"') return false;
                int start = i++;
                while (i < s.Length && s[i] != '"') i += s[i] == '\\' ? 2 : 1;
                if (i++ >= s.Length) return false;
                Result.Append(s, start, i - start);
                return true;
            }
        }

        /// <summary>A string for JSON, quotes included.</summary>
        public static string Quote(string t)
        {
            var b = new StringBuilder("\"");
            foreach (char c in t)
                if (c == '"' || c == '\\') b.Append('\\').Append(c);
                else if (c == '\n') b.Append("\\n");
                else if (c < 32) b.Append("\\u").Append(((int)c).ToString("x4"));
                else b.Append(c);
            return b.Append('"').ToString();
        }
    }
}
