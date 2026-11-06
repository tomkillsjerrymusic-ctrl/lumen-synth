#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "dsp/Wavetable.h"
#include "dsp/ModDisplay.h"
#include "dsp/Spectral.h"

namespace lumen
{
    // Large pseudo-3D wavetable view of the selected oscillator. Follows the
    // live (modulated) position of the latest note. A/B/C tabs switch oscillator.
    class HeroDisplay final : public juce::Component
    {
    public:
        HeroDisplay (juce::AudioProcessorValueTreeState& state, const WavetableBank& bank, const ModDisplay& display);

        void setOsc (int index);
        int getOsc() const noexcept { return osc; }
        std::function<void (int)> onOscSelected;

        void refresh();
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        juce::Rectangle<float> tabBounds (int i) const;
        float liveValue (const char* name, int field) const;
        spectral::Params currentSpectralParams() const;
        void paintWave (juce::Graphics&, juce::Rectangle<float> inner, juce::Colour base, bool active);
        void paintSpectrum (juce::Graphics&, juce::Rectangle<float> inner, juce::Colour base, bool active);

        juce::AudioProcessorValueTreeState& state;
        const WavetableBank& bank;
        const ModDisplay& display;
        int osc = 0;
        float on = -1, table = -1, basePos = -1, livePos = -1;
        bool spectralView = false;
        spectral::Params lastSpectral;
    };

    // ADSR curve for one envelope.
    class EnvDisplay final : public juce::Component
    {
    public:
        EnvDisplay (juce::AudioProcessorValueTreeState& state, int envIndex, juce::Colour colour);
        void refresh();
        void paint (juce::Graphics&) override;

    private:
        std::array<std::atomic<float>*, 4> params;
        std::array<float, 4> last { -1, -1, -1, -1 };
        juce::Colour colour;
    };

    // One LFO cycle with a dot at the latest note's phase.
    class LfoDisplay final : public juce::Component
    {
    public:
        LfoDisplay (juce::AudioProcessorValueTreeState& state, const ModDisplay& display, int lfoIndex, juce::Colour colour);
        void refresh();
        void paint (juce::Graphics&) override;

    private:
        static float shapeValue (int shape, float phase);

        std::atomic<float>* shape;
        const ModDisplay& display;
        int index;
        juce::Colour colour;
        float lastShape = -1, lastPhase = -2;
    };
}
