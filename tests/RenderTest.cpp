// Offline render test: plays a chord through the real processor, checks the
// output is sane, and writes build/render-test.wav for listening.
#include "PluginProcessor.h"
#include "dsp/ImpulseResponses.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <functional>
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

// 2 s test tone at 220 Hz: 12 harmonics at 1/k whose upper harmonics fade
// out over time (bright -> dark), with a short fade-in/out.
static juce::AudioBuffer<float> makeTestTone (double sr)
{
    const int len = (int) (sr * 2.0);
    juce::AudioBuffer<float> b (1, len);
    for (int i = 0; i < len; ++i)
    {
        const double t = i / sr;
        const double darken = t / 2.0;   // 0 -> 1
        double s = 0.0;
        for (int k = 1; k <= 12; ++k)
        {
            const double fade = k == 1 ? 1.0 : std::pow (1.0 - 0.9 * darken, k - 1);
            s += (1.0 / k) * fade * std::sin (juce::MathConstants<double>::twoPi * 220.0 * k * t);
        }
        const double env = juce::jmin (1.0, t / 0.01) * juce::jmin (1.0, (2.0 - t) / 0.01);
        b.setSample (0, i, (float) (0.4 * s * env));
    }
    return b;
}

// Draws the editor off-screen with a few demo modulations while a note plays.
static int screenshot (const juce::File& file, int page, const juce::String& preset)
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

    if (preset.isNotEmpty())
    {
        auto& pm = proc.getPresets();
        for (int i = 0; i < pm.getNumFactoryPresets(); ++i)
            if (pm.getFactoryName (i) == preset)
                pm.loadFactory (i);
        for (int b = 0; b < 40; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 57, 0.9f), 0);
            proc.processBlock (buf, midi);
        }
    }

    if (preset == "fxdemo")   // every effect and the arpeggiator on, for the FX page
    {
        for (auto* unit : { "Dist", "Eq", "Chorus", "Phaser", "Delay", "Reverb", "Conv", "Comp" })
            setParam (proc, fx (unit, "on"), 1.0f);
        setParam (proc, fx ("Conv", "space"), 2.0f);   // Cathedral
        setParam (proc, loop ("on"), 1.0f);
        setParam (proc, loop ("rec"), 1.0f);
        setParam (proc, arp ("on"), 1.0f);
        setParam (proc, arp ("octaves"), 2.0f);
        setParam (proc, fx ("Dist", "drive"), 0.55f);
        setParam (proc, fx ("Eq", "low"), 5.0f);
        setParam (proc, fx ("Eq", "mid"), -6.0f);
        setParam (proc, fx ("Eq", "high"), 4.0f);
        setParam (proc, fx ("Delay", "feedback"), 0.6f);
        for (int b = 0; b < 900; ++b)   // ~4.8 s: the looper is part-way through recording its first pass
        {
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 57, 0.9f), 0);
            proc.processBlock (buf, midi);
        }
    }

    if (preset == "resynth")
    {
        juce::String err;
        proc.setResynth (0, lumen::resynth::analyse (makeTestTone (48000.0), 48000.0, "test tone", err));
        setParam (proc, osc (0, "mode"), 2.0f);
        setParam (proc, osc (0, "pos"), 0.0f);
        setParam (proc, osc (0, "specFilter"), 0.0f);
        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        proc.processBlock (buf, off);
        for (int b = 0; b < 160; ++b)   // ~0.85 s into the sample
        {
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 57, 0.9f), 0);
            proc.processBlock (buf, midi);
        }
    }

    // "tables 12 13 4": show three wavetables (by index) on oscillators A, B, C.
    if (preset.startsWith ("tables"))
    {
        const auto ids = juce::StringArray::fromTokens (preset.fromFirstOccurrenceOf ("tables", false, false).trim(), " ", "");
        for (int i = 0; i < juce::jmin (3, ids.size()); ++i)
        {
            setParam (proc, osc (i, "on"), 1.0f);
            setParam (proc, osc (i, "mode"), 0.0f);
            setParam (proc, osc (i, "table"), (float) ids[i].getIntValue());
            setParam (proc, osc (i, "pos"), 0.6f);
        }
    }

    proc.lastEditorPage = page;
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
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

    // --screenshot out.png [page 0..3: easy, main, fx, matrix] [factory preset name | "resynth" | "tables a b c"]
    if (argc >= 3 && juce::String (argv[1]) == "--screenshot")
        return screenshot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]),
                           argc >= 4 ? juce::String (argv[3]).getIntValue() : 1,
                           argc >= 5 ? juce::String (argv[4]) : juce::String());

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

    // 7) Arpeggiator: 120 bpm, 1/16 = 8 steps per second; Up mode cycles through the chord.
    {
        lumen::Arpeggiator arp;
        arp.prepare (sr);
        lumen::Arpeggiator::Settings s;
        s.on = true; s.mode = 0; s.stepBeats = 0.25; s.octaves = 2; s.gate = 0.5f;

        std::vector<int> notes;
        int offs = 0;
        const int blocks = (int) sr / block;   // 1 second
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                for (int n : { 64, 60, 67 })
                    midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
            arp.process (midi, block, 120.0, s);
            for (const auto meta : midi)
            {
                if (meta.getMessage().isNoteOn())  notes.push_back (meta.getMessage().getNoteNumber());
                if (meta.getMessage().isNoteOff()) ++offs;
            }
        }
        juce::String seq;
        for (auto n : notes) seq << n << " ";
        std::cout << "Arp (Up, 2 oct, 1/16 @120): " << seq << "\n";
        check (notes.size() >= 7 && notes.size() <= 9, "arp: 8 steps per second at 120 bpm 1/16");
        const std::vector<int> expected { 60, 64, 67, 72, 76, 79, 60, 64 };
        check (notes.size() >= 8 && std::equal (expected.begin(), expected.end(), notes.begin()), "arp: Up over 2 octaves in order");
        check (offs >= (int) notes.size() - 1, "arp: every step is released (gate)");
    }

    // 8) Effects: each unit on its own stays finite and bounded; delay and reverb leave a tail.
    {
        using namespace lumen::param;
        const char* units[] = { "Dist", "Eq", "Chorus", "Phaser", "Delay", "Reverb", "Comp" };
        for (auto* unit : units)
        {
            LumenProcessor proc;
            setParam (proc, fx (unit, "on"), 1.0f);
            juce::AudioBuffer<float> out (2, (int) (sr * 2.5));
            auto r = render (proc, out, sr, block);
            check (r.finite && r.rms > 0.005 && r.peak < 1.5f, juce::String ("fx ") + unit + ": finite, audible, bounded");
        }

        auto tail = [&] (const char* unit)
        {
            LumenProcessor proc;
            if (unit != nullptr) setParam (proc, fx (unit, "on"), 1.0f);
            setParam (proc, env (0, "release"), 0.01f);
            juce::AudioBuffer<float> out (2, (int) (sr * 2.5));
            render (proc, out, sr, block);
            return out.getRMSLevel (0, (int) (sr * 1.6), (int) (sr * 0.5));   // 0.1 s after release
        };
        const float dry = tail (nullptr), delay = tail ("Delay"), reverb = tail ("Reverb");
        std::cout << "Tail rms after release: dry " << dry << ", delay " << delay << ", reverb " << reverb << "\n";
        check (delay > dry * 10.0f + 1.0e-5f, "fx delay: repeats after the note ends");
        check (reverb > dry * 10.0f + 1.0e-5f, "fx reverb: tail after the note ends");
    }

    // 9) Factory presets: every parameter id and mod target exists, each renders cleanly.
    {
        LumenProcessor probe;
        int badIds = 0, badTargets = 0;
        for (const auto& preset : lumen::factoryPresets())
            for (const auto& [id, value] : preset.values)
            {
                if (probe.apvts.getParameter (id) == nullptr) { ++badIds; std::cout << "    unknown id in " << preset.name << ": " << id << "\n"; }
                if (id.endsWith ("_tgt") && value < 1.0f)     { ++badTargets; std::cout << "    no target in " << preset.name << ": " << id << "\n"; }
            }
        check (badIds == 0, "presets: all parameter ids exist");
        check (badTargets == 0, "presets: all modulation targets resolve");

        int clean = 0;
        const int count = probe.getPresets().getNumFactoryPresets();
        for (int i = 0; i < count; ++i)
        {
            LumenProcessor proc;
            proc.getPresets().loadFactory (i);
            juce::AudioBuffer<float> out (2, (int) (sr * 2.5));
            auto r = render (proc, out, sr, block);
            const bool ok = r.finite && r.rms > 0.003 && r.peak < 1.2f;
            std::cout << "    " << (ok ? "ok  " : "BAD ") << proc.getPresets().getCurrentName()
                      << ": peak " << juce::String (r.peak, 3) << ", rms " << juce::String (r.rms, 4) << "\n";
            clean += ok ? 1 : 0;
        }
        check (clean == count, "presets: all " + juce::String (count) + " factory presets render cleanly");
    }

    // 10) State round trip (projects / user presets)
    {
        using namespace lumen::param;
        LumenProcessor a;
        a.getPresets().loadFactory (5);
        setParam (a, osc (1, "detune"), 0.77f);
        a.apvts.state.setProperty (macroNameProperty (2), "My Macro", nullptr);
        juce::MemoryBlock blob;
        a.getStateInformation (blob);

        LumenProcessor b;
        b.setStateInformation (blob.getData(), (int) blob.getSize());
        const float detune = b.apvts.getRawParameterValue (osc (1, "detune"))->load();
        check (std::abs (detune - 0.77f) < 0.001f
               && b.apvts.state.getProperty (macroNameProperty (2)).toString() == "My Macro"
               && b.getPresets().getCurrentName() == a.getPresets().getCurrentName(),
               "state: parameters, macro names and preset name survive save/load");
    }

    // 14) v0.5: voice modes, glide, unison width, LFO tempo sync
    {
        using namespace lumen::param;
        struct Ev { int atBlock; juce::MidiMessage msg; };
        struct Measured { double hz = 0.0, rms = 0.0; int voices = 0; juce::AudioBuffer<float> audio; };

        // Plays the events on a pure sine patch and measures pitch / level over blocks [from, to).
        auto run = [&] (const std::function<void (LumenProcessor&)>& setup, const std::vector<Ev>& events, int from, int to)
        {
            LumenProcessor proc;
            setParam (proc, osc (0, "pos"), 0.0f);       // sine
            setParam (proc, filter (0, "on"), 0.0f);
            setup (proc);
            proc.prepareToPlay (sr, block);

            Measured m;
            m.audio.setSize (2, (to - from) * block);
            juce::AudioBuffer<float> buf (2, block);
            int crossings = 0;
            float last = 0.0f;
            double sumSq = 0.0;
            for (int b = 0; b < to; ++b)
            {
                juce::MidiBuffer midi;
                for (const auto& e : events)
                    if (e.atBlock == b) midi.addEvent (e.msg, 0);
                proc.processBlock (buf, midi);
                if (b < from)
                    continue;
                for (int ch = 0; ch < 2; ++ch)
                    m.audio.copyFrom (ch, (b - from) * block, buf, ch, 0, block);
                for (int i = 0; i < block; ++i)
                {
                    const float v = buf.getSample (0, i);
                    if ((v >= 0.0f) != (last >= 0.0f)) ++crossings;
                    last = v;
                    sumSq += (double) v * v;
                }
            }
            const double seconds = (double) (to - from) * block / sr;
            m.hz = crossings / 2.0 / seconds;
            m.rms = std::sqrt (sumSq / ((to - from) * block));
            m.voices = proc.activeVoices.load();
            return m;
        };
        auto on  = [] (int b, int note) { return Ev { b, juce::MidiMessage::noteOn (1, note, 0.8f) }; };
        auto off = [] (int b, int note) { return Ev { b, juce::MidiMessage::noteOff (1, note) }; };
        auto modeIs = [] (VoiceMode m) { return [m] (LumenProcessor& p) { setParam (p, voiceMode, (float) (int) m); }; };
        const int bps = (int) sr / block;   // blocks per second

        // a) Two overlapping keys: Poly = 2 voices, Mono = 1 voice at the new pitch (E4 = 329.6 Hz).
        const auto poly = run (modeIs (VoiceMode::Poly), { on (0, 57), on (20, 64) }, 40, 40 + bps);
        const auto mono = run (modeIs (VoiceMode::Mono), { on (0, 57), on (20, 64) }, 40, 40 + bps);
        std::cout << "Voice modes: poly " << poly.voices << " voices, mono " << mono.voices << " voice at " << mono.hz << " Hz\n";
        check (poly.voices == 2, "voice mode Poly: overlapping keys play together");
        check (mono.voices == 1 && std::abs (mono.hz - 329.63) < 4.0, "voice mode Mono: one voice, moves to the new key");

        // b) Releasing the top key falls back to the key still held (A3 = 220 Hz); releasing all ends the note.
        const auto back = run (modeIs (VoiceMode::Mono), { on (0, 57), on (20, 64), off (40, 64) }, 60, 60 + bps);
        check (back.voices == 1 && std::abs (back.hz - 220.0) < 3.0, "voice mode Mono: releasing a key returns to the held key");
        const auto done = run (modeIs (VoiceMode::Mono), { on (0, 57), on (20, 64), off (40, 64), off (50, 57) }, 50 + 2 * bps, 50 + 2 * bps + 10);
        check (done.voices == 0 && done.rms < 1.0e-4, "voice mode Mono: releasing every key ends the note");

        // c) Legato does not restart the envelopes; Mono does. (Amp env decays to silence first.)
        auto pluck = [] (VoiceMode m)
        {
            return [m] (LumenProcessor& p)
            {
                setParam (p, voiceMode, (float) (int) m);
                setParam (p, env (0, "decay"), 0.05f);
                setParam (p, env (0, "sustain"), 0.0f);
            };
        };
        const auto legato  = run (pluck (VoiceMode::Legato), { on (0, 57), on (bps, 64) }, bps + 1, bps + 8);
        const auto retrig  = run (pluck (VoiceMode::Mono),   { on (0, 57), on (bps, 64) }, bps + 1, bps + 8);
        std::cout << "Legato second key rms " << legato.rms << ", Mono " << retrig.rms << "\n";
        check (legato.rms < 1.0e-3 && retrig.rms > 0.01, "voice mode Legato: overlapping keys do not retrigger, Mono does");

        // d) Glide: an octave jump with 0.5 s glide is still in between shortly after, and arrives.
        auto gliding = [] (LumenProcessor& p) { setParam (p, voiceMode, (float) (int) VoiceMode::Mono); setParam (p, glide, 0.5f); };
        const auto mid     = run (gliding, { on (0, 45), on (bps / 2, 57) }, bps / 2 + 4, bps / 2 + 14);
        const auto arrived = run (gliding, { on (0, 45), on (bps / 2, 57) }, bps / 2 + 2 * bps, bps / 2 + 3 * bps);
        std::cout << "Glide A2 -> A3: " << mid.hz << " Hz shortly after, " << arrived.hz << " Hz at the end\n";
        check (mid.hz > 115.0 && mid.hz < 205.0, "glide: pitch slides between the notes");
        check (std::abs (arrived.hz - 220.0) < 3.0, "glide: arrives at the new note");
        const auto polyGlide = run ([] (LumenProcessor& p) { setParam (p, glide, 0.5f); }, { on (0, 45), off (10, 45), on (bps / 2, 57) }, bps / 2 + 4, bps / 2 + 14);
        check (polyGlide.hz > 115.0 && polyGlide.hz < 205.0, "glide: works in Poly mode from the previous note");

        // e) Unison width: 0 = mono-compatible, 1 = wide; 0.7 is the old fixed value.
        auto side = [&] (float width)
        {
            const auto m = run ([width] (LumenProcessor& p)
            {
                setParam (p, osc (0, "unison"), 6.0f);
                setParam (p, osc (0, "detune"), 0.5f);
                setParam (p, osc (0, "width"), width);
            }, { on (0, 57) }, 4, 4 + bps);
            double s2 = 0.0, m2 = 0.0;
            for (int i = 0; i < m.audio.getNumSamples(); ++i)
            {
                const double l = m.audio.getSample (0, i), r = m.audio.getSample (1, i);
                s2 += (l - r) * (l - r);
                m2 += (l + r) * (l + r);
            }
            return std::sqrt (s2 / juce::jmax (1.0e-12, m2));
        };
        const double narrow = side (0.0f), wide = side (1.0f);
        std::cout << "Unison width side/mid: 0 = " << narrow << ", 1 = " << wide << "\n";
        check (narrow < 0.01 && wide > 0.2, "unison width: 0 is centred, 1 is wide");

        // f) LFO sync: 1/4 note at 120 bpm is 2 Hz, so it must match a free LFO at 2 Hz
        //    and ignore the Rate knob.
        auto lfoPatch = [] (bool sync, float rate)
        {
            return [sync, rate] (LumenProcessor& p)
            {
                setParam (p, lfo (0, "rate"), rate);
                setParam (p, lfo (0, "sync"), sync ? 1.0f : 0.0f);
                setParam (p, lfo (0, "division"), 4.0f);   // 1/4
                setParam (p, mod (0, "src"), (float) srcLfo1);
                setParam (p, mod (0, "tgt"), (float) modTargetChoiceFor (osc (0, "level")));
                setParam (p, mod (0, "amt"), 0.5f);
            };
        };
        auto difference = [] (const Measured& a, const Measured& b)
        {
            double d = 0.0;
            for (int i = 0; i < a.audio.getNumSamples(); ++i)
            {
                const double x = a.audio.getSample (0, i) - b.audio.getSample (0, i);
                d += x * x;
            }
            return std::sqrt (d / a.audio.getNumSamples());
        };
        const auto free2  = run (lfoPatch (false, 2.0f),  { on (0, 57) }, 0, bps);
        const auto synced = run (lfoPatch (true, 0.05f),  { on (0, 57) }, 0, bps);
        const auto slow   = run (lfoPatch (false, 0.05f), { on (0, 57) }, 0, bps);
        std::cout << "LFO sync: synced vs free 2 Hz diff " << difference (synced, free2) << ", vs free 0.05 Hz " << difference (synced, slow) << "\n";
        check (difference (synced, free2) < 1.0e-4 && difference (synced, slow) > 0.005, "lfo sync: 1/4 at 120 bpm equals 2 Hz and ignores Rate");
    }

    // 15) Every wavetable: finite, audible and not clipping at the start, middle and end
    {
        using namespace lumen::param;
        const auto names = lumen::WavetableBank::names();
        int good = 0;
        for (int t = 0; t < names.size(); ++t)
        {
            bool ok = true;
            for (float pos : { 0.0f, 0.5f, 1.0f })
            {
                LumenProcessor proc;
                setParam (proc, osc (0, "table"), (float) t);
                setParam (proc, osc (0, "pos"), pos);
                juce::AudioBuffer<float> out (2, (int) sr);
                const auto r = render (proc, out, sr, block);
                ok = ok && r.finite && r.rms > 0.003 && r.peak < 1.0f;
                if (! (r.finite && r.rms > 0.003 && r.peak < 1.0f))
                    std::cout << "    " << names[t] << " @ " << pos << ": rms " << r.rms << " peak " << r.peak << "\n";
            }
            good += ok ? 1 : 0;
        }
        check (good == names.size(), "wavetables: all " + juce::String (names.size()) + " tables render cleanly across their range");
    }

    // 16) v0.6: convolution reverb
    {
        using namespace lumen::param;
        const auto spaces = lumen::ir::names();

        // RMS of a 0.5 s window starting `after` seconds after the note is released (at 1.5 s).
        auto tail = [&] (int space, double after, double seconds = 4.5, double* cpu = nullptr)
        {
            LumenProcessor proc;
            if (space >= 0)
            {
                setParam (proc, fx ("Conv", "on"), 1.0f);
                setParam (proc, fx ("Conv", "space"), (float) space);
                setParam (proc, fx ("Conv", "mix"), 1.0f);
            }
            setParam (proc, env (0, "release"), 0.01f);
            juce::AudioBuffer<float> out (2, (int) (sr * seconds));
            const auto start = juce::Time::getMillisecondCounterHiRes();
            const auto r = render (proc, out, sr, block);
            if (cpu != nullptr)
                *cpu = (juce::Time::getMillisecondCounterHiRes() - start) / (seconds * 1000.0) * 100.0;
            return r.finite && r.peak < 1.5f ? out.getRMSLevel (0, (int) (sr * (1.5 + after)), (int) (sr * 0.5)) : -1.0f;
        };

        const float dry = tail (-1, 0.1);
        int good = 0;
        for (int sp = 0; sp < (int) lumen::ir::User; ++sp)
        {
            const float t = tail (sp, 0.1);
            std::cout << "    convolution " << spaces[sp] << ": tail rms " << t << "\n";
            good += t > dry * 10.0f + 1.0e-4f ? 1 : 0;
        }
        check (good == (int) lumen::ir::User, "convolution: every built-in space is finite, bounded and leaves a tail");

        double cpu = 0.0;
        const float cathedral = tail (lumen::ir::Cathedral, 2.0, 4.5, &cpu), room = tail (lumen::ir::Room, 2.0);
        std::cout << "Convolution 2 s after release: cathedral " << cathedral << ", room " << room << "; cathedral render " << cpu << "% of one core (with the synth)\n";
        check (cathedral > room * 20.0f + 1.0e-5f, "convolution: the cathedral rings far longer than the room");
        check (cpu < 25.0, "convolution: a 4.5 s space stays affordable");

        // Your own impulse response: a click and one echo 0.5 s later. It must survive save / load.
        const auto irFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lumen-test-ir.wav");
        {
            juce::AudioBuffer<float> ir (1, (int) (sr * 0.6));
            ir.clear();
            ir.setSample (0, 0, 1.0f);
            ir.setSample (0, (int) (sr * 0.5), 0.8f);
            irFile.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (irFile), sr, 1, 24, {}, 0));
            if (writer != nullptr)
                writer->writeFromAudioSampleBuffer (ir, 0, ir.getNumSamples());
        }
        auto echo = [&] (LumenProcessor& proc)
        {
            setParam (proc, fx ("Conv", "on"), 1.0f);
            setParam (proc, fx ("Conv", "space"), (float) lumen::ir::User);
            setParam (proc, fx ("Conv", "mix"), 1.0f);
            setParam (proc, env (0, "release"), 0.01f);
            juce::AudioBuffer<float> out (2, (int) (sr * 2.5));
            render (proc, out, sr, block);
            // The note ends at 1.5 s: only the 0.5 s echo can still sound at 1.6 .. 1.9 s, nothing after 2.1 s.
            return std::pair<float, float> { out.getRMSLevel (0, (int) (sr * 1.6), (int) (sr * 0.3)), out.getRMSLevel (0, (int) (sr * 2.15), (int) (sr * 0.3)) };
        };
        LumenProcessor a;
        juce::String error;
        const bool loaded = a.loadConvolutionFile (irFile, error);
        const auto [during, after] = echo (a);
        std::cout << "User IR echo: " << during << " during, " << after << " after\n";
        check (loaded && during > 0.01f && after < during * 0.05f, "convolution: a loaded impulse response is what you hear");

        juce::MemoryBlock blob;
        a.getStateInformation (blob);
        LumenProcessor b;
        b.setStateInformation (blob.getData(), (int) blob.getSize());
        const auto [during2, after2] = echo (b);
        check (b.getConvolutionFileName() == "lumen-test-ir" && during2 > 0.01f && after2 < during2 * 0.05f,
               "convolution: the impulse response is restored with the project");
        irFile.deleteFile();
    }

    // 17) v0.6: looper (1 bar at 120 bpm = 2 s)
    {
        using namespace lumen::param;
        LumenProcessor proc;
        setParam (proc, env (0, "release"), 0.01f);
        setParam (proc, loop ("length"), 0.0f);
        setParam (proc, loop ("on"), 1.0f);
        setParam (proc, loop ("rec"), 1.0f);
        proc.prepareToPlay (sr, block);

        const int bps = (int) sr / block;
        juce::AudioBuffer<float> buf (2, block);
        bool finite = true;
        // Runs `seconds` of audio and returns its level; a note sounds during [noteFrom, noteTo) seconds.
        auto run = [&] (double seconds, double noteFrom = -1.0, double noteTo = -1.0)
        {
            double sumSq = 0.0;
            const int blocks = (int) (seconds * bps);
            for (int b = 0; b < blocks; ++b)
            {
                juce::MidiBuffer midi;
                if (b == (int) (noteFrom * bps)) midi.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), 0);
                if (b == (int) (noteTo * bps))   midi.addEvent (juce::MidiMessage::noteOff (1, 57), 0);
                proc.processBlock (buf, midi);
                for (int i = 0; i < block; ++i)
                {
                    const float v = buf.getSample (0, i);
                    finite = finite && std::isfinite (v);
                    sumSq += (double) v * v;
                }
            }
            return std::sqrt (sumSq / juce::jmax (1, blocks * block));
        };

        const double played  = run (1.0, 0.0, 0.9);   // first half of the bar: a note, recorded
        const double silence = run (1.0);             // second half: nothing
        setParam (proc, loop ("rec"), 0.0f);
        const double loopA = run (1.0), loopB = run (1.0);   // second time round: the loop alone
        std::cout << "Looper: played " << played << ", then " << silence << "; loop plays " << loopA << ", then " << loopB << "\n";
        check (finite && loopA > played * 0.8 && loopA < played * 1.2 && loopB < played * 0.05,
               "looper: plays back what was recorded, in time");

        setParam (proc, loop ("rec"), 1.0f);          // overdub the silent half
        run (1.0);
        const double dub = run (1.0, 0.0, 0.9);
        setParam (proc, loop ("rec"), 0.0f);
        const double a2 = run (1.0), b2 = run (1.0);
        check (dub > played * 0.5 && a2 > played * 0.8 && b2 > played * 0.8, "looper: overdub adds to the loop without erasing it");

        setParam (proc, loop ("on"), 0.0f);
        run (0.1);
        const double off = run (1.0);
        setParam (proc, loop ("on"), 1.0f);
        const double again = run (1.0);
        check (off < played * 0.01 && again > played * 0.8, "looper: off is silent and keeps the loop");

        proc.clearLoop();
        run (0.1);
        check (run (1.0) < played * 0.01 && finite, "looper: Clear erases the loop");
    }

    // 13) Parameter freeze: saved projects identify parameters by ID and store
    //     choices by index, so released IDs, ranges and choice orders must never
    //     change. New parameters / appended choices are fine.
    {
        LumenProcessor proc;
        auto describe = [] (juce::RangedAudioParameter* p)
        {
            juce::String line = p->getParameterID() + "|";
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
                line << "choice|" << c->choices.joinIntoString (";");
            else if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr)
                line << "bool|";
            else if (auto* i = dynamic_cast<juce::AudioParameterInt*> (p))
                line << "int|" << i->getRange().getStart() << ";" << i->getRange().getEnd();
            else
            {
                const auto& r = p->getNormalisableRange();
                line << "float|" << r.start << ";" << r.end << ";" << r.skew;
            }
            return line;
        };

        std::map<juce::String, juce::String> current;
        for (auto* p : proc.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                current[rp->getParameterID()] = describe (rp);

        const auto snapshotFile = juce::File (__FILE__).getSiblingFile ("parameters.snapshot");
        if (! snapshotFile.existsAsFile())
        {
            juce::StringArray lines;
            for (auto& [id, line] : current)
                lines.add (line);
            snapshotFile.replaceWithText (lines.joinIntoString ("\n") + "\n");
            std::cout << "Parameter snapshot created with " << lines.size() << " parameters: " << snapshotFile.getFullPathName() << "\n";
        }
        else
        {
            juce::StringArray lines;
            lines.addLines (snapshotFile.loadFileAsString());
            lines.removeEmptyStrings();
            int broken = 0;
            for (const auto& line : lines)
            {
                const auto id = line.upToFirstOccurrenceOf ("|", false, false);
                auto it = current.find (id);
                if (it == current.end()) { std::cout << "    REMOVED: " << id << "\n"; ++broken; continue; }

                const auto oldType = line.fromFirstOccurrenceOf ("|", false, false).upToFirstOccurrenceOf ("|", false, false);
                const auto newType = it->second.fromFirstOccurrenceOf ("|", false, false).upToFirstOccurrenceOf ("|", false, false);
                const auto oldSpec = line.fromLastOccurrenceOf ("|", false, false);
                const auto newSpec = it->second.fromLastOccurrenceOf ("|", false, false);

                const bool ok = oldType == newType
                             && (oldType == "choice" ? newSpec.startsWith (oldSpec) : newSpec == oldSpec);
                if (! ok) { std::cout << "    CHANGED: " << line << "  ->  " << it->second << "\n"; ++broken; }
            }
            const int added = (int) current.size() - (lines.size() - 0);
            std::cout << "Parameter freeze: " << lines.size() << " frozen, " << juce::jmax (0, added) << " new\n";
            check (broken == 0, "parameters: no frozen ID, range or choice order changed (saved projects stay compatible)");
        }
    }

    // 12) Benchmark: realistic presets at full polyphony (16 notes held for 2 s, 48 kHz, 256-sample blocks)
    {
        const char* names[] = { "Super Saw Lead", "Blur Pad", "Formant Choir", "Glass Bells", "Reese Growl", "Frozen Air" };
        for (auto* name : names)
        {
            LumenProcessor proc;
            auto& pm = proc.getPresets();
            for (int i = 0; i < pm.getNumFactoryPresets(); ++i)
                if (pm.getFactoryName (i) == name)
                    pm.loadFactory (i);
            proc.prepareToPlay (sr, block);

            juce::AudioBuffer<float> buf (2, block);
            const int blocks = (int) (2.0 * sr) / block;
            double ms = 0.0;
            bool finite = true;
            for (int b = 0; b < blocks; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)
                    for (int n = 0; n < 16; ++n)
                        midi.addEvent (juce::MidiMessage::noteOn (1, 40 + n * 2, 0.8f), 0);
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                proc.processBlock (buf, midi);
                ms += juce::Time::getMillisecondCounterHiRes() - t0;
                finite = finite && std::isfinite (buf.getSample (0, 0));
            }
            std::cout << "BENCH 16 voices, " << juce::String (name).paddedRight (' ', 15) << ": "
                      << juce::String (100.0 * ms / 2000.0, 1) << "% of one core\n";
            check (finite, juce::String ("bench ") + name + ": finite");
        }
    }

    // 11) Resynthesis
    {
        using namespace lumen::param;
        auto tone = makeTestTone (sr);
        juce::String error;
        auto data = lumen::resynth::analyse (tone, sr, "test tone", error);
        check (data != nullptr, "resynth: analysis succeeds (" + error + ")");
        if (data != nullptr)
        {
            const float* early = data->frame (2);
            const float* late  = data->frame (data->numFrames - 3);
            std::cout << "Resynth: f0 " << data->f0 << " Hz, root " << data->rootNote() << ", " << data->numFrames
                      << " frames over " << data->duration() << " s; early h2/h1 " << early[2] / early[1]
                      << ", h3/h1 " << early[3] / early[1] << ", late h3/h1 " << late[3] / late[1] << "\n";
            check (std::abs (data->f0 - 220.0) < 2.0 && data->pitched && data->rootNote() == 57, "resynth: detects 220 Hz (A3) as the root");
            check (std::abs (early[2] / early[1] - 0.5f) < 0.08f && std::abs (early[3] / early[1] - 0.33f) < 0.08f,
                   "resynth: harmonic levels match the source (1/k)");
            check (late[3] / late[1] < early[3] / early[1] * 0.5f, "resynth: captures the spectrum changing over time");
            check (std::abs (data->duration() - 2.0) < 0.1, "resynth: duration matches the sample");

            // Noise has no pitch
            juce::AudioBuffer<float> noise (1, (int) sr);
            juce::Random rng (7);
            for (int i = 0; i < noise.getNumSamples(); ++i)
                noise.setSample (0, i, rng.nextFloat() * 2.0f - 1.0f);
            auto n = lumen::resynth::analyse (noise, sr, "noise", error);
            check (n != nullptr && ! n->pitched, "resynth: white noise is reported as unpitched");

            // Playing it: A4 sounds at 440 Hz, and the playhead moves (brightness falls over time).
            LumenProcessor proc;
            proc.setResynth (0, data);
            setParam (proc, osc (0, "mode"), 2.0f);
            setParam (proc, osc (0, "pos"), 0.0f);   // play from the start
            setParam (proc, filter (0, "on"), 0.0f);
            setParam (proc, env (0, "sustain"), 1.0f);
            proc.prepareToPlay (sr, block);

            juce::AudioBuffer<float> out (2, (int) (sr * 2.0));
            juce::AudioBuffer<float> buf (2, block);
            for (int pos = 0; pos + block <= out.getNumSamples(); pos += block)
            {
                juce::MidiBuffer midi;
                if (pos == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 69, 0.8f), 0);
                proc.processBlock (buf, midi);
                for (int ch = 0; ch < 2; ++ch)
                    out.copyFrom (ch, pos, buf, ch, 0, block);
            }

            int crossings = 0;
            for (int i = (int) (0.1 * sr); i < (int) (0.6 * sr); ++i)
                if ((out.getSample (0, i) >= 0.0f) != (out.getSample (0, i - 1) >= 0.0f))
                    ++crossings;
            const double hz = crossings / 2.0 / 0.5;
            auto hf = [&out] (int start, int len)
            {
                double s = 0.0, e = 0.0;
                for (int i = start + 1; i < start + len; ++i)
                {
                    const double d = out.getSample (0, i) - out.getSample (0, i - 1);
                    s += d * d;
                    e += (double) out.getSample (0, i) * out.getSample (0, i);
                }
                return std::sqrt (s / juce::jmax (1.0e-12, e));   // brightness: HF energy relative to level
            };
            const double bright0 = hf ((int) (0.1 * sr), (int) (0.3 * sr)), bright1 = hf ((int) (1.6 * sr), (int) (0.3 * sr));
            std::cout << "Resynth playback: A4 measured " << hz << " Hz; brightness " << bright0 << " -> " << bright1 << "\n";
            check (std::abs (hz - 440.0) < 8.0, "resynth: plays at the keyboard pitch (A4 = 440 Hz)");
            check (bright1 < bright0 * 0.8, "resynth: playhead moves through the sample (gets darker like the source)");

            // Samples travel with the project state.
            juce::MemoryBlock blob;
            proc.getStateInformation (blob);
            LumenProcessor restored;
            restored.setStateInformation (blob.getData(), (int) blob.getSize());
            auto back = restored.getResynth (0);
            check (back != nullptr && back->numFrames == data->numFrames && std::abs (back->f0 - data->f0) < 0.01
                   && back->amps == data->amps && back->name == data->name,
                   "resynth: sample analysis is saved and restored with the project (" + juce::String ((int) blob.getSize() / 1024) + " KB state)");

            // Loading a factory preset clears it again.
            restored.getPresets().loadFactory (0);
            check (restored.getResynth (0) == nullptr, "resynth: factory presets clear loaded samples");
        }
    }

    std::cout << (failures == 0 ? "ALL PASSED\n" : "FAILURES\n");
    return failures == 0 ? 0 : 1;
}
