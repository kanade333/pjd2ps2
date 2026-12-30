// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// Custom DLCs: the levels made with the editor of a PSP game, that the person adds to a disc. This is what is known of them: the reader (outils/dlc.py)
// finds them and says what they are worth, and here they are kept in order. One Niveaux for each port that takes levels; its page: Liste.cs.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Threading;
using PspSaveManager.Core;

namespace PrimaPort
{

sealed class Niveau
{
    public string Etat = "", Titre = "", Nom = "", Chemin = "", Musique = "", Empreinte = "", Detail = "";      // Etat, in the words of the reader: pret, musique, chiffre, abime, autre_jeu
    public string Donne = "";               // the name that the person gave it in Tools: it is shown everywhere instead of its title
    public string Anglais = "";             // its title in English, while the person asks for it: only the official levels have one (Titres.cs)
    public string Nouveau { get { return Donne != "" ? Donne : Anglais; } }         // what is shown instead of its title; "" if nothing is
    public int Place = -1, Notes;           // Place: its number on the PSP, 0 to 89; -1 when nothing tells it
    public double Secondes;
    public bool Choisie;                    // its music, by the person: the reader does not change it any more
    public bool Possible { get { return Etat == "pret" || Etat == "musique"; } }       // it can go on a disc, now or once it has its music
    public bool SansNom { get { return Titre + Donne == "" && !Possible; } }                   // nothing to call it by, but its folder
    public string EnClair { get { return SansNom ? Path.GetFileName(Chemin) : Nouveau != "" ? Nouveau : Titre == "" ? T.De("dlc_sans_titre") : Titre; } }
}

sealed class Niveaux
{
    public const int Max = 64;              // on a disc: MAX in dlc.py
    public List<Niveau> Liste = new List<Niveau>();         // in the order of the disc, then those that cannot go on it
    public readonly Dictionary<string, double> Sons = new Dictionary<string, double>(StringComparer.OrdinalIgnoreCase);     // the music files seen so far, and their seconds
    public string Message = "", Souci = "";         // what came out of the last search, and what did not work in it
    public int Recherches;                  // how many of them are over
    public Niveau[] AMontrer;               // the levels that the last one added or changed: the last and the first of them, then the one to pick
    public event Action<string> Casse;      // the reader itself broke: its details
    public Memoire Memoire;                 // the names and the music that the person chose, for good
    readonly Atelier atelier;
    readonly string script;
    Travail lecteur;
    readonly Queue<string[]> arrive = new Queue<string[]>();                    // what it says waits here for the clock of the window
    readonly List<string> attente = new List<string>();                         // given during a search: for the next one
    readonly Dictionary<Niveau, string> voulus = new Dictionary<Niveau, string>();      // music chosen by hand, that the reader has to look at first
    readonly Stopwatch depuis = new Stopwatch();
    bool montre;
    static int numero;                      // of the searches: each has its own list of paths
    // the search under way, with those that follow it at once: what is given meanwhile makes one answer with the rest
    readonly HashSet<string> retires = new HashSet<string>(StringComparer.OrdinalIgnoreCase);           // taken out of the list since it started: it still speaks of them
    string[] donnes = new string[0];
    readonly List<string[]> vides = new List<string[]>();       // path, why nothing was found there
    readonly HashSet<string> fermes = new HashSet<string>(StringComparer.OrdinalIgnoreCase), archives = new HashSet<string>(StringComparer.OrdinalIgnoreCase);       // folders and archives that could not be opened
    readonly Dictionary<Niveau, string> avant = new Dictionary<Niveau, string>();       // the levels that were there before it, and their state then
    readonly HashSet<Niveau> nouveaux = new HashSet<Niveau>(), redonnes = new HashSet<Niveau>(), changes = new HashSet<Niveau>(), remis = new HashSet<Niveau>();      // of those before: given again; whose files are not the same; with a better music
    readonly List<Niveau[]> memes = new List<Niveau[]>();       // two levels with the same place on the PSP
    int copies, sons, mises;                // copies: of levels that it added; mises: music chosen by hand
    bool complet, casse, arrete, suite;
    // what the reader leaves aside goes to the code of the Tools page: encrypted levels, archives that it does not open
    sealed class Ouverture
    {
        public volatile bool Assez, Finie;
        public double Part;
        public Opener.Result Resultat;
        public readonly Dictionary<string, string> Choix = new Dictionary<string, string>();        // the music that the person chose for a level another time: by its digest
        public Exception Erreur;
    }
    Ouverture ouverture;
    readonly HashSet<string> essayes = new HashSet<string>(StringComparer.OrdinalIgnoreCase);       // once is enough, until they are given again
    int dechiffres, partVue = -1;           // levels of this search that were encrypted; the percentage that is shown

