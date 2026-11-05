#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/ParamSection.h"
#include "ui/WaveDisplay.h"

// M1 editor: oscillator row (with live wavetable views), filter row,
// envelope/LFO row and an on-screen keyboard. Drag-and-drop modulation,
// mod rings and the large hero display arrive in M2.
class LumenEditor final : public juce::AudioProcessorEditor
{
public:
    explicit LumenEditor (LumenProcessor&);
    ~LumenEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    lumen::ParamSection& addSection (std::unique_ptr<lumen::ParamSection>);

    LumenProcessor& processor;
    juce::LookAndFeel_V4 lnf;

    std::vector<std::unique_ptr<lumen::ParamSection>> sections;
    std::vector<std::unique_ptr<lumen::WaveDisplay>> waveDisplays;

    // Non-owning views into `sections`, by row.
    std::vector<lumen::ParamSection*> oscRow, filterRow, modRow;

    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumenEditor)
};
