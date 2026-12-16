#include "SpectralOscillator.h"
#include <algorithm>
#include <cmath>

namespace lumen
{
    using namespace spectral;

    namespace
    {
        constexpr float maxDetuneCents = 50.0f;
        double detuneRatio (float spread, float detune) { return std::pow (2.0, (spread * detune * maxDetuneCents) / 1200.0); }
    }

    SpectralOscillator::SpectralOscillator()
        : tableA ((size_t) tableSize + 1, 0.0f),
          tableB ((size_t) tableSize + 1, 0.0f),
          fftBuffer ((size_t) tableSize * 2, 0.0f)
    {
        prev = tableA.data();
        cur  = tableB.data();
    }

    void SpectralOscillator::prepare (double sr) { sampleRate = sr; }

    void SpectralOscillator::noteOn (juce::Random& rng, int unison)
    {
        for (auto& p : phase)
            p = rng.nextDouble();
        if (unison <= 1)
            phase[0] = 0.0;

        current.fill (0.0f);
        settled = false;
        lastMaxBin = -1;
        lastUnison = -1;
        bankCount.fill (0);
        firstUpdate = true;
        counter = 0;
    }

    void SpectralOscillator::update (const Params& p, const WavetableBank& wavetables, double f0, int unison, float detune)
    {
        const bool harmonic = std::abs (p.stretch) < 0.001f;
        const int maxBin = juce::jmin (numBins - 1, (int) ((0.45 * sampleRate) / juce::jmax (1.0, f0 * 0.5)));

        // Nothing to do if the spectrum is unchanged, blur has settled and (for a
        // baked table) the band limit is the same; sine banks also need the same
        // pitch and unison settings.
        const bool sameParams = ! firstUpdate && p.nearlyEquals (lastParams, paramTolerance);
        interval = updateInterval;

        if (sameParams && settled
            && (harmonic ? maxBin == lastMaxBin
                         : (std::abs (f0 - lastF0) < f0 * 1.0e-4 && unison == lastUnison && detune == lastDetune)))
        {
            if (harmonic)
                xfade = 1.0f;
            else
                for (int u = 0; u < bankUnison; ++u)
                    lanes[(size_t) u].step.fill (0.0f);
            return;
        }

        const bool spectrumChanged = ! sameParams;
        if (spectrumChanged)
            lastParams = p;
        else
            interval = glideInterval;   // only the blur glide is moving: update less often
        lastF0 = f0;
        lastMaxBin = maxBin;
        lastUnison = unison;
        lastDetune = detune;

        if (spectrumChanged)
        {
            gain = compute (p, wavetables, target);
            blurFrequency (target, p.blur);
        }
        stretch = p.stretch;

        // Time blur: partial amplitudes glide towards the target (0 = instant, 1 = ~2 s).
        const float tau = p.blur * p.blur * 2.0f;
        if (tau < 0.002f)
        {
            current = target;
            settled = true;
        }
        else
        {
            const float alpha = 1.0f - std::exp (-(float) interval / (tau * (float) sampleRate));
            float maxDiff = 0.0f, maxTarget = 0.0f;
            for (size_t j = 0; j < current.size(); ++j)
            {
                const float d = target[j] - current[j];
                current[j] += d * alpha;
                maxDiff = juce::jmax (maxDiff, std::abs (d));
                maxTarget = juce::jmax (maxTarget, target[j]);
            }
            // Close enough (about -54 dB of the loudest partial): snap and stop updating.
            settled = maxDiff <= 0.002f * maxTarget + 1.0e-7f;
            if (settled)
                current = target;
        }

        if (harmonic)
            bake (f0);
        else
            updateBank (f0, unison, detune);
    }

    void SpectralOscillator::syncLanesToBanks()
    {
        for (int u = 0; u < bankUnison; ++u)
            for (int k = 0; k < bankCount[(size_t) u]; ++k)
            {
                auto& p = banks[(size_t) u][(size_t) k];
                const auto& l = lanes[(size_t) u];
                p.re = l.re[(size_t) k];
                p.im = l.im[(size_t) k];
                p.amp = l.amp[(size_t) k];
            }
    }

