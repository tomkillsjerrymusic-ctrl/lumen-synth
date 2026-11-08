#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "Parameters.h"
#include "PresetManager.h"
#include "dsp/Wavetable.h"
#include "dsp/Voice.h"
#include "dsp/ModDisplay.h"
#include "dsp/FxChain.h"
#include "dsp/Arpeggiator.h"

class LumenProcessor final : public juce::AudioProcessor
{
public:
    LumenProcessor();
    ~LumenProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }   // delay + reverb tails

    // Host "programs" = factory presets
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    std::unique_ptr<juce::XmlElement> createStateXml();
    void applyStateXml (const juce::XmlElement&);
    void clearResynth() {}   // resynthesis data arrives in M4

    const lumen::WavetableBank& getWavetables() const noexcept { return wavetables; }
    const lumen::ModDisplay& getModDisplay() const noexcept    { return modDisplay; }
    lumen::PresetManager& getPresets() noexcept                 { return presets; }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;   // on-screen keyboard
    int lastEditorPage = 0;                  // UI only: reopen on the same page

private:
    // Declaration order matters: apvts -> wavetables -> voiceParams -> synth.
    lumen::WavetableBank wavetables;
    lumen::VoiceParams voiceParams;
    lumen::ModDisplay modDisplay;
    juce::Synthesiser synth;
    lumen::FxChain fx;
    lumen::Arpeggiator arpeggiator;
    juce::dsp::Gain<float> masterGain;
    lumen::PresetManager presets { *this };
    int currentProgram = 0;

    struct { std::atomic<float> *on, *mode, *rate, *octaves, *gate; } arpParams;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumenProcessor)
};
