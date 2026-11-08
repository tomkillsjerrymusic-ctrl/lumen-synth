// Factory presets. Each preset starts from the default patch and lists only
// what it changes. Values are real parameter values (Hz, seconds, choice index...).
#include "PresetManager.h"
#include "Parameters.h"

namespace lumen
{
    namespace
    {
        using namespace param;

        struct Builder
        {
            FactoryPreset p;

            Builder (const char* name, const char* category) { p.name = name; p.category = category; }

            Builder& set (const juce::String& id, float v)   { p.values.push_back ({ id, v }); return *this; }

            Builder& oscA (const char* n, float v) { return set (osc (0, n), v); }
            Builder& oscB (const char* n, float v) { return set (osc (1, n), v); }
            Builder& oscC (const char* n, float v) { return set (osc (2, n), v); }
            Builder& flt1 (const char* n, float v) { return set (filter (0, n), v); }
            Builder& flt2 (const char* n, float v) { return set (filter (1, n), v); }

            Builder& amp (float a, float d, float s, float r)     { return envelope (0, a, d, s, r); }
            Builder& fltEnv (float a, float d, float s, float r)  { return envelope (1, a, d, s, r); }
            Builder& modEnv (float a, float d, float s, float r)  { return envelope (2, a, d, s, r); }
            Builder& envelope (int i, float a, float d, float s, float r)
            {
                return set (env (i, "attack"), a).set (env (i, "decay"), d).set (env (i, "sustain"), s).set (env (i, "release"), r);
            }

            Builder& lfo1 (int shape, float rate) { return set (lfo (0, "shape"), (float) shape).set (lfo (0, "rate"), rate); }
            Builder& lfo2 (int shape, float rate) { return set (lfo (1, "shape"), (float) shape).set (lfo (1, "rate"), rate); }

            int nextSlot = 0;
            Builder& modulate (int source, const juce::String& targetId, float amount)
            {
                const int s = nextSlot++;
                return set (mod (s, "src"), (float) source)
                      .set (mod (s, "tgt"), (float) modTargetChoiceFor (targetId))
                      .set (mod (s, "amt"), amount);
            }
            Builder& macroTo (int m, const char* name, const juce::String& targetId, float amount, float initial = 0.0f)
            {
                p.macroNames[(size_t) m] = name;
                set (macro (m), initial);
                return modulate (srcMacro1 + m, targetId, amount);
            }

            Builder& fxOn (const char* unit) { return set (fx (unit, "on"), 1.0f); }
            Builder& fxSet (const char* unit, const char* n, float v) { return set (fx (unit, n), v); }
            Builder& delay (int time, float feedback, float mix)
            {
                return fxOn ("Delay").fxSet ("Delay", "time", (float) time).fxSet ("Delay", "feedback", feedback).fxSet ("Delay", "mix", mix);
            }
            Builder& reverb (float size, float mix)
            {
                return fxOn ("Reverb").fxSet ("Reverb", "size", size).fxSet ("Reverb", "mix", mix);
            }
            Builder& chorus (float rate, float depth, float mix)
            {
                return fxOn ("Chorus").fxSet ("Chorus", "rate", rate).fxSet ("Chorus", "depth", depth).fxSet ("Chorus", "mix", mix);
            }

            operator FactoryPreset() const { return p; }
        };

        // Indices for readability
        enum { Basic, Pulse, Formant, Build };                       // wavetables
        enum { WT, Additive };                                       // osc mode
        enum { LP12, HP12, BP12, LP24, HP24 };                       // filter types
        enum { Off, SLow, SHigh, SBand, SComb, SFormant };           // spectral filter
        enum { HOff, HOctUp, HFifth, HOctDown, HTwelfth, HPower };   // harmonize
        enum { Sine, Tri, Saw, Square, SH };                         // LFO shapes
        // delay times: 0 1/32, 1 1/16, 2 1/16D, 3 1/8, 4 1/8D, 5 1/4, 6 1/4D, 7 1/2