    public Niveaux(Atelier a, string s)
    {
        atelier = a;
        script = s;
    }

    public bool Cherche { get { return lecteur != null || ouverture != null; } }
    public int Ouvre { get { return ouverture == null ? -1 : (int)(100 * ouverture.Part); } }           // archives and encrypted levels are being opened: how much of it is done
    public bool Montre { get { return Cherche && depuis.ElapsedMilliseconds > 350; } }      // most searches are too short to be worth a sentence
    Niveau[] Prets { get { return Liste.Where(delegate(Niveau n) { return n.Etat == "pret"; }).ToArray(); } }
    public Niveau[] Choisis { get { return Prets.Take(Max).ToArray(); } }           // what goes on the disc, in its order
    public int EnTrop { get { return Math.Max(0, Prets.Length - Max); } }
    public int SansMusique { get { return Liste.Count(delegate(Niveau n) { return n.Etat == "musique"; }); } }
    public int Refuses { get { return Liste.Count(delegate(Niveau n) { return !n.Possible; }); } }
    public int Possibles { get { return Liste.Count - Refuses; } }
    // What they take on the disc, in gigabytes: their music, 32 samples in 18 bytes on two channels (outils/musique.py), and their pictures
    public double Taille { get { return Choisis.Sum(delegate(Niveau n) { return 50400 * Math.Max(n.Secondes, Sons.ContainsKey(n.Musique) ? Sons[n.Musique] : 0) + 360000; }) / (1 << 30); } }

    static bool Meme(string a, string b) { return string.Equals(a, b, StringComparison.OrdinalIgnoreCase); }
    static bool Sous(string x, string dossier) { return Meme(x, dossier) || x.StartsWith(dossier.TrimEnd('\\') + "\\", StringComparison.OrdinalIgnoreCase); }
    static bool Va(string etat) { return etat == "pret" || etat == "musique"; }

    // A file of the disk, or of an archive that is on the disk
    static bool Existe(string x) { return SurDisque(x) != null; }

    static string SurDisque(string x)
    {
        for (; !string.IsNullOrEmpty(x); x = Path.GetDirectoryName(x))
            if (File.Exists(x))
                return x;
        return null;
    }

    // Any file of a level stands for it, but not the music that is beside them
    static bool Designe(string x, Niveau n)
    {
        return Sous(n.Chemin, x) || Meme(Path.GetDirectoryName(x), n.Chemin) && !new[] {".mp3", ".wav", ".wma", ".m4a", ".aac", ".ogg", ".opus", ".flac"}.Contains(Path.GetExtension(x).ToLowerInvariant());
    }

