#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Parameters.h"

// Fixed colour language (research/03-synth-design.md): same colour = same thing everywhere.
namespace lumen::theme
{
    inline const juce::Colour background { 0xff101218 };
    inline const juce::Colour panel      { 0xff1a1d26 };
    inline const juce::Colour panelEdge  { 0xff272b38 };
    inline const juce::Colour text       { 0xffe6e8ee };
    inline const juce::Colour textDim    { 0xff8a90a2 };

    inline const juce::Colour oscA   { 0xff35d0e0 };   // cyan
    inline const juce::Colour oscB   { 0xffffb347 };   // amber
    inline const juce::Colour oscC   { 0xffe052c8 };   // magenta
    inline const juce::Colour filter { 0xff7aa2ff };
    inline const juce::Colour env    { 0xff9be37a };
    inline const juce::Colour lfo    { 0xffc9a0ff };
    inline const juce::Colour global { 0xffd0d4de };
    inline const juce::Colour fx     { 0xffffa07a };
    inline const juce::Colour arp    { 0xff6ff0c4 };
    inline const juce::Colour well   { 0xff0c0e13 };   // display / inset background

    inline juce::Colour forOsc (int i) { return i == 0 ? oscA : i == 1 ? oscB : oscC; }

    // One colour per effect card, in signal order:
    // distortion, EQ, chorus, phaser, delay, reverb, compressor.
    inline juce::Colour forFx (int i)
    {
        static const juce::uint32 colours[] = { 0xffff6b4a, 0xffb4e04a, 0xff4ac8ff, 0xffb07aff,
                                                0xff5a8cff, 0xffff6fb5, 0xffffc24a,
                                                0xff4fe0c0, 0xffff5c7a };   // 7 = convolution, 8 = looper
        return juce::Colour (colours[juce::jlimit (0, 8, i)]);
    }

    // Modulation sources: every ring, chip and matrix row uses these.
    inline juce::Colour forSource (int s)
    {
        switch (s)
        {
            case param::srcLfo1:      return juce::Colour (0xffc9a0ff);
            case param::srcLfo2:      return juce::Colour (0xffff7eb6);
            case param::srcFilterEnv: return juce::Colour (0xff9be37a);
            case param::srcModEnv:    return juce::Colour (0xffe8d65c);
            case param::srcVelocity:  return juce::Colour (0xffff8a5c);
            case param::srcModWheel:  return juce::Colour (0xff8ad4ff);
            default:
                if (s >= param::srcMacro1 && s <= param::srcMacro8)
                    return juce::Colour (0xff6ff0c4);   // mint: all macros
                return textDim;
        }
    }

    class LookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            setColourScheme (getMidnightColourScheme());
            setColour (juce::PopupMenu::backgroundColourId, panel);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, panelEdge.brighter (0.2f));
            setColour (juce::BubbleComponent::backgroundColourId, panel);
            setColour (juce::BubbleComponent::outlineColourId, panelEdge);
            setColour (juce::TooltipWindow::backgroundColourId, panel);
            setColour (juce::TooltipWindow::textColourId, text);
            setColour (juce::TooltipWindow::outlineColourId, panelEdge);
            setColour (juce::Label::textColourId, text);
            setColour (juce::ComboBox::backgroundColourId, background);
            setColour (juce::ComboBox::outlineColourId, panelEdge);
            setColour (juce::TextButton::buttonColourId, panel);
            setColour (juce::TextButton::buttonOnColourId, panelEdge.brighter (0.3f));
            setColour (juce::TextButton::textColourOffId, textDim);
            setColour (juce::TextButton::textColourOnId, text);
        }

        // Flat buttons; page tabs (radio groups) get an accent line when selected.
        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            const bool on = b.getToggleState();
            auto fill = on ? panelEdge.brighter (0.15f) : panel.brighter (over ? 0.08f : 0.0f);
            if (down)
                fill = fill.brighter (0.1f);
            g.setColour (fill);
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (on ? b.findColour (juce::TextButton::textColourOnId).withAlpha (0.55f) : panelEdge);
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
        }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            const juce::Rectangle<float> r (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f);
            g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (box.findColour (juce::ComboBox::outlineColourId));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);

            const float cx = (float) w - 11.0f, cy = (float) h * 0.5f;
            juce::Path arrow;
            arrow.startNewSubPath (cx - 3.5f, cy - 1.5f);
            arrow.lineTo (cx, cy + 2.0f);
            arrow.lineTo (cx + 3.5f, cy - 1.5f);
            g.setColour (box.findColour (juce::ComboBox::arrowColourId).withAlpha (box.isEnabled() ? 1.0f : 0.4f));
            g.strokePath (arrow, juce::PathStrokeType (1.6f));
        }

        void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
        {
            label.setBounds (6, 0, box.getWidth() - 24, box.getHeight());
            label.setFont (getComboBoxFont (box));
        }

        juce::Font getComboBoxFont (juce::ComboBox&) override              { return juce::Font (juce::FontOptions (13.0f)); }
        juce::Font getPopupMenuFont() override                              { return juce::Font (juce::FontOptions (14.0f)); }
        juce::Font getTextButtonFont (juce::TextButton&, int) override      { return juce::Font (juce::FontOptions (13.0f, juce::Font::bold)); }
    };
}
