#include "Voice.h"
#include <algorithm>
#include <cmath>

namespace lumen
{
    using namespace param;

    VoiceParams::VoiceParams (juce::AudioProcessorValueTreeState& s,
                              const std::array<std::atomic<const ResynthData*>, numOscs>& resynthSlots)
        : resynth (&resynthSlots)
    {
        auto get = [&s] (const juce::String& id)
        {
            auto* v = s.getRawParameterValue (id);
            jassert (v != nullptr);
            return v;
        };

        for (int i = 0; i < numOscs; ++i)
            osc[(size_t) i] = { get (param::osc (i, "on")), get (param::osc (i, "table")), get (param::osc (i, "oct")),
                                get (param::osc (i, "semi")), get (param::osc (i, "unison")), get (param::osc (i, "mode")),
                                get (param::osc (i, "spectral")), get (param::osc (i, "harmonics")), get (param::osc (i, "even")),
                                get (param::osc (i, "specFilter")), get (param::osc (i, "harmonize")),
                                get (param::osc (i, "speed")), get (param::osc (i, "playback")),
                                get (param::osc (i, "width")) };

        for (int i = 0; i < numFilters; ++i)
            flt[(size_t) i] = { get (filter (i, "on")), get (filter (i, "type")), get (filter (i, "key")) };

        for (int i = 0; i < numEnvs; ++i)
            env[(size_t) i] = { get (param::env (i, "attack")), get (param::env (i, "decay")),
                                get (param::env (i, "sustain")), get (param::env (i, "release")) };

        for (int i = 0; i < numLfos; ++i)
            lfo[(size_t) i] = { get (param::lfo (i, "shape")), get (param::lfo (i, "sync")), get (param::lfo (i, "division")) };

        for (int i = 0; i < numModSlots; ++i)
            slots[(size_t) i] = { get (mod (i, "src")), get (mod (i, "tgt")), get (mod (i, "amt")) };

        const auto& targets = modTargets();
        for (int t = 0; t < tgt::count; ++t)
        {
            targetRaw[(size_t) t] = get (targets[(size_t) t].paramId);
            targetParam[(size_t) t] = s.getParameter (targets[(size_t) t].paramId);
            jassert (targetParam[(size_t) t] != nullptr);
        }

        for (int i = 0; i < numMacros; ++i)
            macros[(size_t) i] = get (macro (i));

        routing   = get (filterRouting);
        bendRange = get (param::bendRange);
        voiceMode = get (param::voiceMode);
        glide     = get (param::glide);
    }

    Voice::Voice (const VoiceParams& params, const WavetableBank& b, ModDisplay& d, int voiceId)
        : p (params), bank (b), display (d), id (voiceId)
    {
    }

    void Voice::prepare (double sr, int)
    {
        sampleRate = sr;
        ampEnv.setSampleRate (sr);
        fltEnv.setSampleRate (sr);
        modEnv.setSampleRate (sr);

        const juce::dsp::ProcessSpec spec { sr, (juce::uint32) chunkSize, 2 };
        for (int i = 0; i < numFilters; ++i)
        {
            svf[(size_t) i].prepare (spec);
            ladder[(size_t) i].prepare (spec);
        }
        for (auto& o : oscs)
            o.prepare (sr);
        for (auto& o : spectralOscs)
            o.prepare (sr);
    }

