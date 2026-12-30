// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Reflection;
using System.Runtime.Versioning;
using System.Windows;

[assembly: AssemblyTitle("PSP Save Manager")]
[assembly: AssemblyProduct("PSP Save Manager")]
[assembly: AssemblyDescription("Explores, decrypts, extracts and archives PSP saves and custom content")]
[assembly: AssemblyVersion("0.3.0.0")]
// Without it, .NET would imitate its behaviour of 2010
[assembly: TargetFramework(".NETFramework,Version=v4.8", FrameworkDisplayName = ".NET Framework 4.8")]

namespace PspSaveManager.App
{
    static class EntryPoint
    {
        [STAThread]
        static void Main(string[] args)
        {
            var app = new Application();
            // The paths given on the command line: files dropped on the icon of the program
            app.Run(new MainWindow(args).Window);
        }
    }
}