    // Looks there for levels and music, without holding up the window: Avancer takes what is found. What is already in the list is looked at once more
    // with it: new music may be for a level that had none
    public void Chercher(params string[] chemins)
    {
        attente.AddRange(chemins.Select(delegate(string x) { return x.Replace('/', '\\'); }));
        if (Cherche || attente.Count + Liste.Count == 0)
            return;
        donnes = attente.ToArray();
        attente.Clear();
        if (!suite)
        {
            Commencer();
            essayes.RemoveWhere(delegate(string x) { return donnes.Any(delegate(string y) { return Sous(x, y); }); });
        }
        complet = suite = false;
        if (Memoire != null)
            Memoire.Charger();
        redonnes.UnionWith(avant.Keys.Where(delegate(Niveau n) { return donnes.Any(delegate(string x) { return Designe(x, n); }); }));
        sons += donnes.Count(Sons.ContainsKey);
        // the music that was there before is said to be: only what is given now can have been given for a level
        string[] tout = Liste.Select(delegate(Niveau n) { return n.Chemin; }).Concat(Sons.Keys.Except(donnes, StringComparer.OrdinalIgnoreCase).Select(delegate(string x) { return x + "\tseen"; }))
            .Concat(donnes).Distinct(StringComparer.OrdinalIgnoreCase).ToArray();
        string liste = atelier.Chemin("dlc_" + ++numero + ".txt");
        Travail t = new Travail(atelier, script, new[] {"lire", "garde=" + atelier.Chemin("sons.txt"), "@" + liste});
        lock (arrive)
        {
            arrive.Clear();
            lecteur = t;
        }
        t.Ligne += delegate(string[] l) { Noter(t, l); };
        t.Fini += delegate(int code) { Noter(t, new[] {"fin", "(" + code + ")\r\n" + t.Erreurs}); };
        ThreadPool.QueueUserWorkItem(delegate
        {
            try
            {
                File.WriteAllLines(liste, tout);
                atelier.Lancer(t);
            }
            catch (Exception e) { Noter(t, new[] {"fin", e.ToString()}); }
        });
    }

    void Commencer()
    {
        foreach (HashSet<string> x in new[] {retires, fermes, archives})
            x.Clear();
        foreach (HashSet<Niveau> x in new[] {nouveaux, redonnes, changes, remis})
            x.Clear();
        vides.Clear();
        memes.Clear();
        avant.Clear();
        foreach (Niveau n in Liste)
            avant[n] = n.Etat;
        copies = sons = mises = dechiffres = 0;
        casse = false;
        depuis.Restart();
    }

    void Noter(Travail t, string[] l)
    {
        lock (arrive)
            if (t == lecteur)
                arrive.Enqueue(l);
    }

    // From the clock of the window -> true if there is something new to show
    public bool Avancer()
    {
        string[][] recu;
        lock (arrive)
        {
            recu = arrive.ToArray();
            arrive.Clear();
        }
        foreach (string[] l in recu)
            if (l[0] == "niveau" && l.Length > 10)
                Recevoir(l);
            else if (l[0] == "musique" && l.Length > 3)
            {
                sons += Sons.ContainsKey(l[1]) ? 0 : 1;
                Sons[l[1]] = Nombre(l[3]);
            }
            else if (l[0] == "ferme" && l.Length > 2)
                (l[1] == "archive" ? archives : fermes).Add(l[2]);
            else if (l[0] == "fini")
                complet = true;
            else if (l[0] == "fin")
                Conclure(l[1]);
        Ouverture o = ouverture;
        bool avant = montre, ouvert = o != null && o.Finie;
        if (ouvert)
            Recevoir(o);
        montre = Montre;
        int part = montre ? Ouvre : -1;
        bool bouge = part != partVue;
        partVue = part;
        return recu.Length > 0 || montre != avant || ouvert || bouge;
    }

    static double Nombre(string s)
    {
        double r;
        return double.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out r) ? r : 0;
    }

