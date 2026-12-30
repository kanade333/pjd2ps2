// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.Linq;

namespace PspSaveManager.Core
{
    /// <summary>Decrypts, in memory, the files that the analysis has cleared. The others are named, with no result for them.</summary>
    public static class Decryptor
    {
        /// <param name="onlyNew">Leaves alone what is decrypted already.</param>
        public static int Run(Library library, Action<Message> log, Action<double> progress = null, bool onlyNew = false)
        {
            var todo = library.Saves.SelectMany(s => s.Files.Where(f => f.State == FileState.Encrypted && !(onlyNew && f.Decrypted != null)).Select(f => new { Save = s, File = f })).ToList();
            if (onlyNew && todo.Count == 0) return 0;
            bool quiet = onlyNew || todo.Count > Importer.Many;
            var changed = new HashSet<SaveEntry>(todo.Select(x => x.Save));
            log(new Message(Level.Info, Code.DecryptStart, todo.Count));
            int done = 0, seen = 0;
            foreach (var x in todo)
            {
                if (progress != null) progress((double)seen++ / todo.Count);
                if (!x.File.CanDecrypt)
                {
                    log(new Message(Level.Error, Code.FileNotDecrypted, x.Save.Name, x.File.Name, x.File.Integrity));
                    continue;
                }
                x.File.Decrypted = SaveCrypto.Decrypt(x.File.Data, x.File.Mode, x.File.Key == null ? null : x.File.Key.Key);
                done++;
                if (!quiet) log(new Message(Level.Good, Code.FileDecrypted, x.Save.Name, x.File.Name, (long)x.File.Decrypted.Length));
            }
            foreach (ContentSource s in library.Sources) if (s.Saves.Any(changed.Contains)) s.Derive();
            if (progress != null) progress(1);
            if (todo.Count == 0) log(new Message(Level.Warning, Code.DecryptNothing));
            else log(new Message(done == todo.Count ? Level.Good : Level.Warning, Code.DecryptDone, done, todo.Count));
            return done;
        }
    }
}
