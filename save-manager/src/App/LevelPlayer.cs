// PSP Save Manager - license GPL-3.0-or-later (see LICENSE)
using System;
using System.Diagnostics;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using PspSaveManager.Core;

namespace PspSaveManager.App
{
    /// <summary>
    /// Plays the music of a level while a cursor goes over its notes. The time is the one of the level: its music may start in the middle of the file, or
    /// some seconds after the level.
    /// </summary>
    public sealed class LevelPlayer
    {
        readonly MainWindow main;
        readonly Player sound;
        readonly Slider position;
        readonly ScrollViewer view;
        readonly Stopwatch silence = new Stopwatch();
        ChartView chart;
        bool playing, moving, following;
        // The time of the level when the clock was last set, for the seconds before the music
        double from;

        public Track Track { get; private set; }
        public bool Playing { get { return playing; } }

        public LevelPlayer(MainWindow main)
        {
            this.main = main;
            sound = new Player(main.Library.NewCopy);
            position = main.Get<Slider>("LevelPosition");
            view = main.Get<ScrollViewer>("LevelChart");
            main.On("LevelPlay", Toggle);
            position.ValueChanged += (s, e) => { if (!moving) Seek(position.Value); };
            main.Get<Slider>("LevelVolume").ValueChanged += (s, e) => sound.Volume = e.NewValue;
            sound.Changed += () => { if (sound.Error != null) Pause(); };
        }

        /// <summary>Where the level is, in seconds.</summary>
        public double Time
        {
            get
            {
                if (Track == null) return 0;
                if (!playing) return from;
                double t = silence.IsRunning ? from + silence.Elapsed.TotalSeconds : Track.LevelTime(sound.Smooth);
                return Math.Max(0, Math.Min(Track.Seconds, t));
            }
        }

        public void Choose(Track t)
        {
            Pause();
            sound.Choose(t == null ? null : t.Music);
            Track = t;
            from = 0;
            bool can = t != null && t.Chart != null && t.Level != null;
            chart = can ? new ChartView(t.Level) : null;
            if (chart != null) chart.MouseLeftButtonDown += (s, e) => { double x = chart.TimeAt(e.GetPosition(chart)); if (x >= 0) Seek(x); };
            view.Content = chart;
            view.ScrollToHome();
            main.Get<UIElement>("LevelPlayer").Visibility = can ? Visibility.Visible : Visibility.Collapsed;
            ShowTime();
        }

        public void Toggle()
        {
            if (playing) Pause();
            else Play();
        }

        public void Play()
        {
            if (Track == null || Track.Music == null || playing) return;
            main.Files.Player.Pause();
            if (from >= Track.Seconds - 0.05) from = 0;
            playing = true;
            Start();
            CompositionTarget.Rendering += Frame;
            ShowTime();
        }

        void Start()
        {
            double music = Track.MusicTime(from);
            if (music < 0)
            {
                // The level starts before its music
                sound.Pause();
                silence.Restart();
                return;
            }
            silence.Reset();
            sound.Seek(music);
            sound.Play();
        }

        public void Pause()
        {
            if (!playing) return;
            from = Time;
            playing = false;
            silence.Reset();
            sound.Pause();
            CompositionTarget.Rendering -= Frame;
            ShowTime();
        }

        public void Seek(double seconds)
        {
            from = Track == null ? 0 : Math.Max(0, Math.Min(Track.Seconds, seconds));
            if (playing) Start();
            following = true;
            ShowTime();
        }

        void Frame(object o, EventArgs e)
        {
            if (!playing) return;
            double t = Time;
            if (silence.IsRunning && Track.MusicTime(t) >= 0)
            {
                from = t;
                Start();
            }
            if (t >= Track.Seconds - 0.02 || !silence.IsRunning && sound.Ended)
            {
                Pause();
                from = 0;
            }
            ShowTime();
        }

        void ShowTime()
        {
            bool can = Track != null && Track.Music != null && sound.Error == null;
            main.Get<Button>("LevelPlay").IsEnabled = can;
            main.Label("LevelPlayIcon").Text = playing ? "\uE769" : "\uE768";
            AutomationProperties.SetName(main.Get<Button>("LevelPlay"), Texts.Get(playing ? "pause" : "play"));
            main.Put("LevelPlayerNote", Track == null || can ? "" : sound.Error != null ? string.Format(Texts.Get("player.failed"), sound.Error) : Texts.Get("player.nomusic"));
            double t = Time;
            main.Label("LevelTime").Text = Formats.Clock(Math.Floor(t));
            main.Label("LevelLength").Text = Track == null ? "" : Formats.Clock(Track.Seconds);
            if (chart != null)
            {
                chart.Cursor_ = t;
                // The row that is played stays in sight, unless the user is looking elsewhere
                if (playing || following)
                {
                    double top = chart.RowOf(t);
                    if (top < view.VerticalOffset || top + ChartView.RowHeight > view.VerticalOffset + view.ViewportHeight) view.ScrollToVerticalOffset(Math.Max(0, top - 4));
                }
                following = false;
            }
            if (position.IsMouseCaptureWithin) return;
            moving = true;
            position.Maximum = Track == null ? 1 : Math.Max(1, Track.Seconds);
            position.Value = t;
            moving = false;
        }
    }
}
