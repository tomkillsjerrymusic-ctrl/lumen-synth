#include "Resynth.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>

namespace lumen
{
    // ---- Serialisation ---------------------------------------------------------------
    juce::ValueTree ResynthData::toValueTree (int oscIndex) const
    {
        juce::ValueTree t (resynth::treeType);
        t.setProperty ("osc", oscIndex, nullptr);
        t.setProperty ("name", name, nullptr);
        t.setProperty ("f0", f0, nullptr);
        t.setProperty ("pitched", pitched, nullptr);
        t.setProperty ("frameSeconds", frameSeconds, nullptr);
        t.setProperty ("frames", numFrames, nullptr);
        t.setProperty ("norm", normGain, nullptr);
        juce::MemoryBlock block (amps.data(), amps.size() * sizeof (float));
        t.setProperty ("data", block.toBase64Encoding(), nullptr);
        return t;
    }

    std::shared_ptr<ResynthData> ResynthData::fromValueTree (const juce::ValueTree& t)
    {
        if (! t.hasType (resynth::treeType))
            return nullptr;

        auto d = std::make_shared<ResynthData>();
        d->name = t.getProperty ("name").toString();
        d->f0 = (double) t.getProperty ("f0", 130.81);
        d->pitched = (bool) t.getProperty ("pitched", true);
        d->frameSeconds = (double) t.getProperty ("frameSeconds", 0.01);
        d->numFrames = juce::jlimit (0, maxFrames, (int) t.getProperty ("frames", 0));
        d->normGain = (float) t.getProperty ("norm", 1.0f);

        juce::MemoryBlock block;
        if (! block.fromBase64Encoding (t.getProperty ("data").toString())
            || block.getSize() != (size_t) d->numFrames * stride * sizeof (float) || d->numFrames == 0)
            return nullptr;

        d->amps.resize ((size_t) d->numFrames * stride);
        std::memcpy (d->amps.data(), block.getData(), block.getSize());
        return d;
    }

    namespace resynth
    {
        // ---- Pitch detection (YIN, de Cheveigné & Kawahara 2002) --------------------------
        double detectPitch (const float* x, int len, double sr)
        {
            const int window = juce::jmin (2048, len / 3);
            const int tauMin = juce::jmax (2, (int) (sr / 1500.0));
            const int tauMax = juce::jmin (window - 1, (int) (sr / 40.0));
            if (window < 256 || tauMax <= tauMin + 2)
                return 0.0;

            // Analyse the loudest region (skipping the very start, often a transient).
            int start = 0;
            float best = -1.0f;
            const int span = len - window - tauMax;
            for (int c = 0; c < 16 && span > 0; ++c)
            {
                const int s = (int) ((double) span * (0.05 + 0.9 * c / 15.0));
                float e = 0.0f;
                for (int j = 0; j < window; j += 4)
                    e += x[s + j] * x[s + j];
                if (e > best) { best = e; start = s; }
            }
            if (span <= 0)
                return 0.0;

            std::vector<float> d ((size_t) tauMax + 1, 0.0f), cmnd ((size_t) tauMax + 1, 1.0f);
            const float* w = x + start;
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                double sum = 0.0;
                for (int j = 0; j < window; ++j)
                {
                    const double diff = w[j] - w[j + tau];
                    sum += diff * diff;
                }
                d[(size_t) tau] = (float) sum;
            }

            double running = 0.0;
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                running += d[(size_t) tau];
                cmnd[(size_t) tau] = running > 0.0 ? (float) (d[(size_t) tau] * tau / running) : 1.0f;
            }

            int tau = -1;
            for (int t = tauMin; t < tauMax; ++t)
                if (cmnd[(size_t) t] < 0.15f)
                {
                    while (t + 1 < tauMax && cmnd[(size_t) (t + 1)] < cmnd[(size_t) t])
                        ++t;
                    tau = t;
                    break;
                }

            if (tau < 0)
            {
                // No clear dip: take the global minimum if it is convincing enough.
                tau = tauMin;
                for (int t = tauMin; t < tauMax; ++t)
                    if (cmnd[(size_t) t] < cmnd[(size_t) tau])
                        tau = t;
                if (cmnd[(size_t) tau] > 0.35f)
                    return 0.0;
            }

