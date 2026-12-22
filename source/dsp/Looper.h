#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "ModDisplay.h"

namespace lumen
{
    // Tempo-length audio looper at the end of the effects chain.
    //  - Rec on an empty loop starts a loop of the chosen length (bars at the host tempo).
    //  - Rec on an existing loop overdubs: new audio is added on top.
    //  - While the looper is on, the loop plays back. Switching it off keeps the loop.
    // The loop is not saved with the project.
    class Looper
    {
    public:
        static constexpr double maxSeconds = 32.0;

        struct Settings { bool on = false, rec = false; double lengthBeats = 16.0; float level = 1.0f; };

        void prepare (double sr)
        {
            sampleRate = sr;
            loop.setSize (2, (int) (sr * maxSeconds), false, true, false);
            length = 0;
            position = 0;
            firstPass = false;
            recGain = playGain = 0.0f;
        }

        // Any thread. The audio thread forgets the loop at the next block.
        void requestClear() noexcept { clearRequested.store (true); }

        void process (juce::AudioBuffer<float>& buffer, double bpm, const Settings& s, ModDisplay& display)
        {
            if (clearRequested.exchange (false))
            {
                // No need to wipe 30 s of memory here: the next recording
                // overwrites instead of adding during its first pass.
                length = 0;
                position = 0;
                firstPass = false;
            }

            const bool rec = s.on && s.rec;
            if (rec && length == 0 && loop.getNumSamples() > 0)
            {
                const double seconds = s.lengthBeats * 60.0 / juce::jmax (20.0, bpm);
                length = juce::jlimit (64, loop.getNumSamples(), (int) (seconds * sampleRate));
                position = 0;
                firstPass = true;
            }

            if (length > 0 && buffer.getNumChannels() >= 2)
            {
                auto* l = buffer.getWritePointer (0);
                auto* r = buffer.getWritePointer (1);
                auto* ll = loop.getWritePointer (0);
                auto* lr = loop.getWritePointer (1);
                const float step = 1.0f / (float) (0.005 * sampleRate);   // 5 ms fades: no clicks
                const float recTarget = rec ? 1.0f : 0.0f, playTarget = s.on ? 1.0f : 0.0f;

                for (int i = 0; i < buffer.getNumSamples(); ++i)
                {
                    recGain  += juce::jlimit (-step, step, recTarget - recGain);
                    playGain += juce::jlimit (-step, step, playTarget - playGain);

                    // Stopped (and the first pass has finished): wait at the start.
                    if (recGain <= 0.0f && playGain <= 0.0f && ! firstPass)
                    {
                        position = 0;
                        continue;
                    }

                    const float oldL = firstPass ? 0.0f : ll[position];
                    const float oldR = firstPass ? 0.0f : lr[position];
                    ll[position] = oldL + l[i] * recGain;
                    lr[position] = oldR + r[i] * recGain;
                    l[i] += oldL * playGain * s.level;
                    r[i] += oldR * playGain * s.level;

                    if (++position >= length)
                    {
                        position = 0;
                        firstPass = false;
                    }
                }
            }

            display.loopPos.store (length > 0 ? (float) position / (float) length : 0.0f, std::memory_order_relaxed);
            display.loopState.store (length == 0 ? 0 : firstPass ? 1 : 2, std::memory_order_relaxed);
        }

    private:
        juce::AudioBuffer<float> loop;
        double sampleRate = 44100.0;
        int length = 0, position = 0;      // samples; length 0 = empty
        bool firstPass = false;            // first time round: overwrite old memory
        float recGain = 0.0f, playGain = 0.0f;
        std::atomic<bool> clearRequested { false };
    };
}
