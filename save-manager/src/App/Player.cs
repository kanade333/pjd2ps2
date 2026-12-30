// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.IO;
using System.Windows.Media;
using System.Windows.Threading;
using PspSaveManager.Core;

namespace PspSaveManager.App
{
    /// <summary>Plays a copy of a sound file with the decoders of Windows. The original is never opened by them.</summary>
    public sealed class Player
    {
        static readonly string[] Formats = { "MP3", "WAV", "FLAC", "Windows Media", "MPEG-4 audio" }, Extensions = { ".mp3", ".wav", ".flac", ".wma", ".m4a" };

        readonly Func<string> newCopy;
        readonly DispatcherTimer clock;
        MediaPlayer media;
        string copy;
        double wanted, volume = 0.7;

        public ContentFile File { get; private set; }
        public bool Playing { get; private set; }
        /// <summary>Why Windows cannot play it.</summary>
        public string Error { get; private set; }
        public event Action Changed = () => { };

        public Player(Func<string> newCopy)
        {
            this.newCopy = newCopy;
            clock = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(100) };
            clock.Tick += (s, e) => Changed();
        }

        public static bool Knows(ContentFile f) { return Array.IndexOf(Formats, f.Identity.Format) >= 0; }

        public double Position { get { return media == null ? wanted : media.Position.TotalSeconds; } }
        /// <summary>The end was reached since it was last started.</summary>
        public bool Ended { get; private set; }

        // Windows says where it is by steps: between two of them, the time goes on
        readonly System.Diagnostics.Stopwatch since = new System.Diagnostics.Stopwatch();
        double said = -1;

        /// <summary>The position, without steps: for something that moves with the music.</summary>
        public double Smooth
        {
            get
            {
                double p = Position;
                if (!Playing) return p;
                double guess = said + since.Elapsed.TotalSeconds;
                if (said >= 0 && since.IsRunning && Math.Abs(guess - p) < 0.12) return guess;
                said = p;
                since.Restart();
                return p;
            }
        }

        public void Play() { if (!Playing && File != null) Toggle(); }
        public void Pause() { if (Playing) Toggle(); }

        public double Seconds { get { return media != null && media.NaturalDuration.HasTimeSpan ? media.NaturalDuration.TimeSpan.TotalSeconds : File == null ? 0 : File.Identity.Seconds; } }

        public double Volume
        {
            get { return volume; }
            set
            {
                volume = value;
                if (media != null) media.Volume = value;
            }
        }

        public void Choose(ContentFile f)
        {
            Close();
            File = f;
            Changed();
        }

        public void Toggle()
        {
            if (Playing)
            {
                media.Pause();
                Stopped();
                return;
            }
            if (media == null)
            {
                // A simple name with the right extension: the names inside an archive can hold anything
                copy = newCopy() + Extensions[Array.IndexOf(Formats, File.Identity.Format)];
                using (Stream from = File.Open()) using (var to = new FileStream(copy, FileMode.CreateNew)) from.CopyTo(to);
                media = new MediaPlayer { Volume = volume };
                MediaPlayer mine = media;
                media.MediaFailed += (s, e) =>
                {
                    if (media != mine) return;
                    Error = e.ErrorException == null ? "" : e.ErrorException.Message;
                    Close();
                    Changed();
                };
                media.MediaEnded += (s, e) =>
                {
                    if (media != mine) return;
                    media.Stop();
                    Ended = true;
                    Stopped();
                };
                media.Open(new Uri(copy));
                media.Position = TimeSpan.FromSeconds(wanted);
            }
            media.Play();
            Ended = false;
            said = -1;
            Playing = true;
            clock.Start();
            Changed();
        }

        void Stopped()
        {
            Playing = false;
            clock.Stop();
            Changed();
        }

        public void Seek(double seconds)
        {
            wanted = seconds;
            said = -1;
            if (media != null) media.Position = TimeSpan.FromSeconds(seconds);
        }

        /// <summary>Lets go of the copy, so that it can be deleted. The reason of a failure stays until another file is chosen.</summary>
        void Close()
        {
            clock.Stop();
            Playing = false;
            wanted = 0;
            if (media == null)
            {
                Error = null;
                return;
            }
            media.Close();
            media = null;
        }
    }
}
