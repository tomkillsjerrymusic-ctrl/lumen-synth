#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

// Built-in spaces for the convolution reverb. They are synthesised (shaped,
// filtered noise) rather than recorded, so there are no files to ship and
// they are generated at the host's own sample rate.
namespace lumen::ir
{
    enum Space { Room, Hall, Cathedral, Plate, Spring, Reverse, User, numSpaces };

    inline juce::StringArray names() { return { "Room", "Hall", "Cathedral", "Plate", "Spring", "Reverse", "User IR" }; }

    struct Shape
    {
        float seconds;      // time to fall by 60 dB
        float attack;       // build-up time (big rooms swell in)
        float brightHz;     // low-pass at the start ...
        float darkHz;       // ... and at the end (air and walls eat the highs)
        float early;        // level of the discrete early reflections
    };

    inline Shape shapeOf (int space)
    {
        switch (space)
        {
            case Room:      return { 0.55f, 0.002f, 14000.0f, 5000.0f, 0.9f };
            case Cathedral: return { 4.5f,  0.060f, 7000.0f,  1100.0f, 0.25f };
            case Plate:     return { 1.7f,  0.001f, 16000.0f, 6000.0f, 0.0f };
            case Spring:    return { 1.4f,  0.001f, 5500.0f,  2500.0f, 0.0f };
            case Reverse:   return { 1.2f,  0.0f,   9000.0f,  9000.0f, 0.0f };
            case Hall:
            default:        return { 2.4f,  0.015f, 11000.0f, 2200.0f, 0.5f };
        }
    }

    // Loudness over time (0..1), also used to draw the space on the FX card.
    inline float envelopeAt (int space, float t)
    {
        const auto s = shapeOf (space);
        if (t < 0.0f || t > s.seconds)
            return 0.0f;
        if (space == Reverse)
            return std::pow (t / s.seconds, 2.5f);
        const float rise = s.attack > 0.0f ? juce::jmin (1.0f, t / s.attack) : 1.0f;
        return rise * std::exp (-6.91f * t / s.seconds);
    }

    inline juce::AudioBuffer<float> make (int space, double sampleRate)
    {
        const auto s = shapeOf (space);
        const int length = juce::jmax (64, (int) (s.seconds * sampleRate));
        const float sr = (float) sampleRate;
        juce::AudioBuffer<float> buffer (2, length);
        buffer.clear();

        for (int ch = 0; ch < 2; ++ch)
        {
            juce::Random rng (0x1a2b3c + space * 977 + ch * 131);   // fixed seeds: same space every time
            auto* d = buffer.getWritePointer (ch);

            if (space == Spring)
            {
                // A spring answers with a train of downward chirps ("boing").
                const float spacing = ch == 0 ? 0.043f : 0.047f;
                for (int echo = 0; echo * spacing < s.seconds; ++echo)
                {
                    const int start = (int) ((float) echo * spacing * sr);
                    const float level = std::pow (0.78f, (float) echo);
                    double phase = 0.0;
                    for (int i = 0; i < (int) (0.035f * sr) && start + i < length; ++i)
                    {
                        const float tau = (float) i / sr;
                        const float freq = 300.0f + 4200.0f * std::exp (-tau / 0.008f);
                        phase += juce::MathConstants<double>::twoPi * freq / sampleRate;
                        d[start + i] += level * std::exp (-tau / 0.012f) * (float) std::sin (phase);
                    }
                }
            }
            else
            {
                float lowpass = 0.0f;
                for (int i = 0; i < length; ++i)
                {
                    const float t = (float) i / sr;
                    const float cutoff = s.brightHz * std::pow (s.darkHz / s.brightHz, t / s.seconds);
                    const float coeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (cutoff, sr * 0.45f) / sr);
                    lowpass += ((rng.nextFloat() * 2.0f - 1.0f) - lowpass) * coeff;
                    d[i] = lowpass * envelopeAt (space, t);
                }

                // A handful of distinct first echoes off the nearest walls.
                for (int k = 0; k < 8 && s.early > 0.0f; ++k)
                {
                    const int at = (int) ((0.004f + rng.nextFloat() * 0.03f * (1.0f + s.seconds)) * sr);
                    if (at < length)
                        d[at] += s.early * std::pow (0.8f, (float) k) * (rng.nextBool() ? 1.0f : -1.0f);
                }
            }

            // Remove rumble, and fade the very end so nothing clicks.
            float hp = 0.0f;
            const float hpCoeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 90.0f / sr);
            const int fade = juce::jmin (length, (int) (0.005f * sr));
            for (int i = 0; i < length; ++i)
            {
                hp += (d[i] - hp) * hpCoeff;
                d[i] -= hp;
                if (i >= length - fade)
                    d[i] *= (float) (length - i) / (float) fade;
            }
        }
        return buffer;
    }
}
