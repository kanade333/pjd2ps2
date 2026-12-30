// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Text;

namespace PspSaveManager.Core
{
    /// <summary>How much a reading can be trusted.</summary>
    public enum Doubt
    {
        /// <summary>Only signs that are always read the same way.</summary>
        None,
        /// <summary>Hiragana without spaces: where the words stop, and whether "ha" is read "wa", is a guess.</summary>
        Kana,
        /// <summary>Kanji: the usual reading of each word. Its author may read it in another way.</summary>
        Kanji,
        /// <summary>Kanji that have several usual readings, or that form no known word.</summary>
        Several,
        /// <summary>Something could not be read and was left as it is.</summary>
        Unread
    }

    /// <summary>
    /// Writes a Japanese title with Latin letters (Hepburn). Kana are read by rule. Kanji are read with a table of usual words (readings.gz, made by
    /// tools/make_readings.py from JMdict and KANJIDIC2 of the EDRDG, licence CC BY-SA 4.0): it is a guess, and it is said to be one. The program of
    /// Windows that does the same only answers on computers where Japanese is installed.
    /// </summary>
    public static class Romaji
    {
        const int Longest = 10;

        sealed class Word { public string Reading; public bool Several, Inflected; }

        static Dictionary<string, Word> words;
        static Dictionary<char, string[]> kanji;
        static readonly object loading = new object();

        // The singers, whose names no dictionary holds, and what is written with their names most of the time
        static readonly string[] Names = { "初音みく", "はつね みく", "鏡音りん", "かがみね りん", "鏡音れん", "かがみね れん", "巡音るか", "めぐりね るか", "千本桜", "せんぼんざくら", "初音", "はつね", "鏡音", "かがみね", "巡音", "めぐりね", "亞北", "あきた", "亜北", "あきた", "弱音", "よわね", "咲音", "さきね", "重音", "かさね", "神威", "かむい",
            "氷山", "ひやま", "猫村", "ねこむら", "歌愛", "かあい", "結月", "ゆづき", "紲星", "きずな", "琴葉", "ことのは", "東北", "とうほく", "音街", "おとまち", "可不", "かふ", "星界", "せかい", "鳴花", "めいか" };

        static readonly string[] Particles = { "から", "まで", "より", "だけ", "って", "では", "には", "とは", "での", "への", "との", "は", "が", "を", "に", "の", "と", "で", "も", "へ", "や" };

        public static string Of(string title, out Doubt doubt)
        {
            doubt = Doubt.None;
            string t = title.Normalize(NormalizationForm.FormKC);
            if (!t.Any(c => IsKana(c) || IsKanji(c))) return t.Any(c => c > 0x7E) ? Signs(t) : t;
            if (t.Any(IsKanji)) Load();
            t = Endings(t);
            var tokens = new List<Token>();
            Doubt worst = Doubt.None;
            Action<Doubt> maybe = d => { if (d > worst) worst = d; };
            for (int i = 0; i < t.Length;)
            {
                char c = t[i];
                int n;
                Word w = LongestAt(t, i, out n);
                // Several kanji in a row that are only known one by one form a word that the table does not have
                if (w != null && !(n == 1 && IsKanji(c) && (Single(t, i + 1) || tokens.Count > 0 && tokens[tokens.Count - 1].Alone && i > 0 && IsKanji(t[i - 1]))))
                {
                    tokens.Add(new Token { Kana = w.Reading, Kind = w.Inflected ? Kind.Verb : Kind.Word });
                    maybe(w.Several ? Doubt.Several : Doubt.Kanji);
                    i += n;
                }
                else if (IsKanji(c))
                {
                    string[] r;
                    if (kanji.TryGetValue(c, out r))
                    {
                        // Alone, a kanji is usually read in the Japanese way; beside another one, in the Chinese way
                        bool beside = i > 0 && IsKanji(t[i - 1]) || i + 1 < t.Length && IsKanji(t[i + 1]);
                        tokens.Add(new Token { Kana = r[beside ? 0 : r.Length - 1], Kind = Kind.Word, Joined = i > 0 && IsKanji(t[i - 1]) && tokens.Count > 0 && tokens[tokens.Count - 1].Alone, Alone = true });
                        maybe(Doubt.Several);
                    }
                    else
                    {
                        tokens.Add(new Token { Text = c.ToString() });
                        maybe(Doubt.Unread);
                    }
                    i++;
                }
                else if (IsKatakana(c))
                {
                    n = i;
                    while (n < t.Length && (IsKatakana(t[n]) || t[n] == 'ー')) n++;
                    // "とらドラ" is one word
                    bool joined = tokens.Count > 0 && tokens[tokens.Count - 1].Text == null && tokens[tokens.Count - 1].Kind == Kind.Word && tokens[tokens.Count - 1].Kana.Length <= 2 && i >= 2 && !IsKatakana(t[i - 1]) && !IsKanji(t[i - 1])
                        && (tokens.Count == 1 || tokens[tokens.Count - 2].Text != null);
                    tokens.Add(new Token { Kana = Hiragana(t.Substring(i, n - i)), Kind = Kind.Foreign, Joined = joined });
                    i = n;
                }
                else if (IsKana(c))
                {
                    n = i;
                    int length;
                    while (n < t.Length && IsKana(t[n]) && !IsKatakana(t[n]) && (n == i || LongestAt(t, n, out length) == null)) n++;
                    Split(tokens, t.Substring(i, n - i), n == t.Length || !IsKana(t[n]), maybe);
                    i = n;
                }
                else
                {
                    // A sign that only the font of the game knows
                    if (char.GetUnicodeCategory(c) == System.Globalization.UnicodeCategory.PrivateUse) maybe(Doubt.Unread);
                    tokens.Add(new Token { Text = c.ToString() });
                    i++;
                }
            }
            doubt = worst;
            return Write(tokens);
        }