    // One line of the reader: niveau, state, slot, title, edit name, path, music, seconds, notes, digest, detail
    void Recevoir(string[] l)
    {
        string chemin = l[5];
        if (retires.Contains(chemin))
            return;
        Niveau n = Liste.Find(delegate(Niveau x) { return Meme(x.Chemin, chemin); });
        if (l[1] == "rien")
        {
            if (n != null)
            {
                Perdre(n, "abime", "dlc_parti");
                return;
            }
            bool connu = Sons.Remove(chemin), donne = donnes.Contains(chemin, StringComparer.OrdinalIgnoreCase);
            sons -= connu && donne ? 1 : 0;     // it was counted when the search began
            foreach (Niveau x in Liste.Where(delegate(Niveau y) { return y.Possible && Meme(y.Musique, chemin); }))
                Perdre(x, "musique", "dlc_son_parti");
            if (!connu || donne)
                vides.Add(new[] {chemin, l[10]});
            return;
        }
        bool nouveau = n == null;
        if (nouveau && l[9] != "" && (n = Liste.Find(delegate(Niveau x) { return x.Empreinte == l[9]; })) != null)
        {
            // the same level from another place: it only counts if it brings what the first one lacks
            if (avant.ContainsKey(n))
                redonnes.Add(n);
            else
                copies++;
            nouveau = false;
            if (n.Etat == "pret" || l[1] != "pret")
                return;
        }
        if (nouveau)
        {
            Liste.Add(n = new Niveau());
            nouveaux.Add(n);
        }
        else if (n.Empreinte != "" && l[9] != "" && n.Empreinte != l[9])        // another level took its place in its folder
        {
            changes.Add(n);
            n.Choisie = false;
            n.Etat = n.Donne = "";
        }
        n.Place = (int)Nombre(l[2]);
        n.Titre = l[3];
        n.Nom = l[4];
        n.Chemin = chemin;
        n.Secondes = Nombre(l[7]);
        n.Notes = (int)Nombre(l[8]);
        n.Empreinte = l[9];
        if (Memoire != null && Memoire.Nom(n.Empreinte) != "")
            n.Donne = Memoire.Nom(n.Empreinte);
        // the music chosen by the person stays, and the one it had: what is added later is for others, whatever the reader finds in it.
        // If that file is not there any more, the reader has found another one, or says so further on
        if (!(n.Choisie && Va(l[1]) || n.Etat == "pret" && (l[1] == "musique" || l[1] == "pret" && !Meme(n.Musique, l[6]) && Existe(n.Musique))))
        {
            if (n.Etat == "pret" && l[1] == "pret" && !Meme(n.Musique, l[6]))
                remis.Add(n);
            n.Etat = l[1];
            n.Musique = l[6];
            n.Detail = l[10];
            n.Choisie = false;
        }
        Niveau autre = !nouveau || !n.Possible || n.Place < 0 ? null : Liste.Find(delegate(Niveau x) { return x != n && x.Possible && x.Place == n.Place; });
        if (autre != null)
            memes.Add(new[] {autre, n});
    }

    static void Perdre(Niveau n, string etat, string pourquoi)
    {
        n.Etat = etat;
        n.Musique = "";
        n.Choisie = false;
        n.Detail = T.De(pourquoi);
    }

    // The search is over: the order of the list, and what to say about it. "details": in case the reader broke
    void Conclure(string details)
    {
        arrete = lecteur.Arrete;
        lock (arrive)
            lecteur = null;
        Ordonner();
        foreach (Niveau n in Liste.Where(delegate(Niveau x) { return x.Etat == "pret" && x.Detail == ""; }))
            n.Detail = Remarque(n);
        if (!arrete && !complet)
        {
            casse = true;
            if (Casse != null)
                Casse(details);
        }
        foreach (KeyValuePair<Niveau, string> v in voulus.Where(delegate(KeyValuePair<Niveau, string> x) { return !attente.Contains(x.Value); }).ToArray())
        {
            voulus.Remove(v.Key);
            string etat;
            if (Sons.ContainsKey(v.Value))
            {
                mises++;
                Donner(v.Key, v.Value);
            }
            else if (avant.TryGetValue(v.Key, out etat) && etat == "musique" && v.Key.Etat == "pret")       // not the one that was asked for: the person chooses again
                Perdre(v.Key, "musique", "dlc_son_rate");
        }
        if (attente.Count > 0)
        {
            suite = true;
            Chercher();
            return;
        }
        if (!arrete && complet && Ouvrir())
            return;
        Finir();
    }

