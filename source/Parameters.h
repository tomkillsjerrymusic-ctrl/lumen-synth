#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Central list of parameter IDs. Never rename an ID once released:
// hosts store automation and presets by these strings.
namespace lumen::param
{
    inline constexpr const char* masterGain = "masterGain";
    inline constexpr const char* attack     = "ampAttack";
    inline constexpr const char* decay      = "ampDecay";
    inline constexpr const char* sustain    = "ampSustain";
    inline constexpr const char* release    = "ampRelease";
    inline constexpr const char* cutoff     = "filterCutoff";

    inline constexpr int version = 1;

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
