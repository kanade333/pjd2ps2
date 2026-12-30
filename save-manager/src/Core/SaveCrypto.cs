// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Security.Cryptography;

namespace PspSaveManager.Core
{
    /// <summary>
    /// The PSP save format: AES-128 and its CMAC, as documented by the source code of the PPSSPP emulator (Core/HLE/sceChnnlsv.cpp,
    /// GPL 2.0 or later). This is a separate implementation, on the AES of Windows. It only reads: nothing here writes a save.
    ///
    /// An encrypted file is a 16-byte header followed by the data. The hash that PARAM.SFO holds for it is
    ///     hash = AES(CMAC(file) ^ constant ^ gameKey)
    /// so a file that is intact gives back its game key: gameKey = AES^-1(hash) ^ CMAC(file) ^ constant.
    /// A damaged file gives a wrong one, which is why KeyFinder asks for a proof before using it.
    /// </summary>
    public static class SaveCrypto
    {
        public const int HeaderSize = 16, KeySize = 16;

        sealed class Set
        {
            public byte[] Mac, MacEnd, Header, HeaderBefore, HeaderAfter, Data;
        }

        static readonly byte[] Zero = new byte[16];
        static readonly Set One = new Set {
            Mac = H("9802c4e6ec9e9e2ffc634ce42fbb4668"), MacEnd = Zero, Header = H("99244cd258f51bcbb0619ca73830075f"),
            HeaderBefore = Zero, HeaderAfter = Zero, Data = H("affe8eb13dd17ed80a61241c959256b6") };
        static readonly Set Three = new Set {
            Mac = H("8485c848750843bc9b9aeca79c7f6018"), MacEnd = H("faaa50ec2fde5493ad14b2cea53005df"), Header = H("c871fdb3bcc5d2f2e2d7729ddf826882"),
            HeaderBefore = H("d8c0b0f33e6b7685fdfb4d7d451e9203"), HeaderAfter = H("36a53eacc5269ea383d9ec256c484872"), Data = H("1c9bc490e3066481fa59fdb600bb2870") };
        static readonly Set Five = new Set {
            Mac = H("32295bd5eaf7a34216c88e48ff50d371"), MacEnd = H("cb15f407f96a523c04b9b2ee5c53fa86"), Header = H("5dc71139d01938bc027fdddcb0837d9d"),
            HeaderBefore = H("ec6d29592635a57f972a0dbca3263300"), HeaderAfter = H("7044a3aeef5da5f2857ff2d694f5363b"), Data = H("03b302e85ff381b13b8daa2a90ff5e61") };

        static byte[] H(string hex) { return Bytes.ParseKey(hex); }

        static Set For(CryptMode mode)
        {
            switch (mode)
            {
                case CryptMode.Mode1: return One;
                case CryptMode.Mode3: return Three;
                case CryptMode.Mode5: return Five;
            }
            throw new ArgumentException("not an encrypted mode", "mode");
        }

        public static bool NeedsKey(CryptMode mode) { return mode == CryptMode.Mode3 || mode == CryptMode.Mode5; }

        static byte[] Aes(byte[] key, byte[] data, bool encrypt, CipherMode mode)
        {
            using (var aes = new AesCryptoServiceProvider { Mode = mode, Padding = PaddingMode.None, Key = key, IV = Zero })
            using (var t = encrypt ? aes.CreateEncryptor() : aes.CreateDecryptor())
                return t.TransformFinalBlock(data, 0, data.Length);
        }

        static byte[] Xor(byte[] a, byte[] b)
        {
            var r = new byte[16];
            for (int i = 0; i < 16; i++) r[i] = (byte)(a[i] ^ b[i]);
            return r;
        }

        /// <summary>CMAC of the data completed with zeros up to 16 bytes, then the constant of the mode.</summary>
        static byte[] Mac(byte[] data, Set s)
        {
            byte[] sub = Aes(s.Mac, Zero, true, CipherMode.ECB);
            bool carry = (sub[0] & 0x80) != 0;
            for (int i = 0; i < 16; i++) sub[i] = (byte)((sub[i] << 1) | (i < 15 ? sub[i + 1] >> 7 : 0));
            if (carry) sub[15] ^= 0x87;
            var padded = new byte[Math.Max(16, (data.Length + 15) / 16 * 16)];
            Buffer.BlockCopy(data, 0, padded, 0, data.Length);
            for (int i = 0; i < 16; i++) padded[padded.Length - 16 + i] ^= sub[i];
            byte[] chain = Aes(s.Mac, padded, true, CipherMode.CBC);
            return Xor(Bytes.Slice(chain, chain.Length - 16, 16), s.MacEnd);
        }

        /// <summary>The hash the console writes. Without a key (mode 1, PARAM.SFO itself) the last encryption is not done.</summary>
        public static byte[] Hash(byte[] data, CryptMode mode, byte[] key)
        {
            Set s = For(mode);
            byte[] mac = Mac(data, s);
            return key == null ? mac : Aes(s.Mac, Xor(mac, key), true, CipherMode.ECB);
        }

        /// <summary>The only game key for which this file has this hash.</summary>
        public static byte[] KeyFromHash(byte[] data, CryptMode mode, byte[] hash)
        {
            if (!NeedsKey(mode)) throw new ArgumentException("this mode has no game key", "mode");
            Set s = For(mode);
            return Xor(Aes(s.Mac, hash, false, CipherMode.ECB), Mac(data, s));
        }

        /// <summary>Decrypts into a new array; the one given is left as it is. The caller has already checked the key.</summary>
        public static byte[] Decrypt(byte[] file, CryptMode mode, byte[] key)
        {
            if (file.Length <= HeaderSize) throw new SaveException(Code.FileTooShort, "");
            if (NeedsKey(mode) != (key != null)) throw new ArgumentException("key and mode do not go together", "key");
            Set s = For(mode);
            byte[] seed = Xor(Bytes.Slice(file, 0, 16), s.HeaderBefore);
            if (key != null) seed = Xor(seed, key);
            seed = Xor(Aes(s.Header, seed, false, CipherMode.ECB), s.HeaderAfter);

            int length = file.Length - HeaderSize, blocks = (length + 15) / 16;
            // Counter blocks: 12 bytes of the seed, then the block number. Decrypted in CBC, the first one with a zero IV
            var counters = new byte[blocks * 16];
            for (int i = 0; i < blocks; i++)
            {
                Buffer.BlockCopy(seed, 0, counters, i * 16, 12);
                int n = i + 1, o = i * 16 + 12;
                counters[o] = (byte)n;
                counters[o + 1] = (byte)(n >> 8);
                counters[o + 2] = (byte)(n >> 16);
                counters[o + 3] = (byte)(n >> 24);
            }
            byte[] stream = Aes(s.Data, counters, false, CipherMode.CBC);
            var result = new byte[length];
            for (int i = 0; i < length; i++) result[i] = (byte)(file[HeaderSize + i] ^ stream[i]);
            return result;
        }
    }
}
