param([string]$OutDir)
$ErrorActionPreference = "Stop"

Add-Type -TypeDefinition @'
using System;
using System.IO;

public static class Synth
{
    const int SR = 22050;
    static double Midi(double n) { return 440.0 * Math.Pow(2.0, (n - 69.0) / 12.0); }

    // chord: root midi note, minor?  layers: pad, arp, bass, kick, hat, pulse
    public static void Render(string path, double bpm, int[] roots, bool[] minor, int barsPerChord, int loops,
                              double padVol, double arpVol, double bassVol, double kickVol, double hatVol,
                              int arpDiv, int bassDiv, double tensionVol, int seed)
    {
        double beat = 60.0 / bpm;
        double bar = beat * 4;
        int chords = roots.Length;
        double total = bar * barsPerChord * chords * loops;
        int n = (int)(total * SR);
        double[] buf = new double[n];
        Random rng = new Random(seed);

        for (int i = 0; i < n; i++)
        {
            double t = (double)i / SR;
            double tl = t % (bar * barsPerChord * chords);
            int ci = (int)(tl / (bar * barsPerChord)) % chords;
            double tc = tl - ci * bar * barsPerChord;        // time inside chord
            int root = roots[ci];
            int third = minor[ci] ? 3 : 4;
            int[] tones = { root, root + third, root + 7, root + 12 };
            double s = 0;

            // pad: soft detuned triad, swells in at chord start
            double env = Math.Min(1.0, tc / 0.6) * (0.85 + 0.15 * Math.Sin(2 * Math.PI * 0.25 * t));
            env *= Math.Min(1.0, (bar * barsPerChord - tc) / 0.4);   // fade out before the next chord (an abrupt cut clicks)
            for (int k = 0; k < 3; k++)
            {
                double f = Midi(tones[k] + 12);
                s += padVol * env * (Math.Sin(2 * Math.PI * f * t) + 0.3 * Math.Sin(2 * Math.PI * f * 1.003 * t) + 0.15 * Math.Sin(2 * Math.PI * f * 2 * t)) / 3.0;
            }

            // arp: plucked notes going up the chord
            if (arpVol > 0)
            {
                double step = beat * 4.0 / arpDiv;
                int si = (int)(tc / step);
                double ts = tc - si * step;
                double f = Midi(tones[si % 4] + 24);
                double e = Math.Exp(-ts * 7.0) * Math.Min(1.0, ts / 0.006) * Math.Min(1.0, (step - ts) / 0.01);   // soft attack and tail
                s += arpVol * e * (Math.Sin(2 * Math.PI * f * ts) + 0.25 * Math.Sin(2 * Math.PI * f * 2 * ts));
            }

            // bass: root, repeated
            if (bassVol > 0)
            {
                double step = beat * 4.0 / bassDiv;
                int si = (int)(tc / step);
                double ts = tc - si * step;
                double f = Midi(root - 12);
                double e = Math.Exp(-ts * 4.0) * Math.Min(1.0, ts / 0.02) * Math.Min(1.0, (step - ts) / 0.01);
                s += bassVol * e * (Math.Sin(2 * Math.PI * f * ts) + 0.4 * Math.Sin(2 * Math.PI * f * 2 * ts));
            }

            // kick on beats 1 and 3
            if (kickVol > 0)
            {
                double tb = t % (beat * 2);
                double f = 50 + 90 * Math.Exp(-tb * 30);
                s += kickVol * Math.Exp(-tb * 9) * Math.Sin(2 * Math.PI * f * tb);
            }

            // hat on off-beats (8ths)
            if (hatVol > 0)
            {
                double th = (t + beat * 0.5) % beat;
                s += hatVol * Math.Exp(-th * 60) * (rng.NextDouble() * 2 - 1);
            }

            // tension: high slow-beating tone a minor second above the fifth
            if (tensionVol > 0)
            {
                double f = Midi(root + 8 + 24);
                s += tensionVol * (0.6 + 0.4 * Math.Sin(2 * Math.PI * 2.0 * t)) * Math.Sin(2 * Math.PI * f * t);
            }

            buf[i] = s;
        }

        // short fade at both ends so the loop point does not click
        int fade = SR / 50;
        for (int i = 0; i < fade; i++) { double g = (double)i / fade; buf[i] *= g; buf[n - 1 - i] *= g; }

        // normalize to -3 dBFS peak
        double peak = 1e-9;
        foreach (double v in buf) peak = Math.Max(peak, Math.Abs(v));
        double gain = 0.707 / peak;

        using (var fs = new FileStream(path, FileMode.Create))
        using (var w = new BinaryWriter(fs))
        {
            int dataBytes = n * 2;
            w.Write(new char[] { 'R', 'I', 'F', 'F' }); w.Write(36 + dataBytes);
            w.Write(new char[] { 'W', 'A', 'V', 'E' }); w.Write(new char[] { 'f', 'm', 't', ' ' });
            w.Write(16); w.Write((short)1); w.Write((short)1); w.Write(SR); w.Write(SR * 2); w.Write((short)2); w.Write((short)16);
            w.Write(new char[] { 'd', 'a', 't', 'a' }); w.Write(dataBytes);
            foreach (double v in buf) w.Write((short)Math.Max(-32767, Math.Min(32767, v * gain * 32767)));
        }
    }
}
'@

# A=57 C=60 D=62 E=64 F=65 G=67 Bb=58
#                path                          bpm   roots              minor                          bars loops pad  arp  bass kick hat  arpDiv bassDiv tension seed
[Synth]::Render("$OutDir\bgm_menu.wav",       96, @(57,53,60,55), @($true,$false,$false,$false),   1, 4, 0.5, 0.35, 0.3, 0.25, 0.0,  8, 2, 0.0, 1)
[Synth]::Render("$OutDir\bgm_briefing.wav",   72, @(62,58,53,60), @($true,$false,$false,$false),   2, 1, 0.7, 0.0, 0.25, 0.0, 0.0,  4, 1, 0.0, 2)
[Synth]::Render("$OutDir\bgm_sortie.wav",    110, @(52,48,55,50), @($true,$false,$false,$false),   2, 2, 0.45, 0.3, 0.35, 0.35, 0.06, 8, 8, 0.0, 3)
[Synth]::Render("$OutDir\bgm_crisis.wav",    124, @(48,48,49,49), @($true,$true,$false,$false),    1, 2, 0.35, 0.0, 0.5, 0.45, 0.08, 8, 16, 0.12, 4)
[Synth]::Render("$OutDir\bgm_settings.wav",   60, @(60,57,53,55), @($false,$true,$false,$false),  2, 1, 0.6, 0.12, 0.18, 0.0, 0.0,  4, 1, 0.0, 5)   # 音量調節（静か：キック・ハイハット無し）
"done"
