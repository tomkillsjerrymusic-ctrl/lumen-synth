#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "Parameters.h"
#include "ModDisplay.h"
#include "Wavetable.h"
#include "WavetableOscillator.h"
#include "SpectralOscillator.h"

namespace lumen
{
    // Cached parameter pointers, shared by all voices (read-only, lock-free).
    struct VoiceParams
    {
        using P = std::atomic<float>*;
        struct Osc  { P on, table, oct, semi, unison, mode, spectral, harmonics, even, specFilter, harmonize, speed, playback, width; };
        struct Flt  { P on, type, key; };
        struct Env  { P attack, decay, sustain, release; };
        struct Lfo  { P shape, sync, division; };
        struct Slot { P src, tgt, amt; };

        std::array<Osc, param::numOscs> osc;
        std::array<Flt, param::numFilters> flt;
        std::array<Env, param::numEnvs> env;
        std::array<Lfo, param::numLfos> lfo;
        std::array<Slot, param::numModSlots> slots;

        // Modulatable parameters, indexed by param::tgt.
        std::array<P, param::tgt::count> targetRaw;
        std::array<juce::RangedAudioParameter*, param::tgt::count> targetParam;

        std::array<P, param::numMacros> macros;
        P routing, bendRange, voiceMode, glide;

        // Shared performance state. bpm is written by the processor each block;
        // lastNote is only touched on the audio thread (glide start pitch).
        std::atomic<float> bpm { 120.0f };
        mutable float lastNote = -1.0f;

        // Resynthesis data per oscillator, owned by the processor (lock-free reads).
        const std::array<std::atomic<const ResynthData*>, param::numOscs>* resynth = nullptr;

        VoiceParams (juce::AudioProcessorValueTreeState& state,
                     const std::array<std::atomic<const ResynthData*>, param::numOscs>& resynthSlots);
    };

    struct Sound final : juce::SynthesiserSound
    {
        bool appliesToNote (int) override    { return true; }
        bool appliesToChannel (int) override { return true; }
    };

    // Voice: 3 wavetable oscillators -> 2 filters (serial/parallel) -> amp envelope.
    // Sources and the mod matrix are evaluated every 32 samples.
    class Voice final : public juce::SynthesiserVoice
    {
    public:
        Voice (const VoiceParams& params, const WavetableBank& bank, ModDisplay& display, int id);

        void prepare (double sampleRate, int maxBlockSize);

        bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<Sound*> (s) != nullptr; }
        void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
        void stopNote (float velocity, bool allowTailOff) override;
        void pitchWheelMoved (int newValue) override;
        void controllerMoved (int, int) override {}
        void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;

        // Mono / legato: move a sounding voice to a new note (with glide).
        // retrigger restarts the envelopes from their current level (no click).
        void glideTo (int midiNote, float newVelocity, bool retrigger);

    private:
        static constexpr int chunkSize = 32;

        struct LfoState { double phase = 0.0; float held = 0.0f; };

        float modulated (int target) const noexcept;
        float lfoValue (int index, int numSamples);
        void updateEnvelopes();
        void evaluateModulation (int numSamples);
        void processFilter (int index, juce::dsp::AudioBlock<float>& block, float cutoffHz);
        void renderChunk (float* left, float* right, int numSamples);
        void finishNote();

        const VoiceParams& p;
        const WavetableBank& bank;
        ModDisplay& display;
        const int id;

        std::array<WavetableOscillator, param::numOscs> oscs;
        std::array<SpectralOscillator, param::numOscs> spectralOscs;
        std::array<juce::dsp::StateVariableTPTFilter<float>, param::numFilters> svf;
        std::array<juce::dsp::LadderFilter<float>, param::numFilters> ladder;
        std::array<LfoState, param::numLfos> lfoState;
        std::array<float, param::tgt::count> offsets {};
        std::array<float, param::numModSources> sources {};
        juce::ADSR ampEnv, fltEnv, modEnv;
        juce::Random rng;

        double sampleRate = 44100.0;
        int note = 60;
        float pitchNote = 60.0f;       // current (gliding) pitch in MIDI note units
        float velocity = 1.0f;
        float bendSemis = 0.0f;
        juce::int64 noteSamples = 0;   // time since note-on (resynthesis playhead)
    };

    // Synthesiser with Poly / Mono / Legato voice modes.
    //  Mono:   one voice; every new key retriggers the envelopes and glides.
    //  Legato: one voice; overlapping keys glide without retriggering.
    // Releasing a key falls back to the most recent key still held.
    class Synth final : public juce::Synthesiser
    {
    public:
        explicit Synth (const VoiceParams& params) : p (params) { held.reserve (128); }

        void noteOn (int midiChannel, int midiNoteNumber, float velocity) override;
        void noteOff (int midiChannel, int midiNoteNumber, float velocity, bool allowTailOff) override;
        void allNotesOff (int midiChannel, bool allowTailOff) override;

        int countActiveVoices() const;

    private:
        Voice* monoVoice() const;
        param::VoiceMode syncMode();

        const VoiceParams& p;
        std::vector<int> held;      // keys down in mono modes, most recent last
        int baseNote = -1;          // the note the mono voice was started with
        int baseChannel = 1;
        param::VoiceMode lastMode = param::VoiceMode::Poly;
    };
}
