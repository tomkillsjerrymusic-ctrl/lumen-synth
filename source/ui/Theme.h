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

    inline juce::Colour forOsc (int i) { return i == 0 ? oscA : i == 1 ? oscB : oscC; }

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

        juce::Font getComboBoxFont (juce::ComboBox&) override              { return juce::Font (juce::FontOptions (13.0f)); }
        juce::Font getPopupMenuFont() override                              { return juce::Font (juce::FontOptions (14.0f)); }
        juce::Font getTextButtonFont (juce::TextButton&, int) override      { return juce::Font (juce::FontOptions (13.0f, juce::Font::bold)); }
    };
}
