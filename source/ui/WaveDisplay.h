#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "dsp/Wavetable.h"

namespace lumen
{
    // Pseudo-3D view of one oscillator's wavetable: faint frames stacked in
    // depth, the frame at the current position drawn bright. Repaints only
    // when table, position or on/off changes (cheap "eye candy that informs").
    class WaveDisplay final : public juce::Component, private juce::Timer
    {
    public:
        WaveDisplay (juce::AudioProcessorValueTreeState& state, const WavetableBank& bank,
                     int oscIndex, juce::Colour colour);

        void paint (juce::Graphics&) override;

    private:
        void timerCallback() override;
        juce::Path framePath (const Wavetable&, float position, juce::Rectangle<float> area) const;

        const WavetableBank& bank;
        juce::Colour colour;
        std::atomic<float>* on;
        std::atomic<float>* table;
        std::atomic<float>* pos;
        float lastOn = -1.0f, lastTable = -1.0f, lastPos = -1.0f;
    };
}