        /// <summary>A kanji that starts no word longer than itself.</summary>
        static bool Single(string t, int i)
        {
            int n;
            return i < t.Length && IsKanji(t[i]) && (LongestAt(t, i, out n) == null || n == 1);
        }

        /// <summary>Some titles write in katakana what usually follows a kanji in hiragana: 桜ノ雨, 結ンデ開イテ.</summary>
        static string Endings(string t)
        {
            var r = new StringBuilder(t);
            for (int i = 1; i < t.Length; i++)
            {
                if (!IsKanji(t[i - 1]) || !IsKatakana(t[i])) continue;
                int n = i;
                while (n < t.Length && (IsKatakana(t[n]) || t[n] == 'ー')) n++;
                string run = t.Substring(i, n - i);
                if (run.Length <= 3 && run.IndexOf('ー') < 0) r.Remove(i, n - i).Insert(i, Hiragana(run));
                i = n;
            }
            return r.ToString();
        }

        enum Kind { Sign, Word, Verb, Foreign, Particle }

        sealed class Token
        {
            /// <summary>Something that is not read: signs, figures, Latin letters.</summary>
            public string Text;
            public string Kana;
            public Kind Kind;
            /// <summary>Written without a space after the one before.</summary>
            public bool Joined;
            /// <summary>A kanji read by itself.</summary>
            public bool Alone;
        }

        /// <summary>Hiragana that follow a word are its ending, or a particle.</summary>
        static void Split(List<Token> tokens, string run, bool ends, Action<Doubt> maybe)
        {
            Token before = tokens.Count > 0 && tokens[tokens.Count - 1].Text == null ? tokens[tokens.Count - 1] : null;
            if (before != null && before.Kind == Kind.Verb)
            {
                // The end of a verb, and maybe a particle before the next word
                string last = run.Length > 1 && ends ? new[] { "は", "が", "を", "に", "の", "と", "へ", "も" }.FirstOrDefault(p => run.EndsWith(p, StringComparison.Ordinal)) : null;
                tokens.Add(new Token { Kana = last == null ? run : run.Substring(0, run.Length - 1), Kind = Kind.Word, Joined = true });
                if (last != null) tokens.Add(new Token { Kana = last, Kind = Kind.Particle });
                return;
            }
            if (before != null)
            {
                string p = Particles.FirstOrDefault(x => run.StartsWith(x, StringComparison.Ordinal));
                if (p != null)
                {
                    tokens.Add(new Token { Kana = p, Kind = Kind.Particle });
                    if (run.Length > p.Length)
                    {
                        maybe(Doubt.Kana);
                        tokens.Add(new Token { Kana = run.Substring(p.Length), Kind = Kind.Word });
                    }
                    return;
                }
                tokens.Add(new Token { Kana = run, Kind = Kind.Word, Joined = run.Length <= 2 && before.Kind == Kind.Word });
                return;
            }
            if (run.Length > 5 || run.IndexOfAny(new[] { 'は', 'へ' }) > 0) maybe(Doubt.Kana);
            tokens.Add(new Token { Kana = run, Kind = Kind.Word });
        }

