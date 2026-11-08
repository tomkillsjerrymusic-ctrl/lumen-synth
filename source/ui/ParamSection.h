#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "ModKnob.h"

namespace lumen
{
    // A titled panel that builds the right control for each parameter
    // (mod-aware knob for numbers, combo box for choices, toggle for on/off)
    // and lays them out on a grid. Optional: a display above the grid and
    // small components (e.g. drag chips) in the header.
    class ParamSection final : public juce::Component
    {
    public:
        ParamSection (const juce::String& title, juce::Colour colour,
                      juce::AudioProcessorValueTreeState& state,
                      ModMatrix& matrix, const ModDisplay& display,
                      const juce::StringArray& paramIds,
                      int columns, const juce::String& namePrefixToStrip);
        ~ParamSection() override;

        void setDisplay (juce::Component* display, int heightPx);
        void addHeaderItem (juce::Component& item, int widthPx);

        void setSelected (bool shouldBeSelected);
        void setMaxKnobSize (int px) { maxKnobSize = px; resized(); }
        std::function<void()> onHeaderClicked;

        void refreshModulation();

        // Greys out a control (and its label) that has no effect in the current mode.
        void setParamEnabled (const juce::String& paramId, bool enabled);

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        struct Control
        {
            std::unique_ptr<juce::Component> component;
            juce::Label label;
            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   sliderAttachment;
            std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
            std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>   buttonAttachment;
            ModKnob* knob = nullptr;
            juce::String paramId;
            int span = 1;   // grid columns used (combo boxes take 2)
        };

        juce::String title;
        juce::Colour colour;
        int columns;
        bool selected = false;
        int maxKnobSize = 80;
        juce::Component* display = nullptr;
        int displayHeight = 0;
        std::vector<std::unique_ptr<Control>> controls;
        std::vector<std::pair<juce::Component*, int>> headerItems;
    };
}
