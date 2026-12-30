// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Xml;
using System.Xml.Linq;

namespace PspSaveManager.Core
{
    /// <summary>
    /// What the user decided for each level: its name, and which sound is its music. Kept in the library (choices.xml), by the content of the level and of
    /// the sound: files may be renamed, moved or added again, the choice stays. The program never changes one by itself.
    /// </summary>
    public sealed class Choices
    {
        sealed class Choice { public string Title, Original = "", Music, MusicName = ""; }

        readonly string path;
        readonly Dictionary<string, Choice> all = new Dictionary<string, Choice>(StringComparer.Ordinal);
        readonly object writing = new object();
        /// <summary>It is there, and could not be read: then it is not written over.</summary>
        public bool Unreadable { get; private set; }

        public Choices(string root) { path = root == null ? null : Path.Combine(root, "choices.xml"); }

        // Read by the window while a thread may be writing in it
        public int Count { get { lock (all) return all.Count; } }
        public string TitleOf(string level) { Choice c; lock (all) return all.TryGetValue(level, out c) ? c.Title : null; }
        public string MusicOf(string level) { Choice c; lock (all) return all.TryGetValue(level, out c) ? c.Music : null; }

        Choice At(string level)
        {
            Choice c;
            if (!all.TryGetValue(level, out c)) all[level] = c = new Choice();
            return c;
        }

        /// <param name="title">Null or the original: back to its own name.</param>
        public void SetTitle(string level, string original, string title)
        {
            lock (all)
            {
                Choice c = At(level);
                c.Original = original;
                c.Title = title == original ? null : title;
                if (c.Title == null && c.Music == null) all.Remove(level);
            }
        }

        /// <param name="sound">SHA-256 of the sound alone. Null: the program looks for it again.</param>
        public void SetMusic(string level, string original, string sound, string name)
        {
            lock (all)
            {
                Choice c = At(level);
                c.Original = original;
                c.Music = sound;
                c.MusicName = sound == null ? "" : name;
                if (c.Title == null && c.Music == null) all.Remove(level);
            }
        }

        public void Load(Action<Message> log)
        {
            var found = new Dictionary<string, Choice>();
            Unreadable = false;
            if (path != null && File.Exists(path))
                try
                {
                    XElement x;
                    using (XmlReader r = XmlReader.Create(path, new XmlReaderSettings { DtdProcessing = DtdProcessing.Prohibit, XmlResolver = null })) x = XDocument.Load(r).Root;
                    foreach (XElement e in x.Elements("level"))
                        found[(string)e.Attribute("id")] = new Choice { Title = (string)e.Attribute("title"), Original = (string)e.Attribute("original") ?? "", Music = (string)e.Attribute("music"), MusicName = (string)e.Attribute("file") ?? "" };
                }
                catch (Exception e)
                {
                    if (!Paths.IsDiskError(e) && !(e is XmlException || e is ArgumentException || e is NullReferenceException)) throw;
                    Unreadable = true;
                    found.Clear();
                    log(new Message(Level.Error, Code.ShelfUnreadable, Path.GetFileName(path), e.Message));
                }
            lock (all)
            {
                all.Clear();
                foreach (var c in found) all[c.Key] = c.Value;
            }
        }

        public void Save()
        {
            if (path == null) return;
            if (Unreadable) throw new IOException(path);
            lock (writing)
            {
                Directory.CreateDirectory(Path.GetDirectoryName(path));
                XElement x;
                lock (all) x = new XElement("choices", all.OrderBy(c => c.Key, StringComparer.Ordinal).Select(c => new XElement("level", new XAttribute("id", c.Key), new XAttribute("original", Shelf.Safe(c.Value.Original)),
                    c.Value.Title == null ? null : new XAttribute("title", Shelf.Safe(c.Value.Title)), c.Value.Music == null ? null : new XAttribute("music", c.Value.Music),
                    c.Value.Music == null ? null : new XAttribute("file", Shelf.Safe(c.Value.MusicName)))));
                Shelf.Write(x, path);
            }
        }
    }
}
