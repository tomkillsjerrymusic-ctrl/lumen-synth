#pragma once

#include "Wavetable.h"
#include <juce_core/juce_core.h>
#include <array>
#include <cmath>

namespace lumen
{
    // One oscillator slot of a voice: up to 8 unison copies with detune and
    // stereo spread, reading two neighbouring frames and crossfading them.
    class WavetableOscillator
    {
    public:
        static constexpr int maxUnison = 8;

        void prepare (double sr) noexcept { sampleRate = sr; }

        void noteOn (juce::Random& rng, int unison) noexcept
        {
            for (auto& p : phase)
                p = rng.nextDouble();
            if (unison <= 1)
                phase[0] = 0.0;
        }

        void render (float* left, float* right, int numSamples, const Wavetable& wt,
                     double freq, float position, float level, int unison, float detune, float pan, float width = 0.7f) noexcept
        {
            unison = juce::jlimit (1, maxUnison, unison);

            constexpr float maxDetuneCents = 50.0f;
            const double topFreq = freq * std::pow (2.0, (detune * maxDetuneCents) / 1200.0);
            const int mip = Wavetable::mipForFrequency (topFreq, sampleRate);

            const float framePos = juce::jlimit (0.0f, 1.0f, position) * (float) (wt.getNumFrames() - 1);
            const int f0 = (int) framePos;
            const int f1 = juce::jmin (f0 + 1, wt.getNumFrames() - 1);
            const float frameFrac = framePos - (float) f0;

            const float* a = wt.getFrame (mip, f0);
            const float* b = wt.getFrame (mip, f1);
            const float gain = level / std::sqrt ((float) unison);

            for (int u = 0; u < unison; ++u)
            {
                const float spread = unison > 1 ? 2.0f * (float) u / (float) (unison - 1) - 1.0f : 0.0f;   // -1..1
                const double inc = freq * std::pow (2.0, (spread * detune * maxDetuneCents) / 1200.0) / sampleRate;

                // At or above Nyquist even the 1-harmonic mip would alias: stay silent.
                // (Extreme pitch: +3 oct, +12 semi, LFO and bend on a high note.)
                if (! (inc > 0.0 && inc < 0.5))
                    continue;

                const float p = juce::jlimit (-1.0f, 1.0f, pan + spread * (unison > 1 ? width : 0.0f));
                const float angle = (p + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
                const float gl = std::cos (angle) * gain;
                const float gr = std::sin (angle) * gain;

                double ph = phase[(size_t) u];
                for (int i = 0; i < numSamples; ++i)
                {
                    const double idx = ph * Wavetable::tableSize;
                    const int i0 = (int) idx;
                    const float frac = (float) (idx - (double) i0);

                    const float sa = a[i0] + (a[i0 + 1] - a[i0]) * frac;
                    const float sb = b[i0] + (b[i0 + 1] - b[i0]) * frac;
                    const float s = sa + (sb - sa) * frameFrac;

                    left[i]  += s * gl;
                    right[i] += s * gr;

                    ph += inc;   // inc < 0.5, so one subtraction always wraps
                    if (ph >= 1.0)
                        ph -= 1.0;
                }
                phase[(size_t) u] = ph;
            }
        }

    private:
        double sampleRate = 44100.0;
        std::array<double, maxUnison> phase {};
    };
}