    // Levels that are encrypted, archives that the reader does not open, and music that the person chose another time -> true if there is something to look at
    bool Ouvrir()
    {
        string[] fichiers = Liste.Where(delegate(Niveau n) { return n.Etat == "chiffre"; }).Select(delegate(Niveau n) { return n.Chemin; }).Concat(archives)
            .Concat(vides.Select(delegate(string[] v) { return v[0]; }).Where(delegate(string x) { return Archives.IsArchiveName(x) && File.Exists(x); }))
            .Select(delegate(string x) { return SurDisque(x) ?? x; }).Where(delegate(string x) { return Archives.IsArchiveName(x) || Directory.Exists(x); }).Where(essayes.Add).ToArray();
        // the music of a level: not again as long as there is no other file to look at
        KeyValuePair<string, string>[] voulues = Memoire == null ? new KeyValuePair<string, string>[0] : Liste.Where(delegate(Niveau n) { return n.Possible && !n.Choisie && Memoire.Musique(n.Empreinte) != ""; })
            .Where(delegate(Niveau n) { return essayes.Add(n.Empreinte + " " + Sons.Count); }).Select(delegate(Niveau n) { return new KeyValuePair<string, string>(n.Empreinte, Memoire.Musique(n.Empreinte)); }).ToArray();
        if (fichiers.Length + voulues.Length == 0 || Memoire == null)
            return false;
        Ouverture o = ouverture = new Ouverture();
        string[] sons = Sons.Keys.ToArray();
        HashSet<string> lisibles = new HashSet<string>(sons, StringComparer.OrdinalIgnoreCase);
        ThreadPool.QueueUserWorkItem(delegate
        {
            Action<double> avance = delegate(double x)
            {
                if (o.Assez)
                    throw new OperationCanceledException();
                if (x >= 0)
                    o.Part = x;
            };
            try
            {
                foreach (string x in voulues.Length == 0 ? new string[0] : sons)
                {
                    avance(-1);
                    string marque = Memoire.Marque(x);
                    foreach (KeyValuePair<string, string> v in voulues.Where(delegate(KeyValuePair<string, string> y) { return y.Value == marque && marque != ""; }))
                        o.Choix[v.Key] = x;
                }
                if (fichiers.Length > 0)
                    o.Resultat = Opener.Open(fichiers, Memoire.Choix, atelier.Nouveau, lisibles.Contains, avance);
            }
            catch (OperationCanceledException) { }
            catch (Exception e) { o.Erreur = e; }
            o.Finie = true;
        });
        return true;
    }

    // What came out of it. The reader then looks at the new levels as at any other: it has the last word on what can go on a disc
    void Recevoir(Ouverture o)
    {
        ouverture = null;
        arrete |= o.Assez;
        if (o.Erreur != null)
        {
            casse = true;
            if (Casse != null)
                Casse(o.Erreur.ToString());
        }
        foreach (KeyValuePair<string, string> x in o.Finie ? o.Choix : new Dictionary<string, string>())
            foreach (Niveau n in Liste.Where(delegate(Niveau y) { return y.Empreinte == x.Key && y.Possible && !y.Choisie; }).ToArray())
                Mettre(n, x.Value);
        if (o.Resultat != null)
        {
            // given by itself, an archive has a sentence of its own; the others are only counted
            string[] seules = vides.Select(delegate(string[] v) { return v[0]; }).ToArray();
            archives.Clear();
            archives.UnionWith(o.Resultat.Failed.Except(seules, StringComparer.OrdinalIgnoreCase));
            vides.RemoveAll(delegate(string[] v) { return Archives.IsArchiveName(v[0]) && !o.Resultat.Failed.Concat(o.Resultat.Empty).Contains(v[0], StringComparer.OrdinalIgnoreCase); });
            foreach (string[] v in vides.Where(delegate(string[] x) { return Archives.IsArchiveName(x[0]) && !x[0].EndsWith(".zip", StringComparison.OrdinalIgnoreCase); }))
                v[1] = T.De(o.Resultat.Failed.Contains(v[0], StringComparer.OrdinalIgnoreCase) ? "dlc_archive_ratee" : "dlc_archive_vide");
            foreach (DiscLevel d in o.Resultat.Levels)
            {
                // the line of the encrypted one becomes that of the readable one
                Niveau n = Liste.Find(delegate(Niveau x) { return x.Etat == "chiffre" && x.Empreinte == d.Raw; }), autre = Liste.Find(delegate(Niveau x) { return x.Possible && x.Empreinte == d.Digest; });
                // the folder of a level was opened alone: the reader has seen the music that is beside it, on its memory card
                if (d.Music == "" && n != null && n.Musique != "" && SurDisque(n.Chemin) == null && Existe(n.Musique))
                    d.Music = n.Musique;
                if (autre != null)
                {
                    if (n != null)
                        Oublier(n);
                    if (autre.Etat != "pret" && d.Music != "")
                        Mettre(autre, d.Music);
                    else if (avant.ContainsKey(autre))
                        redonnes.Add(autre);
                    else
                        copies++;
                    continue;
                }
                if (n == null)
                {
                    Liste.Add(n = new Niveau());
                    nouveaux.Add(n);
                }
                dechiffres += d.Raw != d.Digest ? 1 : 0;
                Remplir(n, d);
            }
            attente.AddRange(o.Resultat.Sounds);
        }
        if (attente.Count > 0 && !o.Assez)
        {
            suite = true;
            Chercher();
            return;
        }
        Ordonner();
        Finir();
    }

