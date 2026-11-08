#include "PluginProcessor.h"
#include "PluginEditor.h"

LumenProcessor::LumenProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LumenState", lumen::param::createLayout()),
      voiceParams (apvts),
      fx (apvts)
{
    constexpr int numVoices = 16;
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new lumen::Voice (voiceParams, wavetables, modDisplay, i));

    synth.addSound (new lumen::Sound());

    using namespace lumen::param;
    arpParams = { apvts.getRawParameterValue (arp ("on")), apvts.getRawParameterValue (arp ("mode")),
                  apvts.getRawParameterValue (arp ("rate")), apvts.getRawParameterValue (arp ("octaves")),
                  apvts.getRawParameterValue (arp ("gate")) };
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

    fx.prepare (sampleRate, samplesPerBlock);
    arpeggiator.prepare (sampleRate);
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
    const int numSamples = buffer.getNumSamples();

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isControllerOfType (1))
            modDisplay.modWheel.store ((float) msg.getControllerValue() / 127.0f);
    }

    double bpm = 120.0;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
            if (auto hostBpm = pos->getBpm())
                bpm = *hostBpm;

    lumen::Arpeggiator::Settings arp;
    arp.on        = arpParams.on->load() > 0.5f;
    arp.mode      = (int) arpParams.mode->load();
    arp.stepBeats = lumen::param::arpRateBeats ((int) arpParams.rate->load());
    arp.octaves   = (int) arpParams.octaves->load();
    arp.gate      = arpParams.gate->load();
    arpeggiator.process (midi, numSamples, bpm, arp);

    synth.renderNextBlock (buffer, midi, 0, numSamples);

    if (buffer.getNumChannels() >= 2)
        fx.process (buffer, bpm);

    masterGain.setGainDecibels (apvts.getRawParameterValue (lumen::param::masterGain)->load());
    juce::dsp::AudioBlock<float> block (buffer);
    masterGain.process (juce::dsp::ProcessContextReplacing<float> (block));
}

juce::AudioProcessorEditor* LumenProcessor::createEditor()
{
    return new LumenEditor (*this);
}

// ---- Programs -------------------------------------------------------------------
int LumenProcessor::getNumPrograms()
{
    return juce::jmax (1, presets.getNumFactoryPresets());
}

void LumenProcessor::setCurrentProgram (int index)
{
    if (juce::isPositiveAndBelow (index, presets.getNumFactoryPresets()) && index != currentProgram)
    {
        currentProgram = index;
        presets.loadFactory (index);
    }
}

const juce::String LumenProcessor::getProgramName (int index)
{
    return presets.getFactoryName (index);
}

// ---- State ------------------------------------------------------------------------
std::unique_ptr<juce::XmlElement> LumenProcessor::createStateXml()
{
    return apvts.copyState().createXml();
}

void LumenProcessor::applyStateXml (const juce::XmlElement& xml)
{
    if (xml.hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (xml));
}

void LumenProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = createStateXml())
        copyXmlToBinary (*xml, destData);
}

void LumenProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        applyStateXml (*xml);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LumenProcessor();
}
