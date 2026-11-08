#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Theme.h"
#include "ui/ModMatrix.h"
#include "ui/ParamSection.h"
#include "ui/Displays.h"
#include "ui/DragChip.h"
#include "ui/MatrixView.h"
#include "ui/PresetBar.h"
#include "ui/EasyPage.h"
#include "dsp/Spectral.h"

// Editor (layout from research/03-synth-design.md):
//   header: logo, preset bar, page tabs (Easy / Main / FX / Mod Matrix), macro chips
//   Easy:   hero display + 8 macros
//   Main:   oscillators + hero + spectral strip, filters + global, envelopes + LFOs
//   FX:     effects rack + arpeggiator
//   Matrix: all 16 modulation slots
//   on-screen keyboard at the bottom of every page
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
    enum Page { easy, main, effects, matrixPage, numPages };

    void timerCallback() override;
    void updateEnabledStates();
    void showPage (int page);
    void selectOsc (int index);
    void loadSample (int osc, const juce::File& file);
    lumen::ParamSection& addSection (juce::Component& page, std::unique_ptr<lumen::ParamSection>);
    lumen::DragChip& addChip (lumen::ParamSection& section, int source, const juce::String& text);
    void layoutMainPage();
    void layoutFxPage();

    LumenProcessor& processor;
    lumen::theme::LookAndFeel lnf;
    lumen::ModMatrix matrix;
    juce::TooltipWindow tooltips { this, 700 };

    lumen::PresetBar presetBar;
    std::array<juce::TextButton, numPages> tabs;
    juce::Component mainPage, fxPage;

    // Displays and chips are declared before the sections that show them.
    std::unique_ptr<lumen::HeroDisplay> hero;
    std::vector<std::unique_ptr<lumen::EnvDisplay>> envDisplays;
    std::vector<std::unique_ptr<lumen::LfoDisplay>> lfoDisplays;
    std::vector<std::unique_ptr<lumen::DragChip>> chips;
    std::vector<std::unique_ptr<lumen::DragChip>> macroChips;
    std::unique_ptr<lumen::MatrixView> matrixView;
    std::unique_ptr<lumen::EasyPage> easyPage;

    std::vector<std::unique_ptr<lumen::ParamSection>> sections;
    std::vector<lumen::ParamSection*> oscRow, filterRow, modRow, spectralStrips, fxSections;

    juce::MidiKeyboardComponent keyboard;
    int currentPage = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumenEditor)
};
