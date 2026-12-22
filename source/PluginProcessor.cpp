#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

LumenProcessor::LumenProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LumenState", lumen::param::createLayout()),
      voiceParams (apvts, resynthSlots),
      fx (apvts)
{
    constexpr int numVoices = 16;
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new lumen::Voice (voiceParams, *wavetables, modDisplay, i));

    synth.addSound (new lumen::Sound());

    using namespace lumen::param;
    arpParams = { apvts.getRawParameterValue (arp ("on")), apvts.getRawParameterValue (arp ("mode")),
                  apvts.getRawParameterValue (arp ("rate")), apvts.getRawParameterValue (arp ("octaves")),
                  apvts.getRawParameterValue (arp ("gate")) };
    loopParams = { apvts.getRawParameterValue (loop ("on")), apvts.getRawParameterValue (loop ("rec")),
                   apvts.getRawParameterValue (loop ("length")), apvts.getRawParameterValue (loop ("level")) };

    startTimerHz (10);   // swaps the convolution impulse response when Space changes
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
    looper.prepare (sampleRate);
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

    if (const int bend = uiPitchBend.exchange (-1); bend >= 0)
        midi.addEvent (juce::MidiMessage::pitchWheel (1, juce::jlimit (0, 16383, bend)), 0);
    if (const int wheel = uiModWheel.exchange (-1); wheel >= 0)
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, juce::jlimit (0, 127, wheel)), 0);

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

    voiceParams.bpm.store ((float) bpm, std::memory_order_relaxed);
    modDisplay.bpm.store ((float) bpm, std::memory_order_relaxed);

    lumen::Arpeggiator::Settings arp;
    arp.on        = arpParams.on->load() > 0.5f;
    arp.mode      = (int) arpParams.mode->load();
    arp.stepBeats = lumen::param::arpRateBeats ((int) arpParams.rate->load());
    arp.octaves   = (int) arpParams.octaves->load();
    arp.gate      = arpParams.gate->load();
    arpeggiator.process (midi, numSamples, bpm, arp);

    synth.renderNextBlock (buffer, midi, 0, numSamples);

    if (buffer.getNumChannels() >= 2)
    {
        fx.process (buffer, bpm);

        lumen::Looper::Settings ls;
        ls.on          = loopParams.on->load() > 0.5f;
        ls.rec         = loopParams.rec->load() > 0.5f;
        ls.lengthBeats = lumen::param::loopLengthBeats ((int) loopParams.length->load());
        ls.level       = loopParams.level->load();
        looper.process (buffer, bpm, ls, modDisplay);
    }

    masterGain.setGainDecibels (apvts.getRawParameterValue (lumen::param::masterGain)->load());
    juce::dsp::AudioBlock<float> block (buffer);
    masterGain.process (juce::dsp::ProcessContextReplacing<float> (block));

    // Metering for the editor (peak-hold; the UI resets it when it reads).
    const float peakL = buffer.getMagnitude (0, 0, numSamples);
    const float peakR = buffer.getNumChannels() > 1 ? buffer.getMagnitude (1, 0, numSamples) : peakL;
    if (peakL > meterPeakL.load (std::memory_order_relaxed)) meterPeakL.store (peakL, std::memory_order_relaxed);
    if (peakR > meterPeakR.load (std::memory_order_relaxed)) meterPeakR.store (peakR, std::memory_order_relaxed);
    activeVoices.store (synth.countActiveVoices(), std::memory_order_relaxed);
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

// ---- Convolution impulse response -------------------------------------------------
bool LumenProcessor::loadConvolutionFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
    {
        error = "Can't read " + file.getFileName() + " (supported: WAV, AIFF, FLAC, Ogg).";
        return false;
    }

    // Impulse responses longer than 10 s are cut: they would cost a lot of CPU.
    const auto length = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 10.0));
    juce::AudioBuffer<float> audio ((int) juce::jmin (2u, reader->numChannels), length);
    reader->read (&audio, 0, length, 0, true, audio.getNumChannels() > 1);

    fx.setUserIr (std::move (audio), reader->sampleRate);
    convolutionFile = file.getFullPathName();
    apvts.state.setProperty (lumen::param::convIrFileProperty, convolutionFile, nullptr);
    return true;
}

