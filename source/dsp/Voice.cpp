#include "Voice.h"
#include <cmath>

namespace lumen
{
    using namespace param;

    VoiceParams::VoiceParams (juce::AudioProcessorValueTreeState& s)
    {
        auto get = [&s] (const juce::String& id)
        {
            auto* v = s.getRawParameterValue (id);
            jassert (v != nullptr);
            return v;
        };

        for (int i = 0; i < numOscs; ++i)
            osc[(size_t) i] = { get (param::osc (i, "on")), get (param::osc (i, "table")), get (param::osc (i, "pos")),
                                get (param::osc (i, "level")), get (param::osc (i, "oct")), get (param::osc (i, "semi")),
                                get (param::osc (i, "fine")), get (param::osc (i, "unison")), get (param::osc (i, "detune")),
                                get (param::osc (i, "pan")) };

        for (int i = 0; i < numFilters; ++i)
            flt[(size_t) i] = { get (filter (i, "on")), get (filter (i, "type")), get (filter (i, "cutoff")),
                                get (filter (i, "res")), get (filter (i, "drive")), get (filter (i, "env")),
                                get (filter (i, "key")) };

        for (int i = 0; i < numEnvs; ++i)
            env[(size_t) i] = { get (param::env (i, "attack")), get (param::env (i, "decay")),
                                get (param::env (i, "sustain")), get (param::env (i, "release")) };

        for (int i = 0; i < numLfos; ++i)
            lfo[(size_t) i] = { get (param::lfo (i, "shape")), get (param::lfo (i, "rate")),
                                get (param::lfo (i, "amount")), get (param::lfo (i, "dest")) };

        routing   = get (filterRouting);
        bendRange = get (param::bendRange);
    }

    Voice::Voice (const VoiceParams& params, const WavetableBank& b)
        : p (params), bank (b)
    {
    }

    void Voice::prepare (double sr, int)
    {
        sampleRate = sr;
        ampEnv.setSampleRate (sr);
        fltEnv.setSampleRate (sr);

        const juce::dsp::ProcessSpec spec { sr, (juce::uint32) chunkSize, 2 };
        for (int i = 0; i < numFilters; ++i)
        {
            svf[(size_t) i].prepare (spec);
            ladder[(size_t) i].prepare (spec);
        }
        for (auto& o : oscs)
            o.prepare (sr);
    }

    void Voice::updateEnvelopes()
    {
        auto params = [] (const VoiceParams::Env& e)
        {
            return juce::ADSR::Parameters { e.attack->load(), e.decay->load(), e.sustain->load(), e.release->load() };
        };
        ampEnv.setParameters (params (p.env[0]));
        fltEnv.setParameters (params (p.env[1]));
    }

    void Voice::startNote (int midiNote, float vel, juce::SynthesiserSound*, int wheel)
    {
        note = midiNote;
        velocity = vel;
        pitchWheelMoved (wheel);

        for (int i = 0; i < numOscs; ++i)
            oscs[(size_t) i].noteOn (rng, (int) p.osc[(size_t) i].unison->load());

        for (int i = 0; i < numFilters; ++i)
        {
            svf[(size_t) i].reset();
            ladder[(size_t) i].reset();
        }

        for (auto& l : lfoState)
            l = { 0.0, rng.nextFloat() * 2.0f - 1.0f };

        updateEnvelopes();
        ampEnv.noteOn();
        fltEnv.noteOn();
    }

    void Voice::stopNote (float, bool allowTailOff)
    {
        if (allowTailOff)
        {
            ampEnv.noteOff();
            fltEnv.noteOff();
        }
        else
        {
            ampEnv.reset();
            fltEnv.reset();
            clearCurrentNote();
        }
    }

    void Voice::pitchWheelMoved (int newValue)
    {
        pitchWheel = newValue;
        bendSemis = (float) (newValue - 8192) / 8192.0f * p.bendRange->load();
    }

    float Voice::lfoValue (int index, int numSamples)
    {
        auto& s = lfoState[(size_t) index];
        const auto shape = (LfoShape) (int) p.lfo[(size_t) index].shape->load();
        const auto ph = (float) s.phase;

        float v = 0.0f;
        switch (shape)
        {
            case LfoShape::Sine:       v = std::sin (ph * juce::MathConstants<float>::twoPi); break;
            case LfoShape::Triangle:   v = 1.0f - 4.0f * std::abs (ph - 0.5f); break;
            case LfoShape::Saw:        v = 2.0f * ph - 1.0f; break;
            case LfoShape::Square:     v = ph < 0.5f ? 1.0f : -1.0f; break;
            case LfoShape::SampleHold: v = s.held; break;
        }

        s.phase += p.lfo[(size_t) index].rate->load() * (double) numSamples / sampleRate;
        if (s.phase >= 1.0)
        {
            s.phase -= std::floor (s.phase);
            s.held = rng.nextFloat() * 2.0f - 1.0f;
        }
        return v;
    }