    float Voice::modulated (int target) const noexcept
    {
        const float raw = p.targetRaw[(size_t) target]->load (std::memory_order_relaxed);
        const float off = offsets[(size_t) target];
        if (off == 0.0f)
            return raw;

        auto* param = p.targetParam[(size_t) target];
        return param->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, param->convertTo0to1 (raw) + off));
    }

    void Voice::updateEnvelopes()
    {
        auto params = [] (const VoiceParams::Env& e)
        {
            return juce::ADSR::Parameters { e.attack->load(), e.decay->load(), e.sustain->load(), e.release->load() };
        };
        ampEnv.setParameters (params (p.env[0]));
        fltEnv.setParameters (params (p.env[1]));
        modEnv.setParameters (params (p.env[2]));
    }

    void Voice::startNote (int midiNote, float vel, juce::SynthesiserSound*, int wheel)
    {
        note = midiNote;
        velocity = vel;
        pitchWheelMoved (wheel);

        // Glide starts from the previous note. In Legato mode only overlapping
        // keys glide (see glideTo), so a fresh note starts on pitch.
        const bool legato = (int) p.voiceMode->load() == (int) VoiceMode::Legato;
        pitchNote = (p.glide->load() > 0.001f && p.lastNote >= 0.0f && ! legato) ? p.lastNote : (float) midiNote;
        p.lastNote = (float) midiNote;

        for (int i = 0; i < numOscs; ++i)
        {
            oscs[(size_t) i].noteOn (rng, (int) p.osc[(size_t) i].unison->load());
            spectralOscs[(size_t) i].noteOn (rng, (int) p.osc[(size_t) i].unison->load());
        }

        for (int i = 0; i < numFilters; ++i)
        {
            svf[(size_t) i].reset();
            ladder[(size_t) i].reset();
        }

        for (auto& l : lfoState)
            l = { 0.0, rng.nextFloat() * 2.0f - 1.0f };
        offsets.fill (0.0f);
        noteSamples = 0;

        updateEnvelopes();
        ampEnv.noteOn();
        fltEnv.noteOn();
        modEnv.noteOn();

        display.owner.store (id);
    }

    void Voice::glideTo (int midiNote, float newVelocity, bool retrigger)
    {
        note = midiNote;
        p.lastNote = (float) midiNote;
        if (p.glide->load() <= 0.001f)
            pitchNote = (float) midiNote;

        if (retrigger)
        {
            velocity = newVelocity;
            noteSamples = 0;
            updateEnvelopes();
            ampEnv.noteOn();
            fltEnv.noteOn();
            modEnv.noteOn();
        }
        display.owner.store (id);
    }

    void Voice::stopNote (float, bool allowTailOff)
    {
        if (allowTailOff)
        {
            ampEnv.noteOff();
            fltEnv.noteOff();
            modEnv.noteOff();
        }
        else
        {
            ampEnv.reset();
            fltEnv.reset();
            modEnv.reset();
            finishNote();
        }
    }

    void Voice::finishNote()
    {
        int expected = id;
        if (display.owner.compare_exchange_strong (expected, -1))
            for (auto& o : display.offsets)
                o.store (0.0f);

        clearCurrentNote();
    }

    void Voice::pitchWheelMoved (int newValue)
    {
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

        const auto& lp = p.lfo[(size_t) index];
        const double hz = lp.sync->load() > 0.5f
                            ? (double) p.bpm.load (std::memory_order_relaxed) / 60.0 / lfoDivisionBeats ((int) lp.division->load())
                            : (double) modulated (tgt::lfoRate (index));
        s.phase += hz * (double) numSamples / sampleRate;
        if (s.phase >= 1.0)
        {
            s.phase -= std::floor (s.phase);
            s.held = rng.nextFloat() * 2.0f - 1.0f;
        }
        return v;
    }

    void Voice::evaluateModulation (int n)
    {
        // Sources (LFO rates use the previous chunk's offsets).
        for (int i = 0; i < numLfos; ++i)
            sources[(size_t) (srcLfo1 + i)] = lfoValue (i, n);

        sources[srcFilterEnv] = fltEnv.getNextSample();
        sources[srcModEnv]    = modEnv.getNextSample();
        for (int i = 1; i < n; ++i)
        {
            fltEnv.getNextSample();
            modEnv.getNextSample();
        }
        sources[srcVelocity] = velocity;
        sources[srcModWheel] = display.modWheel.load (std::memory_order_relaxed);
        for (int i = 0; i < numMacros; ++i)
            sources[(size_t) (srcMacro1 + i)] = p.macros[(size_t) i]->load (std::memory_order_relaxed);

        // Matrix
        offsets.fill (0.0f);
        for (const auto& slot : p.slots)
        {
            const int s = (int) slot.src->load (std::memory_order_relaxed);
            const int t = (int) slot.tgt->load (std::memory_order_relaxed) - 1;
            if (s > srcNone && s < numModSources && t >= 0 && t < tgt::count)
                offsets[(size_t) t] += slot.amt->load (std::memory_order_relaxed) * sources[(size_t) s];
        }

        // Publish for the UI if this is the most recent voice.
        if (display.owner.load (std::memory_order_relaxed) == id)
        {
            for (int t = 0; t < tgt::count; ++t)
                display.offsets[(size_t) t].store (offsets[(size_t) t], std::memory_order_relaxed);
            for (int i = 0; i < numLfos; ++i)
                display.lfoPhase[(size_t) i].store ((float) lfoState[(size_t) i].phase, std::memory_order_relaxed);
        }
    }

    void Voice::processFilter (int index, juce::dsp::AudioBlock<float>& block, float cutoff)
    {
        const auto type  = (FilterType) (int) p.flt[(size_t) index].type->load();
        const float res   = modulated (tgt::flt (index, tgt::FltRes));
        const float drive = modulated (tgt::flt (index, tgt::FltDrive));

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
        evaluateModulation (n);

        // ---- Oscillators ------------------------------------------------------
        juce::FloatVectorOperations::clear (left, n);
        juce::FloatVectorOperations::clear (right, n);

        // Glide: exponential approach, ~98 % of the way after the glide time.
        const float glideTime = p.glide->load();
        const float diff = (float) note - pitchNote;
        if (glideTime <= 0.001f || std::abs (diff) < 0.005f)
            pitchNote = (float) note;
        else
            pitchNote += diff * (1.0f - std::exp (-(float) n / (glideTime * 0.25f * (float) sampleRate)));

        const double baseHz = 440.0 * std::exp2 (((double) pitchNote - 69.0) / 12.0);
        const float globalPitch = modulated (tgt::pitch);

        for (int i = 0; i < numOscs; ++i)
        {
            const auto& o = p.osc[(size_t) i];
            if (o.on->load() < 0.5f)
                continue;

            const float semis = o.oct->load() * 12.0f + o.semi->load()
                              + modulated (tgt::osc (i, tgt::OscFine)) * 0.01f + bendSemis + globalPitch;

            const double freq = baseHz * std::exp2 (semis / 12.0f);
            const auto mode = (spectral::Mode) (int) o.mode->load();

            if (mode != spectral::Mode::Wavetable || o.spectral->load() > 0.5f)
            {
                spectral::Params sp;
                sp.mode         = mode;
                sp.table        = (int) o.table->load();
                sp.position     = modulated (tgt::osc (i, tgt::OscPos));

                if (mode == spectral::Mode::Resynth)
                {
                    // Playhead: start at Pos, move at Speed (0 = frozen), stop or loop at the end.
                    sp.resynth = (*p.resynth)[(size_t) i].load (std::memory_order_acquire);
                    if (sp.resynth != nullptr)
                    {
                        const double travelled = ((double) noteSamples / sampleRate) * o.speed->load() / sp.resynth->duration();
                        const double start = sp.position;
                        double pos = start + travelled;
                        if (o.playback->load() > 0.5f)
                            pos = start + std::fmod (travelled, juce::jmax (0.001, 1.0 - start));
                        sp.position = (float) juce::jmin (1.0, pos);

                        if (display.owner.load (std::memory_order_relaxed) == id)
                            display.resynthPos[(size_t) i].store (sp.position, std::memory_order_relaxed);
                    }
                }
                sp.harmonics    = o.harmonics->load();
                sp.tilt         = modulated (tgt::osc (i, tgt::OscTilt));
                sp.even         = o.even->load();
                sp.stretch      = modulated (tgt::osc (i, tgt::OscStretch));
                sp.blur         = modulated (tgt::osc (i, tgt::OscBlur));
                sp.filter       = (spectral::FilterType) (int) o.specFilter->load();
                sp.cutoff       = modulated (tgt::osc (i, tgt::OscSpecCutoff));
                sp.resonance    = modulated (tgt::osc (i, tgt::OscSpecRes));
                sp.harmonize    = (spectral::Harmonize) (int) o.harmonize->load();
                sp.harmonizeMix = modulated (tgt::osc (i, tgt::OscHarmMix));

                spectralOscs[(size_t) i].render (left, right, n, sp, bank, freq,
                                                 modulated (tgt::osc (i, tgt::OscLevel)),
                                                 (int) o.unison->load(),
                                                 modulated (tgt::osc (i, tgt::OscDetune)),
                                                 modulated (tgt::osc (i, tgt::OscPan)),
                                                 o.width->load());
            }
            else
            {
                oscs[(size_t) i].render (left, right, n,
                                         bank.get ((int) o.table->load()),
                                         freq,
                                         modulated (tgt::osc (i, tgt::OscPos)),
                                         modulated (tgt::osc (i, tgt::OscLevel)),
                                         (int) o.unison->load(),
                                         modulated (tgt::osc (i, tgt::OscDetune)),
                                         modulated (tgt::osc (i, tgt::OscPan)),
                                         o.width->load());
            }
        }

        // ---- Filters ----------------------------------------------------------
        const bool f1 = p.flt[0].on->load() > 0.5f;
        const bool f2 = p.flt[1].on->load() > 0.5f;
        const bool parallel = p.routing->load() > 0.5f;

        auto cutoffFor = [&] (int i)
        {
            const float envOct = modulated (tgt::flt (i, tgt::FltEnv)) * 5.0f * sources[srcFilterEnv];
            const float keyOct = p.flt[(size_t) i].key->load() * (pitchNote - 60.0f) / 12.0f;
            return juce::jlimit (20.0f, (float) (sampleRate * 0.45),
                                 modulated (tgt::flt (i, tgt::FltCutoff)) * std::exp2 (envOct + keyOct));
        };

        float* chans[] = { left, right };
        juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);

        if (parallel && f1 && f2)
        {
            float l2[chunkSize], r2[chunkSize];
            juce::FloatVectorOperations::copy (l2, left, n);
            juce::FloatVectorOperations::copy (r2, right, n);
            float* chans2[] = { l2, r2 };
            juce::dsp::AudioBlock<float> block2 (chans2, 2, (size_t) n);

            processFilter (0, block, cutoffFor (0));
            processFilter (1, block2, cutoffFor (1));

            juce::FloatVectorOperations::add (left, l2, n);
            juce::FloatVectorOperations::add (right, r2, n);
            juce::FloatVectorOperations::multiply (left, 0.707f, n);
            juce::FloatVectorOperations::multiply (right, 0.707f, n);
        }
        else
        {
            if (f1) processFilter (0, block, cutoffFor (0));
            if (f2) processFilter (1, block, cutoffFor (1));
        }

        noteSamples += n;

        // ---- Amp envelope -------------------------------------------------------
        const float gain = 0.3f * velocity;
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
                finishNote();
                break;
            }
        }
    }

    // =========================================================================
    // Synth (voice modes)
    // =========================================================================
    VoiceMode Synth::syncMode()
    {
        const auto mode = (VoiceMode) juce::jlimit (0, 2, (int) p.voiceMode->load());
        if (mode != lastMode)
        {
            // Mode changed while keys were down: release the mono voice so nothing hangs.
            if (baseNote >= 0)
                Synthesiser::noteOff (baseChannel, baseNote, 0.0f, true);
            held.clear();
            baseNote = -1;
            lastMode = mode;
        }
        return mode;
    }

    Voice* Synth::monoVoice() const
    {
        if (baseNote < 0)
            return nullptr;
        for (auto* v : voices)
            if (v->isVoiceActive() && v->getCurrentlyPlayingNote() == baseNote && ! v->isPlayingButReleased())
                return dynamic_cast<Voice*> (v);
        return nullptr;
    }

    void Synth::noteOn (int midiChannel, int midiNoteNumber, float velocity)
    {
        const auto mode = syncMode();
        if (mode == VoiceMode::Poly)
        {
            Synthesiser::noteOn (midiChannel, midiNoteNumber, velocity);
            return;
        }

        held.erase (std::remove (held.begin(), held.end(), midiNoteNumber), held.end());
        held.push_back (midiNoteNumber);

        if (auto* v = monoVoice())
        {
            v->glideTo (midiNoteNumber, velocity, mode == VoiceMode::Mono);
            return;
        }

        baseNote = midiNoteNumber;
        baseChannel = midiChannel;
        Synthesiser::noteOn (midiChannel, midiNoteNumber, velocity);
    }

    void Synth::noteOff (int midiChannel, int midiNoteNumber, float velocity, bool allowTailOff)
    {
        const auto mode = syncMode();
        const auto it = std::find (held.begin(), held.end(), midiNoteNumber);
        if (mode == VoiceMode::Poly || it == held.end())
        {
            Synthesiser::noteOff (midiChannel, midiNoteNumber, velocity, allowTailOff);
            return;
        }

        const bool wasSounding = held.back() == midiNoteNumber;
        held.erase (it);
        if (! wasSounding)
            return;

        if (! held.empty())
        {
            if (auto* v = monoVoice())
            {
                v->glideTo (held.back(), velocity, false);
                return;
            }
        }

        if (baseNote >= 0)
            Synthesiser::noteOff (baseChannel, baseNote, velocity, allowTailOff);
        if (held.empty())
            baseNote = -1;
    }

    void Synth::allNotesOff (int midiChannel, bool allowTailOff)
    {
        held.clear();
        baseNote = -1;
        Synthesiser::allNotesOff (midiChannel, allowTailOff);
    }

    int Synth::countActiveVoices() const
    {
        int n = 0;
        for (auto* v : voices)
            if (v->isVoiceActive())
                ++n;
        return n;
    }
}
