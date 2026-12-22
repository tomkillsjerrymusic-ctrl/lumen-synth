#pragma once

#include "Widgets.h"

// The FX page: one card per effect. Each card has its own colour, a power
// button, a live display of what the effect does, and its controls.
namespace lumen
{
    enum class FxKind { Distortion, Eq, Chorus, Phaser, Delay, Reverb, Compressor, Arp, Convolution, Looper };

    // Picture of one effect, computed from its parameters with the same
    // formulas as the audio code. Moving effects animate while switched on.
    class FxDisplay final : public juce::Component
    {
    public:
        FxDisplay (juce::AudioProcessorValueTreeState&, const ModDisplay&, FxKind, juce::Colour,
                   const juce::String& onId, const juce::StringArray& paramIds);

        void refresh (float dtSeconds);   // UI timer
        void paint (juce::Graphics&) override;

    private:
        float v (int i) const noexcept { return values[(size_t) i]; }
        bool animates() const noexcept;

        void paintDistortion (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;
        void paintEq         (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;
        void paintChorus     (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;
        void paintPhaser     (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;
        void paintDelay      (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;
        void paintReverb     (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;
        void paintCompressor (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;
        void paintArp        (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;
        void paintConvolution (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;
        void paintLooper     (juce::Graphics&, juce::Rectangle<float>, juce::Colour) const;

        const FxKind kind;
        const juce::Colour colour;
        std::atomic<float>* on;
        std::vector<std::atomic<float>*> params;
        std::vector<float> values;
        bool isOn = false, first = true;
        double time = 0.0;   // seconds the effect has been on while visible
        double beat = 0.0;   // the same in beats at the host tempo (delay taps, arp steps)
        const ModDisplay& live;
    };

    class FxCard final : public juce::Component
    {
    public:
        struct Control
        {
            enum Type { Knob, Choice, Toggle };
            juce::String id, label;
            Type type = Knob;
        };

        // The order of `controls` is the order FxDisplay reads its values in.
        struct Spec
        {
            FxKind kind;
            juce::String title, tagline;
            juce::Colour colour;
            juce::String onId;
            std::vector<Control> controls;

            // Optional small button in the card's header ("LOAD IR", "CLEAR").
            juce::String buttonText, buttonTooltip;
            std::function<void()> onButton;
        };

        FxCard (const UiContext&, const Spec&);

        void refresh (float dtSeconds);   // UI timer
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        const Spec spec;
        std::atomic<float>* on;
        int lastOn = -1;

        PowerButton power;
        FxDisplay display;
        std::vector<std::unique_ptr<KnobCell>> knobs;
        std::vector<std::unique_ptr<ChoiceBox>> choices;
        std::vector<std::unique_ptr<TextToggle>> toggles;
        std::unique_ptr<juce::TextButton> headerButton;
    };

    // Things the cards' buttons do that need the processor.
    struct FxActions
    {
        std::function<void()> loadImpulseResponse, clearLoop;
    };

    // The ten cards: effects in signal order, then looper and arpeggiator.
    std::vector<std::unique_ptr<FxCard>> makeFxCards (const UiContext&, const FxActions&);
}
