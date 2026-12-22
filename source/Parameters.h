#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

// Central list of parameter IDs.
//
// FROZEN since v0.4.0 (tests/parameters.snapshot, checked by LumenRenderTest):
//  - never rename or remove an ID, or change a range; hosts store automation
//    and projects by these strings and normalised values
//  - choice lists (including mod sources / targets) are stored by index:
//    only APPEND new items at the end, never reorder or insert
//  - new modulation targets must be appended after tgt::pitch, new sources
//    after the macros
// Adding new parameters is fine.
namespace lumen::param
{
    inline constexpr int version     = 1;
    inline constexpr int numOscs     = 3;
    inline constexpr int numFilters  = 2;
    inline constexpr int numEnvs     = 3;   // 0 = amp, 1 = filter, 2 = mod
    inline constexpr int numLfos     = 2;
    inline constexpr int numModSlots = 16;
    inline constexpr int numMacros   = 8;

    inline juce::String osc (int i, const char* name)    { return "osc" + juce::String::charToString ((juce::juce_wchar) ('A' + i)) + "_" + name; }
    inline juce::String filter (int i, const char* name) { return "flt" + juce::String (i + 1) + "_" + name; }
    inline juce::String env (int i, const char* name)    { return "env" + juce::String (i + 1) + "_" + name; }
    inline juce::String lfo (int i, const char* name)    { return "lfo" + juce::String (i + 1) + "_" + name; }
    inline juce::String mod (int slot, const char* name) { return "mod" + juce::String (slot + 1) + "_" + name; }
    inline juce::String macro (int i)                    { return "macro" + juce::String (i + 1); }
    inline juce::String fx (const char* unit, const char* name) { return juce::String ("fx") + unit + "_" + name; }
    inline juce::String arp (const char* name)           { return juce::String ("arp_") + name; }
    inline juce::String loop (const char* name)          { return juce::String ("loop_") + name; }   // looper (v0.6)

    // Non-parameter state stored in the APVTS tree (saved with projects and presets).
    inline juce::Identifier macroNameProperty (int i) { return juce::Identifier ("macroName" + juce::String (i + 1)); }
    inline const juce::Identifier presetNameProperty     { "presetName" };
    inline const juce::Identifier presetCategoryProperty { "presetCategory" };
    inline const juce::Identifier stateVersionProperty   { "stateVersion" };
    inline const juce::Identifier convIrFileProperty     { "convIrFile" };   // path of the user's impulse response
    inline constexpr int currentStateVersion = 1;   // bump + migrate in applyStateXml if the format changes

    inline const juce::String masterGain    { "masterGain" };
    inline const juce::String filterRouting { "filterRouting" };
    inline const juce::String bendRange     { "bendRange" };
    inline const juce::String pitch         { "pitch" };
    inline const juce::String voiceMode     { "voiceMode" };   // Poly / Mono / Legato (v0.5)
    inline const juce::String glide         { "glide" };       // portamento time in seconds (v0.5)

    enum class VoiceMode { Poly, Mono, Legato };

    enum class FilterType { LP12, HP12, BP12, LP24, HP24 };
    enum class LfoShape   { Sine, Triangle, Saw, Square, SampleHold };

    // ---- Modulation sources -------------------------------------------------
    enum ModSource { srcNone, srcLfo1, srcLfo2, srcFilterEnv, srcModEnv, srcVelocity, srcModWheel,
                     srcMacro1, srcMacro8 = srcMacro1 + numMacros - 1, numModSources };
    inline bool isBipolarSource (int s) { return s == srcLfo1 || s == srcLfo2; }

    // ---- Modulation targets (continuous parameters, fixed order) -------------
    // A target's modulation is an offset in the parameter's normalised 0..1
    // range, so depth means the same thing on every knob (as drawn on the ring).
    namespace tgt
    {
        enum OscField { OscPos, OscLevel, OscPan, OscDetune, OscFine,
                        OscTilt, OscSpecCutoff, OscSpecRes, OscStretch, OscBlur, OscHarmMix, numOscFields };
        enum FltField { FltCutoff, FltRes, FltDrive, FltEnv, numFltFields };

        constexpr int osc (int i, OscField f)  { return i * numOscFields + f; }
        constexpr int flt (int i, FltField f)  { return numOscs * numOscFields + i * numFltFields + f; }
        constexpr int lfoRate (int i)          { return numOscs * numOscFields + numFilters * numFltFields + i; }
        constexpr int pitch = numOscs * numOscFields + numFilters * numFltFields + numLfos;   // global pitch
        constexpr int count = pitch + 1;
    }

    struct ModTarget { juce::String paramId; juce::String name; };
    const std::vector<ModTarget>& modTargets();   // index == tgt:: index

    // Choice index for a target parameter (0 = "None", target t = t + 1).
    int modTargetChoiceFor (const juce::String& paramId);

    juce::StringArray filterTypeNames();
    juce::StringArray lfoShapeNames();
    juce::StringArray lfoDivisionNames();
    double lfoDivisionBeats (int index);
    juce::StringArray modSourceNames();
    juce::StringArray modTargetChoices();

    // FX and arpeggiator choices
    juce::StringArray distTypeNames();
    juce::StringArray delayTimeNames();
    double delayTimeBeats (int index);
    juce::StringArray arpModeNames();
    juce::StringArray arpRateNames();
    juce::StringArray loopLengthNames();
    double loopLengthBeats (int index);
    double arpRateBeats (int index);

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