// ---- Resynthesis ------------------------------------------------------------------
bool LumenProcessor::loadResynthFile (int osc, const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Can't read " + file.getFileName() + " (supported: WAV, AIFF, FLAC, Ogg).";
        return false;
    }

    const auto length = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 30.0));
    juce::AudioBuffer<float> audio ((int) juce::jmin (2u, reader->numChannels), length);
    reader->read (&audio, 0, length, 0, true, audio.getNumChannels() > 1);

    auto data = lumen::resynth::analyse (audio, reader->sampleRate, file.getFileNameWithoutExtension(), error);
    if (data == nullptr)
        return false;

    setResynth (osc, std::move (data));
    return true;
}

void LumenProcessor::setResynth (int osc, std::shared_ptr<const lumen::ResynthData> data)
{
    if (! juce::isPositiveAndBelow (osc, lumen::param::numOscs))
        return;

    if (resynthCurrent[(size_t) osc] != nullptr)
        resynthRetired.push_back (resynthCurrent[(size_t) osc]);
    // Voices read the pointer at most one block before seeing the new one,
    // so only the last few replaced datasets can still be in use.
    while (resynthRetired.size() > 8)
        resynthRetired.erase (resynthRetired.begin());

    resynthCurrent[(size_t) osc] = std::move (data);
    resynthSlots[(size_t) osc].store (resynthCurrent[(size_t) osc].get(), std::memory_order_release);
}

std::shared_ptr<const lumen::ResynthData> LumenProcessor::getResynth (int osc) const
{
    return juce::isPositiveAndBelow (osc, lumen::param::numOscs) ? resynthCurrent[(size_t) osc] : nullptr;
}

void LumenProcessor::clearResynth()
{
    for (int i = 0; i < lumen::param::numOscs; ++i)
        setResynth (i, nullptr);
}

// ---- State ------------------------------------------------------------------------
std::unique_ptr<juce::XmlElement> LumenProcessor::createStateXml()
{
    auto state = apvts.copyState();
    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild (i).hasType (lumen::resynth::treeType))
            state.removeChild (i, nullptr);

    for (int osc = 0; osc < lumen::param::numOscs; ++osc)
        if (auto data = resynthCurrent[(size_t) osc])
            state.appendChild (data->toValueTree (osc), nullptr);

    state.setProperty (lumen::param::stateVersionProperty, lumen::param::currentStateVersion, nullptr);
    return state.createXml();
}

void LumenProcessor::applyStateXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (xml);

    // Samples travel with the state but are not parameters: take them out first.
    std::array<std::shared_ptr<const lumen::ResynthData>, lumen::param::numOscs> loaded;
    for (int i = tree.getNumChildren(); --i >= 0;)
    {
        auto child = tree.getChild (i);
        if (child.hasType (lumen::resynth::treeType))
        {
            const int osc = (int) child.getProperty ("osc", -1);
            if (juce::isPositiveAndBelow (osc, lumen::param::numOscs))
                loaded[(size_t) osc] = lumen::ResynthData::fromValueTree (child);
            tree.removeChild (i, nullptr);
        }
    }

    apvts.replaceState (tree);

    // replaceState only notifies parameters whose stored value changed. A
    // bool/choice can hold an in-between normalised value (e.g. 0.26 from
    // automation) that maps to the same stored value, so re-sync explicitly.
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto child = apvts.state.getChildWithProperty ("id", rp->getParameterID());
            if (child.isValid() && child.hasProperty ("value"))
            {
                const float norm = rp->convertTo0to1 ((float) child.getProperty ("value"));
                if (std::abs (rp->getValue() - norm) > 1.0e-6f)
                    rp->setValueNotifyingHost (norm);
            }
        }

    for (int osc = 0; osc < lumen::param::numOscs; ++osc)
        setResynth (osc, loaded[(size_t) osc]);

    // The user's impulse response is stored as a path; reload it if it is still there.
    const auto irPath = apvts.state.getProperty (lumen::param::convIrFileProperty).toString();
    if (irPath != convolutionFile)
    {
        juce::String ignored;
        if (irPath.isEmpty() || ! juce::File (irPath).existsAsFile() || ! loadConvolutionFile (juce::File (irPath), ignored))
        {
            fx.setUserIr ({}, 0.0);
            convolutionFile.clear();
        }
    }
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
