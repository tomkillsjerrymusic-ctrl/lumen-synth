#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace lumen
{
    // Global effects after the voices, in fixed order:
    // Distortion -> EQ -> Chorus -> Phaser -> Delay -> Reverb -> Compressor.
    // Every unit is bypassed (no CPU) when switched off.
    class FxChain
    {
    public:
        explicit FxChain (juce::AudioProcessorValueTreeState& state);

        void prepare (double sampleRate, int maxBlockSize);
        void reset();
        void process (juce::AudioBuffer<float>& buffer, double bpm);

    private:
        using P = std::atomic<float>*;
        struct { P on, type, drive, mix; } dist;
        struct { P on, low, mid, midFreq, high; } eq;
        struct { P on, rate, depth, mix; } chorusP;
        struct { P on, rate, depth, feedback, mix; } phaserP;
        struct { P on, time, feedback, mix, pingpong; } delayP;
        struct { P on, size, damping, width, mix; } reverbP;
        struct { P on, threshold, ratio, makeup; } comp;

        void processDistortion (juce::AudioBuffer<float>&);
        void processEq (juce::dsp::ProcessContextReplacing<float>&);
        void processDelay (juce::AudioBuffer<float>&, double bpm);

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
        bool delayWasOn = false, reverbWasOn = false;
    };
}
