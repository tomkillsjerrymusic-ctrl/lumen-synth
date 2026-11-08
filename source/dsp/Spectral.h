#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include "Wavetable.h"
#include "Resynth.h"

// Shared spectral model, used by the audio engine and the UI (so the display
// always shows exactly what is synthesised).
//
// Spectra live on a half-harmonic grid: bin j is at frequency j * f0 / 2.
// Normal harmonics sit on even bins; the odd bins make room for an octave
// down and fifths (Harmonize) while everything stays periodic at f0 / 2,
// which lets the engine bake the spectrum into a cheap wavetable.
namespace lumen::spectral
{
    constexpr int tableSize    = 1024;               // baked table = one period of f0 / 2
    constexpr int numBins      = tableSize / 2;      // j = 0..511 (0 unused)
    constexpr int maxHarmonics = (numBins - 1) / 2;  // 255

    enum class Mode       { Wavetable, Additive, Resynth };
    enum class FilterType { Off, Lowpass, Highpass, Bandpass, Comb, Formant };
    enum class Harmonize  { Off, OctaveUp, FifthUp, OctaveDown, Twelfth, PowerChord };

    juce::StringArray modeNames();
    juce::StringArray filterNames();
    juce::StringArray harmonizeNames();

    struct Params
    {
        Mode mode = Mode::Wavetable;
        int table = 0;
        float position = 0.0f;
        float harmonics = 64.0f, tilt = 0.0f, even = 1.0f;
        float stretch = 0.0f, blur = 0.0f;
        FilterType filter = FilterType::Off;
        float cutoff = 0.5f, resonance = 0.3f;
        Harmonize harmonize = Harmonize::Off;
        float harmonizeMix = 0.5f;
        const ResynthData* resynth = nullptr;   // Resynth mode: position = playhead (0..1)

        bool operator== (const Params&) const = default;

        // True when no audible change: choices equal, continuous values within `tol`
        // (normalised-ish units; harmonics compared as whole numbers).
        bool nearlyEquals (const Params& o, float tol) const noexcept
        {
            auto close = [tol] (float a, float b) { return std::abs (a - b) <= tol; };
            return mode == o.mode && table == o.table && filter == o.filter && harmonize == o.harmonize
                && resynth == o.resynth && juce::roundToInt (harmonics) == juce::roundToInt (o.harmonics)
                && close (position, o.position) && close (tilt, o.tilt) && close (even, o.even)
                && close (stretch, o.stretch) && close (blur, o.blur) && close (cutoff, o.cutoff)
                && close (resonance, o.resonance) && close (harmonizeMix, o.harmonizeMix);
        }
    };

    using Bins = std::array<float, numBins>;

    // Source spectrum + harmonize + spectral filter. Returns the loudness gain
    // to apply when rendering (keeps additive patches at a sensible level).
    float compute (const Params&, const WavetableBank&, Bins& out);

    // Gain of the spectral filter at a frequency given in harmonics of f0.
    float filterGain (FilterType, float cutoff, float resonance, float harmonic);

    // Smooths the spectral envelope across neighbouring harmonics.
    void blurFrequency (Bins& amps, float blur);

    // Frequency of bin j relative to f0, including stretch (inharmonicity).
    inline double binRatio (int j, float stretch)
    {
        const double h = (double) j * 0.5;
        return stretch == 0.0f ? h : std::pow (h, 1.0 + 0.5 * (double) stretch);
    }
}