    // A readable level in a folder of the disk, with its music if it is known
    void Remplir(Niveau n, DiscLevel d)
    {
        n.Chemin = d.Folder;
        n.Titre = d.Original;
        n.Empreinte = d.Digest;
        n.Donne = d.Title == d.Original ? "" : d.Title;
        n.Musique = d.Music;
        n.Choisie = d.Music != "" && d.Chosen;
        n.Etat = d.Music == "" ? "musique" : "pret";
        n.Detail = "";
        attente.Add(d.Folder);
        if (d.Music != "" && !Sons.ContainsKey(d.Music))
            attente.Add(d.Music);
    }

    // From the Tools page: they are in the list at once, and the reader checks them
    public void Ajouter(IEnumerable<DiscLevel> l)
    {
        if (!Cherche)                       // a search of its own, and not the end of the one before
        {
            Commencer();
            suite = true;
        }
        foreach (DiscLevel d in l)
        {
            Niveau n = Liste.Find(delegate(Niveau x) { return x.Empreinte == d.Digest; });
            if (n == null)
            {
                Liste.Add(n = new Niveau());
                nouveaux.Add(n);
            }
            retires.Remove(d.Folder);
            Remplir(n, d);
        }
        Ordonner();
        Chercher();
    }

    // The person gave this name in Tools, or took it back
    public void Renommer(string empreinte)
    {
        foreach (Niveau n in Liste.Where(delegate(Niveau x) { return x.Empreinte == empreinte && x.Empreinte != ""; }))
            n.Donne = Memoire.Nom(empreinte);
    }

    // The official levels under their English titles, or under their own
    public void Traduire(bool anglais)
    {
        foreach (Niveau n in Liste)
            n.Anglais = anglais ? Titres.De(n.Empreinte) : "";
    }

    // The search is over
    void Finir()
    {
        depuis.Reset();
        Recherches++;
        Dire();
        if (Message + Souci == "" && mises == 0 && donnes.Length > 0)
            Message = T.De("dlc_rien");
        Niveau[] l = Liste.Where(nouveaux.Contains).ToArray();
        if (l.Length == 0)
            l = Liste.Where(delegate(Niveau n) { return Change(n) || remis.Contains(n); }).ToArray();
        AMontrer = l.Length == 0 ? null : new[] {l.Last(delegate(Niveau n) { return n.Possible == l[0].Possible; }), l[0], l.FirstOrDefault(delegate(Niveau n) { return n.Etat == "musique"; }) ?? l[0]};
    }

    bool Change(Niveau n) { return avant.ContainsKey(n) && avant[n] != n.Etat; }

    // How many of the levels that were there before the search went from one state to another
    int Passes(bool allait, string vers) { return avant.Count(delegate(KeyValuePair<Niveau, string> x) { return Va(x.Value) == allait && x.Key.Etat == vers && x.Value != vers; }); }

