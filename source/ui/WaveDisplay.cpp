#include "WaveDisplay.h"
#include "Parameters.h"
#include "Theme.h"

namespace lumen
{
    WaveDisplay::WaveDisplay (juce::AudioProcessorValueTreeState& state, const WavetableBank& b,
                              int oscIndex, juce::Colour c)
        : bank (b), colour (c),
          on    (state.getRawParameterValue (param::osc (oscIndex, "on"))),
          table (state.getRawParameterValue (param::osc (oscIndex, "table"))),
          pos   (state.getRawParameterValue (param::osc (oscIndex, "pos")))
    {
        setInterceptsMouseClicks (false, false);
        startTimerHz (30);
    }

    void WaveDisplay::timerCallback()
    {
        const float o = on->load(), t = table->load(), p = pos->load();
        if (o != lastOn || t != lastTable || p != lastPos)
        {
            lastOn = o; lastTable = t; lastPos = p;
            repaint();
        }
    }

    juce::Path WaveDisplay::framePath (const Wavetable& wt, float position, juce::Rectangle<float> area) const
    {
        const float framePos = juce::jlimit (0.0f, 1.0f, position) * (float) (wt.getNumFrames() - 1);
        const int f0 = (int) framePos;
        const int f1 = juce::jmin (f0 + 1, wt.getNumFrames() - 1);
        const float frac = framePos - (float) f0;
        const float* a = wt.getFrame (0, f0);
        const float* b = wt.getFrame (0, f1);

        constexpr int points = 200;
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

    void WaveDisplay::paint (juce::Graphics& g)
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour (theme::background);
        g.fillRoundedRectangle (bounds, 6.0f);

        const bool active = lastOn > 0.5f;
        const auto& wt = bank.get ((int) lastTable);
        const auto base = active ? colour : theme::textDim;

        // Depth stack: frame 0 at the front, last frame at the back.
        auto inner = bounds.reduced (8.0f, 6.0f);
        auto areaForDepth = [inner] (float depth)
        {
            const float w = inner.getWidth() * 0.78f;
            const float h = inner.getHeight() * 0.72f;
            return juce::Rectangle<float> (inner.getX() + depth * (inner.getWidth() - w),
                                           inner.getBottom() - h - depth * (inner.getHeight() - h), w, h);
        };

        constexpr int stack = 9;
        for (int k = stack - 1; k >= 0; --k)
        {
            const float depth = (float) k / (float) (stack - 1);
            g.setColour (base.withAlpha (0.10f + 0.06f * (1.0f - depth)));
            g.strokePath (framePath (wt, depth, areaForDepth (depth)), juce::PathStrokeType (1.0f));
        }

        // Current frame, bright, with soft glow and fill.
        const float p = juce::jlimit (0.0f, 1.0f, lastPos);
        const auto area = areaForDepth (p);
        auto path = framePath (wt, p, area);

        juce::Path fill (path);
        fill.lineTo (area.getRight(), area.getCentreY());
        fill.lineTo (area.getX(), area.getCentreY());
        fill.closeSubPath();
        g.setColour (base.withAlpha (0.12f));
        g.fillPath (fill);

        g.setColour (base.withAlpha (0.25f));
        g.strokePath (path, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (base.withAlpha (active ? 1.0f : 0.5f));
        g.strokePath (path, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (theme::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (wt.getName() + "  " + juce::String (juce::roundToInt (p * 100.0f)) + "%",
                    bounds.reduced (8.0f, 4.0f), juce::Justification::topLeft);
    }
}
