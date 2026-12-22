#include "FxChain.h"
#include "Parameters.h"
#include "ImpulseResponses.h"
#include <cmath>

namespace lumen
{
    using namespace param;

    FxChain::FxChain (juce::AudioProcessorValueTreeState& s)
    {
        auto get = [&s] (const char* unit, const char* name)
        {
            auto* v = s.getRawParameterValue (fx (unit, name));
            jassert (v != nullptr);
            return v;
        };
        dist    = { get ("Dist", "on"), get ("Dist", "type"), get ("Dist", "drive"), get ("Dist", "mix") };
        eq      = { get ("Eq", "on"), get ("Eq", "low"), get ("Eq", "mid"), get ("Eq", "midFreq"), get ("Eq", "high") };
        chorusP = { get ("Chorus", "on"), get ("Chorus", "rate"), get ("Chorus", "depth"), get ("Chorus", "mix") };
        phaserP = { get ("Phaser", "on"), get ("Phaser", "rate"), get ("Phaser", "depth"), get ("Phaser", "feedback"), get ("Phaser", "mix") };
        delayP  = { get ("Delay", "on"), get ("Delay", "time"), get ("Delay", "feedback"), get ("Delay", "mix"), get ("Delay", "pingpong") };
        reverbP = { get ("Reverb", "on"), get ("Reverb", "size"), get ("Reverb", "damping"), get ("Reverb", "width"), get ("Reverb", "mix") };
        comp    = { get ("Comp", "on"), get ("Comp", "threshold"), get ("Comp", "ratio"), get ("Comp", "makeup") };
        convP   = { get ("Conv", "on"), get ("Conv", "space"), get ("Conv", "predelay"), get ("Conv", "tone"), get ("Conv", "mix") };
    }

    void FxChain::prepare (double sr, int maxBlockSize)
    {
        sampleRate = sr;
        const juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlockSize, 2 };

        for (auto* f : { &eqLow, &eqMid, &eqHigh })
        {
            f->state = new juce::dsp::IIR::Coefficients<float> (1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);   // 2nd order, unity
            f->prepare (spec);
        }
        lastEq.fill (-999.0f);

        chorus.prepare (spec);
        chorus.setCentreDelay (7.0f);
        chorus.setFeedback (0.0f);
        phaser.prepare (spec);
        phaser.setCentreFrequency (900.0f);
        reverb.prepare (spec);
        compressor.prepare (spec);
        compressor.setAttack (10.0f);
        compressor.setRelease (120.0f);

        delayLine.setMaximumDelayInSamples ((int) (sr * 4.0) + 8);
        delayLine.prepare (spec);
        delaySamples.reset (sr, 0.08);
        delaySamples.setCurrentAndTargetValue ((float) (sr * 0.375));