        std::vector<FactoryPreset> build()
        {
            std::vector<FactoryPreset> v;

            v.push_back (Builder ("Init", "Init"));

            // ---- Bass ---------------------------------------------------------
            v.push_back (Builder ("Deep Sub Bass", "Bass")
                .oscA ("pos", 0.66f).oscA ("level", 0.45f).oscA ("oct", -1)
                .oscB ("on", 1).oscB ("table", Basic).oscB ("pos", 0.0f).oscB ("oct", -2).oscB ("level", 0.9f)
                .flt1 ("type", LP24).flt1 ("cutoff", 420).flt1 ("res", 0.2f).flt1 ("env", 0.35f)
                .fltEnv (0.001f, 0.25f, 0.0f, 0.1f)
                .amp (0.002f, 0.3f, 0.9f, 0.08f)
                .fxOn ("Dist").fxSet ("Dist", "drive", 0.2f)
                .macroTo (0, "Brightness", filter (0, "cutoff"), 0.4f)
                .macroTo (1, "Grit", filter (0, "drive"), 0.6f)
            );

            v.push_back (Builder ("Reese Growl", "Bass")
                .oscA ("pos", 0.66f).oscA ("oct", -1).oscA ("unison", 4).oscA ("detune", 0.35f)
                .oscB ("on", 1).oscB ("table", Basic).oscB ("pos", 0.66f).oscB ("oct", -1).oscB ("unison", 4).oscB ("detune", 0.5f).oscB ("fine", 12)
                .flt1 ("type", LP24).flt1 ("cutoff", 900).flt1 ("res", 0.3f).flt1 ("drive", 0.4f)
                .amp (0.003f, 0.3f, 1.0f, 0.12f)
                .lfo1 (Sine, 0.3f)
                .modulate (srcLfo1, filter (0, "cutoff"), 0.12f)
                .fxOn ("Dist").fxSet ("Dist", "drive", 0.3f)
                .macroTo (0, "Open", filter (0, "cutoff"), 0.45f)
                .macroTo (1, "Width", osc (1, "detune"), 0.5f)
            );

            v.push_back (Builder ("Sub Octave Wobble", "Bass")
                .oscA ("mode", Additive).oscA ("harmonics", 32).oscA ("tilt", -0.2f)
                .oscA ("harmonize", HOctDown).oscA ("harmMix", 0.7f)
                .flt1 ("type", LP24).flt1 ("cutoff", 300).flt1 ("res", 0.5f)
                .amp (0.003f, 0.3f, 1.0f, 0.1f)
                .lfo1 (Sine, 4.0f)
                .modulate (srcLfo1, filter (0, "cutoff"), 0.35f)
                .macroTo (0, "Wobble Speed", lfo (0, "rate"), 0.4f)
                .macroTo (1, "Open", filter (0, "cutoff"), 0.4f)
            );

            // ---- Pluck / Keys -------------------------------------------------------
            v.push_back (Builder ("Hollow Pluck", "Pluck")
                .oscA ("mode", Additive).oscA ("harmonics", 40).oscA ("even", 0.0f).oscA ("tilt", -0.2f)
                .oscA ("specFilter", SLow).oscA ("specCut", 0.55f).oscA ("specRes", 0.3f)
                .flt1 ("type", LP24).flt1 ("cutoff", 2500).flt1 ("env", 0.5f)
                .fltEnv (0.001f, 0.2f, 0.0f, 0.2f)
                .amp (0.001f, 0.35f, 0.0f, 0.3f)
                .delay (4, 0.3f, 0.2f).reverb (0.5f, 0.2f)
                .macroTo (0, "Tone", osc (0, "specCut"), 0.35f)
            );

            v.push_back (Builder ("Electric Keys", "Keys")
                .oscA ("mode", Additive).oscA ("harmonics", 30).oscA ("tilt", -0.4f).oscA ("stretch", 0.05f)
                .flt1 ("on", 0)
                .modEnv (0.001f, 0.6f, 0.0f, 0.3f)
                .modulate (srcModEnv, osc (0, "tilt"), 0.25f)
                .amp (0.002f, 1.5f, 0.4f, 0.4f)
                .chorus (0.4f, 0.3f, 0.4f)
                .macroTo (0, "Bark", osc (0, "tilt"), 0.3f)
            );

            v.push_back (Builder ("Harmonic Organ", "Keys")
                .oscA ("mode", Additive).oscA ("harmonics", 9).oscA ("tilt", 0.4f).oscA ("even", 0.8f)
                .oscA ("harmonize", HOctUp).oscA ("harmMix", 0.5f)
                .flt1 ("on", 0)
                .amp (0.005f, 0.1f, 1.0f, 0.1f)
                .chorus (1.2f, 0.25f, 0.5f)
                .macroTo (0, "Drawbar", osc (0, "harmMix"), 0.5f)
                .macroTo (1, "Brightness", osc (0, "tilt"), 0.3f)
            );

            v.push_back (Builder ("Glass Bells", "Bell")
                .oscA ("mode", Additive).oscA ("harmonics", 24).oscA ("tilt", 0.2f).oscA ("stretch", 0.35f)
                .flt1 ("on", 0)
                .amp (0.001f, 2.5f, 0.0f, 2.0f)
                .reverb (0.7f, 0.3f)
                .macroTo (0, "Metal", osc (0, "stretch"), 0.3f)
            );

            // ---- Pads ------------------------------------------------------------------
            v.push_back (Builder ("Blur Pad", "Pad")
                .oscA ("mode", Additive).oscA ("harmonics", 64).oscA ("tilt", -0.3f).oscA ("blur", 0.7f)
                .oscA ("unison", 4).oscA ("detune", 0.3f)
                .oscB ("on", 1).oscB ("table", Formant).oscB ("pos", 0.3f).oscB ("spectral", 1).oscB ("blur", 0.6f)
                .oscB ("level", 0.5f).oscB ("oct", 1)
                .flt1 ("type", LP24).flt1 ("cutoff", 3000)
                .amp (1.2f, 1.0f, 0.8f, 2.5f)
                .lfo1 (Sine, 0.15f)
                .modulate (srcLfo1, osc (1, "pos"), 0.3f)
                .chorus (0.5f, 0.4f, 0.4f).reverb (0.85f, 0.4f)
                .macroTo (0, "Smear", osc (0, "blur"), 0.3f)
                .macroTo (1, "Brightness", filter (0, "cutoff"), 0.35f)
            );

            v.push_back (Builder ("Formant Choir", "Pad")
                .oscA ("mode", Additive).oscA ("harmonics", 96).oscA ("unison", 5).oscA ("detune", 0.25f)
                .oscA ("specFilter", SFormant).oscA ("specCut", 0.5f).oscA ("specRes", 0.5f)
                .flt1 ("on", 0)
                .lfo1 (Sine, 0.2f)
                .modulate (srcLfo1, osc (0, "specCut"), 0.12f)
                .amp (0.6f, 1.0f, 0.9f, 1.5f)
                .oscA ("level", 1.0f).set (masterGain, 2.0f)
                .reverb (0.8f, 0.35f)
                .macroTo (0, "Vowel", osc (0, "specCut"), 0.3f)
            );

            v.push_back (Builder ("Frozen Air", "Pad")
                .oscA ("table", Build).oscA ("pos", 0.8f).oscA ("spectral", 1).oscA ("blur", 0.85f).oscA ("stretch", 0.15f)
                .oscA ("unison", 3).oscA ("detune", 0.4f)
                .flt1 ("type", LP24).flt1 ("cutoff", 5000)
                .amp (2.0f, 1.0f, 1.0f, 4.0f)
                .oscA ("level", 1.0f).set (masterGain, 3.0f)
                .chorus (0.3f, 0.5f, 0.5f).reverb (0.9f, 0.5f)
                .macroTo (0, "Shimmer", osc (0, "stretch"), 0.3f)
            );

            // ---- Leads -----------------------------------------------------------------
            v.push_back (Builder ("Super Saw Lead", "Lead")
                .oscA ("pos", 0.66f).oscA ("unison", 7).oscA ("detune", 0.45f)
                .oscB ("on", 1).oscB ("table", Basic).oscB ("pos", 0.66f).oscB ("oct", 1).oscB ("level", 0.4f).oscB ("unison", 3)
                .flt1 ("type", LP24).flt1 ("cutoff", 7000).flt1 ("res", 0.2f)
                .amp (0.01f, 0.3f, 0.9f, 0.25f)
                .delay (4, 0.3f, 0.2f).reverb (0.6f, 0.2f)
                .macroTo (0, "Brightness", filter (0, "cutoff"), 0.3f)
                .macroTo (1, "Width", osc (0, "detune"), 0.3f)
            );

            v.push_back (Builder ("PWM Lead", "Lead")
                .oscA ("table", Pulse).oscA ("pos", 0.2f)
                .lfo1 (Tri, 0.8f)
                .modulate (srcLfo1, osc (0, "pos"), 0.25f)
                .flt1 ("type", LP24).flt1 ("cutoff", 4000).flt1 ("env", 0.2f)
                .fltEnv (0.005f, 0.4f, 0.3f, 0.3f)
                .amp (0.005f, 0.3f, 0.85f, 0.2f)
                .delay (3, 0.35f, 0.25f)
                .macroTo (0, "PWM Depth", osc (0, "pos"), 0.3f)
            );

            v.push_back (Builder ("Power Fifths", "Lead")
                .oscA ("mode", Additive).oscA ("harmonics", 64)
                .oscA ("harmonize", HPower).oscA ("harmMix", 0.6f)
                .flt1 ("type", LP24).flt1 ("cutoff", 3500).flt1 ("res", 0.25f)
                .amp (0.005f, 0.3f, 0.9f, 0.2f)
                .fxOn ("Dist").fxSet ("Dist", "drive", 0.5f)
                .macroTo (0, "Chord", osc (0, "harmMix"), 0.4f)
                .macroTo (1, "Brightness", filter (0, "cutoff"), 0.35f)
            );

            // ---- Motion / FX -------------------------------------------------------------
            v.push_back (Builder ("Spectral Arp", "Arp")
                .oscA ("pos", 0.66f).oscA ("spectral", 1).oscA ("specFilter", SLow).oscA ("specCut", 0.45f).oscA ("specRes", 0.5f)
                .modEnv (0.001f, 0.25f, 0.0f, 0.2f)
                .modulate (srcModEnv, osc (0, "specCut"), 0.3f)
                .flt1 ("on", 0)
                .amp (0.001f, 0.2f, 0.0f, 0.2f)
                .set (arp ("on"), 1).set (arp ("mode"), 2).set (arp ("rate"), 3).set (arp ("octaves"), 2).set (arp ("gate"), 0.5f)
                .delay (4, 0.35f, 0.25f).reverb (0.6f, 0.2f)
                .macroTo (0, "Tone", osc (0, "specCut"), 0.3f)
            );

            v.push_back (Builder ("Comb Sweep", "FX")
                .oscA ("pos", 0.66f).oscA ("spectral", 1).oscA ("specFilter", SComb).oscA ("specCut", 0.3f).oscA ("specRes", 0.7f)
                .oscA ("unison", 3).oscA ("detune", 0.3f)
                .lfo1 (Tri, 0.1f)
                .modulate (srcLfo1, osc (0, "specCut"), 0.4f)
                .flt1 ("on", 0)
                .amp (0.3f, 1.0f, 0.9f, 1.5f)
                .set (fx ("Delay", "pingpong"), 1).delay (5, 0.4f, 0.3f).reverb (0.7f, 0.3f)
                .macroTo (0, "Comb", osc (0, "specCut"), 0.3f)
            );

            return v;
        }
    }

    const std::vector<FactoryPreset>& factoryPresets()
    {
        static const std::vector<FactoryPreset> presets = build();
        return presets;
    }
}
