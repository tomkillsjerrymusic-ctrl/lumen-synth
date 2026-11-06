#include "Displays.h"
#include "Parameters.h"
#include "Theme.h"

namespace lumen
{
    // =========================================================================
    // HeroDisplay
    // =========================================================================
    namespace
    {
        juce::Path framePath (const Wavetable& wt, float position, juce::Rectangle<float> area, int points = 256)
        {
            const float framePos = juce::jlimit (0.0f, 1.0f, position) * (float) (wt.getNumFrames() - 1);
            const int f0 = (int) framePos;
            const int f1 = juce::jmin (f0 + 1, wt.getNumFrames() - 1);
            const float frac = framePos - (float) f0;
            const float* a = wt.getFrame (0, f0);
            const float* b = wt.getFrame (0, f1);

            juce::Path path;
            for (int i = 0; i < points; ++i)
            {
                const int idx = i * Wavetable::tableSize / points;
                const float v = a[idx] + (b[idx] - a[idx]) * frac;
                const float x = area.getX() + area.getWidth() * (float) i / (float) (points - 1);
                const float y = area.getCentreY() - v * area.getHeight() * 0.45f;
                if (i == 0) path.startNewSubPath (x, y);
                else        path.lineTo (x, y);
            }
            return path;
        }
    }

    HeroDisplay::HeroDisplay (juce::AudioProcessorValueTreeState& s, const WavetableBank& b, const ModDisplay& d)
        : state (s), bank (b), display (d)
    {
        setTitle ("Wavetable display");
    }

    void HeroDisplay::setOsc (int index)
    {
        osc = juce::jlimit (0, param::numOscs - 1, index);
        on = -1;   // force refresh
        refresh();
    }

    void HeroDisplay::refresh()
    {
        const float o = state.getRawParameterValue (param::osc (osc, "on"))->load();
        const float t = state.getRawParameterValue (param::osc (osc, "table"))->load();
        const float p = state.getRawParameterValue (param::osc (osc, "pos"))->load();
        const float live = juce::jlimit (0.0f, 1.0f, p + display.offset (param::tgt::osc (osc, param::tgt::OscPos)));

        if (o != on || t != table || p != basePos || std::abs (live - livePos) > 0.001f)
        {
            on = o; table = t; basePos = p; livePos = live;
            repaint();
        }
    }

    juce::Rectangle<float> HeroDisplay::tabBounds (int i) const
    {
        const float w = 30.0f, h = 22.0f;
        return { (float) getWidth() - 12.0f - (float) (param::numOscs - i) * (w + 4.0f), 10.0f, w, h };
    }

    void HeroDisplay::mouseUp (const juce::MouseEvent& e)
    {
        for (int i = 0; i < param::numOscs; ++i)
            if (tabBounds (i).contains (e.position))
            {
                setOsc (i);
                if (onOscSelected) onOscSelected (i);
            }
    }

