#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Central list of parameter IDs. Never rename an ID once released:
// hosts store automation and presets by these strings.
namespace lumen::param
{
    inline constexpr int version    = 1;
    inline constexpr int numOscs    = 3;
    inline constexpr int numFilters = 2;
    inline constexpr int numEnvs    = 2;   // 0 = amp, 1 = filter
    inline constexpr int numLfos    = 2;

    inline juce::String osc (int i, const char* name)    { return "osc" + juce::String::charToString ((juce::juce_wchar) ('A' + i)) + "_" + name; }
    inline juce::String filter (int i, const char* name) { return "flt" + juce::String (i + 1) + "_" + name; }
    inline juce::String env (int i, const char* name)    { return "env" + juce::String (i + 1) + "_" + name; }
    inline juce::String lfo (int i, const char* name)    { return "lfo" + juce::String (i + 1) + "_" + name; }

    inline const juce::String masterGain    { "masterGain" };
    inline const juce::String filterRouting { "filterRouting" };
    inline const juce::String bendRange     { "bendRange" };

    enum class FilterType { LP12, HP12, BP12, LP24, HP24 };
    enum class LfoShape   { Sine, Triangle, Saw, Square, SampleHold };
    enum class LfoDest    { Off, Pitch, Cutoff, WtPosition, Level };

    juce::StringArray filterTypeNames();
    juce::StringArray lfoShapeNames();
    juce::StringArray lfoDestNames();

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