        // Queue the impulse response first: one that is pending when the
        // convolution is prepared is in place before the first block.
        {
            const juce::ScopedLock lock (irLock);
            loadedSpace = -1;
        }
        serviceConvolution();
        convolution.prepare (spec);
        convPredelay.setMaximumDelayInSamples ((int) (sr * 0.25) + 8);
        convPredelay.prepare (spec);
        convWet.setSize (2, maxBlockSize, false, true, false);
        reset();
    }

    void FxChain::reset()
    {
        for (auto* f : { &eqLow, &eqMid, &eqHigh })
            f->reset();
        chorus.reset();
        phaser.reset();
        reverb.reset();
        compressor.reset();
        delayLine.reset();
        feedbackLowpass.fill (0.0f);
        convolution.reset();
        convPredelay.reset();
        convLowpass.fill (0.0f);
    }

    // ---- Convolution ------------------------------------------------------------
    bool FxChain::hasUserIr() const
    {
        const juce::ScopedLock lock (irLock);
        return userIr.getNumSamples() > 0;
    }

    void FxChain::setUserIr (juce::AudioBuffer<float> newIr, double irSampleRate)
    {
        {
            const juce::ScopedLock lock (irLock);
            userIr = std::move (newIr);
            userIrRate = irSampleRate;
            loadedSpace = -1;   // reload whatever is selected
        }
        serviceConvolution();
    }

    void FxChain::serviceConvolution()
    {
        using Conv = juce::dsp::Convolution;
        const juce::ScopedLock lock (irLock);

        int space = juce::jlimit (0, (int) ir::numSpaces - 1, (int) convP.space->load());
        const bool user = space == ir::User && userIr.getNumSamples() > 0;
        if (space == ir::User && ! user)
            space = ir::Hall;   // "User IR" with nothing loaded yet

        if (space == loadedSpace)
            return;
        loadedSpace = space;

        if (user)
            convolution.loadImpulseResponse (juce::AudioBuffer<float> (userIr), userIrRate,
                                             userIr.getNumChannels() > 1 ? Conv::Stereo::yes : Conv::Stereo::no,
                                             Conv::Trim::yes, Conv::Normalise::yes);
        else
            convolution.loadImpulseResponse (ir::make (space, sampleRate), sampleRate,
                                             Conv::Stereo::yes, Conv::Trim::no, Conv::Normalise::yes);
    }

    void FxChain::processConvolution (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        if (buffer.getNumChannels() < 2 || n > convWet.getNumSamples())
            return;

        for (int ch = 0; ch < 2; ++ch)
            convWet.copyFrom (ch, 0, buffer, ch, 0, n);

        juce::dsp::AudioBlock<float> wet (convWet.getArrayOfWritePointers(), 2, (size_t) n);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (wet));

        const int predelay = juce::jlimit (0, convPredelay.getMaximumDelayInSamples(), (int) (convP.predelay->load() * (float) sampleRate));
        const float tone = convP.tone->load();
        const float cutoff = 600.0f * std::pow (20000.0f / 600.0f, tone);   // 600 Hz .. 20 kHz
        const float lp = tone >= 0.999f ? 1.0f : 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (cutoff, (float) sampleRate * 0.45f) / (float) sampleRate);
        // JUCE normalises an impulse response to an energy of 1/8, which is
        // 18 dB quieter than the dry sound: bring the wet signal back up.
        const float mix = convP.mix->load() * 6.0f;
        const float dry = 1.0f - convP.mix->load() * 0.5f;

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* out = buffer.getWritePointer (ch);
            const auto* w = convWet.getReadPointer (ch);
            float state = convLowpass[(size_t) ch];
            for (int i = 0; i < n; ++i)
            {
                convPredelay.pushSample (ch, w[i]);
                state += (convPredelay.popSample (ch, (float) predelay) - state) * lp;
                out[i] = out[i] * dry + state * mix;
            }
            convLowpass[(size_t) ch] = state;
        }
    }

    void FxChain::processDistortion (juce::AudioBuffer<float>& buffer)
    {
        const int type = (int) dist.type->load();
        const float drive = dist.drive->load();
        const float mix = dist.mix->load();
        const float g = std::pow (10.0f, drive * 1.5f);         // 1 .. ~32x
        const float makeup = 1.0f / (1.0f + drive * 1.5f);

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const float x = d[i] * g;
                float y;
                switch (type)
                {
                    case 1:  y = juce::jlimit (-1.0f, 1.0f, x); break;                     // hard
                    case 2:  y = std::sin (x * juce::MathConstants<float>::halfPi); break;  // fold
                    default: y = std::tanh (x); break;                                      // soft
                }
                d[i] = d[i] + (y * makeup - d[i]) * mix;
            }
        }
    }

    void FxChain::processEq (juce::dsp::ProcessContextReplacing<float>& ctx)
    {
        const std::array<float, 4> now { eq.low->load(), eq.mid->load(), eq.midFreq->load(), eq.high->load() };
        if (now != lastEq)
        {
            using AC = juce::dsp::IIR::ArrayCoefficients<float>;
            const float sr = (float) sampleRate;
            *eqLow.state  = AC::makeLowShelf  (sr, 180.0f, 0.71f, juce::Decibels::decibelsToGain (now[0]));
            *eqMid.state  = AC::makePeakFilter (sr, juce::jmin (now[2], sr * 0.45f), 0.9f, juce::Decibels::decibelsToGain (now[1]));
            *eqHigh.state = AC::makeHighShelf (sr, juce::jmin (6000.0f, sr * 0.45f), 0.71f, juce::Decibels::decibelsToGain (now[3]));
            lastEq = now;
        }
        eqLow.process (ctx);
        eqMid.process (ctx);
        eqHigh.process (ctx);
    }

    void FxChain::processDelay (juce::AudioBuffer<float>& buffer, double bpm)
    {
        const double beats = delayTimeBeats ((int) delayP.time->load());
        const float target = (float) juce::jlimit (1.0, sampleRate * 4.0, beats * 60.0 / juce::jmax (20.0, bpm) * sampleRate);
        delaySamples.setTargetValue (target);

        const float fb = delayP.feedback->load();
        const float mix = delayP.mix->load();
        const bool pingpong = delayP.pingpong->load() > 0.5f;
        const float lpCoeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 5000.0f / (float) sampleRate);

        auto* l = buffer.getWritePointer (0);
        auto* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : l;

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float d = delaySamples.getNextValue();
            float dl = delayLine.popSample (0, d);
            float dr = delayLine.popSample (1, d);

            // Gentle low-pass in the feedback path so repeats darken.
            feedbackLowpass[0] += (dl - feedbackLowpass[0]) * lpCoeff;
            feedbackLowpass[1] += (dr - feedbackLowpass[1]) * lpCoeff;
            dl = feedbackLowpass[0];
            dr = feedbackLowpass[1];

            const float inL = l[i], inR = r[i];
            if (pingpong)
            {
                delayLine.pushSample (0, 0.5f * (inL + inR) + fb * dr);
                delayLine.pushSample (1, fb * dl);
            }
            else
            {
                delayLine.pushSample (0, inL + fb * dl);
                delayLine.pushSample (1, inR + fb * dr);
            }

            l[i] = inL + mix * dl;
            if (r != l)
                r[i] = inR + mix * dr;
        }
    }

    void FxChain::process (juce::AudioBuffer<float>& buffer, double bpm)
    {
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);

        if (dist.on->load() > 0.5f)
            processDistortion (buffer);

        if (eq.on->load() > 0.5f)
            processEq (ctx);

        if (chorusP.on->load() > 0.5f)
        {
            chorus.setRate (chorusP.rate->load());
            chorus.setDepth (chorusP.depth->load());
            chorus.setMix (chorusP.mix->load());
            chorus.process (ctx);
        }

        if (phaserP.on->load() > 0.5f)
        {
            phaser.setRate (phaserP.rate->load());
            phaser.setDepth (phaserP.depth->load());
            phaser.setFeedback (phaserP.feedback->load());
            phaser.setMix (phaserP.mix->load());
            phaser.process (ctx);
        }

        const bool delayOn = delayP.on->load() > 0.5f;
        if (delayOn && ! delayWasOn)
        {
            delayLine.reset();
            feedbackLowpass.fill (0.0f);
        }
        delayWasOn = delayOn;
        if (delayOn)
            processDelay (buffer, bpm);

        const bool reverbOn = reverbP.on->load() > 0.5f;
        if (reverbOn && ! reverbWasOn)
            reverb.reset();
        reverbWasOn = reverbOn;
        if (reverbOn)
        {
            juce::dsp::Reverb::Parameters rp;
            rp.roomSize = reverbP.size->load();
            rp.damping = reverbP.damping->load();
            rp.width = reverbP.width->load();
            const float mix = reverbP.mix->load();
            rp.wetLevel = mix * 0.5f;
            rp.dryLevel = 1.0f - mix * 0.5f;
            reverb.setParameters (rp);
            reverb.process (ctx);
        }

        const bool convOn = convP.on->load() > 0.5f;
        if (convOn && ! convWasOn)
        {
            convolution.reset();
            convPredelay.reset();
            convLowpass.fill (0.0f);
        }
        convWasOn = convOn;
        if (convOn)
            processConvolution (buffer);

        if (comp.on->load() > 0.5f)
        {
            compressor.setThreshold (comp.threshold->load());
            compressor.setRatio (comp.ratio->load());
            compressor.process (ctx);
            buffer.applyGain (juce::Decibels::decibelsToGain (comp.makeup->load()));
        }
    }
}