    void HeroDisplay::paint (juce::Graphics& g)
    {
        auto bounds = getLocalBounds().toFloat();
        const auto colour = theme::forOsc (osc);
        const bool active = on > 0.5f;
        const auto base = active ? colour : theme::textDim;
        const auto& wt = bank.get ((int) table);

        // Background with a subtle glow in the oscillator colour
        g.setColour (theme::panel);
        g.fillRoundedRectangle (bounds.reduced (1.0f), 8.0f);
        g.setGradientFill (juce::ColourGradient (base.withAlpha (0.10f), bounds.getCentreX(), bounds.getBottom(),
                                                 juce::Colours::transparentBlack, bounds.getCentreX(), bounds.getY(), false));
        g.fillRoundedRectangle (bounds.reduced (1.0f), 8.0f);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (bounds.reduced (1.0f), 8.0f, 1.0f);

        // Title
        g.setColour (colour);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText ("OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + osc)), bounds.reduced (14.0f, 10.0f).removeFromTop (22.0f),
                    juce::Justification::centredLeft);
        g.setColour (theme::textDim);
        g.setFont (juce::FontOptions (12.0f));
        const int frame = juce::roundToInt (livePos * (float) (wt.getNumFrames() - 1)) + 1;
        g.drawText (wt.getName() + "   frame " + juce::String (frame) + " / " + juce::String (wt.getNumFrames())
                        + (active ? "" : "   (off)"),
                    bounds.reduced (14.0f, 10.0f).removeFromTop (22.0f).withTrimmedLeft (64.0f), juce::Justification::centredLeft);

        // Tabs
        for (int i = 0; i < param::numOscs; ++i)
        {
            const auto r = tabBounds (i);
            const auto c = theme::forOsc (i);
            g.setColour (i == osc ? c.withAlpha (0.25f) : theme::background);
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (i == osc ? c : theme::panelEdge);
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
            g.setColour (i == osc ? c : theme::textDim);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + i)), r, juce::Justification::centred);
        }

        // Depth stack
        auto inner = bounds.reduced (20.0f, 16.0f).withTrimmedTop (30.0f);
        auto areaForDepth = [inner] (float depth)
        {
            const float w = inner.getWidth() * 0.74f;
            const float h = inner.getHeight() * 0.62f;
            return juce::Rectangle<float> (inner.getX() + depth * (inner.getWidth() - w),
                                           inner.getBottom() - h - depth * (inner.getHeight() - h), w, h);
        };

        constexpr int stack = 16;
        for (int k = stack - 1; k >= 0; --k)
        {
            const float depth = (float) k / (float) (stack - 1);
            g.setColour (base.withAlpha (0.07f + 0.08f * (1.0f - depth)));
            g.strokePath (framePath (wt, depth, areaForDepth (depth), 160), juce::PathStrokeType (1.0f));
        }

        // Base position (faint) when modulation moves it
        if (std::abs (livePos - basePos) > 0.005f)
        {
            g.setColour (base.withAlpha (0.35f));
            g.strokePath (framePath (wt, basePos, areaForDepth (juce::jlimit (0.0f, 1.0f, basePos))),
                          juce::PathStrokeType (1.2f), juce::AffineTransform());
        }

        // Live frame
        const auto area = areaForDepth (livePos);
        auto path = framePath (wt, livePos, area);

        juce::Path fill (path);
        fill.lineTo (area.getRight(), area.getCentreY());
        fill.lineTo (area.getX(), area.getCentreY());
        fill.closeSubPath();
        g.setColour (base.withAlpha (0.14f));
        g.fillPath (fill);

        g.setColour (base.withAlpha (0.22f));
        g.strokePath (path, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (base.withAlpha (active ? 1.0f : 0.5f));
        g.strokePath (path, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // =========================================================================
    // EnvDisplay
    // =========================================================================
    EnvDisplay::EnvDisplay (juce::AudioProcessorValueTreeState& s, int i, juce::Colour c) : colour (c)
    {
        const char* names[] = { "attack", "decay", "sustain", "release" };
        for (int k = 0; k < 4; ++k)
            params[(size_t) k] = s.getRawParameterValue (param::env (i, names[k]));
        setInterceptsMouseClicks (false, false);
    }

    void EnvDisplay::refresh()
    {
        bool changed = false;
        for (size_t k = 0; k < 4; ++k)
        {
            const float v = params[k]->load();
            changed |= v != last[k];
            last[k] = v;
        }
        if (changed)
            repaint();
    }

    void EnvDisplay::paint (juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (theme::background);
        g.fillRoundedRectangle (b, 5.0f);
        b = b.reduced (6.0f, 5.0f);

        // Log-ish time scaling so 1 ms and 10 s both stay readable.
        auto w = [] (float seconds) { return std::log10 (1.0f + seconds * 200.0f); };
        const float a = w (last[0]), d = w (last[1]), s = last[2], r = w (last[3]);
        const float hold = 1.2f;
        const float scale = b.getWidth() / (a + d + hold + r);

        const float x0 = b.getX(), yTop = b.getY(), yBot = b.getBottom();
        const float xA = x0 + a * scale, xD = xA + d * scale, xS = xD + hold * scale, xR = xS + r * scale;
        const float yS = yBot - s * b.getHeight();

        juce::Path p;
        p.startNewSubPath (x0, yBot);
        p.lineTo (xA, yTop);
        p.quadraticTo (xA + (xD - xA) * 0.25f, yS, xD, yS);
        p.lineTo (xS, yS);
        p.quadraticTo (xS + (xR - xS) * 0.25f, yBot, xR, yBot);

        juce::Path fill (p);
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.25f), 0, yTop, colour.withAlpha (0.02f), 0, yBot, false));
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // =========================================================================
    // LfoDisplay
    // =========================================================================
    LfoDisplay::LfoDisplay (juce::AudioProcessorValueTreeState& s, const ModDisplay& d, int i, juce::Colour c)
        : shape (s.getRawParameterValue (param::lfo (i, "shape"))), display (d), index (i), colour (c)
    {
        setInterceptsMouseClicks (false, false);
    }

    float LfoDisplay::shapeValue (int s, float ph)
    {
        switch ((param::LfoShape) s)
        {
            case param::LfoShape::Sine:     return std::sin (ph * juce::MathConstants<float>::twoPi);
            case param::LfoShape::Triangle: return 1.0f - 4.0f * std::abs (ph - 0.5f);
            case param::LfoShape::Saw:      return 2.0f * ph - 1.0f;
            case param::LfoShape::Square:   return ph < 0.5f ? 1.0f : -1.0f;
            case param::LfoShape::SampleHold:
            {
                static const float steps[] = { 0.3f, -0.7f, 0.9f, -0.2f, 0.6f, -0.9f, 0.1f, -0.5f };
                return steps[juce::jlimit (0, 7, (int) (ph * 8.0f))];
            }
        }
        return 0.0f;
    }

    void LfoDisplay::refresh()
    {
        const float s = shape->load();
        const float ph = display.owner.load() >= 0 ? display.lfoPhase[(size_t) index].load() : -1.0f;
        if (s != lastShape || std::abs (ph - lastPhase) > 0.002f)
        {
            lastShape = s;
            lastPhase = ph;
            repaint();
        }
    }

    void LfoDisplay::paint (juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (theme::background);
        g.fillRoundedRectangle (b, 5.0f);
        b = b.reduced (6.0f, 6.0f);

        g.setColour (theme::panelEdge);
        g.drawHorizontalLine ((int) b.getCentreY(), b.getX(), b.getRight());

        const int s = (int) lastShape;
        constexpr int points = 120;
        juce::Path p;
        for (int i = 0; i < points; ++i)
        {
            const float ph = (float) i / (float) (points - 1);
            const float x = b.getX() + ph * b.getWidth();
            const float y = b.getCentreY() - shapeValue (s, juce::jmin (ph, 0.9999f)) * b.getHeight() * 0.45f;
            if (i == 0) p.startNewSubPath (x, y);
            else        p.lineTo (x, y);
        }
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.6f));

        if (lastPhase >= 0.0f)
        {
            const float x = b.getX() + lastPhase * b.getWidth();
            const float y = b.getCentreY() - shapeValue (s, lastPhase) * b.getHeight() * 0.45f;
            g.setColour (colour.withAlpha (0.25f));
            g.drawVerticalLine ((int) x, b.getY(), b.getBottom());
            g.setColour (theme::text);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x, y }));
        }
    }
}
