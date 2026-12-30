// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.Linq;

namespace PspSaveManager.Core
{
    /// <summary>
    /// Works out what each file is, whether it is intact, and which key opens it. A key is only accepted with a proof:
    ///   the user typed it, or it is written in the game's program, and it is the one that gives the hash of PARAM.SFO;
    ///   two different files give the same key;
    ///   or the content becomes readable with it, which chance cannot do.
    /// </summary>
    public sealed class Analyzer
    {
        sealed class Candidate
        {
            public SaveEntry Save;
            public SaveFile File;
            public byte[] Key;
        }

        readonly Library library;
        readonly Action<Message> log;
        readonly Action<double> progress;

        public Analyzer(Library library, Action<Message> log, Action<double> progress = null)
        {
            this.library = library;
            this.log = log;
            this.progress = progress ?? (x => { });
        }

        bool quiet;

        void Say(Level level, Code code, params object[] args)
        {
            if (!quiet || level == Level.Warning || level == Level.Error) log(new Message(level, code, args));
        }

        /// <summary>Looks only at what was added since the last time.</summary>
        public void RunOnNew()
        {
            var todo = library.Saves.Where(s => !s.Analyzed).ToList();
            if (todo.Count > 0) Run("", todo, true);
        }

        /// <param name="typedKey">What the user typed; empty to find the keys without it.</param>
        public void Run(string typedKey) { Run(typedKey, library.Saves.ToList(), library.Saves.Count > Importer.Many); }

        void Run(string typedKey, List<SaveEntry> todo, bool few)
        {
            byte[] typed = null;
            if (!string.IsNullOrWhiteSpace(typedKey) && (typed = Bytes.ParseKey(typedKey)) == null) throw new SaveException(Code.KeyMalformed);
            Say(Level.Info, Code.AnalysisStart, todo.Count);
            quiet = few;

            var candidates = new List<Candidate>();
            for (int i = 0; i < todo.Count; i++)
            {
                progress(0.4 * i / todo.Count);
                candidates.AddRange(Inspect(todo[i]));
            }
            Prove(candidates, typed);
            JudgeTheRest(candidates, typed);
            var loose = todo.Where(s => s.Sfo == null).ToList();
            foreach (SaveEntry s in loose) InspectLoose(s, typed);
            foreach (SaveEntry s in todo) s.Analyzed = true;
            var changed = new HashSet<SaveEntry>(todo);
            foreach (ContentSource s in library.Sources) if (s.Saves.Any(changed.Contains)) s.Derive();
            CompareWithPrograms();
            progress(1);
            quiet = false;
            int files = todo.Sum(s => s.Files.Count(f => f.CanDecrypt));
            Say(files > 0 ? Level.Good : Level.Info, Code.AnalysisDone, todo.Count, files);
        }

        // ---- 1. what PARAM.SFO says

