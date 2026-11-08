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

// Draws the editor off-screen with a few demo modulations while a note plays.
static int screenshot (const juce::File& file, bool matrixPage)
{
    LumenProcessor proc;
    using namespace lumen::param;
    auto slot = [&proc] (int s, int src, const juce::String& targetId, float amt)
    {
        setParam (proc, mod (s, "src"), (float) src);
        setParam (proc, mod (s, "tgt"), (float) modTargetChoiceFor (targetId));
        setParam (proc, mod (s, "amt"), amt);
    };
    slot (0, srcLfo1, osc (0, "specCut"), 0.3f);
    setParam (proc, osc (0, "mode"), 1.0f);              // Additive
    setParam (proc, osc (0, "harmonics"), 96.0f);
    setParam (proc, osc (0, "specFilter"), 1.0f);        // Lowpass
    setParam (proc, osc (0, "specCut"), 0.45f);
    setParam (proc, osc (0, "specRes"), 0.6f);
    setParam (proc, osc (0, "harmonize"), 5.0f);         // Power chord
    setParam (proc, osc (0, "harmMix"), 0.4f);
    slot (1, srcModEnv, filter (0, "cutoff"), 0.4f);
    slot (2, srcVelocity, osc (0, "level"), -0.3f);
    slot (3, srcLfo2, filter (0, "res"), 0.5f);
    slot (4, srcModWheel, osc (1, "detune"), 0.6f);
    setParam (proc, osc (1, "on"), 1.0f);
    setParam (proc, osc (1, "unison"), 5.0f);
    setParam (proc, env (2, "decay"), 2.0f);
    setParam (proc, lfo (1, "shape"), 4.0f);

    proc.prepareToPlay (48000.0, 256);
    juce::AudioBuffer<float> buf (2, 256);
    for (int b = 0; b < 40; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 57, 0.9f), 0);
        proc.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    editor->setSize (1200, 780);
    if (matrixPage)
        if (auto* tab = dynamic_cast<juce::Button*> (editor->findChildWithID ("matrixTab")))
            tab->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);   // let UI timers run

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat png;
    const bool ok = out.openedOk() && png.writeImageToStream (image, out);
    std::cout << (ok ? "Wrote " : "FAILED to write ") << file.getFullPathName() << "\n";
    return ok ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;

    if (argc >= 3 && juce::String (argv[1]) == "--screenshot")
        return screenshot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]),
                           argc >= 4 && juce::String (argv[3]) == "--matrix");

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
        // Mod matrix: LFO 1 -> cutoff, LFO 2 (S&H) -> Osc A position, Mod Env -> Osc B level
        auto slot = [&proc] (int s, int src, const juce::String& targetId, float amt)
        {
            setParam (proc, mod (s, "src"), (float) src);
            setParam (proc, mod (s, "tgt"), (float) modTargetChoiceFor (targetId));
            setParam (proc, mod (s, "amt"), amt);
        };
        slot (0, srcLfo1, filter (0, "cutoff"), 0.5f);
        slot (1, srcLfo2, osc (0, "pos"), -1.0f);
        slot (2, srcModEnv, osc (1, "level"), 1.0f);
        setParam (proc, lfo (1, "shape"), 4.0f);
        setParam (proc, lfo (0, "rate"), 20.0f);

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
        setParam (proc, mod (0, "src"), (float) srcLfo1);
        setParam (proc, mod (0, "tgt"), (float) modTargetChoiceFor (osc (0, "fine")));
        setParam (proc, mod (0, "amt"), 1.0f);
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

    // 4) Mod matrix has an audible effect: Velocity -> Filter 1 cutoff at -100 % darkens the sound.
    {
        auto rmsWith = [&] (float amount)
        {
            LumenProcessor proc;
            using namespace lumen::param;
            setParam (proc, mod (0, "src"), (float) srcVelocity);
            setParam (proc, mod (0, "tgt"), (float) modTargetChoiceFor (filter (0, "cutoff")));
            setParam (proc, mod (0, "amt"), amount);
            juce::AudioBuffer<float> out (2, (int) (sr * 1.0));
            return render (proc, out, sr, block).rms;
        };
        const double dry = rmsWith (0.0f), dark = rmsWith (-1.0f);
        std::cout << "Velocity->cutoff: rms " << dry << " -> " << dark << "\n";
        check (dark < dry * 0.7, "mod matrix: velocity -> cutoff darkens the sound");
    }

    // 5) Spectral engine (M3)
    {
        using namespace lumen::param;
        auto rmsOf = [] (const juce::AudioBuffer<float>& b, int start, int len)
        {
            double s = 0.0;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = start; i < start + len; ++i)
                    s += (double) b.getSample (ch, i) * b.getSample (ch, i);
            return std::sqrt (s / (2.0 * len));
        };
        auto renderWith = [&] (std::function<void (LumenProcessor&)> setup, juce::AudioBuffer<float>& out)
        {
            LumenProcessor proc;
            setup (proc);
            return render (proc, out, sr, block);
        };

        // a) Spectral mode of a wavetable is as loud as the wave mode (checks iFFT scaling).
        juce::AudioBuffer<float> wave (2, (int) sr), spec (2, (int) sr);
        auto rWave = renderWith ([] (LumenProcessor&) {}, wave);
        auto rSpec = renderWith ([] (LumenProcessor& p) { setParam (p, osc (0, "spectral"), 1.0f); }, spec);
        std::cout << "Wave vs spectral mode rms: " << rWave.rms << " vs " << rSpec.rms << "\n";
        check (rSpec.finite && rSpec.rms > rWave.rms * 0.75 && rSpec.rms < rWave.rms * 1.33, "spectral mode matches wave mode loudness");

        // b) Additive oscillator
        juce::AudioBuffer<float> add (2, (int) sr);
        auto rAdd = renderWith ([] (LumenProcessor& p) { setParam (p, osc (0, "mode"), 1.0f); }, add);
        std::cout << "Additive: peak " << rAdd.peak << ", rms " << rAdd.rms << "\n";
        check (rAdd.finite && rAdd.rms > 0.01 && rAdd.peak < 1.0f, "additive: audible, finite, no clipping");

        // c) Spectral low-pass darkens
        juce::AudioBuffer<float> lp (2, (int) sr), noLp (2, (int) sr);
        auto rLp = renderWith ([] (LumenProcessor& p)
        {
            setParam (p, osc (0, "mode"), 1.0f);
            setParam (p, osc (0, "specFilter"), 1.0f);
            setParam (p, osc (0, "specCut"), 0.15f);
            setParam (p, filter (0, "on"), 0.0f);
        }, lp);
        auto rNoLp = renderWith ([] (LumenProcessor& p) { setParam (p, osc (0, "mode"), 1.0f); setParam (p, filter (0, "on"), 0.0f); }, noLp);
        // High-frequency content: RMS of the first difference (a crude high-pass).
        auto hfRms = [] (const juce::AudioBuffer<float>& b)
        {
            double s = 0.0;
            for (int i = 1; i < b.getNumSamples(); ++i)
            {
                const double d = b.getSample (0, i) - b.getSample (0, i - 1);
                s += d * d;
            }
            return std::sqrt (s / b.getNumSamples());
        };
        const double hfDry = hfRms (noLp), hfLp = hfRms (lp);
        std::cout << "Spectral LP: high-frequency rms " << hfDry << " -> " << hfLp << " (overall " << rNoLp.rms << " -> " << rLp.rms << ")\n";
        check (hfLp < hfDry * 0.3, "spectral filter: low-pass removes high frequencies");

        // d) Blur makes the attack swell in
        juce::AudioBuffer<float> blurred (2, (int) sr);
        renderWith ([] (LumenProcessor& p) { setParam (p, osc (0, "mode"), 1.0f); setParam (p, osc (0, "blur"), 1.0f); }, blurred);
        const int early = (int) (0.05 * sr);
        const double eDry = rmsOf (add, 0, early), eBlur = rmsOf (blurred, 0, early);
        std::cout << "First 50 ms rms: no blur " << eDry << ", blur " << eBlur << "\n";
        check (eBlur < eDry * 0.5, "blur: attack swells in");

        // e) Stretch (sine bank) and harmonize
        juce::AudioBuffer<float> st (2, (int) sr);
        auto rSt = renderWith ([] (LumenProcessor& p)
        {
            setParam (p, osc (0, "mode"), 1.0f);
            setParam (p, osc (0, "stretch"), 0.6f);
            setParam (p, osc (0, "harmonize"), 3.0f);   // -Octave
        }, st);
        std::cout << "Stretch + harmonize: peak " << rSt.peak << ", rms " << rSt.rms << "\n";
        check (rSt.finite && rSt.rms > 0.01 && rSt.peak < 1.0f, "stretch + harmonize: audible, finite, no clipping");

        // f) CPU worst cases
        auto cpu = [&] (const juce::String& label, std::function<void (LumenProcessor&)> setup)
        {
            LumenProcessor proc;
            setup (proc);
            juce::AudioBuffer<float> out (2, (int) (sr * 2.5));
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            auto r = render (proc, out, sr, block);
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            std::cout << label << ": " << juce::String (100.0 * ms / 2500.0, 1) << "% of one core\n";
            check (r.finite, label + ": finite");
        };
        auto heavy = [] (LumenProcessor& p, bool stretched)
        {
            for (int i = 0; i < numOscs; ++i)
            {
                setParam (p, osc (i, "on"), 1.0f);
                setParam (p, osc (i, "mode"), 1.0f);
                setParam (p, osc (i, "harmonics"), 255.0f);
                setParam (p, osc (i, "unison"), 8.0f);
                setParam (p, osc (i, "specFilter"), 1.0f);
                setParam (p, osc (i, "blur"), 0.5f);
                if (stretched) setParam (p, osc (i, "stretch"), 0.3f);
            }
            setParam (p, mod (0, "src"), (float) srcLfo1);
            setParam (p, mod (0, "tgt"), (float) modTargetChoiceFor (osc (0, "tilt")));
            setParam (p, mod (0, "amt"), 0.5f);
        };
        cpu ("CPU spectral (4 notes x 3 osc x 8 unison, 255 harmonics)", [&] (LumenProcessor& p) { heavy (p, false); });
        cpu ("CPU stretched (4 notes x 3 osc x 8 unison, shared 96-partial banks)", [&] (LumenProcessor& p) { heavy (p, true); });

        // g) Stretch now supports unison: wider stereo image than without.
        auto sideRatio = [&] (int unison)
        {
            juce::AudioBuffer<float> out (2, (int) sr);
            renderWith ([unison] (LumenProcessor& p)
            {
                setParam (p, osc (0, "mode"), 1.0f);
                setParam (p, osc (0, "stretch"), 0.4f);
                setParam (p, osc (0, "unison"), (float) unison);
                setParam (p, osc (0, "detune"), 0.6f);
            }, out);
            double side = 0.0, mid = 0.0;
            for (int i = 0; i < out.getNumSamples(); ++i)
            {
                const double l = out.getSample (0, i), r = out.getSample (1, i);
                side += (l - r) * (l - r);
                mid  += (l + r) * (l + r);
            }
            return std::sqrt (side / juce::jmax (1.0e-12, mid));
        };
        const double mono = sideRatio (1), wide = sideRatio (6);
        std::cout << "Stretch side/mid: unison 1 = " << mono << ", unison 6 = " << wide << "\n";
        check (wide > mono + 0.1, "stretch + unison: unison widens the sound");
    }

    // 6) Global pitch: +12 st doubles the frequency (zero crossings of a pure sine at A3 = 220 Hz).
    {
        using namespace lumen::param;
        LumenProcessor proc;
        setParam (proc, osc (0, "pos"), 0.0f);        // Basic Shapes frame 0 = sine
        setParam (proc, filter (0, "on"), 0.0f);
        setParam (proc, pitch, 12.0f);
        proc.prepareToPlay (sr, block);

        juce::AudioBuffer<float> buf (2, block);
        int crossings = 0;
        float last = 0.0f;
        const int blocks = (int) sr / block;
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), 0);
            proc.processBlock (buf, midi);
            for (int i = 0; i < block; ++i)
            {
                const float s = buf.getSample (0, i);
                if (b > 4 && ((s >= 0.0f) != (last >= 0.0f))) ++crossings;
                last = s;
            }
        }
        const double seconds = (double) (blocks - 5) * block / sr;
        const double hz = crossings / 2.0 / seconds;
        std::cout << "Pitch +12 on A3: measured " << hz << " Hz\n";
        check (std::abs (hz - 440.0) < 5.0, "global pitch: +12 semitones = 440 Hz");
    }

    std::cout << (failures == 0 ? "ALL PASSED\n" : "FAILURES\n");
    return failures == 0 ? 0 : 1;
}