    void SpectralOscillator::syncBanksToLanes()
    {
        for (int u = 0; u < bankUnison; ++u)
            for (int k = 0; k < bankCount[(size_t) u]; ++k)
            {
                const auto& p = banks[(size_t) u][(size_t) k];
                auto& l = lanes[(size_t) u];
                l.re[(size_t) k] = (float) p.re;
                l.im[(size_t) k] = (float) p.im;
                l.wr[(size_t) k] = (float) p.wr;
                l.wi[(size_t) k] = (float) p.wi;
                l.amp[(size_t) k] = p.amp;
                l.step[(size_t) k] = p.step;
            }
    }

    void SpectralOscillator::updateBank (double f0, int unison, float detune)
    {
        syncLanesToBanks();
        unison = juce::jlimit (1, maxUnison, unison);
        const int budget = juce::jmax (12, maxBankPartials / unison);
        const double nyquistGuard = 0.45 * sampleRate;
        const float invInterval = 1.0f / (float) interval;
        const float unisonGain = 1.0f / std::sqrt ((float) unison);

        // The lowest audible partials, shared by all unison voices.
        std::array<int, maxBankPartials> chosen {};
        int numChosen = 0;
        for (int j = 1; j < numBins && numChosen < budget; ++j)
            if (current[(size_t) j] * gain >= 1.0e-5f)
                chosen[(size_t) numChosen++] = j;

        for (int u = 0; u < maxUnison; ++u)
        {
            auto& oldBank = banks[(size_t) u];
            const int oldCount = u < bankUnison ? bankCount[(size_t) u] : 0;

            if (u >= unison)
            {
                bankCount[(size_t) u] = 0;
                continue;
            }

            const double ratio = detuneRatio (unisonSpread (u, unison), detune);
            Bank next;
            int count = 0;

            auto findOld = [&] (int bin) -> const Partial*
            {
                for (int k = 0; k < oldCount; ++k)
                    if (oldBank[(size_t) k].bin == bin)
                        return &oldBank[(size_t) k];
                return nullptr;
            };

            for (int s = 0; s < numChosen; ++s)
            {
                const int j = chosen[(size_t) s];
                Partial part;
                if (auto* old = findOld (j))
                {
                    part = *old;
                    const double mag = std::sqrt (part.re * part.re + part.im * part.im);   // renormalise drift
                    if (mag > 0.0) { part.re /= mag; part.im /= mag; }
                }
                else
                {
                    const double ph = (double) (j * (u + 1)) * 2.399963;   // decorrelate unison voices
                    part = { j, std::cos (ph), std::sin (ph), 1.0, 0.0, 0.0f, 0.0f };
                }

                const double f = f0 * binRatio (j, stretch) * ratio;
                const float a = f < nyquistGuard ? current[(size_t) j] * gain * unisonGain : 0.0f;
                const double w = juce::MathConstants<double>::twoPi * juce::jmin (f, nyquistGuard) / sampleRate;
                part.wr = std::cos (w);
                part.wi = std::sin (w);
                part.step = (a - part.amp) * invInterval;
                next[(size_t) count++] = part;
            }

            // Fade out partials that dropped out of the set, if there is room.
            for (int k = 0; k < oldCount && count < maxBankPartials; ++k)
            {
                const auto& old = oldBank[(size_t) k];
                if (old.amp > 1.0e-6f && std::find (chosen.begin(), chosen.begin() + numChosen, old.bin) == chosen.begin() + numChosen)
                {
                    auto fading = old;
                    fading.step = -fading.amp * invInterval;
                    next[(size_t) count++] = fading;
                }
            }

            oldBank = next;
            bankCount[(size_t) u] = count;
        }
        bankUnison = unison;
        syncBanksToLanes();
    }

    void SpectralOscillator::bake (double f0)
    {
        std::fill (fftBuffer.begin(), fftBuffer.end(), 0.0f);

        const double binHz = f0 * 0.5;
        const int maxBin = juce::jmin (numBins - 1, (int) ((0.45 * sampleRate) / juce::jmax (1.0, binHz)));
        const float scale = -(float) tableSize * 0.5f * gain;   // inverse FFT includes 1/N
        for (int j = 1; j <= maxBin; ++j)
            fftBuffer[(size_t) (2 * j + 1)] = current[(size_t) j] * scale;   // sine phase

        fft.performRealOnlyInverseTransform (fftBuffer.data());

        std::swap (prev, cur);
        std::copy (fftBuffer.begin(), fftBuffer.begin() + tableSize, cur);
        cur[tableSize] = cur[0];

        if (firstUpdate)
            std::copy (cur, cur + tableSize + 1, prev);
        xfade = firstUpdate ? 1.0f : 0.0f;
    }

