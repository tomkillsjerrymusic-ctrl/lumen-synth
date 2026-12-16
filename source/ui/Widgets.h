#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "ModKnob.h"
#include "Theme.h"

// Small building blocks shared by the panels of the Synth page.
// Every control talks to its host parameter, so automation, undo and
// presets work the same for all of them.
namespace lumen
{
    // What every parameter control needs.
    struct UiContext
    {
        juce::AudioProcessorValueTreeState& state;
        ModMatrix& matrix;
        const ModDisplay& display;
    };

    // "440 Hz", "12 ms", "+7 ct", "66%" ... from the parameter's unit and range.
    juce::String formatParamValue (const juce::RangedAudioParameter&);

    // Rounded panel with a coloured title. titleX leaves room for a power button.
    void paintPanel (juce::Graphics&, juce::Rectangle<int> bounds, juce::Colour accent,
                     const juce::String& title, int titleX = 10);

    // Knob with its name underneath; the name turns into the value while the
    // mouse is over the knob or dragging it.
    class KnobCell final : public juce::Component
    {
    public:
        KnobCell (const UiContext&, const juce::String& paramId, const juce::String& label, juce::Colour);
        ~KnobCell() override;

        void refresh()                 { knob.refreshModulation(); }
        void setActive (bool active);  // greyed out when it has no effect in the current mode

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseEnter (const juce::MouseEvent&) override { updateHover(); }
        void mouseExit (const juce::MouseEvent&) override  { updateHover(); }
        void mouseUp (const juce::MouseEvent&) override    { updateHover(); }

        ModKnob knob;

    private:
        void updateHover();

        juce::RangedAudioParameter& param;
        juce::String name;
        bool hover = false;
        juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    };

    // Compact "CAPTION  value" box: drag up / down, wheel, double-click to reset.
    class NumberBox final : public juce::Slider
    {
    public:
        NumberBox (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& caption);
        void paint (juce::Graphics&) override;
        void setActive (bool active);

    private:
        juce::RangedAudioParameter& param;
        juce::String caption;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    // Segmented switch for a choice parameter with a few options.
    class ChoiceSwitch final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ChoiceSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::Colour, juce::StringArray labels = {});
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        juce::StringArray labels;
        juce::Colour colour;
        int current = 0;
        juce::ParameterAttachment attachment;
    };

    // Drop-down for a choice parameter: optional dim caption, value, arrow.
    // The mouse wheel steps through the choices.
    class ChoiceBox final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ChoiceBox (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::Colour, const juce::String& caption = {});
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }
        void setActive (bool active);

    private:
        juce::AudioParameterChoice* choice;
        juce::Colour colour;
        juce::String caption;
        int current = 0;
        juce::ParameterAttachment attachment;
    };

    // Round on / off button.
    class PowerButton final : public juce::Button
    {
    public:
        PowerButton (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::Colour);
        void paintButton (juce::Graphics&, bool over, bool down) override;

    private:
        juce::Colour colour;
        juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
    };

    // Small text toggle ("SYNC", "SPECTRAL").
    class TextToggle final : public juce::Button
    {
    public:
        TextToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& text, juce::Colour);
        void paintButton (juce::Graphics&, bool over, bool down) override;
        void setActive (bool active);

    private:
        juce::Colour colour;
        juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
    };

    // Pitch-bend / mod wheel next to the keyboard. Value is 0..1.
    class Wheel final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Wheel (bool springsBackToCentre, juce::Colour);
        std::function<void (float)> onChange;
        void setValue (float newValue);   // from outside (hardware wheel); no callback
        bool isBeingDragged() const noexcept { return dragging; }

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        const bool spring;
        juce::Colour colour;
        float value, startValue = 0.0f;
        bool dragging = false;
    };

    // Stereo output peak meter, -48..+6 dB.
    class Meter final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Meter() { setTooltip ("Output level (after effects and Master)"); }
        void push (float peakLeft, float peakRight);   // linear peaks since the last call
        void paint (juce::Graphics&) override;

    private:
        float level[2] { 0.0f, 0.0f }, hold[2] { 0.0f, 0.0f };
        int clip = 0;
    };
}
