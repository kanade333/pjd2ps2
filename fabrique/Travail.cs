// PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
// The work is done in a separate Python (outils/convertir.py), stored in the exe with the rest and extracted to a temporary folder.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

namespace PrimaPort
{

// Work folder: %TEMP%\PrimaPort-<process number>, deleted on exit. If %TEMP% points to nowhere, we take the folder it normally points to
sealed class Atelier
{
    const string Debut = "PrimaPort-";
    public readonly string Dossier;
    Travail lance;
    bool pret;

    public Atelier()
    {
        string temp = "";
        for (int i = 0; i < 2; i++)
            try
            {
                string essai = i == 0 ? Path.GetTempPath() : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Temp");
                if (!Path.IsPathRooted(essai))
                    break;                  // Windows cannot find the folders of this account
                temp = essai;
                Directory.CreateDirectory(temp);
                foreach (string d in Directory.GetDirectories(temp, Debut + "*"))   // leftovers of an abrupt stop
                {
                    int n;
                    if (int.TryParse(Path.GetFileName(d).Substring(Debut.Length), out n) && (n == Process.GetCurrentProcess().Id || !Vivant(n)))
                        Vider(d, true);
                }
                Dossier = Path.Combine(temp, Debut + Process.GetCurrentProcess().Id);
                Directory.CreateDirectory(Dossier);
                return;
            }
            catch (Exception) { }
        throw new IOException(T.De("sans_dossier", temp));
    }

    static bool Vivant(int n)
    {
        try
        {
            Process.GetProcessById(n).Dispose();
            return true;            // perhaps this tool under another name: leave its folder alone
        }
        catch (ArgumentException) { return false; }
        catch (InvalidOperationException) { return false; }
    }

    // Deletes the files of the work, or everything; and first the unfinished disc, which is elsewhere: convertir.py wrote its path in partiel.txt
    static void Vider(string atelier, bool tout)
    {
        string travail = Path.Combine(atelier, "travail"), note = Path.Combine(travail, "partiel.txt");
        Insister(delegate
        {
            string f = File.Exists(note) ? File.ReadAllText(note) : "";
            if (f.EndsWith(".partiel"))
                File.Delete(f);
        });
        Insister(delegate { Directory.Delete(tout ? atelier : travail, true); });
    }

    // A program that was just stopped can hold its files a moment longer
    static void Insister(Action a)
    {
        for (int i = 0; i < 20; i++)
            try
            {
                a();
                return;
            }
            catch (DirectoryNotFoundException) { return; }
            catch (Exception) { Thread.Sleep(100); }
    }

    // Extracts what the exe contains. Once is enough, but after a failure (drive full, antivirus) the next call tries again
    public void Sortir()
    {
        lock (this)
        {
            if (pret)
                return;
            using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream("outil.zip"))
            using (ZipArchive z = new ZipArchive(s))
                foreach (ZipArchiveEntry e in z.Entries)
                {
                    string but = Chemin(e.FullName.Replace('/', '\\'));
                    Directory.CreateDirectory(Path.GetDirectoryName(but));
                    if (e.Name != "")
                        e.ExtractToFile(but, true);
                }
            pret = true;
        }
    }

    public void Lancer(Travail t)
    {
        lock (this)
        {
            if (t.Arrete)
                return;             // another image was chosen in the meantime
            Sortir();
            t.Lancer();
            lance = t;
        }
    }

    public string Chemin(string nom) { return Path.Combine(Dossier, nom); }
    int ajoutes;
    public string Nouveau() { return Chemin("ajoutes\\" + Interlocked.Increment(ref ajoutes)); }           // a folder for the files of one level, until the end
    public void Vider() { lock (this) Vider(Dossier, false); }

    public void Fermer()
    {
        Monitor.TryEnter(this, 20000);      // and never given back: nothing can be extracted or started any more
        if (lance != null)
            lance.Tuer();
        Vider(Dossier, true);
    }
}

// One run of convertir.py: its lines arrive through Ligne, and everything stops with it
sealed class Travail
{
    public event Action<string[]> Ligne;
    public event Action<string> Alerte;     // each line of its error output, as it comes
    public event Action<int> Fini;
    readonly Process p = new Process();
    readonly StringBuilder erreurs = new StringBuilder();
    IntPtr groupe;
    bool arrete;

    public bool Arrete { get { return arrete; } }
    public string Erreurs { get { lock (erreurs) return erreurs.ToString(); } }

    public const string Wii = "wii\\outils\\convertir_wii.py";

