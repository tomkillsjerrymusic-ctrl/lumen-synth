#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace lumen
{
    struct Sound final : juce::SynthesiserSound
    {
        bool appliesToNote (int) override    { return true; }
        bool appliesToChannel (int) override { return true; }
    };

    // M0 placeholder voice: band-limited saw (PolyBLEP) -> lowpass -> ADSR.
    // Replaced by the wavetable/spectral oscillators in M1/M3.
    class Voice final : public juce::SynthesiserVoice
    {
    public:
        explicit Voice (juce::AudioProcessorValueTreeState& state);

        void prepare (double sampleRate, int maxBlockSize);

        bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<Sound*> (s) != nullptr; }
        void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
        void stopNote (float velocity, bool allowTailOff) override;
        void pitchWheelMoved (int) override {}
        void controllerMoved (int, int) override {}
        void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;

    private:
        float nextSawSample();
        void updateParams();

        juce::AudioProcessorValueTreeState& apvts;
        std::atomic<float>* attack;
        std::atomic<float>* decay;
        std::atomic<float>* sustain;
        std::atomic<float>* release;
        std::atomic<float>* cutoff;

        juce::ADSR adsr;
        juce::dsp::StateVariableTPTFilter<float> filter;
        juce::AudioBuffer<float> scratch;

        double sampleRate = 44100.0;
        double phase = 0.0, phaseInc = 0.0;
        float level = 0.0f;
    };
}
