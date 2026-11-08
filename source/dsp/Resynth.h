#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <memory>
#include <vector>

namespace lumen
{
    // A sample analysed into harmonic spectra over time (the resynthesis
    // oscillator's "wavetable"). Immutable once built; shared between the UI
    // and the audio thread.
    struct ResynthData
    {
        static constexpr int maxFrames    = 128;
        static constexpr int numHarmonics = 255;   // per frame, index k = 1..255
        static constexpr int stride       = numHarmonics + 1;

        juce::String name;
        double f0 = 130.81;            // detected fundamental (Hz)
        bool pitched = true;           // false: no clear pitch, f0 is a default
        double frameSeconds = 0.01;    // time between frames in the source
        int numFrames = 0;
        float normGain = 1.0f;         // loudness normalisation (like the additive engine)
        std::vector<float> amps;       // numFrames * stride

        const float* frame (int i) const noexcept { return amps.data() + (size_t) juce::jlimit (0, numFrames - 1, i) * stride; }
        double duration() const noexcept          { return juce::jmax (frameSeconds, frameSeconds * numFrames); }
        int rootNote() const noexcept             { return juce::roundToInt (69.0 + 12.0 * std::log2 (f0 / 440.0)); }

        juce::ValueTree toValueTree (int oscIndex) const;
        static std::shared_ptr<ResynthData> fromValueTree (const juce::ValueTree&);
    };

    namespace resynth
    {
        inline const juce::Identifier treeType { "Resynth" };

        // Returns the fundamental in Hz, or 0 if the sound has no clear pitch (YIN).
        double detectPitch (const float* samples, int numSamples, double sampleRate);

        // Analyses mono or stereo audio. Returns nullptr with an error message on failure.
        std::shared_ptr<ResynthData> analyse (const juce::AudioBuffer<float>& audio, double sampleRate,
                                              const juce::String& name, juce::String& error);
    }
}
