#include "PluginProcessor.h"
#include "PluginEditor.h"

LumenProcessor::LumenProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LumenState", lumen::param::createLayout()),
      voiceParams (apvts)
{
    constexpr int numVoices = 16;
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new lumen::Voice (voiceParams, wavetables, modDisplay, i));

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

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isControllerOfType (1))
            modDisplay.modWheel.store ((float) msg.getControllerValue() / 127.0f);
    }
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
