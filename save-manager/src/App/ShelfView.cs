// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using PspSaveManager.Core;

namespace PspSaveManager.App
{
    public sealed class ShelfRow
    {
        public ShelfEntry Entry { get; set; }
        public string Name { get; set; }
        public string Line { get; set; }
        public string Collections { get; set; }
        public Visibility Tagged { get; set; }
        public string Spoken { get { return Name + ", " + Line; } }
        public override string ToString() { return Spoken; }
    }

    public sealed class ShelfFileRow
    {
        public string Name { get; set; }
        public string Icon { get; set; }
        public Brush IconBrush { get; set; }
        public string Size { get; set; }
        public string Kind { get; set; }
        public string Sha { get; set; }
    }

    /// <summary>The Custom Content Library: search, collections, notes, and what can be done with an entry.</summary>
    public sealed class ShelfView
    {
        const int MostFiles = 300;

        readonly MainWindow main;
        readonly ListBox entries;
        readonly TextBox search, notes, collections;
        string collection;
        bool filling;

        public ShelfView(MainWindow main)
        {
            this.main = main;
            entries = main.Get<ListBox>("Entries");
            search = main.Get<TextBox>("Search");
            notes = main.Get<TextBox>("EntryNotes");
            collections = main.Get<TextBox>("EntryCollections");
            search.TextChanged += (s, e) =>
            {
                main.Label("SearchHint").Visibility = search.Text.Length == 0 ? Visibility.Visible : Visibility.Collapsed;
                if (!main.Busy) Refresh();
            };
            entries.SelectionChanged += (s, e) =>
            {
                if (filling) return;
                if (e.RemovedItems.Count > 0) Keep(((ShelfRow)e.RemovedItems[0]).Entry);
                Show();
            };
            notes.LostKeyboardFocus += (s, e) => Keep();
            collections.LostKeyboardFocus += (s, e) => { if (Keep()) Refresh(); };
        }

        public ShelfEntry Selected { get { return entries.SelectedItem == null ? null : ((ShelfRow)entries.SelectedItem).Entry; } }

        public void Select(ShelfEntry e)
        {
            search.Text = "";
            collection = null;
            Refresh(e);
        }

        public void Refresh(ShelfEntry wanted = null)
        {
            wanted = wanted ?? Selected;
            var all = main.Shelf.Entries;
            var names = all.SelectMany(e => e.Collections).Distinct(StringComparer.OrdinalIgnoreCase).OrderBy(c => c, StringComparer.CurrentCultureIgnoreCase).ToList();
            if (collection != null && !names.Contains(collection, StringComparer.OrdinalIgnoreCase)) collection = null;
            var panel = main.Get<WrapPanel>("CollectionChoice");
            panel.Children.Clear();
            if (names.Count > 0)
                foreach (string c in new string[] { null }.Concat(names))
                {
                    string mine = c;
                    var b = new RadioButton { Style = (Style)main.Window.FindResource("Choice"), Content = c ?? Texts.Get("cat.All"), IsChecked = string.Equals(c, collection, StringComparison.OrdinalIgnoreCase),
                        Padding = new Thickness(8, 4, 8, 4), GroupName = "Collection", FontSize = 12 };
                    b.Click += (s, e) => { collection = mine; Refresh(); };
                    panel.Children.Add(b);
                }
            var shown = all.Where(e => (collection == null || e.Collections.Contains(collection, StringComparer.OrdinalIgnoreCase)) && e.Matches(search.Text)).ToList();
            filling = true;
            entries.ItemsSource = shown.Select(e => new ShelfRow { Entry = e, Name = e.Name, Line = string.Join(", ", e.Games.Take(1).Concat(new[] { Sum(e) })), Collections = string.Join(", ", e.Collections),
                Tagged = e.Collections.Count > 0 ? Visibility.Visible : Visibility.Collapsed }).ToList();
            entries.SelectedIndex = Math.Max(shown.Count > 0 ? 0 : -1, shown.IndexOf(wanted));
            filling = false;
            main.Label("ShelfCount").Text = shown.Count == all.Count ? string.Format(Texts.Get("shelf.count"), all.Count) : string.Format(Texts.Get("shelf.found"), shown.Count, all.Count);
            main.Label("ShelfEmptyTitle").Text = Texts.Get(all.Count == 0 ? "shelf.empty" : "shelf.nothing");
            main.Label("ShelfEmptyText").Text = all.Count == 0 ? string.Format(Texts.Get("shelf.empty.text"), main.Shelf.Root) : Texts.Get("shelf.nothing.text");
            Show();
        }

