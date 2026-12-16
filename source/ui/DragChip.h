#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

namespace lumen
{
    // Small coloured pill for a modulation source. Drag it onto a knob.
    class DragChip final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        DragChip (int sourceIndex, juce::String text)
            : source (sourceIndex), label (std::move (text)), colour (theme::forSource (sourceIndex))
        {
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            setTooltip ("Drag onto any knob with a ring to modulate it with "
                        + param::modSourceNames()[source]);
        }

        std::function<void()> onClick;   // plain click (no drag)

        int getPreferredWidth() const { return 14 + label.length() * 7; }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            const bool hot = isMouseOver();
            g.setColour (colour.withAlpha (hot ? 0.35f : 0.18f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (colour);
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (label, getLocalBounds(), juce::Justification::centred);
        }

        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (onClick != nullptr && ! e.mouseWasDraggedSinceMouseDown())
                onClick();
        }

        void mouseDrag (const juce::MouseEvent&) override
        {
            if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
                if (! container->isDragAndDropActive())
                    container->startDragging ("modsrc:" + juce::String (source), this);
        }

    private:
        int source;
        juce::String label;
        juce::Colour colour;
    };
}
