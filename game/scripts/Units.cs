using System;
using System.Globalization;

namespace EMSimulator;

/// <summary>A real-world scale for the simulation. In vacuum the physics is scale-invariant,
/// so a preset only changes how cells and steps are labelled.</summary>
public record ScalePreset(string Name, double WavelengthMeters);

/// <summary>Scale presets and SI formatting for lengths, times and frequencies.</summary>
public static class Units
{
    public const double SpeedOfLight = 299_792_458.0;  // m/s

    public static readonly ScalePreset[] Presets =
    {
        new("Radio", 1.0),            // 300 MHz
        new("Wi-Fi", 0.125),          // 2.4 GHz
        new("Visible light", 500e-9), // green, 600 THz
    };

    private static readonly CultureInfo Invariant = CultureInfo.InvariantCulture;

    // Three significant digits without trailing zeros: 1.25, 12.5, 125, 0.0104.
    public static string Sig3(double x) => Math.Abs(x) >= 1000 ? x.ToString("F0", Invariant) : x.ToString("G3", Invariant);

    public static string Length(double meters)
    {
        double a = Math.Abs(meters);
        if (a >= 1) return $"{Sig3(meters)} m";
        if (a >= 0.01) return $"{Sig3(meters * 100)} cm";
        if (a >= 1e-3) return $"{Sig3(meters * 1e3)} mm";
        if (a >= 1e-6) return $"{Sig3(meters * 1e6)} µm";
        return $"{Sig3(meters * 1e9)} nm";
    }

    public static string Frequency(double hertz)
    {
        if (hertz >= 1e12) return $"{Sig3(hertz / 1e12)} THz";
        if (hertz >= 1e9) return $"{Sig3(hertz / 1e9)} GHz";
        if (hertz >= 1e6) return $"{Sig3(hertz / 1e6)} MHz";
        return $"{Sig3(hertz / 1e3)} kHz";
    }

    /// <summary>The time unit for a preset, picked so the light travel time to the wall is at
    /// least 1 unit: the clock keeps one unit for the whole run instead of jumping between units.</summary>
    public static (string Name, double Seconds) TimeUnit(double wallSeconds)
    {
        if (wallSeconds >= 1e-9) return ("ns", 1e-9);
        if (wallSeconds >= 1e-12) return ("ps", 1e-12);
        return ("fs", 1e-15);
    }
}
