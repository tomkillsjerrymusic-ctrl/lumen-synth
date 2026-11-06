#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "ModMatrix.h"

namespace lumen
{
    // Horizontal bar for a -1..1 amount that fills outward from a centre line.
    class BipolarBar final : public juce::Slider
    {
    public:
        BipolarBar() : juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox) {}
        void paint (juce::Graphics&) override;
        juce::Colour fill { juce::Colours::grey };
    };

    // Full list view of the 16 modulation slots: source, target, amount, clear.
    class MatrixView final : public juce::Component
    {
    public:
        MatrixView (juce::AudioProcessorValueTreeState& state, ModMatrix& matrix);
        ~MatrixView() override;

        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Row
        {
            juce::ComboBox source, target;
            BipolarBar amount;
            juce::TextButton clear { "x" };
            std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> srcAtt, tgtAtt;
            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amtAtt;
            int lastSource = -1;
        };

        ModMatrix& matrix;
        std::vector<std::unique_ptr<Row>> rows;
    };
}
