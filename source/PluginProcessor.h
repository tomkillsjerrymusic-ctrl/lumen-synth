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
#include "dsp/Resynth.h"
#include "dsp/Looper.h"

class LumenProcessor final : public juce::AudioProcessor,
                             private juce::Timer
{
public:
    LumenProcessor();
    ~LumenProcessor() override { stopTimer(); }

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
    // ---- Resynthesis samples (message thread) --------------------------------------
    bool loadResynthFile (int osc, const juce::File& file, juce::String& error);
    void setResynth (int osc, std::shared_ptr<const lumen::ResynthData> data);
    std::shared_ptr<const lumen::ResynthData> getResynth (int osc) const;
    void clearResynth();

    // ---- Convolution reverb: your own impulse response (message thread) ----------
    bool loadConvolutionFile (const juce::File& file, juce::String& error);
    juce::String getConvolutionFileName() const { return juce::File (convolutionFile).getFileNameWithoutExtension(); }

    void clearLoop() noexcept { looper.requestClear(); }

    const lumen::WavetableBank& getWavetables() const noexcept { return *wavetables; }
    const lumen::ModDisplay& getModDisplay() const noexcept    { return modDisplay; }
    lumen::PresetManager& getPresets() noexcept                 { return presets; }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;   // on-screen keyboard
    int lastEditorPage = 1;                  // UI only: reopen on the same page
    int lastModTab = 0;                      // UI only: selected modulator tab
    int lastEditorWidth = 0;                 // UI only: reopen at the same size (0 = default)

    // UI -> audio: on-screen wheels (14-bit bend / 0..127 mod wheel, -1 = nothing pending)
    std::atomic<int> uiPitchBend { -1 }, uiModWheel { -1 };
    // audio -> UI: output peak since the UI last read it, and sounding voices
    std::atomic<float> meterPeakL { 0.0f }, meterPeakR { 0.0f };
    std::atomic<int> activeVoices { 0 };

private:
    // Declaration order matters: apvts -> wavetables -> resynth slots -> voiceParams -> synth.
    // One bank shared by every Lumen instance in the host (built once, read-only).
    juce::SharedResourcePointer<lumen::WavetableBank> wavetables;

    // The audio thread only reads these raw pointers. The shared_ptrs below keep
    // the data alive; replaced data is retired (kept a while) rather than freed,
    // so a voice can never see freed memory and the audio thread never frees.
    std::array<std::atomic<const lumen::ResynthData*>, lumen::param::numOscs> resynthSlots {};
    std::array<std::shared_ptr<const lumen::ResynthData>, lumen::param::numOscs> resynthCurrent;
    std::vector<std::shared_ptr<const lumen::ResynthData>> resynthRetired;

    lumen::VoiceParams voiceParams;
    lumen::ModDisplay modDisplay;
    lumen::Synth synth { voiceParams };
    lumen::FxChain fx;
    lumen::Looper looper;
    juce::String convolutionFile;   // full path of the loaded user impulse response, or empty
    void timerCallback() override { fx.serviceConvolution(); }
    struct { std::atomic<float> *on, *rec, *length, *level; } loopParams;
    lumen::Arpeggiator arpeggiator;
    juce::dsp::Gain<float> masterGain;
    lumen::PresetManager presets { *this };
    int currentProgram = 0;

    struct { std::atomic<float> *on, *mode, *rate, *octaves, *gate; } arpParams;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumenProcessor)
};