            // Parabolic interpolation around the minimum.
            double refined = tau;
            if (tau > 1 && tau < tauMax)
            {
                const double a = cmnd[(size_t) (tau - 1)], b = cmnd[(size_t) tau], c = cmnd[(size_t) (tau + 1)];
                const double denom = a - 2.0 * b + c;
                if (std::abs (denom) > 1.0e-12)
                    refined += 0.5 * (a - c) / denom;
            }
            return sr / refined;
        }

        // ---- Analysis ----------------------------------------------------------------------
        std::shared_ptr<ResynthData> analyse (const juce::AudioBuffer<float>& audio, double sr,
                                              const juce::String& name, juce::String& error)
        {
            const int len = juce::jmin (audio.getNumSamples(), (int) (sr * 30.0));   // max 30 s
            if (len < 2048 || audio.getNumChannels() == 0 || sr <= 0.0)
            {
                error = "The sample is too short (it needs at least ~50 ms of audio).";
                return nullptr;
            }

            // Mono mix
            std::vector<float> mono ((size_t) len, 0.0f);
            for (int ch = 0; ch < audio.getNumChannels(); ++ch)
                juce::FloatVectorOperations::add (mono.data(), audio.getReadPointer (ch), len);
            juce::FloatVectorOperations::multiply (mono.data(), 1.0f / (float) audio.getNumChannels(), len);

            if (juce::FloatVectorOperations::findMaximum (mono.data(), len) - juce::FloatVectorOperations::findMinimum (mono.data(), len) < 1.0e-6f)
            {
                error = "The sample is silent.";
                return nullptr;
            }

            auto data = std::make_shared<ResynthData>();
            data->name = name;

            const double f0 = detectPitch (mono.data(), len, sr);
            data->pitched = f0 > 0.0;
            data->f0 = data->pitched ? f0 : 65.41;   // unpitched: dense C2 harmonic grid

            // Frames: FFT of 4096 (8192 above 48 kHz), Hann window, hop chosen for <= 128 frames.
            const int order = sr > 50000.0 ? 13 : 12;
            const int n = 1 << order;
            juce::dsp::FFT fft (order);
            juce::dsp::WindowingFunction<float> hann ((size_t) n, juce::dsp::WindowingFunction<float>::hann, false);

            const int hop = juce::jmax (256, (len + ResynthData::maxFrames - 1) / ResynthData::maxFrames);
            data->numFrames = juce::jlimit (1, ResynthData::maxFrames, 1 + (len - 1) / hop);
            data->frameSeconds = hop / sr;
            data->amps.assign ((size_t) data->numFrames * ResynthData::stride, 0.0f);

            std::vector<float> buffer ((size_t) n * 2, 0.0f);
            const double binsPerHarmonic = data->f0 * n / sr;
            const float ampScale = 4.0f / (float) n;   // peak magnitude -> sine amplitude (Hann sum = N/2)

            for (int f = 0; f < data->numFrames; ++f)
            {
                std::fill (buffer.begin(), buffer.end(), 0.0f);
                const int centre = f * hop;
                for (int i = 0; i < n; ++i)
                {
                    const int s = centre - n / 2 + i;
                    if (s >= 0 && s < len)
                        buffer[(size_t) i] = mono[(size_t) s];
                }
                hann.multiplyWithWindowingTable (buffer.data(), (size_t) n);
                fft.performFrequencyOnlyForwardTransform (buffer.data(), true);

                auto* out = data->amps.data() + (size_t) f * ResynthData::stride;
                for (int k = 1; k <= ResynthData::numHarmonics; ++k)
                {
                    const double centreBin = k * binsPerHarmonic;
                    if (k * data->f0 >= sr * 0.48)
                        break;
                    const double half = juce::jmax (1.0, 0.5 * binsPerHarmonic);
                    const int lo = juce::jmax (1, (int) std::floor (centreBin - half));
                    const int hi = juce::jmin (n / 2 - 1, (int) std::ceil (centreBin + half));
                    float peak = 0.0f;
                    for (int b = lo; b <= hi; ++b)
                        peak = juce::jmax (peak, buffer[(size_t) b]);
                    out[k] = peak * ampScale;
                }
            }

            float maxRms = 0.0f;
            for (int f = 0; f < data->numFrames; ++f)
            {
                const auto* fr = data->frame (f);
                float sumSq = 0.0f;
                for (int k = 1; k <= ResynthData::numHarmonics; ++k)
                    sumSq += fr[k] * fr[k];
                maxRms = juce::jmax (maxRms, std::sqrt (sumSq));
            }
            data->normGain = maxRms > 1.0e-9f ? 1.0f / (1.2f * maxRms) : 0.0f;
            return data;
        }
    }
}
