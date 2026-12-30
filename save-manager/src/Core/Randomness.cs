// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;

namespace PspSaveManager.Core
{
    public enum Look
    {
        /// <summary>Too few bytes to tell.</summary>
        TooSmall,
        /// <summary>Like noise: encrypted, or compressed.</summary>
        Random,
        /// <summary>Has a structure: neither encrypted, nor decrypted with a wrong key.</summary>
        Structured
    }

    /// <summary>
    /// Tells readable data from noise, by counting the pairs of equal bytes. Encrypted data, like data decrypted with a wrong key, has
    /// n(n-1)/512 of them, give or take a little; the thresholds are far beyond what chance can give.
    /// </summary>
    public static class Randomness
    {
        const int Smallest = 64, Window = 256;

        public static Look Judge(byte[] d)
        {
            if (d.Length < Smallest) return Look.TooSmall;
            if (Excess(d, 0, d.Length) > 8) return Look.Structured;
            // A file may be compressed except for its header: look at each part too
            for (int o = 0; o + Window <= d.Length; o += Window) if (Excess(d, o, Window) > 12) return Look.Structured;
            return Look.Random;
        }

        /// <summary>Pairs of equal bytes beyond what chance gives, in standard deviations.</summary>
        static double Excess(byte[] d, int start, int length)
        {
            var count = new long[256];
            for (int i = 0; i < length; i++) count[d[start + i]]++;
            double pairs = 0, all = (double)length * (length - 1) / 2;
            foreach (long c in count) pairs += (double)c * (c - 1) / 2;
            return (pairs - all / 256) / Math.Sqrt(all / 256 * 255 / 256);
        }
    }
}