        static string Sum(ShelfEntry e) { return string.Format(Texts.Get("files.size"), e.Files.Count, Texts.Size(e.Size)); }

        void Show()
        {
            ShelfEntry e = Selected;
            main.Get<UIElement>("ShelfEmpty").Visibility = e == null ? Visibility.Visible : Visibility.Collapsed;
            main.Get<UIElement>("EntryDetail").Visibility = e == null ? Visibility.Collapsed : Visibility.Visible;
            main.RefreshActions();
            if (e == null) return;
            main.Label("EntryName").Text = e.Name;
            main.Label("EntryLine").Text = string.Format(Texts.Get("shelf.added"), e.Imported.ToString("f", Texts.Culture)) + ", " + Sum(e);
            var rows = e.Games.Select(g => main.Files.Row("detail.game", g)).Concat(main.Files.CreditRows(e.Credits)).ToList();
            if (e.Credits.Count == 0) rows.Add(main.Files.Row("info.author", Texts.Get("author.none"), "Muted"));
            rows.Add(main.Files.Row("info.origin", e.Source, "Muted"));
            if (e.Origins.Count > 0) rows.Add(main.Files.Row("entry.origins", string.Join("\r\n", e.Origins.Take(40).Select(o => o.Sha256.Substring(0, 12) + "…  " + o.Path)) + (e.Origins.Count > 40 ? "\r\n…" : ""), "Muted"));
            main.Get<ItemsControl>("EntryInfo").ItemsSource = rows;
            if (!notes.IsKeyboardFocused) notes.Text = e.Notes;
            if (!collections.IsKeyboardFocused) collections.Text = string.Join(", ", e.Collections);
            main.Label("EntryFilesTitle").Text = e.Files.Count > MostFiles ? string.Format(Texts.Get("shelf.files.first"), MostFiles, e.Files.Count) : string.Format(Texts.Get("shelf.files"), e.Files.Count);
            main.Get<ItemsControl>("EntryFiles").ItemsSource = e.Files.Take(MostFiles).Select(f => new ShelfFileRow { Name = f.Path.Replace(Shelf.Originals, ""), Size = Texts.Size(f.Size), Icon = FilesView.Glyph(f.Category),
                IconBrush = main.Color(f.Corrupt ? "Bad" : f.Derived ? "Good" : "Muted"), Kind = Texts.Get("cat." + f.Category) + ", " + Texts.Format(f.Format)
                    + (f.Corrupt ? ", " + Texts.Get("damaged") : "") + string.Concat(f.Details.Where(d => d.Key == "duration" || d.Key == "title").Select(d => ", " + d.Value)), Sha = "SHA-256 " + f.Sha256 }).ToList();
        }

        /// <summary>Saves the notes and the collections, if they have changed.</summary>
        public bool Keep(ShelfEntry e = null)
        {
            e = e ?? Selected;
            if (e == null || !main.Shelf.Entries.Contains(e)) return false;
            var list = collections.Text.Split(',', ';').Select(c => c.Trim()).Where(c => c.Length > 0).Distinct(StringComparer.OrdinalIgnoreCase).ToList();
            if (notes.Text == e.Notes && list.SequenceEqual(e.Collections)) return false;
            string oldNotes = e.Notes;
            List<string> old = e.Collections;
            e.Notes = notes.Text;
            e.Collections = list;
            try { Shelf.Save(e); }
            catch (Exception x)
            {
                if (!Paths.IsDiskError(x)) throw;
                e.Notes = oldNotes;
                e.Collections = old;
                main.Log(new Message(Level.Error, Code.ShelfFailed, e.Name, x.Message));
                return false;
            }
            e.Touch();
            main.Log(new Message(Level.Info, Code.ShelfSaved, e.Name));
            return true;
        }

        public static void OpenFolder(string path) { Process.Start("explorer.exe", "\"" + path + "\"").Dispose(); }
    }
}
