#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Theme.h"
#include "ui/ModMatrix.h"
#include "ui/ParamSection.h"
#include "ui/Displays.h"
#include "ui/DragChip.h"
#include "ui/MatrixView.h"
#include "dsp/Spectral.h"

// M2 editor (layout from research/03-synth-design.md):
//   header with Main / Mod Matrix tabs
//   oscillator strips (left) + hero wavetable display (right)
//   filters + global
//   envelopes + LFOs, each with its own live display and drag chips
//   on-screen keyboard
class LumenEditor final : public juce::AudioProcessorEditor,
                          public juce::DragAndDropContainer,
                          private juce::Timer
{
public:
    explicit LumenEditor (LumenProcessor&);
    ~LumenEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateEnabledStates();
    void showPage (bool matrix);
    void selectOsc (int index);
    lumen::ParamSection& addSection (std::unique_ptr<lumen::ParamSection>);
    lumen::DragChip& addChip (lumen::ParamSection& section, int source, const juce::String& text);

    LumenProcessor& processor;
    lumen::theme::LookAndFeel lnf;
    lumen::ModMatrix matrix;
    juce::TooltipWindow tooltips { this, 700 };

    juce::TextButton mainTab { "MAIN" }, matrixTab { "MOD MATRIX" };
    juce::Component mainPage;

    // Displays and chips are declared before the sections that show them.
    std::unique_ptr<lumen::HeroDisplay> hero;
    std::vector<std::unique_ptr<lumen::EnvDisplay>> envDisplays;
    std::vector<std::unique_ptr<lumen::LfoDisplay>> lfoDisplays;
    std::vector<std::unique_ptr<lumen::DragChip>> chips;
    std::unique_ptr<lumen::MatrixView> matrixView;

    std::vector<std::unique_ptr<lumen::ParamSection>> sections;
    std::vector<lumen::ParamSection*> oscRow, filterRow, modRow, spectralStrips;

    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumenEditor)
};
