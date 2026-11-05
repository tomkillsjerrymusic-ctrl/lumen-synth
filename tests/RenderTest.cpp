// Offline render test: plays a chord through the real processor, checks the
// output is sane, and writes build/render-test.wav for listening.
#include "PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <iostream>

namespace
{
    void setParam (LumenProcessor& p, const juce::String& id, float realValue)
    {
        auto* param = p.apvts.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (realValue));
    }

    struct Result { float peak = 0.0f; double rms = 0.0; bool finite = true; };

    Result render (LumenProcessor& proc, juce::AudioBuffer<float>& out, double sr, int block)
    {
        proc.prepareToPlay (sr, block);
        const int total = out.getNumSamples();
        const int noteOffAt = (int) (sr * 1.5);
        const int notes[] = { 48, 55, 60, 64 };

        juce::AudioBuffer<float> buf (2, block);
        Result r;
        double sumSq = 0.0;

        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin (block, total - pos);
            buf.setSize (2, n, false, false, true);
            juce::MidiBuffer midi;
            if (pos == 0)
                for (auto nn : notes) midi.addEvent (juce::MidiMessage::noteOn (1, nn, 0.8f), 0);
            if (pos <= noteOffAt && noteOffAt < pos + n)
                for (auto nn : notes) midi.addEvent (juce::MidiMessage::noteOff (1, nn), noteOffAt - pos);

            proc.processBlock (buf, midi);

            for (int ch = 0; ch < 2; ++ch)
            {
                out.copyFrom (ch, pos, buf, ch, 0, n);
                for (int i = 0; i < n; ++i)
                {
                    const float s = buf.getSample (ch, i);
                    if (! std::isfinite (s)) r.finite = false;
                    r.peak = juce::jmax (r.peak, std::abs (s));
                    sumSq += (double) s * s;
                }
            }
        }
        r.rms = std::sqrt (sumSq / (2.0 * total));
        return r;
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juce;
    constexpr double sr = 48000.0;
    constexpr int block = 256;
    int failures = 0;

    auto check = [&failures] (bool ok, const juce::String& what)
    {
        std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << "\n";
        if (! ok) ++failures;
    };

    // 1) Default patch
    {
        LumenProcessor proc;
        juce::AudioBuffer<float> out (2, (int) (sr * 2.5));
        auto r = render (proc, out, sr, block);
        std::cout << "Default patch: peak " << r.peak << ", rms " << r.rms << "\n";
        check (r.finite, "no NaN/inf");
        check (r.rms > 0.01, "audible output");
        check (r.peak < 1.0f, "no clipping");

        // Tail after release should decay to silence
        float tail = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            tail = juce::jmax (tail, out.getMagnitude (ch, out.getNumSamples() - 4800, 4800));
        check (tail < 1.0e-3f, "release decays to silence");

        juce::File wav = juce::File::getCurrentWorkingDirectory().getChildFile ("build/render-test.wav");
        wav.deleteFile();
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::OutputStream> stream (wav.createOutputStream());
        const auto options = juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (24);
        if (stream != nullptr)
            if (auto writer = fmt.createWriterFor (stream, options))
            {
                writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
                std::cout << "Wrote " << wav.getFullPathName() << "\n";
            }
    }

    // 2) Stress patch: all oscillators, 8-voice unison, both filters parallel with drive, LFOs on
    {
        LumenProcessor proc;
        using namespace lumen::param;
        for (int i = 0; i < numOscs; ++i)
        {
            setParam (proc, osc (i, "on"), 1.0f);
            setParam (proc, osc (i, "unison"), 8.0f);
            setParam (proc, osc (i, "detune"), 0.6f);
            setParam (proc, osc (i, "table"), (float) i + 1.0f);
            setParam (proc, osc (i, "pos"), 0.5f);
        }
        setParam (proc, filter (1, "on"), 1.0f);
        setParam (proc, filter (0, "drive"), 1.0f);
        setParam (proc, filter (0, "res"), 1.0f);
        setParam (proc, filter (0, "env"), 1.0f);
        setParam (proc, filterRouting, 1.0f);
        setParam (proc, lfo (0, "dest"), 2.0f);  setParam (proc, lfo (0, "amount"), 1.0f);
        setParam (proc, lfo (1, "dest"), 3.0f);  setParam (proc, lfo (1, "amount"), -1.0f);
        setParam (proc, lfo (1, "shape"), 4.0f);

        juce::AudioBuffer<float> out (2, (int) (sr * 2.5));
        const auto start = juce::Time::getMillisecondCounterHiRes();
        auto r = render (proc, out, sr, block);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;

        std::cout << "Stress patch (4 notes x 3 osc x 8 unison): peak " << r.peak << ", rms " << r.rms
                  << ", " << juce::String (ms, 1) << " ms for 2500 ms of audio ("
                  << juce::String (100.0 * ms / 2500.0, 1) << "% of one core)\n";
        check (r.finite, "stress: no NaN/inf");
        check (r.rms > 0.01, "stress: audible output");
    }

    // 3) Extreme pitch: highest notes with every pitch offset at max (regression: out-of-bounds read)
    {
        LumenProcessor proc;
        using namespace lumen::param;
        for (int i = 0; i < numOscs; ++i)
        {
            setParam (proc, osc (i, "on"), 1.0f);
            setParam (proc, osc (i, "oct"), 3.0f);
            setParam (proc, osc (i, "semi"), 12.0f);
            setParam (proc, osc (i, "unison"), 8.0f);
            setParam (proc, osc (i, "detune"), 1.0f);
        }
        setParam (proc, lfo (0, "dest"), 1.0f);
        setParam (proc, lfo (0, "amount"), 1.0f);
        setParam (proc, bendRange, 24.0f);

        proc.prepareToPlay (sr, block);
        juce::AudioBuffer<float> buf (2, block);
        bool finite = true;
        for (int b = 0; b < 200; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
            {
                midi.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0);
                for (int nn = 100; nn < 128; ++nn)
                    midi.addEvent (juce::MidiMessage::noteOn (1, nn, 1.0f), 0);
            }
            proc.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    finite = finite && std::isfinite (buf.getSample (ch, i));
        }
        check (finite, "extreme pitch: no crash, no NaN/inf");
    }

    std::cout << (failures == 0 ? "ALL PASSED\n" : "FAILURES\n");
    return failures == 0 ? 0 : 1;
}
