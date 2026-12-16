#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include <memory>
#include <vector>

namespace lumen
{
    // A morphable wavetable: numFrames single-cycle frames, each stored as a
    // band-limited mip-map (one level per octave) so playback never aliases.
    // Frames are built from harmonic spectra, the same representation the
    // spectral engine (M3) will use.
    class Wavetable
    {
    public:
        static constexpr int tableSize   = 2048;
        static constexpr int maxHarmonic = tableSize / 2 - 1;   // 1023
        static constexpr int numMips     = 11;                  // 1024, 512 ... 1 harmonics

        // Fills amps[k] (k = 1..maxHarmonic) for morph position 0..1.
        using SpectrumFn = std::function<void (float position, std::vector<float>& amps)>;

        enum class Phase { Sine, Cosine };   // harmonic phase; changes the shape you see, not the timbre

        Wavetable (juce::String name, int numFrames, const SpectrumFn& spectrum, Phase phase = Phase::Sine);

        // Alternative: draw each frame as a waveform. phase and position are 0..1,
        // the result is roughly -1..1. The frame is analysed and band-limited,
        // so any shape is safe (steps, folds, sync...).
        using WaveFn = std::function<float (float phase, float position)>;
        Wavetable (juce::String name, int numFrames, const WaveFn& wave);

        const juce::String& getName() const noexcept { return name; }
        int getNumFrames() const noexcept           { return numFrames; }

        // Returns tableSize + 1 samples (last = guard copy of the first).
        const float* getFrame (int mip, int frame) const noexcept
        {
            return data.data() + ((size_t) mip * (size_t) numFrames + (size_t) frame) * (size_t) (tableSize + 1);
        }

        // Harmonic amplitudes of a frame (index k = 1..storedHarmonics), at the
        // same loudness as the rendered frame. Used by the spectral engine.
        static constexpr int storedHarmonics = 255;
        const float* getHarmonics (int frame) const noexcept
        {
            return harmonics.data() + (size_t) frame * (size_t) (storedHarmonics + 1);
        }

        static int mipForFrequency (double freq, double sampleRate) noexcept;

    private:
        // Fills the complex spectrum (re, im interleaved, bins 0..maxHarmonic) of one frame.
        using BinsFn = std::function<void (float position, std::vector<float>& bins)>;
        void build (const BinsFn&);

        juce::String name;
        int numFrames;
        std::vector<float> data;
        std::vector<float> harmonics;
    };

    class WavetableBank
    {
    public:
        WavetableBank();

        static juce::StringArray names();

        int size() const noexcept                   { return (int) tables.size(); }
        const Wavetable& get (int index) const noexcept { return *tables[(size_t) juce::jlimit (0, size() - 1, index)]; }

    private:
        std::vector<std::unique_ptr<Wavetable>> tables;
    };
}
