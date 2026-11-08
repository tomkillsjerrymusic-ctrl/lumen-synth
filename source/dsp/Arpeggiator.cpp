#include "Arpeggiator.h"
#include <algorithm>
#include <climits>

namespace lumen
{
    void Arpeggiator::prepare (double sr)
    {
        sampleRate = sr;
        output.ensureSize (4096);
        reset();
    }

    void Arpeggiator::reset()
    {
        numHeld = 0;
        playing = -1;
        samplesToOff = 0;
        samplesToStep = 0.0;
        stepIndex = 0;
    }

    void Arpeggiator::noteOn (int note, juce::uint8 velocity)
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[(size_t) i] == note)
                return;
        if (numHeld < (int) held.size())
            held[(size_t) numHeld++] = note;
        velocities[(size_t) note] = velocity;
    }

    void Arpeggiator::noteOff (int note)
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[(size_t) i] == note)
            {
                for (int k = i; k < numHeld - 1; ++k)
                    held[(size_t) k] = held[(size_t) (k + 1)];
                --numHeld;
                return;
            }
    }

    int Arpeggiator::nextNote (const Settings& s)
    {
        // Build the pattern: held notes (sorted, or in press order), across octaves.
        std::array<int, 128> base {};
        std::copy (held.begin(), held.begin() + numHeld, base.begin());
        if (s.mode != 4)
            std::sort (base.begin(), base.begin() + numHeld);

        std::array<int, 512> pattern {};
        int len = 0;
        for (int o = 0; o < s.octaves; ++o)
            for (int i = 0; i < numHeld; ++i)
                if (base[(size_t) i] + 12 * o <= 127)
                    pattern[(size_t) len++] = base[(size_t) i] + 12 * o;

        if (len == 0)
            return -1;

        int idx = 0;
        switch (s.mode)
        {
            case 1:  idx = len - 1 - (stepIndex % len); break;                       // down
            case 2:                                                                   // up/down
            {
                const int period = len > 1 ? 2 * len - 2 : 1;
                const int p = stepIndex % period;
                idx = p < len ? p : period - p;
                break;
            }
            case 3:  idx = rng.nextInt (len); break;                                  // random
            default: idx = stepIndex % len; break;                                    // up, as played
        }
        ++stepIndex;
        return pattern[(size_t) idx];
    }

    void Arpeggiator::advance (int from, int to, juce::MidiBuffer& out, const Settings& s, double stepSamples)
    {
        int t = from;
        while (t < to)
        {
            const int nextOff  = playing >= 0 ? samplesToOff : INT_MAX;
            const int nextStep = numHeld > 0 ? (int) std::ceil (samplesToStep) : INT_MAX;
            const int dt = juce::jmax (0, juce::jmin (nextOff, nextStep));

            if (dt == INT_MAX || t + dt >= to)
            {
                const int consumed = to - t;
                if (playing >= 0) samplesToOff -= consumed;
                if (numHeld > 0)  samplesToStep -= consumed;
                return;
            }

            t += dt;
            if (playing >= 0) samplesToOff -= dt;
            if (numHeld > 0)  samplesToStep -= dt;

            if (playing >= 0 && samplesToOff <= 0)
            {
                out.addEvent (juce::MidiMessage::noteOff (1, playing), t);
                playing = -1;
            }

            if (numHeld > 0 && samplesToStep <= 0.0)
            {
                if (playing >= 0)
                {
                    out.addEvent (juce::MidiMessage::noteOff (1, playing), t);
                    playing = -1;
                }
                const int note = nextNote (s);
                if (note >= 0)
                {
                    const auto vel = velocities[(size_t) juce::jlimit (0, 127, note % 128)];
                    out.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) juce::jmax (1, (int) vel)), t);
                    playing = note;
                    samplesToOff = juce::jmax (1, (int) (stepSamples * s.gate));
                }
                samplesToStep += stepSamples;
            }
        }
    }

    void Arpeggiator::process (juce::MidiBuffer& midi, int numSamples, double bpm, const Settings& s)
    {
        if (! s.on)
        {
            // Track held notes so turning the arp on mid-chord works.
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn())       noteOn (m.getNoteNumber(), m.getVelocity());
                else if (m.isNoteOff()) noteOff (m.getNoteNumber());
                else if (m.isAllNotesOff() || m.isAllSoundOff()) numHeld = 0;
            }

            if (wasOn && playing >= 0)
                midi.addEvent (juce::MidiMessage::noteOff (1, playing), 0);
            playing = -1;
            wasOn = false;
            return;
        }

        if (! wasOn)
        {
            samplesToStep = 0.0;
            stepIndex = 0;
            wasOn = true;
        }

        const double stepSamples = juce::jmax (1.0, s.stepBeats * 60.0 / juce::jmax (20.0, bpm) * sampleRate);
        output.clear();
        int t = 0;

        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            const int pos = juce::jlimit (0, numSamples - 1, meta.samplePosition);
            advance (t, pos, output, s, stepSamples);
            t = pos;

            if (m.isNoteOn())
            {
                const bool wasEmpty = numHeld == 0;
                noteOn (m.getNoteNumber(), m.getVelocity());
                if (wasEmpty)
                {
                    samplesToStep = 0.0;   // start immediately on the first key
                    stepIndex = 0;
                }
            }
            else if (m.isNoteOff())
            {
                noteOff (m.getNoteNumber());
                if (numHeld == 0 && playing >= 0)
                {
                    output.addEvent (juce::MidiMessage::noteOff (1, playing), pos);
                    playing = -1;
                }
            }
            else
            {
                if (m.isAllNotesOff() || m.isAllSoundOff())
                    numHeld = 0;
                output.addEvent (m, pos);   // CCs, pitch bend etc. pass through
            }
        }
        advance (t, numSamples, output, s, stepSamples);

        midi.swapWith (output);
    }
}