        static string Write(List<Token> tokens)
        {
            var r = new StringBuilder();
            bool word = false, first = true;
            foreach (Token k in tokens)
            {
                if (k.Text != null)
                {
                    string s = Signs(k.Text);
                    if ((s == "," || s == ":") && r.Length > 0) s += " ";
                    if ((s == "[" || s == "(") && r.Length > 0) s = " " + s;
                    if (s.StartsWith(" ") && (r.Length == 0 || r[r.Length - 1] == ' ')) s = s.Substring(1);
                    // A Latin word after a Japanese one is another word
                    if (word && s.Length > 0 && s[0] < 0x80 && char.IsLetterOrDigit(s[0])) r.Append(' ');
                    r.Append(s);
                    word = false;
                    continue;
                }
                string x = k.Kind == Kind.Particle ? Particle(k.Kana) : Letters(k.Kana);
                // A small "tsu" at the end is only a way to stop
                if (x.Length == 0) continue;
                bool joined = k.Joined && word;
                if (!joined && r.Length > 0 && (word || char.IsLetterOrDigit(r[r.Length - 1]) && r[r.Length - 1] < 0x80)) r.Append(' ');
                if (!joined && (k.Kind != Kind.Particle || first)) x = string.Join(" ", x.Split(' ').Select(y => y.Length == 0 ? y : char.ToUpperInvariant(y[0]) + y.Substring(1)));
                r.Append(x);
                word = true;
                first = false;
            }
            return string.Join(" ", r.ToString().Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries));
        }

        static string Particle(string p) { return p == "は" ? "wa" : p == "へ" ? "e" : p == "を" ? "o" : p == "では" ? "de wa" : p == "には" ? "ni wa" : p == "とは" ? "to wa" : p == "への" ? "e no" : p == "での" ? "de no" : p == "との" ? "to no" : Letters(p); }

        /// <summary>The Japanese signs that Latin fonts do not have.</summary>
        static string Signs(string t)
        {
            var r = new StringBuilder();
            foreach (char c in t)
            {
                int i = "・、。「」『』【】〈〉《》〔〕〜～―‐−’‘”“　".IndexOf(c);
                r.Append(i < 0 ? c.ToString() : new[] { " ", ",", ".", "\"", "\"", "\"", "\"", "[", "]", "<", ">", "<", ">", "[", "]", "~", "~", "-", "-", "-", "'", "'", "\"", "\"", " " }[i]);
            }
            return r.ToString();
        }

        // ---- kana

        public static bool IsKanji(char c) { return c >= 0x4E00 && c <= 0x9FFF || c >= 0x3400 && c <= 0x4DBF || c >= 0xF900 && c <= 0xFAFF || c == '々' || c == '〆'; }
        public static bool IsKana(char c) { return c >= 0x3041 && c <= 0x3096 || c == 0x309D || c == 0x309E || IsKatakana(c) || c == 'ー'; }
        static bool IsKatakana(char c) { return c >= 0x30A1 && c <= 0x30FA || c == 0x30FD || c == 0x30FE; }
        static string Hiragana(string t) { return new string(t.Select(c => c >= 0x30A1 && c <= 0x30F6 ? (char)(c - 0x60) : c == 0x30FD ? (char)0x309D : c == 0x30FE ? (char)0x309E : c).ToArray()); }

        static readonly Dictionary<string, string> Table = Make();

