#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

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
}
