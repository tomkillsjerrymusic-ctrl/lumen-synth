#include "Voice.h"
#include "Parameters.h"

namespace lumen
{
    Voice::Voice (juce::AudioProcessorValueTreeState& state)
        : apvts (state),
          attack  (state.getRawParameterValue (param::attack)),
          decay   (state.getRawParameterValue (param::decay)),
          sustain (state.getRawParameterValue (param::sustain)),
          release (state.getRawParameterValue (param::release)),
          cutoff  (state.getRawParameterValue (param::cutoff))
    {
        filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        filter.setResonance (0.707f);
    }

    void Voice::prepare (double sr, int maxBlockSize)
    {
        sampleRate = sr;
        adsr.setSampleRate (sr);
        filter.prepare ({ sr, (juce::uint32) maxBlockSize, 1 });
        scratch.setSize (1, maxBlockSize);
    }

    void Voice::updateParams()
    {
        adsr.setParameters ({ attack->load(), decay->load(), sustain->load(), release->load() });
        filter.setCutoffFrequency (juce::jmin (cutoff->load(), (float) (sampleRate * 0.45)));
    }

    void Voice::startNote (int midiNote, float velocity, juce::SynthesiserSound*, int)
    {
        const auto freq = juce::MidiMessage::getMidiNoteInHertz (midiNote);
        phaseInc = freq / sampleRate;
        phase = 0.0;
        level = 0.25f * velocity;

        filter.reset();
        updateParams();
        adsr.noteOn();
    }

    void Voice::stopNote (float, bool allowTailOff)
    {
        if (allowTailOff)
        {
            adsr.noteOff();
        }
        else
        {
            adsr.reset();
            clearCurrentNote();
        }
    }

    // PolyBLEP saw: removes most aliasing of a naive sawtooth.
    float Voice::nextSawSample()
    {
        const double t = phase;
        const double dt = phaseInc;
        double value = 2.0 * t - 1.0;

        if (t < dt)
        {
            const double x = t / dt;
            value -= x + x - x * x - 1.0;
        }
        else if (t > 1.0 - dt)
        {
            const double x = (t - 1.0) / dt;
            value -= x * x + x + x + 1.0;
        }

        phase += phaseInc;
        if (phase >= 1.0)
            phase -= 1.0;

        return (float) value;
    }

    void Voice::renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples)
    {
        if (! isVoiceActive())
            return;

        updateParams();

        auto* buf = scratch.getWritePointer (0);
        for (int i = 0; i < numSamples; ++i)
            buf[i] = nextSawSample() * level;

        for (int i = 0; i < numSamples; ++i)
            buf[i] = filter.processSample (0, buf[i]);

        adsr.applyEnvelopeToBuffer (scratch, 0, numSamples);

        for (int ch = 0; ch < output.getNumChannels(); ++ch)
            output.addFrom (ch, startSample, scratch, 0, 0, numSamples);

        if (! adsr.isActive())
            clearCurrentNote();
    }
}
