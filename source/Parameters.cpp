#include "Parameters.h"
#include "dsp/Wavetable.h"
#include "dsp/Spectral.h"
#include "dsp/ImpulseResponses.h"

namespace lumen::param
{
    juce::StringArray filterTypeNames() { return { "LP 12", "HP 12", "BP 12", "LP 24", "HP 24" }; }
    juce::StringArray lfoShapeNames()   { return { "Sine", "Triangle", "Saw", "Square", "S&H" }; }
    juce::StringArray lfoDivisionNames() { return { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/4 T", "1/8 T", "1/16 T", "1/4 D", "1/8 D" }; }
    double lfoDivisionBeats (int i)
    {
        static const double beats[] = { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 1.5, 0.75 };
        return beats[juce::jlimit (0, 11, i)];
    }

    juce::StringArray modSourceNames()
    {
        juce::StringArray s { "None", "LFO 1", "LFO 2", "Filter Env", "Mod Env", "Velocity", "Mod Wheel" };
        for (int i = 0; i < numMacros; ++i)
            s.add ("Macro " + juce::String (i + 1));
        return s;
    }

    juce::StringArray distTypeNames()  { return { "Soft", "Hard", "Fold" }; }
    juce::StringArray delayTimeNames() { return { "1/32", "1/16", "1/16 D", "1/8", "1/8 D", "1/4", "1/4 D", "1/2" }; }
    double delayTimeBeats (int i)
    {
        static const double beats[] = { 0.125, 0.25, 0.375, 0.5, 0.75, 1.0, 1.5, 2.0 };
        return beats[juce::jlimit (0, 7, i)];
    }
    juce::StringArray arpModeNames()   { return { "Up", "Down", "Up/Down", "Random", "As Played" }; }
    juce::StringArray arpRateNames()   { return { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" }; }
    double arpRateBeats (int i)
    {
        static const double beats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
        return beats[juce::jlimit (0, 5, i)];
    }

    juce::StringArray loopLengthNames() { return { "1 bar", "2 bars", "4 bars", "8 bars" }; }
    double loopLengthBeats (int i)      { return 4.0 * (double) (1 << juce::jlimit (0, 3, i)); }

    const std::vector<ModTarget>& modTargets()
    {
        static const std::vector<ModTarget> targets = []
        {
            std::vector<ModTarget> v;
            const char* oscIds[]   = { "pos", "level", "pan", "detune", "fine",
                                       "tilt", "specCut", "specRes", "stretch", "blur", "harmMix" };
            const char* oscNames[] = { "Position", "Level", "Pan", "Detune", "Fine",
                                       "Tilt", "Spec Cutoff", "Spec Res", "Stretch", "Blur", "Harm Mix" };
            for (int i = 0; i < numOscs; ++i)
                for (int f = 0; f < tgt::numOscFields; ++f)
                    v.push_back ({ osc (i, oscIds[f]), "Osc " + juce::String::charToString ((juce::juce_wchar) ('A' + i)) + " " + oscNames[f] });

            const char* fltIds[]   = { "cutoff", "res", "drive", "env" };
            const char* fltNames[] = { "Cutoff", "Resonance", "Drive", "Env Amount" };
            for (int i = 0; i < numFilters; ++i)
                for (int f = 0; f < tgt::numFltFields; ++f)
                    v.push_back ({ filter (i, fltIds[f]), "Filter " + juce::String (i + 1) + " " + fltNames[f] });

            for (int i = 0; i < numLfos; ++i)
                v.push_back ({ lfo (i, "rate"), "LFO " + juce::String (i + 1) + " Rate" });

            v.push_back ({ pitch, "Pitch" });

            jassert ((int) v.size() == tgt::count);
            return v;
        }();
        return targets;
    }

    juce::StringArray modTargetChoices()
    {
        juce::StringArray s { "None" };
        for (const auto& t : modTargets())
            s.add (t.name);
        return s;
    }

    int modTargetChoiceFor (const juce::String& paramId)
    {
        const auto& t = modTargets();
        for (size_t i = 0; i < t.size(); ++i)
            if (t[i].paramId == paramId)
                return (int) i + 1;
        return 0;
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        using Group = AudioProcessorParameterGroup;
        AudioProcessorValueTreeState::ParameterLayout layout;

        auto pid = [] (const String& id) { return ParameterID { id, version }; };
        auto timeRange = NormalisableRange<float> (0.001f, 10.0f, 0.0f, 0.3f);
        auto seconds = AudioParameterFloatAttributes().withLabel ("s");

        // ---- Oscillators ----------------------------------------------------
        for (int i = 0; i < numOscs; ++i)
        {
            const auto letter = String::charToString ((juce_wchar) ('A' + i));
            const auto n = "Osc " + letter + " ";
            auto g = std::make_unique<Group> ("osc" + letter, "Osc " + letter, "|");

            g->addChild (std::make_unique<AudioParameterBool>   (pid (osc (i, "on")),     n + "On", i == 0));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (osc (i, "table")),  n + "Table", WavetableBank::names(), i == 0 ? 0 : 1));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "pos")),    n + "Position", NormalisableRange<float> (0.0f, 1.0f), i == 0 ? 0.66f : 0.0f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "level")),  n + "Level", NormalisableRange<float> (0.0f, 1.0f), 0.8f));
            g->addChild (std::make_unique<AudioParameterInt>    (pid (osc (i, "oct")),    n + "Octave", -3, 3, 0));
            g->addChild (std::make_unique<AudioParameterInt>    (pid (osc (i, "semi")),   n + "Semi", -12, 12, 0));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "fine")),   n + "Fine", NormalisableRange<float> (-100.0f, 100.0f), 0.0f,
                                                                 AudioParameterFloatAttributes().withLabel ("ct")));
            g->addChild (std::make_unique<AudioParameterInt>    (pid (osc (i, "unison")), n + "Unison", 1, 8, 1));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "detune")), n + "Detune", NormalisableRange<float> (0.0f, 1.0f), 0.2f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "pan")),    n + "Pan", NormalisableRange<float> (-1.0f, 1.0f), 0.0f));

            // Spectral / additive (M3)
            const NormalisableRange<float> unit (0.0f, 1.0f), bipolar (-1.0f, 1.0f);
            g->addChild (std::make_unique<AudioParameterChoice> (pid (osc (i, "mode")),      n + "Mode", spectral::modeNames(), 0));
            g->addChild (std::make_unique<AudioParameterBool>   (pid (osc (i, "spectral")),  n + "Spectral", false));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "harmonics")), n + "Harmonics",
                                                                 NormalisableRange<float> (1.0f, (float) spectral::maxHarmonics, 1.0f, 0.4f), 64.0f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "tilt")),      n + "Tilt", bipolar, 0.0f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "even")),      n + "Even", unit, 1.0f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "stretch")),   n + "Stretch", bipolar, 0.0f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "blur")),      n + "Blur", unit, 0.0f));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (osc (i, "specFilter")), n + "Spec Filter", spectral::filterNames(), 0));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "specCut")),   n + "Spec Cutoff", unit, 0.5f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "specRes")),   n + "Spec Res", unit, 0.3f));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (osc (i, "harmonize")), n + "Harmonize", spectral::harmonizeNames(), 0));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "harmMix")),   n + "Harm Mix", unit, 0.5f));

            // Resynthesis playback (M4)
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "speed")),     n + "Speed",
                                                                 NormalisableRange<float> (0.0f, 4.0f, 0.0f, 0.5f), 1.0f,
                                                                 AudioParameterFloatAttributes().withLabel ("x")));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (osc (i, "playback")),  n + "Playback", StringArray { "Once", "Loop" }, 0));

            // Unison stereo width (v0.5); 0.7 was the fixed value before.
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (osc (i, "width")),     n + "Width", unit, 0.7f));
            layout.add (std::move (g));
        }

        // ---- Filters ----------------------------------------------------------
        for (int i = 0; i < numFilters; ++i)
        {
            const auto n = "Filter " + String (i + 1) + " ";
            auto g = std::make_unique<Group> ("flt" + String (i + 1), "Filter " + String (i + 1), "|");

            g->addChild (std::make_unique<AudioParameterBool>   (pid (filter (i, "on")),     n + "On", i == 0));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (filter (i, "type")),   n + "Type", filterTypeNames(), i == 0 ? 3 : 1));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (filter (i, "cutoff")), n + "Cutoff",
                                                                 NormalisableRange<float> (20.0f, 20000.0f, 0.0f, 0.25f), i == 0 ? 6000.0f : 80.0f,
                                                                 AudioParameterFloatAttributes().withLabel ("Hz")));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (filter (i, "res")),    n + "Resonance", NormalisableRange<float> (0.0f, 1.0f), 0.15f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (filter (i, "drive")),  n + "Drive", NormalisableRange<float> (0.0f, 1.0f), 0.0f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (filter (i, "env")),    n + "Env Amount", NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (filter (i, "key")),    n + "Key Track", NormalisableRange<float> (0.0f, 1.0f), 0.0f));
            layout.add (std::move (g));
        }

        // ---- Envelopes --------------------------------------------------------
        const char* envNames[]   = { "Amp Env ", "Filter Env ", "Mod Env " };
        const float decays[]     = { 0.3f, 0.5f, 0.6f };
        const float sustains[]   = { 0.7f, 0.2f, 0.0f };
        for (int i = 0; i < numEnvs; ++i)
        {
            const String n = envNames[i];
            auto g = std::make_unique<Group> ("env" + String (i + 1), n.trim(), "|");
            g->addChild (std::make_unique<AudioParameterFloat> (pid (env (i, "attack")),  n + "Attack",  timeRange, 0.005f, seconds));
            g->addChild (std::make_unique<AudioParameterFloat> (pid (env (i, "decay")),   n + "Decay",   timeRange, decays[i], seconds));
            g->addChild (std::make_unique<AudioParameterFloat> (pid (env (i, "sustain")), n + "Sustain", NormalisableRange<float> (0.0f, 1.0f), sustains[i]));
            g->addChild (std::make_unique<AudioParameterFloat> (pid (env (i, "release")), n + "Release", timeRange, 0.3f, seconds));
            layout.add (std::move (g));
        }

        // ---- LFOs -------------------------------------------------------------
        for (int i = 0; i < numLfos; ++i)
        {
            const auto n = "LFO " + String (i + 1) + " ";
            auto g = std::make_unique<Group> ("lfo" + String (i + 1), n.trim(), "|");
            g->addChild (std::make_unique<AudioParameterChoice> (pid (lfo (i, "shape")), n + "Shape", lfoShapeNames(), 0));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (lfo (i, "rate")),  n + "Rate",
                                                                 NormalisableRange<float> (0.01f, 20.0f, 0.0f, 0.3f), 2.0f,
                                                                 AudioParameterFloatAttributes().withLabel ("Hz")));
            // Tempo sync (v0.5)
            g->addChild (std::make_unique<AudioParameterBool>   (pid (lfo (i, "sync")),     n + "Sync", false));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (lfo (i, "division")), n + "Division", lfoDivisionNames(), 4));
            layout.add (std::move (g));
        }

        // ---- Modulation matrix --------------------------------------------------
        {
            auto g = std::make_unique<Group> ("modMatrix", "Mod Matrix", "|");
            const auto sources = modSourceNames();
            const auto targets = modTargetChoices();
            for (int s = 0; s < numModSlots; ++s)
            {
                const auto n = "Mod " + String (s + 1) + " ";
                g->addChild (std::make_unique<AudioParameterChoice> (pid (mod (s, "src")), n + "Source", sources, 0));
                g->addChild (std::make_unique<AudioParameterChoice> (pid (mod (s, "tgt")), n + "Target", targets, 0));
                g->addChild (std::make_unique<AudioParameterFloat>  (pid (mod (s, "amt")), n + "Amount", NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
            }
            layout.add (std::move (g));
        }

        // ---- Macros -----------------------------------------------------------
        {
            auto g = std::make_unique<Group> ("macros", "Macros", "|");
            for (int i = 0; i < numMacros; ++i)
                g->addChild (std::make_unique<AudioParameterFloat> (pid (macro (i)), "Macro " + String (i + 1), NormalisableRange<float> (0.0f, 1.0f), 0.0f));
            layout.add (std::move (g));
        }

        // ---- Effects ----------------------------------------------------------
        {
            const NormalisableRange<float> unit (0.0f, 1.0f);
            const NormalisableRange<float> rate (0.05f, 5.0f, 0.0f, 0.4f);
            const NormalisableRange<float> eqGain (-12.0f, 12.0f);
            auto dB = AudioParameterFloatAttributes().withLabel ("dB");
            auto hz = AudioParameterFloatAttributes().withLabel ("Hz");
            auto g = std::make_unique<Group> ("fx", "Effects", "|");

            g->addChild (std::make_unique<AudioParameterBool>   (pid (fx ("Dist", "on")),    "Distortion On", false));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (fx ("Dist", "type")),  "Distortion Type", distTypeNames(), 0));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Dist", "drive")), "Distortion Drive", unit, 0.3f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Dist", "mix")),   "Distortion Mix", unit, 1.0f));

            g->addChild (std::make_unique<AudioParameterBool>   (pid (fx ("Eq", "on")),      "EQ On", false));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Eq", "low")),     "EQ Low", eqGain, 0.0f, dB));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Eq", "mid")),     "EQ Mid", eqGain, 0.0f, dB));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Eq", "midFreq")), "EQ Mid Freq", NormalisableRange<float> (200.0f, 8000.0f, 0.0f, 0.3f), 1000.0f, hz));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Eq", "high")),    "EQ High", eqGain, 0.0f, dB));

            g->addChild (std::make_unique<AudioParameterBool>   (pid (fx ("Chorus", "on")),    "Chorus On", false));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Chorus", "rate")),  "Chorus Rate", rate, 0.6f, hz));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Chorus", "depth")), "Chorus Depth", unit, 0.4f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Chorus", "mix")),   "Chorus Mix", unit, 0.5f));

            g->addChild (std::make_unique<AudioParameterBool>   (pid (fx ("Phaser", "on")),       "Phaser On", false));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Phaser", "rate")),     "Phaser Rate", rate, 0.3f, hz));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Phaser", "depth")),    "Phaser Depth", unit, 0.6f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Phaser", "feedback")), "Phaser Feedback", NormalisableRange<float> (-0.9f, 0.9f), 0.3f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Phaser", "mix")),      "Phaser Mix", unit, 0.5f));

            g->addChild (std::make_unique<AudioParameterBool>   (pid (fx ("Delay", "on")),       "Delay On", false));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (fx ("Delay", "time")),     "Delay Time", delayTimeNames(), 4));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Delay", "feedback")), "Delay Feedback", NormalisableRange<float> (0.0f, 0.95f), 0.35f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Delay", "mix")),      "Delay Mix", unit, 0.25f));
            g->addChild (std::make_unique<AudioParameterBool>   (pid (fx ("Delay", "pingpong")), "Delay Ping-Pong", true));

            g->addChild (std::make_unique<AudioParameterBool>   (pid (fx ("Reverb", "on")),      "Reverb On", false));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Reverb", "size")),    "Reverb Size", unit, 0.6f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Reverb", "damping")), "Reverb Damping", unit, 0.4f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Reverb", "width")),   "Reverb Width", unit, 1.0f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Reverb", "mix")),     "Reverb Mix", unit, 0.25f));

            g->addChild (std::make_unique<AudioParameterBool>   (pid (fx ("Comp", "on")),        "Compressor On", false));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Comp", "threshold")), "Compressor Threshold", NormalisableRange<float> (-40.0f, 0.0f), -12.0f, dB));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Comp", "ratio")),     "Compressor Ratio", NormalisableRange<float> (1.0f, 20.0f, 0.0f, 0.5f), 4.0f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Comp", "makeup")),    "Compressor Makeup", NormalisableRange<float> (0.0f, 24.0f), 0.0f, dB));

            // Convolution reverb (v0.6)
            g->addChild (std::make_unique<AudioParameterBool>   (pid (fx ("Conv", "on")),       "Convolution On", false));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (fx ("Conv", "space")),    "Convolution Space", ir::names(), (int) ir::Hall));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Conv", "predelay")), "Convolution Pre-Delay", NormalisableRange<float> (0.0f, 0.2f), 0.0f,
                                                                 AudioParameterFloatAttributes().withLabel ("s")));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Conv", "tone")),     "Convolution Tone", unit, 0.8f));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (fx ("Conv", "mix")),      "Convolution Mix", unit, 0.3f));
            layout.add (std::move (g));
        }

        // ---- Arpeggiator ------------------------------------------------------
        {
            auto g = std::make_unique<Group> ("arp", "Arpeggiator", "|");
            g->addChild (std::make_unique<AudioParameterBool>   (pid (arp ("on")),      "Arp On", false));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (arp ("mode")),    "Arp Mode", arpModeNames(), 0));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (arp ("rate")),    "Arp Rate", arpRateNames(), 3));
            g->addChild (std::make_unique<AudioParameterInt>    (pid (arp ("octaves")), "Arp Octaves", 1, 4, 1));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (arp ("gate")),    "Arp Gate", NormalisableRange<float> (0.05f, 1.0f), 0.6f));
            layout.add (std::move (g));
        }

        // ---- Looper (v0.6) -----------------------------------------------------
        {
            auto g = std::make_unique<Group> ("looper", "Looper", "|");
            g->addChild (std::make_unique<AudioParameterBool>   (pid (loop ("on")),     "Looper On", false));
            g->addChild (std::make_unique<AudioParameterBool>   (pid (loop ("rec")),    "Looper Record", false));
            g->addChild (std::make_unique<AudioParameterChoice> (pid (loop ("length")), "Looper Length", loopLengthNames(), 2));
            g->addChild (std::make_unique<AudioParameterFloat>  (pid (loop ("level")),  "Looper Level", NormalisableRange<float> (0.0f, 1.0f), 1.0f));
            layout.add (std::move (g));
        }

        // ---- Global -----------------------------------------------------------
        auto g = std::make_unique<Group> ("global", "Global", "|");
        g->addChild (std::make_unique<AudioParameterChoice> (pid (filterRouting), "Filter Routing", StringArray { "Serial", "Parallel" }, 0));
        g->addChild (std::make_unique<AudioParameterFloat>  (pid (pitch), "Pitch", NormalisableRange<float> (-24.0f, 24.0f), 0.0f,
                                                             AudioParameterFloatAttributes().withLabel ("st")));
        g->addChild (std::make_unique<AudioParameterInt>    (pid (bendRange), "Bend Range", 0, 24, 2));
        g->addChild (std::make_unique<AudioParameterFloat>  (pid (masterGain), "Master",
                                                             NormalisableRange<float> (-60.0f, 6.0f, 0.1f), -6.0f,
                                                             AudioParameterFloatAttributes().withLabel ("dB")));
        // Performance (v0.5)
        g->addChild (std::make_unique<AudioParameterChoice> (pid (voiceMode), "Voice Mode", StringArray { "Poly", "Mono", "Legato" }, 0));
        g->addChild (std::make_unique<AudioParameterFloat>  (pid (glide), "Glide", NormalisableRange<float> (0.0f, 2.0f, 0.0f, 0.4f), 0.0f,
                                                             AudioParameterFloatAttributes().withLabel ("s")));
        layout.add (std::move (g));

        return layout;
    }
}