    // What to say about the last search, with what was done by hand since: a level that was removed, or that has its music now, does not count as it did
    void Dire()
    {
        List<string> m = new List<string>(), s = new List<string>();
        int refuses = nouveaux.Count(delegate(Niveau n) { return !n.Possible; }), ajoutes = nouveaux.Count - refuses, muets = nouveaux.Count(delegate(Niveau n) { return n.Etat == "musique"; });
        if (ajoutes > 0)
            m.Add(T.Nombre("dlc_ajoutes", ajoutes) + (muets == 0 ? "" : " " + T.Nombre("dlc_ajoutes_muets", muets)));
        if (refuses > 0)
            (ajoutes > 0 ? m : s).Add(T.Nombre(ajoutes > 0 ? "dlc_refuses" : "dlc_refuses_seuls", refuses));
        int gueris = Passes(false, "pret"), lisibles = Passes(false, "musique"), servis = Passes(true, "pret") + remis.Count(delegate(Niveau n) { return !Change(n); });
        int perdus = avant.Keys.Count(delegate(Niveau n) { return changes.Contains(n) || Va(avant[n]) && (!n.Possible || avant[n] == "pret" && n.Etat == "musique"); });
        int deja = redonnes.Count(delegate(Niveau n) { return !Change(n) && !changes.Contains(n); });
        if (dechiffres > 0)
            m.Add(T.Nombre("dlc_dechiffres", dechiffres));
        if (copies > 0)
            m.Add(T.Nombre("dlc_copies", copies));
        if (gueris > 0)
            m.Add(T.Nombre("dlc_gueris", gueris));
        if (lisibles > 0)
            m.Add(T.Nombre("dlc_lisibles", lisibles));
        if (deja > 0)
            m.Add(T.Nombre("dlc_doubles", deja));
        if (servis > 0)
            m.Add(T.Nombre("dlc_servis", servis));
        if (sons > 0 && nouveaux.Count + servis + mises + gueris == 0)
            m.Add(T.Nombre("dlc_sons", sons));
        Niveau[][] deux = memes.Where(delegate(Niveau[] x) { return x.All(delegate(Niveau n) { return n.Possible && Liste.Contains(n); }); }).ToArray();
        if (deux.Length > 0)
            m.Add(deux.Length > 1 ? T.De("dlc_memes_n") : T.De("dlc_memes_1", deux[0][0].EnClair, deux[0][1].EnClair, deux[0][1].Place.ToString("00")));
        if (perdus > 0)
            s.Add(T.Nombre("dlc_perdus", perdus));
        if (EnTrop > 0)
            s.Add(T.Nombre("dlc_trop", EnTrop, Max));
        // a folder with music and no level is no mistake
        string[][] rates = vides.Where(delegate(string[] v) { return !Sons.Keys.Any(delegate(string x) { return Sous(x, v[0]); }); }).ToArray();
        foreach (string[] v in rates.Take(2))
            s.Add(T.De("dlc_vide_la", Path.GetFileName(v[0].TrimEnd('\\')) == "" ? v[0] : Path.GetFileName(v[0].TrimEnd('\\')), v[1]));
        if (rates.Length > 2)
            s.Add(T.Nombre("dlc_vides", rates.Length - 2));
        if (fermes.Count > 0)
            s.Add(T.Nombre("dlc_fermes", fermes.Count));
        if (archives.Count > 0)
            s.Add(T.Nombre("dlc_archives", archives.Count));
        if (arrete)
            m.Add(T.De("dlc_arrete"));
        if (casse)
            s.Add(T.De("dlc_casse"));
        Message = string.Join(" ", m);
        Souci = string.Join(" ", s);
    }

    // Those that can go on the disc first; the order inside does not change
    void Ordonner() { Liste = Liste.OrderBy(delegate(Niveau n) { return n.Possible ? 0 : 1; }).ToList(); }

    // This music for this level. The reader looks at it first when nobody has seen it yet
    public void Donner(Niveau n, string son)
    {
        double s;
        if (!Sons.TryGetValue(son, out s) || !Existe(son))
        {
            voulus[n] = son;
            Chercher(son);
            return;
        }
        if (!n.Possible)
            return;
        Mettre(n, son);
        if (Memoire != null)
            Memoire.Garder(n, son);
        Dire();
    }

    void Mettre(Niveau n, string son)
    {
        n.Musique = son;
        n.Choisie = true;
        n.Etat = "pret";
        n.Detail = Remarque(n);
    }

    // What to know about a level that is ready
    string Remarque(Niveau n)
    {
        double court = Sons.ContainsKey(n.Musique) && n.Secondes > 0 ? n.Secondes - Sons[n.Musique] : 0;
        return string.Join("; ", new[] {court >= 1 ? T.De("dlc_court", (int)Math.Round(court)) : "", n.Notes == 0 && n.Secondes > 0 ? T.De("dlc_sans_notes") : ""}.Where(delegate(string x) { return x != ""; }));
    }

