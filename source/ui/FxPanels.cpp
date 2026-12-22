#include "FxPanels.h"
#include <juce_dsp/juce_dsp.h>
#include "dsp/ImpulseResponses.h"
#include <cmath>

namespace lumen
{
    namespace
    {
        constexpr float twoPi = juce::MathConstants<float>::twoPi;

        // Deterministic 0..1 noise, so displays don't flicker between repaints.
        float hash (int i)
        {
            auto x = (juce::uint32) i * 2654435761u;
            x ^= x >> 15;
            x *= 2246822519u;
            x ^= x >> 13;
            return (float) (x & 0xffffffu) / (float) 0x1000000;
        }

        // Bright line with a soft halo.
        void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w = 1.8f)
        {
            const auto round = [] (float t) { return juce::PathStrokeType (t, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
            g.setColour (c.withMultipliedAlpha (0.14f));
            g.strokePath (p, round (w * 4.0f));
            g.setColour (c.withMultipliedAlpha (0.30f));
            g.strokePath (p, round (w * 2.2f));
            g.setColour (c);
            g.strokePath (p, round (w));
        }

        // Gradient fill between a left-to-right curve and a base line.
        void fillToBase (juce::Graphics& g, juce::Path p, juce::Rectangle<float> a, float baseY, juce::Colour c)
        {
            p.lineTo (a.getRight(), baseY);
            p.lineTo (a.getX(), baseY);
            p.closeSubPath();
            g.setGradientFill (juce::ColourGradient (c.withMultipliedAlpha (0.32f), 0.0f, a.getY(),
                                                     c.withMultipliedAlpha (0.04f), 0.0f, a.getBottom(), false));
            g.fillPath (p);
        }

        juce::StringArray idsOf (const FxCard::Spec& spec)
        {
            juce::StringArray ids;
            for (const auto& c : spec.controls)
                ids.add (c.id);
            return ids;
        }
    }

    // =========================================================================
    // FxDisplay
    // =========================================================================
    FxDisplay::FxDisplay (juce::AudioProcessorValueTreeState& state, const ModDisplay& md, FxKind k, juce::Colour c,
                          const juce::String& onId, const juce::StringArray& paramIds)
        : kind (k), colour (c), on (state.getRawParameterValue (onId)), live (md)
    {
        for (const auto& id : paramIds)
        {
            auto* p = state.getRawParameterValue (id);
            jassert (p != nullptr);
            params.push_back (p);
            values.push_back (p != nullptr ? p->load() : 0.0f);
        }
        setInterceptsMouseClicks (false, false);
    }

    bool FxDisplay::animates() const noexcept
    {
        return kind == FxKind::Distortion || kind == FxKind::Chorus || kind == FxKind::Phaser
            || kind == FxKind::Delay || kind == FxKind::Reverb || kind == FxKind::Arp || kind == FxKind::Looper;
    }

    void FxDisplay::refresh (float dt)
    {
        bool changed = first;
        first = false;

        const bool nowOn = on->load() > 0.5f;
        changed |= nowOn != isOn;
        isOn = nowOn;

        for (size_t i = 0; i < params.size(); ++i)
        {
            const float x = params[i]->load();
            changed |= x != values[i];
            values[i] = x;
        }

        if (isOn && animates())
        {
            time += dt;
            // Same tempo floor as the delay and arpeggiator DSP.
            beat += dt * juce::jmax (20.0, (double) live.bpm.load (std::memory_order_relaxed)) / 60.0;
            changed = true;
        }

        if (changed)
            repaint();
    }

    void FxDisplay::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (theme::well);
        g.fillRoundedRectangle (b, 6.0f);

        if (isOn)
        {
            g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.17f), b.getCentreX(), b.getBottom(),
                                                     colour.withAlpha (0.0f), b.getCentreX(), b.getY(), false));
            g.fillRoundedRectangle (b, 6.0f);
        }

        g.setColour (theme::panelEdge.withAlpha (0.45f));
        for (int i = 1; i < 4; ++i)
            g.drawVerticalLine ((int) (b.getX() + b.getWidth() * (float) i / 4.0f), b.getY() + 4.0f, b.getBottom() - 4.0f);
        g.drawHorizontalLine ((int) b.getCentreY(), b.getX() + 4.0f, b.getRight() - 4.0f);
        g.setColour (isOn ? colour.withAlpha (0.28f) : theme::panelEdge);
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

        const auto a = b.reduced (10.0f, 9.0f);
        const auto c = isOn ? colour : theme::textDim.withAlpha (0.5f);

        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (b.reduced (2.0f).toNearestInt());

        switch (kind)
        {
            case FxKind::Distortion: paintDistortion (g, a, c); break;
            case FxKind::Eq:         paintEq (g, a, c); break;
            case FxKind::Chorus:     paintChorus (g, a, c); break;
            case FxKind::Phaser:     paintPhaser (g, a, c); break;
            case FxKind::Delay:      paintDelay (g, a, c); break;
            case FxKind::Reverb:     paintReverb (g, a, c); break;
            case FxKind::Compressor: paintCompressor (g, a, c); break;
            case FxKind::Arp:        paintArp (g, a, c); break;
            case FxKind::Convolution: paintConvolution (g, a, c); break;
            case FxKind::Looper:     paintLooper (g, a, c); break;
        }
    }

    // A sine wave before (faint) and after (bright) the shaper. Same maths as FxChain.
    void FxDisplay::paintDistortion (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) const
    {
        const int type = (int) v (0);
        const float drive = v (1), mix = v (2);
        const float gain = std::pow (10.0f, drive * 1.5f);
        const float makeup = 1.0f / (1.0f + drive * 1.5f);

        auto shape = [=] (float x)
        {
            const float xg = x * gain;
            const float y = type == 1 ? juce::jlimit (-1.0f, 1.0f, xg)
                          : type == 2 ? std::sin (xg * juce::MathConstants<float>::halfPi)
                                      : std::tanh (xg);
            return x + (y * makeup - x) * mix;
        };

        float peak = 1.0e-4f;
        for (int i = 0; i <= 64; ++i)
            peak = juce::jmax (peak, std::abs (shape (-0.8f + 1.6f * (float) i / 64.0f)));
        const float norm = 0.8f / peak;   // show the shape, not the level

        const float phase = (float) time * 0.3f;
        const float cy = a.getCentreY(), amp = a.getHeight() * 0.5f;
        constexpr int n = 180;
        juce::Path in, out;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) (n - 1);
            const float x = 0.8f * std::sin (twoPi * (2.0f * t + phase));
            const float px = a.getX() + t * a.getWidth();
            const float yIn = cy - x * amp, yOut = cy - shape (x) * norm * amp;
            if (i == 0) { in.startNewSubPath (px, yIn); out.startNewSubPath (px, yOut); }
            else        { in.lineTo (px, yIn);          out.lineTo (px, yOut); }
        }

        g.setColour (c.withMultipliedAlpha (0.3f));
        g.strokePath (in, juce::PathStrokeType (1.0f));
        fillToBase (g, out, a, cy, c);
        glowStroke (g, out, c);
    }

    // Real response of the three EQ bands, 20 Hz .. 20 kHz, +-15 dB.
    void FxDisplay::paintEq (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) const
    {
        using AC = juce::dsp::IIR::ArrayCoefficients<float>;
        using Coeffs = juce::dsp::IIR::Coefficients<float>;
        constexpr float sr = 48000.0f;
        const float midFreq = juce::jlimit (200.0f, 8000.0f, v (2));

        Coeffs low (1, 0, 0, 1, 0, 0), mid (1, 0, 0, 1, 0, 0), high (1, 0, 0, 1, 0, 0);
        low  = AC::makeLowShelf (sr, 180.0f, 0.71f, juce::Decibels::decibelsToGain (v (0)));
        mid  = AC::makePeakFilter (sr, midFreq, 0.9f, juce::Decibels::decibelsToGain (v (1)));
        high = AC::makeHighShelf (sr, 6000.0f, 0.71f, juce::Decibels::decibelsToGain (v (3)));

        auto dbAt = [&] (double f)
        {
            return (float) juce::Decibels::gainToDecibels (low.getMagnitudeForFrequency (f, sr)
                                                         * mid.getMagnitudeForFrequency (f, sr)
                                                         * high.getMagnitudeForFrequency (f, sr));
        };
        auto xFor = [a] (double f) { return a.getX() + (float) (std::log10 (f / 20.0) / 3.0) * a.getWidth(); };
        auto yFor = [a] (float db) { return a.getCentreY() - juce::jlimit (-15.0f, 15.0f, db) / 15.0f * a.getHeight() * 0.5f; };

        constexpr int n = 140;
        juce::Path curve;
        for (int i = 0; i < n; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, (double) i / (double) (n - 1));
            const float x = xFor (f), y = yFor (dbAt (f));
            if (i == 0) curve.startNewSubPath (x, y);
            else        curve.lineTo (x, y);
        }
        fillToBase (g, curve, a, a.getCentreY(), c);
        glowStroke (g, curve, c);

        for (double f : { 180.0, (double) midFreq, 6000.0 })
        {
            const juce::Point<float> p (xFor (f), yFor (dbAt (f)));
            g.setColour (theme::well);
            g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (p));
            g.setColour (c);
            g.drawEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (p), 1.6f);
        }

        g.setColour (theme::textDim.withAlpha (0.6f));
        g.setFont (juce::FontOptions (9.0f));
        for (auto [f, text] : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1k" }, { 10000.0, "10k" } })
            g.drawText (text, juce::Rectangle<float> (xFor (f) - 14.0f, a.getBottom() - 9.0f, 28.0f, 10.0f), juce::Justification::centred);
    }

    // The dry wave and delayed copies drifting around it at the chorus rate.
    void FxDisplay::paintChorus (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) const
    {
        const float rate = v (0), depth = v (1), mix = v (2);
        const float cy = a.getCentreY(), amp = a.getHeight() * 0.3f;
        constexpr int n = 120, voices = 5;

        auto wave = [&] (float offsetCycles, float yOffset)
        {
            juce::Path p;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) i / (float) (n - 1);
                const float y = cy + yOffset - std::sin (twoPi * (1.75f * t + offsetCycles)) * amp;
                if (i == 0) p.startNewSubPath (a.getX() + t * a.getWidth(), y);
                else        p.lineTo (a.getX() + t * a.getWidth(), y);
            }
            return p;
        };

        for (int i = 0; i < voices; ++i)
        {
            const float lfo = std::sin (twoPi * (rate * (float) time + (float) i / (float) voices));
            const float spread = ((float) i - 2.0f) * 0.5f;
            const auto p = wave (depth * 0.16f * lfo, spread * depth * a.getHeight() * 0.14f);
            g.setColour (c.withMultipliedAlpha ((0.15f + 0.55f * mix) * (1.0f - 0.18f * std::abs (spread))));
            g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        glowStroke (g, wave (0.0f, 0.0f), c);
    }

    // Notches sweeping through the spectrum (stylised: three of them).
    void FxDisplay::paintPhaser (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) const
    {
        const float rate = v (0), depth = v (1), feedback = v (2), mix = v (3);
        const float sweep = 0.5f + 0.26f * depth * std::sin (twoPi * rate * (float) time);
        const float notchDepth = juce::jmin (1.0f, mix * 2.0f) * 0.92f;
        const float width = 0.055f / (1.0f + 1.6f * std::abs (feedback));

        constexpr int n = 200;
        juce::Path curve;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) (n - 1);
            float dip = 0.0f;
            for (int k = -1; k <= 1; ++k)
            {
                const float d = t - (sweep + (float) k * 0.25f);
                dip += std::exp (-(d * d) / (2.0f * width * width));
            }
            const float level = juce::jlimit (0.0f, 1.0f, 1.0f - notchDepth * dip);
            const float y = a.getBottom() - (0.08f + 0.78f * level) * a.getHeight();
            if (i == 0) curve.startNewSubPath (a.getX() + t * a.getWidth(), y);
            else        curve.lineTo (a.getX() + t * a.getWidth(), y);
        }
        fillToBase (g, curve, a, a.getBottom(), c);
        glowStroke (g, curve, c);
    }

    // The dry hit and its repeats: spacing = time, height = feedback decay,
    // up / down = left / right in ping-pong mode. A pulse runs through at the host tempo.
    void FxDisplay::paintDelay (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) const
    {
        const double beats = param::delayTimeBeats ((int) v (0));
        const float feedback = v (1), mix = v (2);
        const bool ping = v (3) > 0.5f;

        const float cy = a.getCentreY(), maxH = a.getHeight() * 0.47f;
        const float x0 = a.getX() + 5.0f;
        const float spacing = juce::jmax (9.0f, a.getWidth() * 0.42f * (float) (beats / 2.0));
        const float firstTap = 0.25f + 0.75f * std::sqrt (mix);

        int count = 0;
        for (int k = 1; k < 64; ++k)
        {
            if (firstTap * std::pow (feedback, (float) (k - 1)) < 0.04f || x0 + (float) k * spacing > a.getRight() - 3.0f)
                break;
            count = k;
        }

        const float pulse = isOn ? (float) std::fmod (beat / beats, (double) count + 2.0) : -1.0f;
        auto brightness = [pulse] (int k) { return pulse >= (float) k ? std::exp (-(pulse - (float) k) * 1.6f) : 0.0f; };

        auto bar = [&] (float x, float up, float down, juce::Colour col, float bright)
        {
            const juce::Rectangle<float> r (x - 2.5f, cy - up, 5.0f, up + down);
            g.setColour (col.withMultipliedAlpha (0.20f + 0.30f * bright));
            g.fillRoundedRectangle (r.expanded (3.0f), 4.0f);
            g.setColour (col.brighter (0.25f + bright * 0.6f));
            g.fillRoundedRectangle (r, 2.5f);
        };

        bar (x0, maxH, maxH, isOn ? theme::text : c, brightness (0));
        for (int k = 1; k <= count; ++k)
        {
            const float h = firstTap * std::pow (feedback, (float) (k - 1)) * maxH;
            const bool upSide = ! ping || (k % 2 == 1);
            const bool downSide = ! ping || (k % 2 == 0);
            bar (x0 + (float) k * spacing, upSide ? h : 1.0f, downSide ? h : 1.0f, c, brightness (k));
        }

        if (ping)
        {
            g.setColour (theme::textDim.withAlpha (0.7f));
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.drawText ("L", a.withTrimmedLeft (a.getWidth() - 10.0f).removeFromTop (10.0f), juce::Justification::centred);
            g.drawText ("R", a.withTrimmedLeft (a.getWidth() - 10.0f).removeFromBottom (10.0f), juce::Justification::centred);
        }
    }

    // A decaying cloud: length = size, fading colour = damping, height = width.
    void FxDisplay::paintReverb (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) const
    {
        const float size = v (0), damping = v (1), width = v (2), mix = v (3);
        const float cy = a.getCentreY();
        const float maxH = a.getHeight() * 0.47f * (0.4f + 0.6f * width);
        const float x0 = a.getX() + 5.0f;
        const float length = (a.getWidth() - 10.0f) * (0.25f + 0.75f * size);
        const int n = juce::jmax (8, (int) (length / 3.0f));
        const float level = 0.55f + 0.45f * mix;

        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) n;
            const float env = std::exp (-3.6f * t);
            auto grain = [&] (int seed)
            {
                const float shimmer = isOn ? 0.2f * std::sin ((float) time * 2.3f + hash (seed + 911) * twoPi) : 0.0f;
                return juce::jlimit (0.05f, 1.0f, 0.4f + 0.6f * hash (seed) + shimmer) * env * maxH;
            };
            const float up = grain (i), down = grain (i + 4000);
            const auto col = c.brighter (0.5f).interpolatedWith (c.darker (0.6f), juce::jmin (1.0f, t * (0.2f + damping * 1.4f)));
            g.setColour (col.withMultipliedAlpha (level * (1.0f - 0.55f * t * damping)));
            g.fillRect (juce::Rectangle<float> (x0 + 6.0f + t * length - 0.8f, cy - up, 1.6f, up + down));
        }

        g.setColour (isOn ? theme::text : c);
        g.fillRoundedRectangle (juce::Rectangle<float> (x0 - 2.0f, cy - a.getHeight() * 0.47f, 4.0f, a.getHeight() * 0.94f), 2.0f);
    }

    // Input level (x) against output level (y), with the 1:1 line for reference.
    void FxDisplay::paintCompressor (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) const
    {
        const float threshold = v (0), ratio = juce::jmax (1.0f, v (1)), makeup = v (2);
        auto xFor = [a] (float in)  { return a.getX() + (in + 48.0f) / 48.0f * a.getWidth(); };
        auto yFor = [a] (float out) { return a.getBottom() - (out + 48.0f) / 60.0f * a.getHeight(); };   // -48 .. +12 dB

        const float dashes[] = { 3.0f, 3.0f };
        g.setColour (theme::textDim.withAlpha (0.45f));
        g.drawDashedLine ({ xFor (-48.0f), yFor (-48.0f), xFor (0.0f), yFor (0.0f) }, dashes, 2, 1.0f);
        g.setColour (c.withMultipliedAlpha (0.45f));
        g.drawDashedLine ({ xFor (threshold), a.getY(), xFor (threshold), a.getBottom() }, dashes, 2, 1.0f);

        juce::Path curve;
        curve.startNewSubPath (xFor (-48.0f), yFor (-48.0f + makeup));
        curve.lineTo (xFor (threshold), yFor (threshold + makeup));
        curve.lineTo (xFor (0.0f), yFor (threshold - threshold / ratio + makeup));
        fillToBase (g, curve, a, a.getBottom(), c);
        glowStroke (g, curve, c);

        const juce::Point<float> knee (xFor (threshold), yFor (threshold + makeup));
        g.setColour (theme::well);
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (knee));
        g.setColour (c);
        g.drawEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (knee), 1.6f);
    }

    // 16 steps of the pattern a C-E-G chord would give (same rules as the
    // arpeggiator), block length = gate, with the playing step lit at the host tempo.
    void FxDisplay::paintArp (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) const
    {
        const int mode = (int) v (0);
        const double stepBeats = param::arpRateBeats ((int) v (1));
        const int octaves = juce::jlimit (1, 4, juce::roundToInt (v (2)));
        const float gate = v (3);

        const int sorted[] = { 0, 4, 7 }, played[] = { 4, 0, 7 };
        std::vector<int> pattern;
        for (int o = 0; o < octaves; ++o)
            for (int i = 0; i < 3; ++i)
                pattern.push_back ((mode == 4 ? played[i] : sorted[i]) + 12 * o);
        const int len = (int) pattern.size();

        constexpr int steps = 16;
        const float stepW = a.getWidth() / (float) steps;
        const float rowH = juce::jmin (13.0f, a.getHeight() / (float) len);
        const float top = a.getCentreY() - rowH * (float) len * 0.5f;
        const int current = isOn ? (int) std::fmod (beat / stepBeats, (double) steps) : -1;

        for (int s = 0; s < steps; ++s)
        {
            int idx = s % len;
            if (mode == 1)      idx = len - 1 - (s % len);
            else if (mode == 2) { const int period = len > 1 ? 2 * len - 2 : 1; const int p = s % period; idx = p < len ? p : period - p; }
            else if (mode == 3) idx = juce::jmin (len - 1, (int) (hash (s * 7 + 3) * (float) len));

            // Row = how high the note is (highest at the top).
            const int pitch = pattern[(size_t) idx];
            int rank = 0;
            for (int p : pattern)
                rank += p < pitch ? 1 : 0;

            const float x = a.getX() + (float) s * stepW;
            if ((s / 4) % 2 == 0)
            {
                g.setColour (theme::panelEdge.withAlpha (0.18f));
                g.fillRect (juce::Rectangle<float> (x, a.getY(), stepW, a.getHeight()));
            }

            const juce::Rectangle<float> block (x + 1.0f, top + (float) (len - 1 - rank) * rowH + 1.0f,
                                                juce::jmax (3.0f, (stepW - 2.0f) * gate), juce::jmax (2.0f, rowH - 2.0f));
            if (s == current)
            {
                g.setColour (c.withMultipliedAlpha (0.3f));
                g.fillRoundedRectangle (block.expanded (3.0f), 4.0f);
                g.setColour (theme::text);
            }
            else
                g.setColour (c.withMultipliedAlpha (0.6f));
            g.fillRoundedRectangle (block, 2.0f);
        }
    }

    // The selected space's real loudness curve over 5 seconds: pre-delay shifts
    // it right, Tone darkens it, Mix sets how tall it is next to the dry hit.
    void FxDisplay::paintConvolution (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) const
    {
        const int space = (int) v (0);
        const float predelay = v (1), tone = v (2), mix = v (3);
        const int shape = space == ir::User ? (int) ir::Hall : space;   // a loaded file has no formula: show a hall
        const float cy = a.getCentreY(), maxH = a.getHeight() * 0.47f;
        const float x0 = a.getX() + 5.0f, span = a.getWidth() - 10.0f;
        constexpr float seconds = 5.0f;
        const float level = 0.5f + 0.5f * mix;

        const int n = (int) (span / 2.5f);
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) n * seconds - predelay;
            const float env = std::pow (ir::envelopeAt (shape, t), 0.55f);   // compressed, so the tail stays visible
            if (env < 0.02f)
                continue;
            const float up = (0.45f + 0.55f * hash (i + space * 97)) * env * maxH;
            const float down = (0.45f + 0.55f * hash (i + 5000 + space * 97)) * env * maxH;
            const float age = juce::jlimit (0.0f, 1.0f, t / ir::shapeOf (shape).seconds);
            const auto col = c.brighter (0.4f * tone).interpolatedWith (c.darker (0.7f), age * (1.0f - 0.6f * tone));
            g.setColour (col.withMultipliedAlpha (level));
            g.fillRect (juce::Rectangle<float> (x0 + 6.0f + (float) i * 2.5f, cy - up, 1.5f, up + down));
        }

        g.setColour (isOn ? theme::text : c);
        g.fillRoundedRectangle (juce::Rectangle<float> (x0 - 2.0f, cy - a.getHeight() * 0.47f, 4.0f, a.getHeight() * 0.94f), 2.0f);

        g.setColour (theme::textDim.withAlpha (0.7f));
        g.setFont (juce::FontOptions (9.0f));
        g.drawText (space == ir::User ? "your impulse response" : juce::String (ir::shapeOf (shape).seconds, 1) + " s",
                    a.removeFromBottom (10.0f), juce::Justification::centredRight);
    }

    // The loop as a strip of bars with a playhead; red while recording.
    void FxDisplay::paintLooper (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) const
    {
        const bool rec = v (0) > 0.5f;
        const int bars = 1 << juce::jlimit (0, 3, (int) v (1));
        const int state = live.loopState.load (std::memory_order_relaxed);   // 0 empty, 1 first pass, 2 loop
        const float pos = live.loopPos.load (std::memory_order_relaxed);
        const bool recording = isOn && rec;
        const auto recColour = juce::Colour (0xffff4d4d);

        const auto strip = a.withSizeKeepingCentre (a.getWidth(), juce::jmin (a.getHeight() * 0.5f, 34.0f));
        const float barW = strip.getWidth() / (float) bars;
        for (int b = 0; b < bars; ++b)
        {
            const auto cell = juce::Rectangle<float> (strip.getX() + (float) b * barW, strip.getY(), barW, strip.getHeight()).reduced (1.5f, 0.0f);
            const float cellStart = (float) b / (float) bars, cellEnd = (float) (b + 1) / (float) bars;
            // Filled = holds audio. During the first pass that is only the part already recorded.
            const float filled = state == 2 ? 1.0f : state == 1 ? juce::jlimit (0.0f, 1.0f, (pos - cellStart) / (cellEnd - cellStart)) : 0.0f;
            g.setColour (c.withMultipliedAlpha (0.12f));
            g.fillRoundedRectangle (cell, 3.0f);
            if (filled > 0.0f)
            {
                g.setColour ((state == 1 ? recColour : c).withMultipliedAlpha (0.55f));
                g.fillRoundedRectangle (cell.withWidth (cell.getWidth() * filled), 3.0f);
            }
            g.setColour (c.withMultipliedAlpha (0.5f));
            g.drawRoundedRectangle (cell, 3.0f, 1.0f);
        }

        if (state != 0 && isOn)
        {
            const float x = strip.getX() + pos * strip.getWidth();
            g.setColour (theme::text);
            g.fillRoundedRectangle (juce::Rectangle<float> (x - 1.5f, strip.getY() - 5.0f, 3.0f, strip.getHeight() + 10.0f), 1.5f);
        }

        const auto status = state == 0 ? (recording ? "starting..." : "empty: switch on, then press REC")
                          : recording  ? (state == 1 ? "recording" : "overdubbing")
                                       : (isOn ? "playing" : "loop kept (looper is off)");
        if (recording)
        {
            g.setColour (recColour.withAlpha (0.6f + 0.4f * std::sin ((float) time * 6.0f)));
            g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ a.getX() + 5.0f, a.getY() + 6.0f }));
        }
        g.setColour (recording ? recColour : theme::textDim);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (juce::String (status).toUpperCase(), a.withTrimmedLeft (recording ? 14.0f : 0.0f).removeFromTop (12.0f), juce::Justification::centredLeft);
        g.setColour (theme::textDim.withAlpha (0.7f));
        g.setFont (juce::FontOptions (9.0f));
        g.drawText (juce::String (bars) + (bars == 1 ? " bar at the host tempo" : " bars at the host tempo"),
                    a.removeFromBottom (10.0f), juce::Justification::centredRight);
    }

    // =========================================================================
    // FxCard
    // =========================================================================
    FxCard::FxCard (const UiContext& ctx, const Spec& s)
        : spec (s),
          on (ctx.state.getRawParameterValue (s.onId)),
          power (ctx.state, s.onId, s.colour),
          display (ctx.state, ctx.display, s.kind, s.colour, s.onId, idsOf (s))
    {
        addAndMakeVisible (power);
        addAndMakeVisible (display);

        for (const auto& c : spec.controls)
        {
            switch (c.type)
            {
                case Control::Knob:
                    knobs.push_back (std::make_unique<KnobCell> (ctx, c.id, c.label, spec.colour));
                    addAndMakeVisible (*knobs.back());
                    break;
                case Control::Choice:
                    choices.push_back (std::make_unique<ChoiceBox> (ctx.state, c.id, spec.colour, c.label));
                    addAndMakeVisible (*choices.back());
                    break;
                case Control::Toggle:
                    toggles.push_back (std::make_unique<TextToggle> (ctx.state, c.id, c.label, spec.colour));
                    addAndMakeVisible (*toggles.back());
                    break;
            }
        }

        if (spec.onButton != nullptr)
        {
            headerButton = std::make_unique<juce::TextButton> (spec.buttonText);
            headerButton->setTooltip (spec.buttonTooltip);
            headerButton->setColour (juce::TextButton::textColourOffId, spec.colour);
            headerButton->onClick = spec.onButton;
            addAndMakeVisible (*headerButton);
        }
    }

    void FxCard::refresh (float dt)
    {
        display.refresh (dt);

        const int nowOn = on->load() > 0.5f ? 1 : 0;
        if (nowOn != lastOn)
        {
            lastOn = nowOn;
            const float alpha = nowOn ? 1.0f : 0.55f;   // still editable while off, just quieter
            for (auto& k : knobs)   k->setAlpha (alpha);
            for (auto& c : choices) c->setAlpha (alpha);
            for (auto& t : toggles) t->setAlpha (alpha);
            repaint();
        }
    }

    void FxCard::paint (juce::Graphics& g)
    {
        const bool isOn = lastOn == 1;
        const auto r = getLocalBounds().toFloat().reduced (2.0f);

        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, 9.0f);

        if (isOn)
        {
            g.setGradientFill (juce::ColourGradient (spec.colour.withAlpha (0.15f), r.getCentreX(), r.getY(),
                                                     spec.colour.withAlpha (0.0f), r.getCentreX(), r.getY() + r.getHeight() * 0.7f, false));
            g.fillRoundedRectangle (r, 9.0f);
            g.setColour (spec.colour.withAlpha (0.10f));
            g.drawRoundedRectangle (r.expanded (0.5f), 9.5f, 3.5f);
            g.setColour (spec.colour.withAlpha (0.65f));
            g.drawRoundedRectangle (r, 9.0f, 1.2f);
        }
        else
        {
            g.setColour (theme::panelEdge);
            g.drawRoundedRectangle (r, 9.0f, 1.0f);
        }

        g.setColour (isOn ? spec.colour : theme::textDim);
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.drawText (spec.title, 40, 8, getWidth() - 50, 16, juce::Justification::centredLeft);
        g.setColour (isOn ? spec.colour.withAlpha (0.7f) : theme::textDim.withAlpha (0.55f));
        g.setFont (juce::FontOptions (9.5f));
        g.drawText (spec.tagline, 40, 24, getWidth() - 50, 12, juce::Justification::centredLeft);
    }

    void FxCard::resized()
    {
        constexpr int pad = 12, headerH = 44, knobRowH = 72, optionRowH = 22;
        auto r = getLocalBounds().reduced (pad, 0);
        r.removeFromBottom (pad);
        r.removeFromTop (headerH);
        power.setBounds (pad, 11, 22, 22);
        if (headerButton != nullptr)
            headerButton->setBounds (getWidth() - pad - 62, 11, 62, 20);

        // Knobs along the bottom, evenly spread.
        auto knobRow = r.removeFromBottom (knobRowH);
        if (! knobs.empty())
        {
            const int cellW = knobRow.getWidth() / (int) knobs.size();
            for (auto& k : knobs)
                k->setBounds (knobRow.removeFromLeft (cellW).withSizeKeepingCentre (juce::jmin (cellW, 64), knobRowH));
        }

        // Choices and switches between the display and the knobs.
        if (! choices.empty() || ! toggles.empty())
        {
            r.removeFromBottom (8);
            auto row = r.removeFromBottom (optionRowH);
            for (auto it = toggles.rbegin(); it != toggles.rend(); ++it)
            {
                (*it)->setBounds (row.removeFromRight (toggles.size() > 1 || choices.size() > 1 ? 50 : 84));
                row.removeFromRight (6);
            }
            const int n = (int) choices.size();
            for (int i = 0; i < n; ++i)
            {
                choices[(size_t) i]->setBounds (row.removeFromLeft ((row.getWidth() - 6 * (n - 1 - i)) / (n - i)));
                row.removeFromLeft (6);
            }
        }

        r.removeFromBottom (8);
        display.setBounds (r);
    }

    // =========================================================================
    // The ten cards
    // =========================================================================
    std::vector<std::unique_ptr<FxCard>> makeFxCards (const UiContext& ctx, const FxActions& actions)
    {
        using C = FxCard::Control;
        using param::fx;
        const auto dot = juce::String (juce::CharPointer_UTF8 ("  \xc2\xb7  "));
        auto tag = [&dot] (juce::StringArray words) { return words.joinIntoString (dot); };

        const std::vector<FxCard::Spec> specs {
            { FxKind::Distortion, "DISTORTION", tag ({ "DRIVE", "SHAPE", "GRIT" }), theme::forFx (0), fx ("Dist", "on"),
              { { fx ("Dist", "type"), "TYPE", C::Choice }, { fx ("Dist", "drive"), "Drive" }, { fx ("Dist", "mix"), "Mix" } } },

            { FxKind::Eq, "EQ", tag ({ "LOW", "MID", "HIGH" }), theme::forFx (1), fx ("Eq", "on"),
              { { fx ("Eq", "low"), "Low" }, { fx ("Eq", "mid"), "Mid" }, { fx ("Eq", "midFreq"), "Mid Freq" }, { fx ("Eq", "high"), "High" } } },

            { FxKind::Chorus, "CHORUS", tag ({ "WIDEN", "THICKEN", "DRIFT" }), theme::forFx (2), fx ("Chorus", "on"),
              { { fx ("Chorus", "rate"), "Rate" }, { fx ("Chorus", "depth"), "Depth" }, { fx ("Chorus", "mix"), "Mix" } } },

            { FxKind::Phaser, "PHASER", tag ({ "SWEEP", "NOTCH", "SWIRL" }), theme::forFx (3), fx ("Phaser", "on"),
              { { fx ("Phaser", "rate"), "Rate" }, { fx ("Phaser", "depth"), "Depth" }, { fx ("Phaser", "feedback"), "Feedback" }, { fx ("Phaser", "mix"), "Mix" } } },

            { FxKind::Delay, "DELAY", tag ({ "REPEAT", "BOUNCE", "FADE" }), theme::forFx (4), fx ("Delay", "on"),
              { { fx ("Delay", "time"), "TIME", C::Choice }, { fx ("Delay", "feedback"), "Feedback" }, { fx ("Delay", "mix"), "Mix" },
                { fx ("Delay", "pingpong"), "PING-PONG", C::Toggle } } },

            { FxKind::Reverb, "REVERB", tag ({ "SPACE", "TAIL", "AIR" }), theme::forFx (5), fx ("Reverb", "on"),
              { { fx ("Reverb", "size"), "Size" }, { fx ("Reverb", "damping"), "Damping" }, { fx ("Reverb", "width"), "Width" }, { fx ("Reverb", "mix"), "Mix" } } },

            { FxKind::Convolution, "CONVOLUTION", tag ({ "REAL", "SPACES" }), theme::forFx (7), fx ("Conv", "on"),
              { { fx ("Conv", "space"), "SPACE", C::Choice }, { fx ("Conv", "predelay"), "Pre-Delay" }, { fx ("Conv", "tone"), "Tone" }, { fx ("Conv", "mix"), "Mix" } },
              "LOAD IR", "Load your own impulse response (WAV, AIFF, FLAC, Ogg) and switch Space to User IR", actions.loadImpulseResponse },

            { FxKind::Compressor, "COMPRESSOR", tag ({ "GLUE", "PUNCH", "LEVEL" }), theme::forFx (6), fx ("Comp", "on"),
              { { fx ("Comp", "threshold"), "Threshold" }, { fx ("Comp", "ratio"), "Ratio" }, { fx ("Comp", "makeup"), "Makeup" } } },

            { FxKind::Looper, "LOOPER", tag ({ "RECORD", "LAYER" }), theme::forFx (8), param::loop ("on"),
              { { param::loop ("rec"), "REC", C::Toggle }, { param::loop ("length"), "LENGTH", C::Choice }, { param::loop ("level"), "Loop Level" } },
              "CLEAR", "Erase the loop", actions.clearLoop },

            { FxKind::Arp, "ARPEGGIATOR", tag ({ "STEP", "PATTERN", "PULSE" }), theme::arp, param::arp ("on"),
              { { param::arp ("mode"), "MODE", C::Choice }, { param::arp ("rate"), "RATE", C::Choice },
                { param::arp ("octaves"), "Octaves" }, { param::arp ("gate"), "Gate" } } },
        };

        std::vector<std::unique_ptr<FxCard>> cards;
        for (const auto& s : specs)
            cards.push_back (std::make_unique<FxCard> (ctx, s));
        return cards;
    }
}