        IEnumerable<Candidate> Inspect(SaveEntry save)
        {
            var found = new List<Candidate>();
            save.Sfo = null;
            save.SfoError = null;
            save.SfoIntegrity = SfoIntegrity.Unknown;
            save.Missing.Clear();
            foreach (SaveFile f in save.Files)
            {
                f.Forget();
                if (Importer.IsCompanion(f.Name)) f.State = FileState.Companion;
            }
            SaveFile sfoFile = save.Find("PARAM.SFO");
            if (sfoFile == null)
            {
                Say(Level.Warning, Code.SfoMissing, save.Name);
                return found;
            }
            try { save.Sfo = ParamSfo.Parse(sfoFile.Data); }
            catch (SaveException e)
            {
                save.SfoError = e.Code;
                Say(Level.Error, e.Code, save.Name);
                return found;
            }
            ParamSfo sfo = save.Sfo;
            save.SfoIntegrity = sfo.CheckIntegrity();
            if (!sfo.IsSave) Say(Level.Warning, Code.SfoNoParams, save.Name);
            else if (save.SfoIntegrity == SfoIntegrity.Intact) Say(Level.Good, Code.SfoIntact, save.Name);
            else if (save.SfoIntegrity == SfoIntegrity.Altered) Say(Level.Warning, Code.SfoAltered, save.Name);
            else Say(Level.Info, Code.SfoNoHash, save.Name);
            sfoFile.Integrity = save.SfoIntegrity == SfoIntegrity.Intact ? Integrity.Verified : save.SfoIntegrity == SfoIntegrity.Altered ? Integrity.Failed : Integrity.NoHash;

            foreach (SfoFile declared in sfo.Files)
            {
                SaveFile f = save.Find(declared.Name);
                if (f == null)
                {
                    save.Missing.Add(declared.Name);
                    Say(Level.Error, Code.FileNotOnDisk, save.Name, declared.Name);
                    continue;
                }
                if (f.State != FileState.New) continue;
                f.Mode = sfo.Mode;
                Look look = Randomness.Judge(f.Data);
                if (sfo.Mode == CryptMode.None || (!declared.HasHash && look == Look.Structured))
                {
                    f.State = FileState.NotEncrypted;
                    f.Integrity = Integrity.NoHash;
                    Say(Level.Info, Code.FileNotEncrypted, save.Name, f.Name);
                }
                else if (f.Data.Length <= SaveCrypto.HeaderSize)
                {
                    f.State = FileState.TooShort;
                    Say(Level.Error, Code.FileTooShort, save.Name, f.Name);
                }
                else if (look == Look.Structured)
                {
                    f.State = FileState.AlreadyDecrypted;
                    f.Integrity = Integrity.NoHash;
                    Say(Level.Warning, Code.FileAlreadyDecrypted, save.Name, f.Name);
                }
                else
                {
                    f.State = FileState.Encrypted;
                    if (!declared.HasHash)
                        found.Add(new Candidate { Save = save, File = f });
                    else if (SaveCrypto.NeedsKey(sfo.Mode))
                        found.Add(new Candidate { Save = save, File = f, Key = SaveCrypto.KeyFromHash(f.Data, sfo.Mode, declared.Hash) });
                    else
                    {
                        bool ok = Bytes.Same(SaveCrypto.Hash(f.Data, sfo.Mode, null), declared.Hash);
                        f.Integrity = ok ? Integrity.Verified : Integrity.Failed;
                        if (ok) Say(Level.Good, Code.KeyNotNeeded, save.Name, f.Name);
                        else Say(Level.Error, Code.FileDamaged, save.Name, f.Name);
                    }
                }
            }
            // What PARAM.SFO does not declare, the console does not encrypt
            foreach (SaveFile f in save.Files.Where(x => x.State == FileState.New))
            {
                f.State = Randomness.Judge(f.Data) == Look.Random ? FileState.Unknown : FileState.NotEncrypted;
                f.Integrity = Integrity.NoHash;
            }
            return found;
        }

        // ---- 2. keys with a proof

        void Prove(List<Candidate> all, byte[] typed)
        {
            var agree = new HashSet<string>(all.Where(c => c.Key != null).GroupBy(c => Bytes.Hex(c.Key))
                .Where(g => g.Select(c => Bytes.Sha256(c.File.Data)).Distinct().Count() > 1).Select(g => g.Key));
            int n = 0;
            foreach (Candidate c in all)
            {
                progress(0.4 + 0.4 * n++ / all.Count);
                if (c.Key == null) continue;
                KeyProof proof = Proof(c, typed, agree);
                if (proof == null) continue;
                c.File.Key = proof;
                c.File.Integrity = Integrity.Verified;
                if (typed != null && proof.Origin != KeyOrigin.Typed) Say(Level.Warning, Code.KeyMismatchFallback, c.Save.Name, c.File.Name);
                Say(Level.Good, Code.KeyFound, c.Save.Name, Bytes.Hex(proof.Key), proof.Origin, proof.Where, proof.Offset);
                Say(Level.Good, Code.FileVerified, c.Save.Name, c.File.Name);
            }
        }

        static readonly System.Text.RegularExpressions.Regex LevelFolder = new System.Text.RegularExpressions.Regex("^ULJM05472EDIT[0-9]{2}");

        /// <summary>A save where the first Project DIVA keeps a level.</summary>
        public static bool ShouldBeLevel(SaveEntry s, string file)
        {
            return string.Equals(file, "SECURE.BIN", StringComparison.OrdinalIgnoreCase) && (LevelFolder.IsMatch(s.Name) || s.Sfo != null && LevelFolder.IsMatch(s.Sfo.Directory));
        }

        KeyProof Proof(Candidate c, byte[] typed, HashSet<string> agree)
        {
            KeyProof proof = AnyProof(c, typed, agree);
            // For a level, what comes out has to be one, whatever the key comes from
            return proof != null && ShouldBeLevel(c.Save, c.File.Name) && DivaLevel.Parse(SaveCrypto.Decrypt(c.File.Data, c.File.Mode, c.Key)) == null ? null : proof;
        }