        static Dictionary<string, string> Make()
        {
            var d = new Dictionary<string, string>();
            const string All = "あ a い i う u え e お o か ka き ki く ku け ke こ ko が ga ぎ gi ぐ gu げ ge ご go さ sa し shi す su せ se そ so ざ za じ ji ず zu ぜ ze ぞ zo た ta ち chi つ tsu て te と to だ da ぢ ji づ zu で de ど do "
                + "な na に ni ぬ nu ね ne の no は ha ひ hi ふ fu へ he ほ ho ば ba び bi ぶ bu べ be ぼ bo ぱ pa ぴ pi ぷ pu ぺ pe ぽ po ま ma み mi む mu め me も mo や ya ゆ yu よ yo ら ra り ri る ru れ re ろ ro わ wa ゐ i ゑ e を o ん n ゔ vu "
                + "ぁ a ぃ i ぅ u ぇ e ぉ o ゃ ya ゅ yu ょ yo ゎ wa ゕ ka ゖ ga "
                + "きゃ kya きゅ kyu きょ kyo ぎゃ gya ぎゅ gyu ぎょ gyo しゃ sha しゅ shu しょ sho しぇ she じゃ ja じゅ ju じょ jo じぇ je ちゃ cha ちゅ chu ちょ cho ちぇ che ぢゃ ja ぢゅ ju ぢょ jo にゃ nya にゅ nyu にょ nyo "
                + "ひゃ hya ひゅ hyu ひょ hyo びゃ bya びゅ byu びょ byo ぴゃ pya ぴゅ pyu ぴょ pyo みゃ mya みゅ myu みょ myo りゃ rya りゅ ryu りょ ryo ふぁ fa ふぃ fi ふぇ fe ふぉ fo ふゅ fyu てぃ ti でぃ di てゅ tyu でゅ dyu とぅ tu どぅ du "
                + "うぃ wi うぇ we うぉ wo ゔぁ va ゔぃ vi ゔぇ ve ゔぉ vo つぁ tsa つぃ tsi つぇ tse つぉ tso いぇ ye くぁ kwa ぐぁ gwa すぃ si ずぃ zi";
            string[] p = All.Split(' ');
            for (int i = 0; i + 1 < p.Length; i += 2) d[p[i]] = p[i + 1];
            return d;
        }

        /// <summary>Hiragana to Latin letters.</summary>
        public static string Letters(string kana)
        {
            var r = new StringBuilder();
            bool twice = false;
            for (int i = 0; i < kana.Length;)
            {
                char c = kana[i];
                string s;
                int n = 1;
                if (c == 'っ')
                {
                    twice = true;
                    i++;
                    continue;
                }
                if (c == 'ー')
                {
                    if (r.Length > 0 && "aiueo".IndexOf(r[r.Length - 1]) >= 0) r.Append(r[r.Length - 1]);
                    i++;
                    continue;
                }
                if ((c == 'ゝ' || c == 'ゞ') && i > 0) c = c == 'ゞ' && Table.ContainsKey(((char)(kana[i - 1] + 1)).ToString()) ? (char)(kana[i - 1] + 1) : kana[i - 1];
                if (i + 1 < kana.Length && Table.TryGetValue(c.ToString() + kana[i + 1], out s)) n = 2;
                else if (!Table.TryGetValue(c.ToString(), out s)) s = c.ToString();
                // "n" before a vowel would read as another sign
                if (r.Length > 0 && i > 0 && kana[i - 1] == 'ん' && "aiueoy".IndexOf(s[0]) >= 0) r.Append('\'');
                if (twice && s.Length > 0 && char.IsLetter(s[0]) && "aiueo".IndexOf(s[0]) < 0) r.Append(s.StartsWith("ch") ? 't' : s[0]);
                twice = false;
                r.Append(s);
                i += n;
            }
            return r.ToString();
        }

        // ---- kanji

        /// <summary>The longest known word that starts there and holds a kanji.</summary>
        static Word LongestAt(string t, int i, out int length)
        {
            length = 0;
            if (words == null) return null;
            if (!IsKanji(t[i]) && !(IsKana(t[i]) && i + 1 < t.Length && t.Substring(i, Math.Min(3, t.Length - i)).Any(IsKanji))) return null;
            for (int n = Math.Min(Longest, t.Length - i); n > 0; n--)
            {
                Word w;
                string s = t.Substring(i, n);
                if (!words.TryGetValue(s, out w) || !s.Any(IsKanji)) continue;
                length = n;
                return w;
            }
            return null;
        }

        /// <summary>The endings of each kind of verb, by the last kana of the word.</summary>
        static readonly Dictionary<char, string> Rows = new Dictionary<char, string> { { 'う', "わいえおっ" }, { 'く', "かきけこい" }, { 'ぐ', "がぎげごい" }, { 'す', "さしせそ" }, { 'つ', "たちてとっ" },
            { 'ぬ', "なにねのん" }, { 'ぶ', "ばびべぼん" }, { 'む', "まみめもん" }, { 'る', "らりれろっ" } };

