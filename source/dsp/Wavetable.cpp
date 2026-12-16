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

        // ---- v0.5 tables: spectra ------------------------------------------------

        // Vowels: A - E - I - O - U, formants placed for a voice around A2
        void vowels (float pos, std::vector<float>& amps)
        {
            // Formant centres as harmonic numbers of a 110 Hz voice.
            static const float f[5][3] = { { 7.3f, 10.9f, 22.2f }, { 3.6f, 20.9f, 25.5f }, { 2.5f, 20.8f, 27.3f },
                                           { 4.5f, 7.3f, 22.0f },  { 3.0f, 7.9f, 20.4f } };
            const float x = pos * 4.0f;
            const int seg = juce::jlimit (0, 3, (int) x);
            const float t = x - (float) seg;
            for (int k = 1; k < (int) amps.size(); ++k)
            {
                float v = 0.0f;
                for (int j = 0; j < 3; ++j)
                {
                    const float centre = f[seg][j] + (f[seg + 1][j] - f[seg][j]) * t;
                    const float d = ((float) k - centre) / (1.2f + 0.08f * centre);
                    v += std::exp (-0.5f * d * d) * (j == 0 ? 1.0f : j == 1 ? 0.6f : 0.3f);
                }
                amps[(size_t) k] = v + 0.25f / (float) (k * k);
            }
        }

        // Hollow: odd harmonics only (clarinet-like) -> all harmonics (saw)
        void hollow (float pos, std::vector<float>& amps)
        {
            for (int k = 1; k < (int) amps.size(); ++k)
                amps[(size_t) k] = (k % 2 == 1 ? 1.0f : pos) / (float) k;
        }

        // Resonant Sweep: a saw through a low-pass with a strong peak, opening up
        void resonantSweep (float pos, std::vector<float>& amps)
        {
            const float cutoff = 1.5f * std::pow (60.0f, pos);
            for (int k = 1; k < (int) amps.size(); ++k)
            {
                const float w = (float) k / cutoff;
                const float lp = 1.0f / std::sqrt ((1.0f - w * w) * (1.0f - w * w) + (w / 6.0f) * (w / 6.0f));
                amps[(size_t) k] = lp / (float) k;
            }
        }

        // Comb Sweep: notches travelling through a saw (flanger-like)
        void combSweep (float pos, std::vector<float>& amps)
        {
            const float delay = 0.5f / (1.5f + pos * 14.0f);
            for (int k = 1; k < (int) amps.size(); ++k)
                amps[(size_t) k] = std::abs (std::cos (pi * (float) k * delay)) / (float) k;
        }

        // Drawbars: organ registrations, from one pipe to the full set
        void drawbars (float pos, std::vector<float>& amps)
        {
            static const int bars[] = { 1, 2, 3, 4, 6, 8, 10, 12, 16 };
            const float n = 1.0f + pos * 8.0f;
            for (int i = 0; i < 9; ++i)
                amps[(size_t) bars[i]] = juce::jlimit (0.0f, 1.0f, n - (float) i) * (i < 4 ? 1.0f : 0.7f);
        }

        // Double Saw: two saws, the second one sliding out of phase
        void doubleSaw (float pos, std::vector<float>& amps)
        {
            for (int k = 1; k < (int) amps.size(); ++k)
                amps[(size_t) k] = std::abs (std::cos (pi * (float) k * pos * 0.5f)) / (float) k;
        }

        // Octaves: fundamental, then octaves above it one by one
        void octaves (float pos, std::vector<float>& amps)
        {
            const float n = 1.0f + pos * 7.0f;
            for (int i = 0; i < 8; ++i)
                amps[(size_t) (1 << i)] = juce::jlimit (0.0f, 1.0f, n - (float) i) / (1.0f + 0.35f * (float) i);
        }

        // Glitter: a fixed random set of partials, from dark and sparse to bright and dense
        void glitter (float pos, std::vector<float>& amps)
        {
            juce::Random rng (0x1ea5e);
            const float top = 4.0f + pos * 90.0f;
            for (int k = 1; k < (int) amps.size() && k < 128; ++k)
            {
                const float r = rng.nextFloat();
                const float present = r > 0.55f ? (r - 0.55f) / 0.45f : 0.0f;
                const float fade = juce::jlimit (0.0f, 1.0f, (top - (float) k) / 6.0f + 1.0f);
                amps[(size_t) k] = (k == 1 ? 1.0f : present) * fade / std::pow ((float) k, 0.6f);
            }
        }

        // ---- v0.5 tables: waveforms ---------------------------------------------
        constexpr float twoPi = juce::MathConstants<float>::twoPi;

        // Sync Sweep: an oscillator hard-synced to the note, its own pitch rising
        float syncSweep (float ph, float pos)   { return std::sin (twoPi * ph * (1.0f + pos * 7.0f)) * (1.0f - ph); }

        // FM: sine modulated by a sine at 2x (smooth) or 7x (metallic), index rising
        float fmLadder (float ph, float pos)    { return std::sin (twoPi * ph + pos * 8.0f * std::sin (twoPi * 2.0f * ph)); }
        float fmMetal (float ph, float pos)     { return std::sin (twoPi * ph + pos * 5.0f * std::sin (twoPi * 7.0f * ph)); }

        // Fold: a sine pushed into a wavefolder
        float fold (float ph, float pos)        { return std::sin ((1.0f + pos * 7.0f) * juce::MathConstants<float>::halfPi * std::sin (twoPi * ph)); }

        // Digital Steps: a sine quantised to 32 levels down to 2 (bit-crusher)
        float digitalSteps (float ph, float pos)
        {
            const float levels = std::round (2.0f + (1.0f - pos) * (1.0f - pos) * 30.0f);
            const float half = levels * 0.5f;
            const float x = juce::jlimit (-0.9999f, 0.9999f, std::sin (twoPi * ph));
            return (std::floor (x * half) + 0.5f) / half;   // 2 levels = a square wave
        }
    }

    Wavetable::Wavetable (juce::String n, int frames, const SpectrumFn& spectrum, Phase phase)
        : name (std::move (n)), numFrames (frames)
    {
        std::vector<float> amps ((size_t) maxHarmonic + 1, 0.0f);
        build ([&] (float position, std::vector<float>& bins)
        {
            std::fill (amps.begin(), amps.end(), 0.0f);
            spectrum (position, amps);
            for (int k = 1; k <= maxHarmonic; ++k)
            {
                if (phase == Phase::Cosine) bins[(size_t) (2 * k)]     = amps[(size_t) k];
                else                        bins[(size_t) (2 * k + 1)] = -amps[(size_t) k];
            }
        });
    }

    Wavetable::Wavetable (juce::String n, int frames, const WaveFn& wave)
        : name (std::move (n)), numFrames (frames)
    {
        juce::dsp::FFT fft ((int) std::log2 (tableSize));
        std::vector<float> buffer ((size_t) tableSize * 2, 0.0f);
        build ([&] (float position, std::vector<float>& bins)
        {
            std::fill (buffer.begin(), buffer.end(), 0.0f);
            for (int i = 0; i < tableSize; ++i)
                buffer[(size_t) i] = wave ((float) i / (float) tableSize, position);
            fft.performRealOnlyForwardTransform (buffer.data(), true);

            // The inverse transform scales by 1/N and a harmonic of amplitude a
            // analyses to a bin of size a*N/2, so halving keeps the same
            // "amplitude 2a/N" convention as the spectrum constructor.
            for (int k = 1; k <= maxHarmonic; ++k)
            {
                bins[(size_t) (2 * k)]     = buffer[(size_t) (2 * k)] * (1.0f / (float) tableSize);
                bins[(size_t) (2 * k + 1)] = buffer[(size_t) (2 * k + 1)] * (1.0f / (float) tableSize);
            }
        });
    }

    void Wavetable::build (const BinsFn& fillBins)
    {
        data.assign ((size_t) numMips * (size_t) numFrames * (size_t) (tableSize + 1), 0.0f);
        harmonics.assign ((size_t) numFrames * (size_t) (storedHarmonics + 1), 0.0f);

        juce::dsp::FFT fft ((int) std::log2 (tableSize));
        std::vector<float> bins ((size_t) tableSize * 2, 0.0f);
        std::vector<float> buffer ((size_t) tableSize * 2, 0.0f);

        for (int f = 0; f < numFrames; ++f)
        {
            std::fill (bins.begin(), bins.end(), 0.0f);
            fillBins (numFrames > 1 ? (float) f / (float) (numFrames - 1) : 0.0f, bins);

            float normalise = 1.0f;

            for (int mip = 0; mip < numMips; ++mip)
            {
                const int mipHarmonics = juce::jmin (maxHarmonic, 1 << (numMips - 1 - mip));

                std::fill (buffer.begin(), buffer.end(), 0.0f);
                std::copy (bins.begin() + 2, bins.begin() + 2 * (mipHarmonics + 1), buffer.begin() + 2);

                fft.performRealOnlyInverseTransform (buffer.data());

                // Normalise every mip with the factor of the full-bandwidth mip,
                // so loudness stays constant across the keyboard.
                if (mip == 0)
                {
                    float peak = 0.0f;
                    for (int i = 0; i < tableSize; ++i)
                        peak = juce::jmax (peak, std::abs (buffer[(size_t) i]));
                    normalise = peak > 1.0e-9f ? 1.0f / peak : 0.0f;

                    // The inverse FFT scales by 1/N, so a bin of size a gives a
                    // partial of amplitude 2a/N. Pure sine- or cosine-phase bins
                    // keep their sign (as before); anything else is stored as a magnitude.
                    auto* h = harmonics.data() + (size_t) f * (size_t) (storedHarmonics + 1);
                    const float binToAmplitude = 2.0f / (float) tableSize;
                    for (int k = 1; k <= storedHarmonics; ++k)
                    {
                        const float re = bins[(size_t) (2 * k)], im = bins[(size_t) (2 * k + 1)];
                        const float amp = re == 0.0f ? -im : im == 0.0f ? re : std::sqrt (re * re + im * im);
                        h[k] = amp * binToAmplitude * normalise;
                    }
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

    // The table parameter stores an index: only append to this list.
    juce::StringArray WavetableBank::names()
    {
        return { "Basic Shapes", "Pulse Width", "Formant Sweep", "Harmonic Build",
                 // v0.5
                 "Vowels", "Hollow", "Resonant Sweep", "Comb Sweep", "Drawbars", "Double Saw", "Octaves", "Glitter",
                 "Sync Sweep", "FM Ladder", "FM Metal", "Fold", "Digital Steps" };
    }

    WavetableBank::WavetableBank()
    {
        constexpr int frames = 32;
        const auto n = names();
        int i = 0;
        auto spectrum = [&] (const Wavetable::SpectrumFn& fn, Wavetable::Phase phase = Wavetable::Phase::Sine)
        {
            tables.push_back (std::make_unique<Wavetable> (n[i++], frames, fn, phase));
        };
        auto wave = [&] (const Wavetable::WaveFn& fn) { tables.push_back (std::make_unique<Wavetable> (n[i++], frames, fn)); };

        spectrum (basicShapes);
        spectrum (pulseWidth, Wavetable::Phase::Cosine);
        spectrum (formantSweep);
        spectrum (harmonicBuild);

        spectrum (vowels);
        spectrum (hollow);
        spectrum (resonantSweep);
        spectrum (combSweep);
        spectrum (drawbars);
        spectrum (doubleSaw);
        spectrum (octaves, Wavetable::Phase::Cosine);
        spectrum (glitter);
        wave (syncSweep);
        wave (fmLadder);
        wave (fmMetal);
        wave (fold);
        wave (digitalSteps);

        jassert (i == n.size());
    }
}