    // So many rows down, or up if it is negative, among those that can go on the disc
    public void Deplacer(Niveau n, int de)
    {
        int i = Liste.IndexOf(n), j = Math.Max(0, Math.Min(Possibles - 1, i + de));
        if (i < 0 || !n.Possible || i == j)
            return;
        Liste.RemoveAt(i);
        Liste.Insert(j, n);
    }

    public void Retirer(Niveau n)
    {
        if (nouveaux.Contains(n) || remis.Contains(n) || Change(n))
            sons = 0;       // its music was not told apart: it is not news now that the level is gone
        Oublier(n);
        retires.Add(n.Chemin);
        Dire();
    }

    void Oublier(Niveau n)
    {
        Liste.Remove(n);
        avant.Remove(n);
        foreach (HashSet<Niveau> x in new[] {nouveaux, redonnes, changes, remis})
            x.Remove(n);
        voulus.Remove(n);
    }

    public void Vider()
    {
        Arreter();
        Liste.Clear();
        Sons.Clear();
        essayes.Clear();
        AMontrer = null;
        Message = Souci = "";
    }

    // What was found so far stays
    public void Arreter()
    {
        if (!Cherche)
            return;
        attente.Clear();
        voulus.Clear();
        if (ouverture != null)              // its thread stops by itself: nobody waits for what it finds any more
        {
            ouverture.Assez = true;
            Recevoir(ouverture);
            return;
        }
        lecteur.Arreter();
        Avancer();
        if (Cherche)
            Conclure("");
    }

    // The place of a level on the disc, from 1; 0 if it is not on it
    public int Numero(Niveau n) { return Array.IndexOf(Choisis, n) + 1; }

    // What the log calls them, and their music: the paths are nobody's business. The longest first: one can be the start of another
    public IEnumerable<KeyValuePair<string, string>> Noms()
    {
        Niveau[] c = Choisis;
        Dictionary<string, string> r = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        for (int i = 0; i < c.Length; i++)
        {
            r[c[i].Chemin] = "(Custom DLC " + (i + 1) + ")";
            r[c[i].Musique] = "(music of Custom DLC " + (i + 1) + ")";
        }
        foreach (string x in Liste.Select(delegate(Niveau n) { return n.Chemin; }).Concat(Sons.Keys).Where(delegate(string y) { return !r.ContainsKey(y); }).ToArray())
            r[x] = Sons.ContainsKey(x) ? "(music file)" : "(level)";
        return r.OrderByDescending(delegate(KeyValuePair<string, string> x) { return x.Key.Length; });
    }

    // For convertir.py: one level per line, with its music, then how to know that it is still the same one
    public string[] Lignes() { return Choisis.Select(delegate(Niveau n) { return n.Chemin + "\t" + n.Musique + "\t" + n.Empreinte + "\t" + n.EnClair + "\t" + n.Nouveau; }).ToArray(); }

    // The music files, those that look like the title first
    public string[] Proches(Niveau n, int combien)
    {
        string titre = Lettres(n.Titre);
        return Sons.Keys.OrderByDescending(delegate(string x) { return Commun(titre, Lettres(Path.GetFileNameWithoutExtension(x))); }).ThenBy(delegate(string x) { return Path.GetFileName(x); }, StringComparer.OrdinalIgnoreCase).Take(combien).ToArray();
    }

    static string Lettres(string s) { return new string(s.ToLowerInvariant().Where(char.IsLetterOrDigit).ToArray()); }

    // How many letters in a row two names share
    static int Commun(string a, string b)
    {
        int r = 0;
        int[] avant = new int[b.Length + 1];
        foreach (char c in a)
        {
            int[] ici = new int[b.Length + 1];
            for (int j = 0; j < b.Length; j++)
                if (b[j] == c)
                    r = Math.Max(r, ici[j + 1] = avant[j] + 1);
            avant = ici;
        }
        return r;
    }
}
}