    public Travail(Atelier a, string script, IEnumerable<string> arguments)
    {
        StringBuilder ligne = new StringBuilder("-I -X utf8 " + Entre(a.Chemin(script)));
        foreach (string x in arguments)
            ligne.Append(' ').Append(Entre(x));
        ProcessStartInfo s = p.StartInfo;
        s.FileName = a.Chemin("python\\python.exe");
        s.Arguments = ligne.ToString();
        s.WorkingDirectory = a.Dossier;
        s.UseShellExecute = false;
        s.CreateNoWindow = s.RedirectStandardOutput = s.RedirectStandardError = true;
        s.StandardOutputEncoding = s.StandardErrorEncoding = new UTF8Encoding(false);
        // not through s.EnvironmentVariables, which refuses two names that only differ by their case
        if (Environment.GetEnvironmentVariable("FABRIQUE_FFMPEG") == null)      // the person can supply their own (LGPL license)
            Environment.SetEnvironmentVariable("FABRIQUE_FFMPEG", a.Chemin("ffmpeg.exe"));
        Environment.SetEnvironmentVariable("FABRIQUE_CHANSONS", a.Chemin("chansons"));
        Environment.SetEnvironmentVariable("FABRIQUE_PAROLES", Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "lyrics"));      // next to the exe
        foreach (string x in new[] {"FABRIQUE_SORTIE", "FABRIQUE_TRAVAIL"})
            Environment.SetEnvironmentVariable(x, null);
        p.EnableRaisingEvents = true;
        p.OutputDataReceived += delegate(object o, DataReceivedEventArgs e) { if (e.Data != null && Ligne != null) Ligne(e.Data.Split('\t')); };
        p.ErrorDataReceived += delegate(object o, DataReceivedEventArgs e) 
        {
            if (e.Data == null)
                return;
            lock (erreurs) erreurs.AppendLine(e.Data);
            if (Alerte != null)
                Alerte(e.Data);
        };
    }

    public void Lancer()
    {
        groupe = CreateJobObject(IntPtr.Zero, null);
        LIMITES l = new LIMITES();
        l.M1 = (UIntPtr)(1 << 30);      // per process: a damaged image must not eat up the memory of the computer
        l.Drapeaux = 0x2100;    // closing the group stops everything running in it
        SetInformationJobObject(groupe, 9, ref l, Marshal.SizeOf(l));
        p.Start();
        AssignProcessToJobObject(groupe, p.Handle);
        try { p.PriorityClass = ProcessPriorityClass.BelowNormal; }
        catch (InvalidOperationException) { }   // already finished
        p.BeginOutputReadLine();
        p.BeginErrorReadLine();
        ThreadPool.QueueUserWorkItem(delegate
        {
            p.WaitForExit(int.MaxValue);
            Fermer();                           // its own processes too, which would otherwise keep both outputs open
            p.WaitForExit();                    // the end of both outputs
            int code = p.ExitCode;
            if (Fini != null)
                Fini(code);
        });
    }

    void Fermer()
    {
        IntPtr g = Interlocked.Exchange(ref groupe, IntPtr.Zero);
        if (g != IntPtr.Zero)
            CloseHandle(g);
    }

    public void Arreter()
    {
        arrete = true;
        Fermer();
    }

    // The same, and waits until it has let go of its files
    public void Tuer()
    {
        Arreter();
        p.WaitForExit(20000);
    }

    // Argument as Windows reads it back: backslashes doubled before a quote
    static string Entre(string s)
    {
        StringBuilder r = new StringBuilder("\"");
        int barres = 0;
        foreach (char c in s)
        {
            if (c == '"')
                r.Append('\\', barres + 1);
            barres = c == '\\' ? barres + 1 : 0;
            r.Append(c);
        }
        return r.Append('\\', barres).Append('"').ToString();
    }

    [StructLayout(LayoutKind.Sequential)]
    struct LIMITES
    {
        public long Temps1, Temps2;
        public uint Drapeaux;
        public UIntPtr Min, Max;
        public uint Nombre;
        public UIntPtr Affinite;
        public uint Priorite, Ordonnancement;
        public ulong L1, L2, L3, E1, E2, E3;
        public UIntPtr M1, M2, M3, M4;
    }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateJobObject(IntPtr a, string nom);
    [DllImport("kernel32.dll")] static extern bool SetInformationJobObject(IntPtr g, int genre, ref LIMITES l, int taille);
    [DllImport("kernel32.dll")] static extern bool AssignProcessToJobObject(IntPtr g, IntPtr p);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
}
}
