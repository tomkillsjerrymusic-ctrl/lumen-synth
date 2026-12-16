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
    //    the previous table: cheap, alias-free.
    //  - stretched (inharmonic): rendered with sine oscillators. The budget of
    //    96 partials is shared between the unison voices, so cost stays fixed.
    class SpectralOscillator
    {
    public:
        static constexpr int updateInterval = 128;      // when parameters move
        static constexpr int glideInterval = 512;       // when only the blur glide moves
        static constexpr float paramTolerance = 0.002f; // smaller changes are inaudible
        static constexpr int maxUnison = 8;
        static constexpr int maxBankPartials = 96;

        SpectralOscillator();

        void prepare (double sampleRate);
        void noteOn (juce::Random& rng, int unison);

        void render (float* left, float* right, int numSamples,
                     const spectral::Params& params, const WavetableBank& bank,
                     double f0, float level, int unison, float detune, float pan, float unisonWidth = 0.7f);

    private:
        void update (const spectral::Params&, const WavetableBank&, double f0, int unison, float detune);
        void updateBank (double f0, int unison, float detune);
        void bake (double f0);
        void renderTables (float* left, float* right, int n, double f0, float level, int unison, float detune, float pan);
        void renderBank (float* left, float* right, int n, float level, float pan);

        static float unisonSpread (int u, int unison) { return unison > 1 ? 2.0f * (float) u / (float) (unison - 1) - 1.0f : 0.0f; }

        double sampleRate = 44100.0;
        float width = 0.7f;   // unison stereo width
        spectral::Bins target {}, current {};
        float gain = 1.0f;
        bool firstUpdate = true;
        int counter = 0;
        int interval = updateInterval;   // length of the current update period
        float stretch = 0.0f;

        // Skip work when nothing changed (the common case for unmodulated patches).
        spectral::Params lastParams;
        double lastF0 = 0.0;
        int lastMaxBin = -1, lastUnison = -1;
        float lastDetune = -1.0f;
        bool settled = false;

        // Baked tables (prev -> cur crossfade)
        std::vector<float> tableA, tableB;
        float* prev = nullptr;
        float* cur = nullptr;
        float xfade = 1.0f;
        std::array<double, maxUnison> phase {};
        juce::dsp::FFT fft { 10 };   // 1024
        std::vector<float> fftBuffer;

        // Sine banks for stretched spectra, one per unison voice
        struct Partial { int bin = -1; double re = 0.0, im = -1.0, wr = 1.0, wi = 0.0; float amp = 0.0f, step = 0.0f; };
        using Bank = std::array<Partial, maxBankPartials>;
        std::array<Bank, maxUnison> banks;
        std::array<int, maxUnison> bankCount {};
        int bankUnison = 1;

        // Render copy of each bank as single-precision lanes (one array per
        // field) so the inner loop vectorises. Synced at every update.
        struct Lanes { alignas (32) std::array<float, maxBankPartials> re, im, wr, wi, amp, step; };
        std::array<Lanes, maxUnison> lanes;
        void syncLanesToBanks();
        void syncBanksToLanes();
    };
}
