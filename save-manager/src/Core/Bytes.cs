// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Security.Cryptography;
using System.Text;

namespace PspSaveManager.Core
{
    public static class Bytes
    {
        public static bool Same(byte[] a, byte[] b)
        {
            if (a == null || b == null || a.Length != b.Length) return false;
            for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false;
            return true;
        }

        public static bool IsZero(byte[] a)
        {
            foreach (byte x in a) if (x != 0) return false;
            return true;
        }

        public static byte[] Slice(byte[] a, int start, int length)
        {
            var r = new byte[length];
            Buffer.BlockCopy(a, start, r, 0, length);
            return r;
        }

        public static string Hex(byte[] a)
        {
            var s = new StringBuilder(a.Length * 2);
            foreach (byte x in a) s.Append(x.ToString("X2"));
            return s.ToString();
        }

        /// <summary>A 16-byte key from its 32 hexadecimal digits (spaces, dashes and 0x allowed), or null.</summary>
        public static byte[] ParseKey(string text)
        {
            var s = new StringBuilder();
            string t = (text ?? "").Trim();
            if (t.StartsWith("0x", StringComparison.OrdinalIgnoreCase)) t = t.Substring(2);
            foreach (char c in t)
            {
                if (char.IsWhiteSpace(c) || c == '-') continue;
                if (!Uri.IsHexDigit(c)) return null;
                s.Append(c);
            }
            if (s.Length != 32) return null;
            var r = new byte[16];
            for (int i = 0; i < 16; i++) r[i] = Convert.ToByte(s.ToString(2 * i, 2), 16);
            return r;
        }

        public static string Sha256(byte[] a)
        {
            using (var h = new SHA256CryptoServiceProvider()) return Hex(h.ComputeHash(a));
        }

        public static int IndexOf(byte[] where, byte[] what)
        {
            int last = where.Length - what.Length;
            for (int i = 0; i <= last; i++)
            {
                if (where[i] != what[0]) continue;
                int j = 1;
                while (j < what.Length && where[i + j] == what[j]) j++;
                if (j == what.Length) return i;
            }
            return -1;
        }
    }
}