    void SpectralOscillator::render (float* left, float* right, int numSamples,
                                     const Params& params, const WavetableBank& wavetables,
                                     double f0, float level, int unison, float detune, float pan, float unisonWidth)
    {
        width = unisonWidth;
        int done = 0;
        while (done < numSamples)
        {
            if (counter <= 0)
            {
                update (params, wavetables, f0, unison, detune);
                firstUpdate = false;
                counter = interval;
            }

            const int n = juce::jmin (numSamples - done, counter);
            if (std::abs (stretch) < 0.001f)
                renderTables (left + done, right + done, n, f0, level, unison, detune, pan);
            else
                renderBank (left + done, right + done, n, level, pan);

            counter -= n;
            done += n;
        }
    }

    void SpectralOscillator::renderTables (float* left, float* right, int n, double f0, float level,
                                           int unison, float detune, float pan)
    {
        unison = juce::jlimit (1, maxUnison, unison);
        const float g = level / std::sqrt ((float) unison);
        const float xfStep = 1.0f / (float) interval;

        for (int u = 0; u < unison; ++u)
        {
            const float spread = unisonSpread (u, unison);
            const double inc = 0.5 * f0 * detuneRatio (spread, detune) / sampleRate;
            if (! (inc > 0.0 && inc < 0.25))
                continue;

            const float pp = juce::jlimit (-1.0f, 1.0f, pan + spread * (unison > 1 ? width : 0.0f));
            const float angle = (pp + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            const float gl = std::cos (angle) * g, gr = std::sin (angle) * g;

            double ph = phase[(size_t) u];

            if (xfade >= 1.0f)   // fast path: crossfade finished, read one table
            {
                for (int i = 0; i < n; ++i)
                {
                    const double idx = ph * tableSize;
                    const int i0 = (int) idx;
                    const float frac = (float) (idx - (double) i0);
                    const float s = cur[i0] + (cur[i0 + 1] - cur[i0]) * frac;
                    left[i] += s * gl;
                    right[i] += s * gr;
                    ph += inc;
                    if (ph >= 1.0) ph -= 1.0;
                }
                phase[(size_t) u] = ph;
                continue;
            }

            float xf = xfade;
            for (int i = 0; i < n; ++i)
            {
                const double idx = ph * tableSize;
                const int i0 = (int) idx;
                const float frac = (float) (idx - (double) i0);
                const float a = prev[i0] + (prev[i0 + 1] - prev[i0]) * frac;
                const float b = cur[i0] + (cur[i0 + 1] - cur[i0]) * frac;
                const float s = a + (b - a) * xf;
                left[i] += s * gl;
                right[i] += s * gr;

                xf = juce::jmin (1.0f, xf + xfStep);
                ph += inc;
                if (ph >= 1.0) ph -= 1.0;
            }
            phase[(size_t) u] = ph;
        }
        xfade = juce::jmin (1.0f, xfade + xfStep * (float) n);
    }

    void SpectralOscillator::renderBank (float* left, float* right, int n, float level, float pan)
    {
        for (int u = 0; u < bankUnison; ++u)
        {
            const float spread = unisonSpread (u, bankUnison);
            const float pp = juce::jlimit (-1.0f, 1.0f, pan + spread * (bankUnison > 1 ? width : 0.0f));
            const float angle = (pp + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            const float gl = std::cos (angle) * level, gr = std::sin (angle) * level;

            auto& l = lanes[(size_t) u];
            const int count = bankCount[(size_t) u];
            float* re = l.re.data();
            float* im = l.im.data();
            float* amp = l.amp.data();
            const float* wr = l.wr.data();
            const float* wi = l.wi.data();
            const float* step = l.step.data();

            for (int i = 0; i < n; ++i)
            {
                float s = 0.0f;
                for (int k = 0; k < count; ++k)   // vectorised (see CMakeLists: /fp:fast for this file)
                {
                    const float r = re[k] * wr[k] - im[k] * wi[k];
                    const float m = re[k] * wi[k] + im[k] * wr[k];
                    re[k] = r;
                    im[k] = m;
                    amp[k] = juce::jmax (0.0f, amp[k] + step[k]);
                    s += amp[k] * m;
                }
                left[i] += s * gl;
                right[i] += s * gr;
            }
        }
    }
}
