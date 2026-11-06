#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "ModMatrix.h"
#include "dsp/ModDisplay.h"

namespace lumen
{
    // Rotary knob that shows modulation on itself:
    //  - an outer ring per assignment, in the source's colour, showing depth
    //  - a moving dot showing the live modulated value of the latest note
    // Drop a source chip on it to assign; Alt+drag changes depth;
    // right-click lists/removes assignments.
    class ModKnob final : public juce::Slider, public juce::DragAndDropTarget
    {
    public:
        ModKnob (int targetIndex, juce::Colour colour, ModMatrix& matrix, const ModDisplay& display);

        void refreshModulation();   // called by the editor's UI timer

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragEnter (const SourceDetails&) override { dragHover = true;  repaint(); }
        void itemDragExit (const SourceDetails&) override  { dragHover = false; repaint(); }
        void itemDropped (const SourceDetails&) override;

    private:
        void showMenu();
        int depthSlot() const;

        const int target;   // tgt:: index, -1 = not modulatable
        juce::Colour colour;
        ModMatrix& matrix;
        const ModDisplay& display;

        std::vector<ModMatrix::Assignment> assigns;
        float liveOffset = 0.0f;
        bool dragHover = false;

        int activeSlot = -1;
        int depthDragSlot = -1;
        float depthStart = 0.0f;
    };
}
