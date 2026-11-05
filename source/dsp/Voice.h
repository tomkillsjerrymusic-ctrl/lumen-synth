#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "Parameters.h"
#include "Wavetable.h"
#include "WavetableOscillator.h"

namespace lumen
{
    // Cached raw parameter pointers, shared by all voices (read-only, lock-free).
    struct VoiceParams
    {
        using P = std::atomic<float>*;
        struct Osc { P on, table, pos, level, oct, semi, fine, unison, detune, pan; };
        struct Flt { P on, type, cutoff, res, drive, env, key; };
        struct Env { P attack, decay, sustain, release; };
        struct Lfo { P shape, rate, amount, dest; };

        std::array<Osc, param::numOscs> osc;
        std::array<Flt, param::numFilters> flt;
        std::array<Env, param::numEnvs> env;
        std::array<Lfo, param::numLfos> lfo;
        P routing, bendRange;

        explicit VoiceParams (juce::AudioProcessorValueTreeState& state);
    };

    struct Sound final : juce::SynthesiserSound
    {
        bool appliesToNote (int) override    { return true; }
        bool appliesToChannel (int) override { return true; }
    };

    // Voice: 3 wavetable oscillators -> 2 filters (serial/parallel) -> amp envelope.
    // Modulation (envelopes, LFOs) is evaluated every 32 samples.
    class Voice final : public juce::SynthesiserVoice
    {
    public:
        Voice (const VoiceParams& params, const WavetableBank& bank);

        void prepare (double sampleRate, int maxBlockSize);

        bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<Sound*> (s) != nullptr; }
        void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
        void stopNote (float velocity, bool allowTailOff) override;
        void pitchWheelMoved (int newValue) override;
        void controllerMoved (int, int) override {}
        void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;

    private:
        static constexpr int chunkSize = 32;

        struct LfoState { double phase = 0.0; float held = 0.0f; };

        void updateEnvelopes();
        float lfoValue (int index, int numSamples);
        void processFilter (int index, juce::dsp::AudioBlock<float>& block, float cutoffOctaves);
        void renderChunk (float* left, float* right, int numSamples);

        const VoiceParams& p;
        const WavetableBank& bank;

        std::array<WavetableOscillator, param::numOscs> oscs;
        std::array<juce::dsp::StateVariableTPTFilter<float>, param::numFilters> svf;
        std::array<juce::dsp::LadderFilter<float>, param::numFilters> ladder;
        std::array<LfoState, param::numLfos> lfoState;
        juce::ADSR ampEnv, fltEnv;
        juce::Random rng;

        double sampleRate = 44100.0;
        int note = 60;
        float velocity = 1.0f;
        float bendSemis = 0.0f;
        int pitchWheel = 8192;
    };
}