    void Voice::processFilter (int index, juce::dsp::AudioBlock<float>& block, float cutoffOctaves)
    {
        const auto& f = p.flt[(size_t) index];
        const auto type = (FilterType) (int) f.type->load();
        const float res = f.res->load();
        const float drive = f.drive->load();

        const float keyOct = f.key->load() * (float) (note - 60) / 12.0f;
        const float cutoff = juce::jlimit (20.0f, (float) (sampleRate * 0.45),
                                           f.cutoff->load() * std::exp2 (cutoffOctaves + keyOct));

        juce::dsp::ProcessContextReplacing<float> ctx (block);

        if (type == FilterType::LP24 || type == FilterType::HP24)
        {
            auto& l = ladder[(size_t) index];
            l.setMode (type == FilterType::LP24 ? juce::dsp::LadderFilterMode::LPF24 : juce::dsp::LadderFilterMode::HPF24);
            l.setCutoffFrequencyHz (cutoff);
            l.setResonance (res * 0.95f);
            l.setDrive (1.0f + drive * 9.0f);
            l.process (ctx);
            return;
        }

        if (drive > 0.001f)
        {
            const float g = 1.0f + drive * 9.0f;
            const float norm = 1.0f / std::tanh (g);
            for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
            {
                auto* d = block.getChannelPointer (ch);
                for (size_t i = 0; i < block.getNumSamples(); ++i)
                    d[i] = std::tanh (d[i] * g) * norm;
            }
        }

        auto& s = svf[(size_t) index];
        s.setType (type == FilterType::LP12 ? juce::dsp::StateVariableTPTFilterType::lowpass
                 : type == FilterType::HP12 ? juce::dsp::StateVariableTPTFilterType::highpass
                                            : juce::dsp::StateVariableTPTFilterType::bandpass);
        s.setCutoffFrequency (cutoff);
        s.setResonance (0.707f * std::pow (14.14f, res));   // Q 0.707 .. 10
        s.process (ctx);
    }

    void Voice::renderChunk (float* left, float* right, int n)
    {
        // ---- Modulation (once per chunk) --------------------------------------
        float pitchMod = 0.0f, cutoffMod = 0.0f, posMod = 0.0f, levelMul = 1.0f;

        for (int i = 0; i < numLfos; ++i)
        {
            const float amount = p.lfo[(size_t) i].amount->load();
            const float v = lfoValue (i, n) * amount;
            switch ((LfoDest) (int) p.lfo[(size_t) i].dest->load())
            {
                case LfoDest::Off:        break;
                case LfoDest::Pitch:      pitchMod += v * 12.0f; break;      // +-12 semitones
                case LfoDest::Cutoff:     cutoffMod += v * 4.0f; break;      // +-4 octaves
                case LfoDest::WtPosition: posMod += v * 0.5f; break;
                case LfoDest::Level:      levelMul *= 1.0f - 0.5f * (std::abs (amount) - v); break;   // tremolo, peaks at 1
            }
        }

        const float fltEnvValue = fltEnv.getNextSample();
        for (int i = 1; i < n; ++i)
            fltEnv.getNextSample();

        // ---- Oscillators ------------------------------------------------------
        juce::FloatVectorOperations::clear (left, n);
        juce::FloatVectorOperations::clear (right, n);

        const double baseHz = juce::MidiMessage::getMidiNoteInHertz (note);

        for (int i = 0; i < numOscs; ++i)
        {
            const auto& o = p.osc[(size_t) i];
            if (o.on->load() < 0.5f)
                continue;

            const float semis = o.oct->load() * 12.0f + o.semi->load() + o.fine->load() * 0.01f + pitchMod + bendSemis;
            oscs[(size_t) i].render (left, right, n,
                                     bank.get ((int) o.table->load()),
                                     baseHz * std::exp2 (semis / 12.0f),
                                     o.pos->load() + posMod,
                                     o.level->load(),
                                     (int) o.unison->load(),
                                     o.detune->load(),
                                     o.pan->load());
        }

        // ---- Filters ----------------------------------------------------------
        const bool f1 = p.flt[0].on->load() > 0.5f;
        const bool f2 = p.flt[1].on->load() > 0.5f;
        const bool parallel = p.routing->load() > 0.5f;

        auto octavesFor = [&] (int i) { return cutoffMod + p.flt[(size_t) i].env->load() * 5.0f * fltEnvValue; };

        float* chans[] = { left, right };
        juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);

        if (parallel && f1 && f2)
        {
            float l2[chunkSize], r2[chunkSize];
            juce::FloatVectorOperations::copy (l2, left, n);
            juce::FloatVectorOperations::copy (r2, right, n);
            float* chans2[] = { l2, r2 };
            juce::dsp::AudioBlock<float> block2 (chans2, 2, (size_t) n);

            processFilter (0, block, octavesFor (0));
            processFilter (1, block2, octavesFor (1));

            juce::FloatVectorOperations::add (left, l2, n);
            juce::FloatVectorOperations::add (right, r2, n);
            juce::FloatVectorOperations::multiply (left, 0.707f, n);
            juce::FloatVectorOperations::multiply (right, 0.707f, n);
        }
        else
        {
            if (f1) processFilter (0, block, octavesFor (0));
            if (f2) processFilter (1, block, octavesFor (1));
        }

        // ---- Amp envelope -------------------------------------------------------
        const float gain = 0.3f * velocity * levelMul;
        for (int i = 0; i < n; ++i)
        {
            const float e = ampEnv.getNextSample() * gain;
            left[i] *= e;
            right[i] *= e;
        }
    }

    void Voice::renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples)
    {
        if (! isVoiceActive())
            return;

        updateEnvelopes();

        float left[chunkSize], right[chunkSize];
        const int outChannels = output.getNumChannels();

        while (numSamples > 0)
        {
            const int n = juce::jmin (chunkSize, numSamples);
            renderChunk (left, right, n);

            if (outChannels >= 2)
            {
                output.addFrom (0, startSample, left, n);
                output.addFrom (1, startSample, right, n);
            }
            else if (outChannels == 1)
            {
                output.addFrom (0, startSample, left, n, 0.5f);
                output.addFrom (0, startSample, right, n, 0.5f);
            }

            startSample += n;
            numSamples -= n;

            if (! ampEnv.isActive())
            {
                clearCurrentNote();
                break;
            }
        }
    }
}
