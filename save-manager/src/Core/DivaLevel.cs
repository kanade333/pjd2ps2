// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text;

namespace PspSaveManager.Core
{
    public struct DivaNote
    {
        /// <summary>0 triangle, 1 circle, 2 cross, 3 square.</summary>
        public int Button;
        public int Step;
        public double Seconds;
    }

    /// <summary>
    /// A level made with the editor of the first Project DIVA on PSP: the content of the SECURE.BIN of ULJM05472EDIT00 to EDIT89, once
    /// readable. Everything the game could not have written is refused, so a file is only called a level when it is one.
    /// </summary>
    public sealed class DivaLevel
    {
        public const int Size = 0x8BF4;
        const int Words = 8000, Bars = 200;

        public static readonly string[] ListNames = { "stage", "display", "dance", "camera", "face", "note" };
        static readonly int[] Width = { 6, 4, 11, 22, 5, 10 }, StepsInBar = { 2, 4, 6, 8 };

        /// <summary>Only if they were asked for: they take ten times the room of the rest.</summary>
        public readonly List<int[]>[] Commands = new List<int[]>[6];
        public readonly List<DivaNote> Notes = new List<DivaNote>();
        public readonly List<KeyValuePair<int, int>> Tempos, Signatures;
        public readonly string Title, EditName;
        public readonly int Length, Outfit, ButtonSound;
        public readonly int[] Stages, Dances;
        public readonly double Seconds, MusicStart;

        /// <summary>Null if these bytes are not a level of the game.</summary>
        /// <param name="whole">Keeps every command, for ToJson.</param>
        public static DivaLevel Parse(byte[] d, bool whole = false)
        {
            if (d.Length != Size) return null;
            try { return new DivaLevel(d, whole); }
            catch (FormatException) { return null; }
        }

        /// <summary>What tells a level from another, wherever it is; the same number as in PrimaPort (outils/dlc.py, empreinte).</summary>
        public readonly string Digest;
        public static string DigestOf(byte[] d)
        {
            uint crc = Crc32.Of(d, 0, d.Length);
            return (crc == 0 ? 1 : crc).ToString("x8");
        }

        static int Int(byte[] d, int p) { return BitConverter.ToInt32(d, p); }

        static void Need(bool ok) { if (!ok) throw new FormatException(); }

        DivaLevel(byte[] d, bool whole)
        {
            int at = 0;
            for (int k = 0; k < 6; k++)
            {
                int size = Int(d, 0x7D18 + 4 * k), start = Int(d, 0x7D30 + 4 * k);
                Need(size >= 0 && size % Width[k] == 0 && start == at && at + size <= Words);
                Commands[k] = new List<int[]>();
                int before = -1;
                for (int i = at; i < at + size; i += Width[k])
                {
                    int[] c = Enumerable.Range(i, Width[k]).Select(x => Int(d, 4 * x)).ToArray();
                    Need(c[0] == 1 && c[1] > before && Plausible(k, c));
                    before = c[1];
                    Commands[k].Add(c);
                }
                at += size;
            }
            Length = Int(d, 0x89C8);
            Outfit = Int(d, 0x89CC);
            Stages = Enumerable.Range(0, 20).Select(i => Int(d, 0x89D0 + 4 * i)).ToArray();
            Dances = Enumerable.Range(0, 30).Select(i => Int(d, 0x8A20 + 4 * i)).ToArray();
            Need(Length >= 1 && Length <= Bars && Outfit >= 0 && Outfit <= 53 && Stages.All(x => x >= -1 && x < 228) && Dances.All(x => x >= -1 && x < 73));
            ButtonSound = Int(d, 0x8A98);
            EditName = Text(d, 0x8AA0);
            Title = Text(d, 0x8ACC);
            MusicStart = BitConverter.ToSingle(d, 0x8AF8);
            Need(!double.IsNaN(MusicStart) && Math.Abs(MusicStart) <= 600);
            Tempos = Changes(d, 0x7D48, 1, 999);
            Signatures = Changes(d, 0x8388, 0, 3);

            // First step and first instant of each bar; a step is half a beat
            var steps = new int[Length + 1];
            var times = new double[Length + 1];
            for (int m = 0; m < Length; m++)
            {
                int n = StepsInBar[At(Signatures, m)];
                steps[m + 1] = steps[m] + n;
                times[m + 1] = times[m] + n * 30.0 / At(Tempos, m);
            }
            Seconds = times[Length];
            int bar = 0;
            foreach (int[] c in Commands[5])
            {
                if (c[1] >= steps[Length]) break;       // after the end: never played
                while (c[1] >= steps[bar + 1]) bar++;
                Notes.Add(new DivaNote { Button = c[3], Step = c[1], Seconds = times[bar] + (c[1] - steps[bar]) * 30.0 / At(Tempos, bar) });
            }
            Notes.TrimExcess();
            Digest = DigestOf(d);
            if (!whole) Array.Clear(Commands, 0, 6);
        }

