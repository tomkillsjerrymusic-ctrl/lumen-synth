#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace lumen
{
    // Global effects after the voices, in fixed order:
    // Distortion -> EQ -> Chorus -> Phaser -> Delay -> Reverb -> Convolution -> Compressor.
    // Every unit is bypassed (no CPU) when switched off.
    class FxChain
    {
    public:
        explicit FxChain (juce::AudioProcessorValueTreeState& state);

        void prepare (double sampleRate, int maxBlockSize);
        void reset();
        void process (juce::AudioBuffer<float>& buffer, double bpm);

        // ---- Convolution reverb: impulse responses (never the audio thread) ---------
        // Loads the impulse response for the selected Space if it changed.
        // Called regularly from the message thread and once from prepare().
        void serviceConvolution();
        void setUserIr (juce::AudioBuffer<float> ir, double irSampleRate);   // empty buffer = none
        bool hasUserIr() const;

    private:
        using P = std::atomic<float>*;
        struct { P on, type, drive, mix; } dist;
        struct { P on, low, mid, midFreq, high; } eq;
        struct { P on, rate, depth, mix; } chorusP;
        struct { P on, rate, depth, feedback, mix; } phaserP;
        struct { P on, time, feedback, mix, pingpong; } delayP;
        struct { P on, size, damping, width, mix; } reverbP;
        struct { P on, threshold, ratio, makeup; } comp;
        struct { P on, space, predelay, tone, mix; } convP;

        void processDistortion (juce::AudioBuffer<float>&);
        void processEq (juce::dsp::ProcessContextReplacing<float>&);
        void processDelay (juce::AudioBuffer<float>&, double bpm);
        void processConvolution (juce::AudioBuffer<float>&);

        double sampleRate = 44100.0;

        using EqFilter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
        EqFilter eqLow, eqMid, eqHigh;
        std::array<float, 4> lastEq { -999.0f, -999.0f, -999.0f, -999.0f };

        juce::dsp::Chorus<float> chorus;
        juce::dsp::Phaser<float> phaser;
        juce::dsp::Reverb reverb;
        juce::dsp::Compressor<float> compressor;

        juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine { 1 };
        juce::SmoothedValue<float> delaySamples;
        std::array<float, 2> feedbackLowpass {};
        bool delayWasOn = false, reverbWasOn = false, convWasOn = false;

        // Partitioned convolution with a short first block: no added latency,
        // and long impulse responses stay affordable.
        juce::dsp::Convolution convolution { juce::dsp::Convolution::NonUniform { 512 } };
        juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> convPredelay { 1 };
        juce::AudioBuffer<float> convWet;
        std::array<float, 2> convLowpass {};

        mutable juce::CriticalSection irLock;   // guards the three members below (never taken on the audio thread)
        juce::AudioBuffer<float> userIr;
        double userIrRate = 0.0;
        int loadedSpace = -1;
    };
}