        KeyProof AnyProof(Candidate c, byte[] typed, HashSet<string> agree)
        {
            if (Bytes.Same(typed, c.Key)) return new KeyProof(c.Key, KeyOrigin.Typed);
            foreach (Program p in library.Programs)
            {
                int at = p.Find(c.Key);
                if (at >= 0) return new KeyProof(c.Key, KeyOrigin.Program, p.Name, at);
            }
            if (agree.Contains(Bytes.Hex(c.Key))) return new KeyProof(c.Key, KeyOrigin.SeveralFiles);
            return Randomness.Judge(SaveCrypto.Decrypt(c.File.Data, c.File.Mode, c.Key)) == Look.Structured ? new KeyProof(c.Key, KeyOrigin.Content) : null;
        }

        // ---- 3. files whose own hash proves nothing: try the keys we are sure of

        void JudgeTheRest(List<Candidate> all, byte[] typed)
        {
            List<KeyProof> known = KnownKeys(typed);
            foreach (Candidate c in all.Where(x => x.File.Key == null))
            {
                KeyProof opens = known.FirstOrDefault(k => Randomness.Judge(SaveCrypto.Decrypt(c.File.Data, c.File.Mode, k.Key)) == Look.Structured);
                if (c.Key == null)
                {
                    if (opens != null)
                    {
                        c.File.Key = opens;
                        c.File.Integrity = Integrity.ReadableOnly;
                        Say(Level.Warning, Code.FileVerifiedByContent, c.Save.Name, c.File.Name);
                    }
                    else
                    {
                        c.File.Integrity = Integrity.NoHash;
                        Say(Level.Warning, Code.FileNoHash, c.Save.Name, c.File.Name);
                    }
                }
                else if (opens != null)
                {
                    // The key is right, since the content is readable, but the hash is not: some of the file has changed
                    c.File.Integrity = Integrity.Failed;
                    Say(Level.Error, Code.FileDamaged, c.Save.Name, c.File.Name);
                }
                else
                {
                    c.File.Integrity = Integrity.NeedsKey;
                    Say(Level.Warning, typed != null ? Code.KeyMismatch : Code.KeyNotProven, c.Save.Name, c.File.Name);
                }
            }
        }

        List<KeyProof> KnownKeys(byte[] typed)
        {
            var known = library.Saves.SelectMany(s => s.Files).Where(f => f.Key != null).Select(f => f.Key).ToList();
            if (typed != null) known.Insert(0, new KeyProof(typed, KeyOrigin.Typed));
            return known.GroupBy(k => Bytes.Hex(k.Key)).Select(g => g.First()).ToList();
        }

        // ---- 4. files without a usable PARAM.SFO

        void InspectLoose(SaveEntry save, byte[] typed)
        {
            foreach (SaveFile f in save.Files.Where(x => x.State == FileState.New))
            {
                f.State = FileState.Unknown;
                f.Integrity = Integrity.NoHash;
                if (Randomness.Judge(f.Data) != Look.Random)
                {
                    Say(Level.Warning, Code.LooseReadable, f.Name);
                    continue;
                }
                var tries = KnownKeys(typed).SelectMany(k => new[] { Tuple.Create(CryptMode.Mode5, k), Tuple.Create(CryptMode.Mode3, k) })
                    .Concat(new[] { Tuple.Create(CryptMode.Mode1, (KeyProof)null) });
                foreach (var t in tries)
                {
                    if (Randomness.Judge(SaveCrypto.Decrypt(f.Data, t.Item1, t.Item2 == null ? null : t.Item2.Key)) != Look.Structured) continue;
                    f.State = FileState.Encrypted;
                    f.Mode = t.Item1;
                    f.Key = t.Item2;
                    f.Integrity = Integrity.ReadableOnly;
                    Say(Level.Warning, Code.FileVerifiedByContent, save.Name, f.Name);
                    break;
                }
                if (f.State == FileState.Unknown) Say(Level.Warning, Code.LooseRandom, f.Name);
            }
        }

        void CompareWithPrograms()
        {
            foreach (Program p in library.Programs)
            {
                if (p.Kind == ProgramKind.Encrypted) Say(Level.Warning, Code.ProgramUnusable, p.Name);
                else if (p.GameId.Length > 0 && library.Saves.Count > 0 && library.Saves.All(s => s.GameId != p.GameId)
                    && !library.Saves.Any(s => s.Files.Any(f => f.Key != null && f.Key.Origin == KeyOrigin.Program && f.Key.Where == p.Name)))
                    Say(Level.Info, Code.ProgramOtherGame, p.Name, p.GameId);
            }
        }
    }
}
