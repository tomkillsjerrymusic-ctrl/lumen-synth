#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace lumen
{
    // A titled panel that builds the right control for each parameter
    // (knob for numbers, combo box for choices, toggle for on/off) and lays
    // them out on a grid. An optional display component sits above the grid.
    class ParamSection final : public juce::Component
    {
    public:
        ParamSection (const juce::String& title, juce::Colour colour,
                      juce::AudioProcessorValueTreeState& state,
                      const juce::StringArray& paramIds,
                      int columns, const juce::String& namePrefixToStrip);
        ~ParamSection() override;

        void setDisplay (juce::Component* display, int heightPx);

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Control
        {
            std::unique_ptr<juce::Component> component;
            juce::Label label;
            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   sliderAttachment;
            std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
            std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>   buttonAttachment;
            bool isKnob = false;
            int span = 1;   // grid columns used (combo boxes take 2)
        };

        juce::String title;
        juce::Colour colour;
        int columns;
        juce::Component* display = nullptr;
        int displayHeight = 0;
        std::vector<std::unique_ptr<Control>> controls;
    };
}
