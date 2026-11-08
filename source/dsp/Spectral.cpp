#include "Spectral.h"
#include <cmath>

namespace lumen::spectral
{
    juce::StringArray modeNames()      { return { "Wavetable", "Additive", "Resynth" }; }
    juce::StringArray filterNames()    { return { "Off", "Lowpass", "Highpass", "Bandpass", "Comb", "Formant" }; }
    juce::StringArray harmonizeNames() { return { "Off", "+Octave", "+Fifth", "-Octave", "+Twelfth", "Power Chord" }; }

    float filterGain (FilterType type, float cutoff, float res, float h)
    {
        if (type == FilterType::Off || h <= 0.0f)
            return 1.0f;

        const float hc = std::exp2 (juce::jlimit (0.0f, 1.0f, cutoff) * 8.0f);   // 1 .. 256 harmonics
        const float x = std::log2 (h / hc);                                       // octaves from cutoff
        auto bump = [] (float d, float width) { return std::exp (-(d * d) / (2.0f * width * width)); };

        switch (type)
        {
            case FilterType::Lowpass:  return 1.0f / (1.0f + std::exp2 (4.0f * x)) + res * 3.0f * bump (x, 0.15f);
            case FilterType::Highpass: return 1.0f / (1.0f + std::exp2 (-4.0f * x)) + res * 3.0f * bump (x, 0.15f);
            case FilterType::Bandpass: return bump (x, 0.12f + (1.0f - res) * 1.2f);
            case FilterType::Comb:
            {
                const float spacing = 1.0f + cutoff * 15.0f;   // harmonics between teeth
                const float depth = 0.3f + 0.7f * res;
                return (1.0f - depth) + depth * 0.5f * (1.0f + std::cos (juce::MathConstants<float>::twoPi * h / spacing));
            }
            case FilterType::Formant:
            {
                const float w = 0.10f + (1.0f - res) * 0.3f;
                return 0.04f + bump (x, w) + 0.6f * bump (std::log2 (h / (hc * 2.7f)), w) + 0.35f * bump (std::log2 (h / (hc * 4.5f)), w);
            }
            case FilterType::Off:      break;
        }
        return 1.0f;
    }

    float compute (const Params& p, const WavetableBank& bank, Bins& out)
    {
        out.fill (0.0f);
        float gain = 1.0f;

        if (p.mode == Mode::Additive)
        {
            const int n = juce::jlimit (1, maxHarmonics, juce::roundToInt (p.harmonics));
            const float exponent = -(1.0f - juce::jlimit (-1.0f, 1.0f, p.tilt));   // -2 (dark) .. 0 (flat)
            float sumSq = 0.0f;
            for (int k = 1; k <= n; ++k)
            {
                const float a = std::pow ((float) k, exponent) * ((k % 2 == 0) ? p.even : 1.0f);
                out[(size_t) (2 * k)] = a;
                sumSq += a * a;
            }
            gain = sumSq > 1.0e-12f ? 1.0f / (1.2f * std::sqrt (sumSq)) : 0.0f;
        }
        else if (p.mode == Mode::Resynth)
        {
            const auto* r = p.resynth;
            if (r == nullptr || r->numFrames == 0)
                return 0.0f;
            const float framePos = juce::jlimit (0.0f, 1.0f, p.position) * (float) (r->numFrames - 1);
            const int f0 = (int) framePos;
            const float frac = framePos - (float) f0;
            const float* a = r->frame (f0);
            const float* b = r->frame (f0 + 1);
            for (int k = 1; k <= juce::jmin (maxHarmonics, ResynthData::numHarmonics); ++k)
                out[(size_t) (2 * k)] = a[k] + (b[k] - a[k]) * frac;
            gain = r->normGain;
        }
        else
        {
            const auto& wt = bank.get (p.table);
            const float framePos = juce::jlimit (0.0f, 1.0f, p.position) * (float) (wt.getNumFrames() - 1);
            const int f0 = (int) framePos;
            const int f1 = juce::jmin (f0 + 1, wt.getNumFrames() - 1);
            const float frac = framePos - (float) f0;
            const float* a = wt.getHarmonics (f0);
            const float* b = wt.getHarmonics (f1);
            for (int k = 1; k <= maxHarmonics; ++k)
                out[(size_t) (2 * k)] = std::abs (a[k] + (b[k] - a[k]) * frac);
        }

        // Harmonize: add shifted copies of the source spectrum.
        if (p.harmonize != Harmonize::Off && p.harmonizeMix > 0.0f)
        {
            static const std::array<std::vector<float>, 6> ratios {{ {}, { 2.0f }, { 1.5f }, { 0.5f }, { 3.0f }, { 1.5f, 2.0f } }};
            const auto& rs = ratios[(size_t) p.harmonize];
            const Bins source = out;
            for (float r : rs)
                for (int j = 2; j < numBins; j += 2)
                {
                    const int t = juce::roundToInt ((float) j * r);
                    if (t > 0 && t < numBins)
                        out[(size_t) t] += p.harmonizeMix * source[(size_t) j];
                }
            gain /= std::sqrt (1.0f + p.harmonizeMix * p.harmonizeMix * (float) rs.size());
        }

        if (p.filter != FilterType::Off)
            for (int j = 1; j < numBins; ++j)
                out[(size_t) j] *= juce::jmax (0.0f, filterGain (p.filter, p.cutoff, p.resonance, (float) j * 0.5f));

        return gain;
    }

    void blurFrequency (Bins& amps, float blur)
    {
        const int passes = juce::roundToInt (juce::jlimit (0.0f, 1.0f, blur) * 10.0f);
        Bins tmp;
        for (int pass = 0; pass < passes; ++pass)
        {
            tmp = amps;
            // Smooth within each parity so harmonics don't leak into half-harmonics.
            for (int j = 1; j < numBins; ++j)
            {
                const float l = j - 2 >= 1 ? tmp[(size_t) (j - 2)] : tmp[(size_t) j];
                const float r = j + 2 < numBins ? tmp[(size_t) (j + 2)] : tmp[(size_t) j];
                amps[(size_t) j] = 0.25f * l + 0.5f * tmp[(size_t) j] + 0.25f * r;
            }
        }
    }
}
