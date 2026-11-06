#include "Wavetable.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>

namespace lumen
{
    namespace
    {
        constexpr float pi = juce::MathConstants<float>::pi;

        void sine (std::vector<float>& a)     { a[1] = 1.0f; }
        void triangle (std::vector<float>& a) { for (int k = 1; k < (int) a.size(); k += 2) a[(size_t) k] = (8.0f / (pi * pi)) * ((((k - 1) / 2) % 2) ? -1.0f : 1.0f) / (float) (k * k); }
        void saw (std::vector<float>& a)      { for (int k = 1; k < (int) a.size(); ++k)    a[(size_t) k] = (2.0f / pi) / (float) k; }
        void square (std::vector<float>& a)   { for (int k = 1; k < (int) a.size(); k += 2) a[(size_t) k] = (4.0f / pi) / (float) k; }

        // Basic Shapes: sine -> triangle -> saw -> square
        void basicShapes (float pos, std::vector<float>& amps)
        {
            using Fn = void (*) (std::vector<float>&);
            const Fn shapes[] = { sine, triangle, saw, square };

            const float x = pos * 3.0f;
            const int seg = juce::jlimit (0, 2, (int) x);
            const float t = x - (float) seg;

            std::vector<float> a (amps.size(), 0.0f), b (amps.size(), 0.0f);
            shapes[seg] (a);
            shapes[seg + 1] (b);

            for (size_t k = 0; k < amps.size(); ++k)
                amps[k] = a[k] + (b[k] - a[k]) * t;
        }

        // Pulse: width 50 % -> 5 %
        void pulseWidth (float pos, std::vector<float>& amps)
        {
            const float w = 0.5f - 0.45f * pos;
            for (int k = 1; k < (int) amps.size(); ++k)
                amps[(size_t) k] = (2.0f / ((float) k * pi)) * std::sin ((float) k * pi * w);
        }

        // Formant: a resonant peak sweeping up through the harmonics
        void formantSweep (float pos, std::vector<float>& amps)
        {
            const float centre = 1.0f + pos * 40.0f;
            const float bw = 2.0f + pos * 3.0f;
            for (int k = 1; k < (int) amps.size(); ++k)
            {
                const float d = ((float) k - centre) / bw;
                amps[(size_t) k] = 0.15f / (float) k + std::exp (-0.5f * d * d) / std::sqrt ((float) k);
            }
        }

        // Harmonic Build: adds harmonics one by one, organ-like
        void harmonicBuild (float pos, std::vector<float>& amps)
        {
            const float n = 1.0f + pos * 63.0f;
            for (int k = 1; k < (int) amps.size(); ++k)
            {
                const float fade = juce::jlimit (0.0f, 1.0f, n - (float) k + 1.0f);
                amps[(size_t) k] = fade / std::sqrt ((float) k);
            }
        }
    }

    Wavetable::Wavetable (juce::String n, int frames, const SpectrumFn& spectrum, Phase phase)
        : name (std::move (n)), numFrames (frames)
    {
        data.assign ((size_t) numMips * (size_t) numFrames * (size_t) (tableSize + 1), 0.0f);
        harmonics.assign ((size_t) numFrames * (size_t) (storedHarmonics + 1), 0.0f);

        juce::dsp::FFT fft ((int) std::log2 (tableSize));
        std::vector<float> amps ((size_t) maxHarmonic + 1, 0.0f);
        std::vector<float> buffer ((size_t) tableSize * 2, 0.0f);

        for (int f = 0; f < numFrames; ++f)
        {
            std::fill (amps.begin(), amps.end(), 0.0f);
            spectrum (numFrames > 1 ? (float) f / (float) (numFrames - 1) : 0.0f, amps);

            float normalise = 1.0f;

            for (int mip = 0; mip < numMips; ++mip)
            {
                const int mipHarmonics = juce::jmin (maxHarmonic, 1 << (numMips - 1 - mip));

                std::fill (buffer.begin(), buffer.end(), 0.0f);
                for (int k = 1; k <= mipHarmonics; ++k)
                {
                    if (phase == Phase::Cosine)
                        buffer[(size_t) (2 * k)] = amps[(size_t) k];
                    else
                        buffer[(size_t) (2 * k + 1)] = -amps[(size_t) k];
                }

                fft.performRealOnlyInverseTransform (buffer.data());

                // Normalise every mip with the factor of the full-bandwidth mip,
                // so loudness stays constant across the keyboard.
                if (mip == 0)
                {
                    float peak = 0.0f;
                    for (int i = 0; i < tableSize; ++i)
                        peak = juce::jmax (peak, std::abs (buffer[(size_t) i]));
                    normalise = peak > 1.0e-9f ? 1.0f / peak : 0.0f;

                    // The inverse FFT scales by 1/N, so a bin value of -a gives a
                    // sine of amplitude 2a/N: the rendered amplitude of harmonic k
                    // is amps[k] * (2/N) * normalise.
                    auto* h = harmonics.data() + (size_t) f * (size_t) (storedHarmonics + 1);
                    const float binToAmplitude = 2.0f / (float) tableSize;
                    for (int k = 1; k <= storedHarmonics; ++k)
                        h[k] = amps[(size_t) k] * binToAmplitude * normalise;
                }

                auto* dest = data.data() + ((size_t) mip * (size_t) numFrames + (size_t) f) * (size_t) (tableSize + 1);
                for (int i = 0; i < tableSize; ++i)
                    dest[i] = buffer[(size_t) i] * normalise;
                dest[tableSize] = dest[0];
            }
        }
    }

    int Wavetable::mipForFrequency (double freq, double sampleRate) noexcept
    {
        const double allowed = (sampleRate * 0.5) / juce::jmax (1.0, freq);
        if (allowed < 2.0)
            return numMips - 1;

        const int octaves = (int) std::floor (std::log2 (allowed));   // 2^octaves harmonics fit
        return juce::jlimit (0, numMips - 1, (numMips - 1) - octaves);
    }

    juce::StringArray WavetableBank::names()
    {
        return { "Basic Shapes", "Pulse Width", "Formant Sweep", "Harmonic Build" };
    }

    WavetableBank::WavetableBank()
    {
        constexpr int frames = 32;
        const auto n = names();
        tables.push_back (std::make_unique<Wavetable> (n[0], frames, basicShapes));
        tables.push_back (std::make_unique<Wavetable> (n[1], frames, pulseWidth, Wavetable::Phase::Cosine));
        tables.push_back (std::make_unique<Wavetable> (n[2], frames, formantSweep));
        tables.push_back (std::make_unique<Wavetable> (n[3], frames, harmonicBuild));
    }
}
