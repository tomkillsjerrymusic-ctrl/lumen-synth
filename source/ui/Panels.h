#pragma once

#include "Widgets.h"
#include "Displays.h"
#include "DragChip.h"

// The panels of the Synth page. Each one owns its controls and lays them out
// in fixed design pixels; the editor scales the whole page as one piece.
namespace lumen
{
    // One oscillator: display on top, every control below (nothing hidden).
    class OscPanel final : public juce::Component
    {
    public:
        static constexpr int width = 272, height = 452;

        OscPanel (const UiContext&, const WavetableBank&, int oscIndex);

        HeroDisplay& getDisplay() noexcept { return display; }
        void refresh();   // UI timer
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        juce::AudioProcessorValueTreeState& state;
        const int index;
        const juce::Colour colour;

        PowerButton power;
        ChoiceBox mode, table, playback, specFilter, harmonize;
        TextToggle spectral;
        HeroDisplay display;
        NumberBox oct, semi, fine, unison;
        KnobCell pos, level, pan, detune, widthKnob;
        KnobCell specCut, specRes, harmMix, stretch, blur;
        KnobCell harmonics, tilt, even, speed;
        int lastMode = -1, lastSpectral = -1;
    };

    // Frequency response of one filter. Drag: left / right = cutoff, up / down = resonance.
    class FilterDisplay final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        FilterDisplay (const UiContext&, int filterIndex);
        void refresh();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        juce::Path curve (juce::Rectangle<float> area, float cutoffHz) const;
        static float magnitude (int type, float ratio, float resonance);

        const ModDisplay& display;
        const int index;
        juce::RangedAudioParameter *cutoff, *res;
        std::atomic<float> *type, *on;
        float lastCutoff = -1, lastLive = -1, lastRes = -1, lastType = -1, lastOn = -1;
    };

    class FilterPanel final : public juce::Component
    {
    public:
        static constexpr int width = 320, height = 192;

        FilterPanel (const UiContext&, int filterIndex);
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        const int index;
        PowerButton power;
        ChoiceBox type;
        FilterDisplay display;
        KnobCell cutoff, res, drive, env, key;
    };

    // Serial / parallel switch under the filters.
    class RoutingPanel final : public juce::Component
    {
    public:
        explicit RoutingPanel (const UiContext&);
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        ChoiceSwitch routing;
    };

    // Draggable ADSR: the three points set attack, decay + sustain and release.
    class EnvEditor final : public juce::Component
    {
    public:
        EnvEditor (juce::AudioProcessorValueTreeState&, int envIndex, juce::Colour);
        void refresh();
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        enum Node { none = -1, attackNode, decayNode, releaseNode };
        struct Geometry { float x0, xA, xD, xS, xR, yTop, yBot, yS, segment; };
        Geometry geometry() const;
        juce::Point<float> nodePosition (int node) const;
        int nodeAt (juce::Point<float>) const;

        std::array<juce::RangedAudioParameter*, 4> p;   // attack, decay, sustain, release
        std::array<float, 4> last { -1, -1, -1, -1 };
        juce::Colour colour;
        int hover = none, dragging = none;
    };

    // All modulators in one place: a tab per source (with a live thumbnail and
    // the drag handle for assigning it), and a large editor for the selected one.
    class ModPanel final : public juce::Component
    {
    public:
        static constexpr int width = 832, height = 218;

        explicit ModPanel (const UiContext&);
        ~ModPanel() override;

        void select (int tab);
        int getSelected() const noexcept { return selected; }
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Tab;
        struct EnvPage;
        struct LfoPage;

        std::vector<std::unique_ptr<Tab>> tabs;
        std::vector<std::unique_ptr<EnvPage>> envPages;
        std::vector<std::unique_ptr<LfoPage>> lfoPages;
        int selected = -1;
    };

    // Voice mode, glide, pitch, bend range, quick arpeggiator controls and the
    // performance sources (velocity, mod wheel).
    class VoicePanel final : public juce::Component
    {
    public:
        explicit VoicePanel (const UiContext&);
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        ChoiceSwitch mode;
        KnobCell glide, pitch;
        NumberBox bend;
        DragChip velocity, modWheel;
        PowerButton arpOn;
        ChoiceBox arpMode, arpRate;
        NumberBox arpOctaves;
    };

    // The 8 macros, always on screen: knob, drag handle and an editable name.
    class MacroRail final : public juce::Component
    {
    public:
        explicit MacroRail (const UiContext&);
        ~MacroRail() override;
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Macro;
        juce::AudioProcessorValueTreeState& state;
        std::vector<std::unique_ptr<Macro>> macros;
    };
}
