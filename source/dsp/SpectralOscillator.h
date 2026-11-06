#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Spectral.h"

namespace lumen
{
    // Renders a spectral::Params spectrum for one oscillator slot of a voice.
    //
    // Every 128 samples the target spectrum is recomputed (so modulation,
    // blur and the filter are live), smoothed over time (Blur), then:
    //  - harmonic (no stretch): baked into a band-limited 1024-sample table at
    //    f0 / 2 with one inverse FFT and played with unison, crossfading from
    //    the previous table: cheap, alias-free, supports unison.
    //  - stretched (inharmonic): rendered with a bank of up to 96 sine
    //    oscillators (unison is not applied in this mode).
    class SpectralOscillator
    {
    public:
        static constexpr int updateInterval = 128;
        static constexpr int maxUnison = 8;
        static constexpr int maxBankPartials = 96;

        SpectralOscillator();

        void prepare (double sampleRate);
        void noteOn (juce::Random& rng, int unison);

        void render (float* left, float* right, int numSamples,
                     const spectral::Params& params, const WavetableBank& bank,
                     double f0, float level, int unison, float detune, float pan);

    private:
        void update (const spectral::Params&, const WavetableBank&, double f0);
        void bake (double f0);
        void renderTables (float* left, float* right, int n, double f0, float level, int unison, float detune, float pan);
        void renderBank (float* left, float* right, int n, float level, float pan);

        double sampleRate = 44100.0;
        spectral::Bins target {}, current {};
        float gain = 1.0f;
        bool firstUpdate = true;
        int counter = 0;
        float stretch = 0.0f;

        // Skip work when nothing changed (the common case for unmodulated patches).
        spectral::Params lastParams;
        double lastF0 = 0.0;
        int lastMaxBin = -1;
        bool settled = false;

        // Baked tables (prev -> cur crossfade)
        std::vector<float> tableA, tableB;
        float* prev = nullptr;
        float* cur = nullptr;
        float xfade = 1.0f;
        std::array<double, maxUnison> phase {};
        juce::dsp::FFT fft { 10 };   // 1024
        std::vector<float> fftBuffer;

        // Sine bank for stretched spectra
        struct Partial { double re = 0.0, im = -1.0, wr = 1.0, wi = 0.0; float amp = 0.0f, step = 0.0f; };
        std::array<Partial, spectral::numBins> partials;
        std::array<int, maxBankPartials> active {};
        int numActive = 0;
    };
}
