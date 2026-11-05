#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/Voice.h"

namespace lumen::param
{
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout layout;

        auto timeRange = NormalisableRange<float> (0.001f, 10.0f, 0.0f, 0.3f);

        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { masterGain, version }, "Master",
                                                           NormalisableRange<float> (-60.0f, 6.0f, 0.1f), -6.0f,
                                                           AudioParameterFloatAttributes().withLabel ("dB")));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { attack,  version }, "Attack",  timeRange, 0.005f,
                                                           AudioParameterFloatAttributes().withLabel ("s")));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { decay,   version }, "Decay",   timeRange, 0.3f,
                                                           AudioParameterFloatAttributes().withLabel ("s")));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { sustain, version }, "Sustain",
                                                           NormalisableRange<float> (0.0f, 1.0f), 0.7f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { release, version }, "Release", timeRange, 0.3f,
                                                           AudioParameterFloatAttributes().withLabel ("s")));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { cutoff,  version }, "Cutoff",
                                                           NormalisableRange<float> (20.0f, 20000.0f, 0.0f, 0.25f), 8000.0f,
                                                           AudioParameterFloatAttributes().withLabel ("Hz")));
        return layout;
    }
}

LumenProcessor::LumenProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LumenState", lumen::param::createLayout())
{
    constexpr int numVoices = 16;
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new lumen::Voice (apvts));

    synth.addSound (new lumen::Sound());
}

void LumenProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* v = dynamic_cast<lumen::Voice*> (synth.getVoice (i)))
            v->prepare (sampleRate, samplesPerBlock);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock,
                                  (juce::uint32) getTotalNumOutputChannels() };
    masterGain.prepare (spec);
    masterGain.setRampDurationSeconds (0.02);
}

bool LumenProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void LumenProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);
    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());

    masterGain.setGainDecibels (apvts.getRawParameterValue (lumen::param::masterGain)->load());
    juce::dsp::AudioBlock<float> block (buffer);
    masterGain.process (juce::dsp::ProcessContextReplacing<float> (block));
}

juce::AudioProcessorEditor* LumenProcessor::createEditor()
{
    return new LumenEditor (*this);
}

void LumenProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void LumenProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LumenProcessor();
}
