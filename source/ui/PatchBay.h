#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "ModMatrix.h"
#include "Theme.h"

namespace lumen
{
    // Horizontal bar for a -1..1 amount that fills outward from a centre line.
    class BipolarBar final : public juce::Slider
    {
    public:
        BipolarBar() : juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox) {}
        void paint (juce::Graphics&) override;
        juce::Colour fill { juce::Colours::grey };
    };

    // The modulation matrix as a patch bay: every source has an output jack,
    // every modulatable parameter an input jack, and each of the 16 matrix
    // slots is a cable between two of them.
    //
    //   drag jack -> jack            plug a new cable (either direction)
    //   drag a plugged input away    move the cable, or unplug it by dropping it in space
    //   mouse wheel on an input      change that cable's amount
    //   CABLES list                  exact amount (double-click = 0) and remove
    //
    // It is only another view of the same parameters: cables made here show as
    // rings on the knobs, and chips dropped on knobs show up here as cables.
    class PatchBay final : public juce::Component, public juce::TooltipClient
    {
    public:
        PatchBay (juce::AudioProcessorValueTreeState&, ModMatrix&);
        ~PatchBay() override;

        void refresh();   // UI timer

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        juce::String getTooltip() override;

    private:
        struct Jack
        {
            bool isSource = false;
            int index = 0;              // source id (1..) or tgt:: index
            juce::Point<float> pos;
            juce::String label, fullName;
        };
        struct Module { juce::Rectangle<int> bounds; juce::String title; juce::Colour colour; };
        struct Cable { int source = 0, target = -1; float amount = 0.0f; };
        struct Row
        {
            BipolarBar amount;
            juce::TextButton remove { "x" };
            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
            juce::Rectangle<int> bounds;
        };

        const Jack* jackAt (juce::Point<float>, int wantSource = -1) const;   // -1 = either kind
        const Jack* sourceJack (int source) const;
        const Jack* targetJack (int target) const;
        int topCableOn (int target) const;      // slot, or -1
        static bool cableValid (const Cable& c) { return c.source > 0 && c.target >= 0; }
        void drawJack (juce::Graphics&, const Jack&, bool hot, bool plugged) const;
        void drawCable (juce::Graphics&, juce::Point<float> from, juce::Point<float> to, juce::Colour, float amount, bool hot, int lane) const;
        void setTarget (int slot, int target);

        juce::AudioProcessorValueTreeState& state;
        ModMatrix& matrix;

        std::vector<Module> modules;
        std::vector<Jack> jacks;
        juce::Rectangle<int> listArea;
        std::array<Cable, param::numModSlots> cables;
        std::vector<std::unique_ptr<Row>> rows;

        // Interaction
        const Jack* hoverJack = nullptr;
        int hoverSlot = -1;
        bool dragging = false;
        Jack dragFrom;                 // the end that stays plugged
        int dragSlot = -1;             // an existing cable being moved, or -1 for a new one
        juce::Point<float> dragPos;
        juce::String message;          // short notice ("all 16 cables are in use")
        int messageTicks = 0;
    };
}