        static bool Plausible(int k, int[] c)
        {
            switch (k)
            {
                case 0: return c[2] == 15 && c[3] == -1 && c[4] == 14 && c[5] >= 1 && c[5] <= 20;
                case 1: return c[2] == 4 && (c[3] == 0 || c[3] == 1);
                case 2: return c[2] == 27 && c[3] >= 0 && c[3] < 30 && c[4] >= 0 && c[4] <= 100000 && c[5] == 20 && c[6] == 0 && c[8] == 20 && c[9] == 1
                    && c[7] >= 0 && c[7] < 9 && c[10] >= 0 && c[10] < 9;
                case 3: return c[2] == 31 && c[3] >= 0 && c[3] <= 10000 && c.Skip(4).All(x => x >= -100000000 && x <= 100000000);
                case 4: return c[2] == 30 && c[3] >= 0 && c[3] <= 14 && c[4] >= 0 && c[4] <= 6;
                default: return c[2] == 6 && c[3] >= 0 && c[3] <= 3 && c.Skip(4).All(x => x >= -2000000 && x <= 2000000);
            }
        }

        static string Text(byte[] d, int p)
        {
            int n = Int(d, p + 40), i = 0;
            Need(n >= 0 && n <= 40);
            while (i < n && d[p + i] != 0) i++;
            return Encoding.GetEncoding(932).GetString(d, p, i).Trim();
        }

        static List<KeyValuePair<int, int>> Changes(byte[] d, int p, int low, int high)
        {
            var r = new List<KeyValuePair<int, int>>();
            for (int i = 0; i < Bars; i++)
            {
                int bar = Int(d, p + 4 * i), value = Int(d, p + 4 * (Bars + i));
                if (bar == -1) break;
                Need(bar >= 0 && bar < 1000 && value >= low && value <= high && (r.Count == 0 || bar > r[r.Count - 1].Key));
                r.Add(new KeyValuePair<int, int>(bar, value));
            }
            Need(r.Count > 0 && r[0].Key == 0);
            return r;
        }

        static int At(List<KeyValuePair<int, int>> changes, int bar) { return changes.Last(c => c.Key <= bar).Value; }

        public string Tempo
        {
            get
            {
                int low = Tempos.Min(t => t.Value), high = Tempos.Max(t => t.Value);
                return low == high ? low + " BPM" : low + "–" + high + " BPM";
            }
        }

        /// <summary>The level in a form that any program can read, every command included. The numbers are those of the game.</summary>
        public string ToJson()
        {
            Func<IEnumerable<int>, string> list = x => "[" + string.Join(", ", x) + "]";
            Func<double, string> real = x => x.ToString("0.####", CultureInfo.InvariantCulture);
            string[] buttons = { "triangle", "circle", "cross", "square" }, bars = { "unknown", "2/4", "3/4", "4/4" };
            var s = new StringBuilder("{\r\n");
            s.Append("  \"format\": \"Project DIVA (PSP, ULJM05472) edit data\",\r\n");
            s.Append("  \"title\": ").Append(TextReading.Quote(Title)).Append(",\r\n  \"editName\": ").Append(TextReading.Quote(EditName)).Append(",\r\n");
            s.Append("  \"seconds\": ").Append(real(Seconds)).Append(",\r\n  \"bars\": ").Append(Length).Append(",\r\n  \"musicStartSeconds\": ").Append(real(MusicStart)).Append(",\r\n");
            s.Append("  \"outfit\": ").Append(Outfit).Append(",\r\n  \"buttonSound\": ").Append(ButtonSound).Append(",\r\n");
            s.Append("  \"stages\": ").Append(list(Stages)).Append(",\r\n  \"dances\": ").Append(list(Dances)).Append(",\r\n");
            s.Append("  \"tempos\": [").Append(string.Join(", ", Tempos.Select(t => "{\"bar\": " + t.Key + ", \"bpm\": " + t.Value + "}"))).Append("],\r\n");
            s.Append("  \"timeSignatures\": [").Append(string.Join(", ", Signatures.Select(t => "{\"bar\": " + t.Key + ", \"value\": \"" + bars[t.Value] + "\"}"))).Append("],\r\n");
            s.Append("  \"notes\": [\r\n").Append(string.Join(",\r\n", Notes.Select(n => "    {\"step\": " + n.Step + ", \"seconds\": " + real(n.Seconds) + ", \"button\": \"" + buttons[n.Button] + "\"}"))).Append("\r\n  ],\r\n");
            s.Append("  \"commands\": {\r\n").Append(string.Join(",\r\n", Commands.Select((l, k) => "    \"" + ListNames[k] + "\": [" + string.Join(", ", l.Select(c => list(c))) + "]"))).Append("\r\n  }\r\n}\r\n");
            return s.ToString();
        }
    }
}