        static void Load()
        {
            lock (loading)
            {
                if (words != null) return;
                var w = new Dictionary<string, Word>(300000);
                var k = new Dictionary<char, string[]>(13000);
                using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream("readings.gz"))
                using (var r = new StreamReader(new GZipStream(s, CompressionMode.Decompress), Encoding.UTF8))
                    for (string l; (l = r.ReadLine()) != null;)
                    {
                        string[] p = l.Split('\t');
                        if (p.Length < 2) continue;
                        if (p[0][0] == '=')
                        {
                            if (p[0].Length == 2) k[p[0][1]] = p.Skip(1).ToArray();
                            continue;
                        }
                        string[] all = p[1].Split('/');
                        w[p[0]] = new Word { Reading = all[0], Several = all.Length > 1 };
                        if (p.Length < 3 || p[0].Length < 2) continue;
                        // How the word looks with other endings, unless that is a word of its own
                        char last = p[0][p[0].Length - 1];
                        string stem = p[0].Substring(0, p[0].Length - 1), read = all[0].Substring(0, all[0].Length - 1), ends = p[2] == "i" ? "くかけさき" : "";
                        w[p[0]].Inflected = p[2] != "i";
                        if (p[2] == "5" && !Rows.TryGetValue(last, out ends)) continue;
                        if (p[2] == "1" && stem.Length > 1 && !IsKanji(stem[stem.Length - 1])) Put(w, stem, read, all.Length > 1);
                        foreach (char e in ends) Put(w, stem + e, read + e, all.Length > 1);
                    }
                for (int i = 0; i < Names.Length; i += 2) w[Names[i]] = new Word { Reading = Names[i + 1] };
                kanji = k;
                words = w;
            }
        }

        static void Put(Dictionary<string, Word> w, string form, string reading, bool several)
        {
            if (!w.ContainsKey(form)) w[form] = new Word { Reading = reading, Several = several, Inflected = true };
        }
    }

    /// <summary>Changes to many names at once. Each one takes a name and gives another; nothing is kept here.</summary>
    public static class Renaming
    {
        /// <summary>The games have room for about twice what their own editor allows.</summary>
        public const int Longest = 80;

        /// <summary>Without what a name cannot hold: line breaks, invisible signs.</summary>
        public static string Clean(string name)
        {
            string r = string.Join(" ", new string(name.Select(c => char.IsControl(c) ? ' ' : c).ToArray()).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries));
            return r.Length > Longest ? r.Substring(0, char.IsHighSurrogate(r[Longest - 1]) ? Longest - 1 : Longest).Trim() : r;
        }

        public static string Replace(string name, string what, string with)
        {
            if (what.Length == 0) return name;
            var r = new StringBuilder();
            int at = 0, i;
            while ((i = name.IndexOf(what, at, StringComparison.OrdinalIgnoreCase)) >= 0)
            {
                r.Append(name, at, i - at).Append(with);
                at = i + what.Length;
            }
            return r.Append(name, at, name.Length - at).ToString();
        }

        public static string AddStart(string name, string text) { return name.StartsWith(text, StringComparison.Ordinal) ? name : text + name; }
        public static string AddEnd(string name, string text) { return name.EndsWith(text, StringComparison.Ordinal) ? name : name + text; }
        public static string RemoveStart(string name, string text) { return name.Length > text.Length && name.StartsWith(text, StringComparison.OrdinalIgnoreCase) ? name.Substring(text.Length).TrimStart() : name; }
        public static string RemoveEnd(string name, string text) { return name.Length > text.Length && name.EndsWith(text, StringComparison.OrdinalIgnoreCase) ? name.Substring(0, name.Length - text.Length).TrimEnd() : name; }

        /// <summary>A capital at the start of each word; what is written in capitals already stays.</summary>
        public static string Capitals(string name)
        {
            var r = new StringBuilder(name);
            for (int i = 0; i < r.Length; i++)
                if (char.IsLower(r[i]) && (i == 0 || !char.IsLetterOrDigit(r[i - 1]) && r[i - 1] != '\'' && r[i - 1] != '’')) r[i] = char.ToUpperInvariant(r[i]);
            return r.ToString();
        }
    }
}
