#include "ModKnob.h"
#include "Theme.h"

namespace lumen
{
    namespace
    {
        void strokeArc (juce::Graphics& g, juce::Point<float> c, float r, float a1, float a2, float thickness)
        {
            if (std::abs (a2 - a1) < 0.001f)
                return;
            juce::Path p;
            p.addCentredArc (c.x, c.y, r, r, 0.0f, juce::jmin (a1, a2), juce::jmax (a1, a2), true);
            g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    ModKnob::ModKnob (int t, juce::Colour c, ModMatrix& m, const ModDisplay& d)
        : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox),
          target (t), colour (c), matrix (m), display (d)
    {
        setPopupDisplayEnabled (true, true, nullptr);
        if (target >= 0)
            setTooltip ("Drag a source chip (LFO, ENV, VEL, MW) here to modulate.\n"
                        "Alt+drag: change depth.  Right-click: list/remove modulation.");
    }

    void ModKnob::refreshModulation()
    {
        if (target < 0)
            return;

        auto now = matrix.forTarget (target);
        const float live = display.offset (target);

        bool changed = std::abs (live - liveOffset) > 0.0005f || now.size() != assigns.size();
        for (size_t i = 0; ! changed && i < now.size(); ++i)
            changed = now[i].slot != assigns[i].slot || now[i].source != assigns[i].source
                   || std::abs (now[i].amount - assigns[i].amount) > 0.0005f;

        if (changed)
        {
            assigns = std::move (now);
            liveOffset = live;
            repaint();
        }
    }

    void ModKnob::paint (juce::Graphics& g)
    {
        const auto rp = getRotaryParameters();
        const float a0 = rp.startAngleRadians, a1 = rp.endAngleRadians;
        auto angleFor = [a0, a1] (float prop) { return a0 + juce::jlimit (0.0f, 1.0f, prop) * (a1 - a0); };

        auto bounds = getLocalBounds().toFloat();
        const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
        const auto centre = bounds.getCentre();
        const float outer = size * 0.5f - 2.0f;
        const float ringGap = 3.5f;
        const int rings = juce::jmin (3, (int) assigns.size());
        const float r = outer - 3.0f - (float) rings * ringGap;

        const float prop = (float) valueToProportionOfLength (getValue());
        const bool bipolar = getMinimum() < 0.0 && getMaximum() > 0.0;
        const float origin = bipolar ? (float) valueToProportionOfLength (0.0) : 0.0f;

        // Track + value arc
        g.setColour (theme::panelEdge);
        strokeArc (g, centre, r, a0, a1, 3.0f);
        g.setColour (isEnabled() ? colour : theme::textDim);
        strokeArc (g, centre, r, angleFor (origin), angleFor (prop), 3.0f);

        // Cap
        const float capR = r - 5.0f;
        if (capR > 4.0f)
        {
            const auto cap = juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (centre);
            g.setGradientFill (juce::ColourGradient (theme::panelEdge.brighter (isMouseOverOrDragging() ? 0.35f : 0.2f), centre.x, centre.y - capR,
                                                     theme::panel.darker (0.25f), centre.x, centre.y + capR, false));
            g.fillEllipse (cap);
            g.setColour (theme::well.withAlpha (0.9f));
            g.drawEllipse (cap, 1.0f);
        }

        // Modulation rings (one per assignment, newest outermost, max 3 drawn)
        for (int i = 0; i < rings; ++i)
        {
            const auto& a = assigns[assigns.size() - (size_t) rings + (size_t) i];
            const float rr = r + 3.0f + (float) (i + 1) * ringGap;
            const auto c = theme::forSource (a.source);

            if (param::isBipolarSource (a.source))
            {
                g.setColour (c.withAlpha (0.35f));
                strokeArc (g, centre, rr, angleFor (prop - a.amount), angleFor (prop), 2.0f);
            }
            g.setColour (c);
            strokeArc (g, centre, rr, angleFor (prop), angleFor (prop + a.amount), 2.0f);
        }

        // Live modulated value of the latest note
        if (std::abs (liveOffset) > 0.0005f)
        {
            const float ang = angleFor (prop + liveOffset);
            const auto pt = centre.getPointOnCircumference (r, ang);
            g.setColour (theme::text);
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (pt));
        }

        // Pointer
        const auto tip = centre.getPointOnCircumference (juce::jmax (2.0f, capR - 2.5f), angleFor (prop));
        const auto base = centre.getPointOnCircumference (juce::jmax (1.0f, capR * 0.35f), angleFor (prop));
        g.setColour (isMouseOverOrDragging() ? theme::text : theme::text.withAlpha (0.85f));
        g.drawLine ({ base, tip }, 2.2f);

        if (dragHover)
        {
            g.setColour (theme::text.withAlpha (0.6f));
            g.drawEllipse (juce::Rectangle<float> (outer * 2.0f, outer * 2.0f).withCentre (centre), 1.5f);
        }
    }

    int ModKnob::depthSlot() const
    {
        for (const auto& a : assigns)
            if (a.slot == activeSlot)
                return activeSlot;
        return assigns.empty() ? -1 : assigns.back().slot;
    }

    void ModKnob::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu() && target >= 0)
        {
            showMenu();
            return;
        }

        if (e.mods.isAltDown() && target >= 0)
        {
            refreshModulation();
            depthDragSlot = depthSlot();
            if (depthDragSlot >= 0)
            {
                depthStart = matrix.amountOf (depthDragSlot);
                matrix.beginAmountGesture (depthDragSlot);
                return;
            }
        }

        juce::Slider::mouseDown (e);
    }

    void ModKnob::mouseDrag (const juce::MouseEvent& e)
    {
        if (depthDragSlot >= 0)
        {
            const float delta = (float) (-e.getDistanceFromDragStartY() + e.getDistanceFromDragStartX()) / 150.0f;
            matrix.setAmount (depthDragSlot, depthStart + delta);
            refreshModulation();
            return;
        }
        juce::Slider::mouseDrag (e);
    }

    void ModKnob::mouseUp (const juce::MouseEvent& e)
    {
        if (depthDragSlot >= 0)
        {
            matrix.endAmountGesture (depthDragSlot);
            activeSlot = depthDragSlot;
            depthDragSlot = -1;
            return;
        }
        juce::Slider::mouseUp (e);
    }

    bool ModKnob::isInterestedInDragSource (const SourceDetails& d)
    {
        return target >= 0 && d.description.toString().startsWith ("modsrc:");
    }

    void ModKnob::itemDropped (const SourceDetails& d)
    {
        dragHover = false;
        const int source = d.description.toString().fromFirstOccurrenceOf ("modsrc:", false, false).getIntValue();
        activeSlot = matrix.assign (source, target);
        refreshModulation();
        repaint();
    }

    void ModKnob::showMenu()
    {
        refreshModulation();
        const auto names = param::modSourceNames();

        juce::PopupMenu menu;
        menu.addSectionHeader ("Modulation");

        if (assigns.empty())
            menu.addItem (1000, "Drag a source chip onto this knob to modulate it", false);

        for (const auto& a : assigns)
        {
            const auto label = names[a.source] + "   " + (a.amount >= 0 ? "+" : "")
                             + juce::String (juce::roundToInt (a.amount * 100.0f)) + "%";
            juce::PopupMenu sub;
            sub.addItem (1 + a.slot, "Use for Alt+drag depth", true, a.slot == depthSlot());
            sub.addItem (100 + a.slot, "Remove");
            menu.addSubMenu (label, sub);
        }

        menu.addSeparator();
        menu.addItem (1001, "Tip: Alt+drag the knob to change depth", false);

        juce::Component::SafePointer<ModKnob> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int result)
        {
            if (safe == nullptr || result <= 0)
                return;
            if (result >= 100 && result < 100 + param::numModSlots)
                safe->matrix.clear (result - 100);
            else if (result >= 1 && result <= param::numModSlots)
                safe->activeSlot = result - 1;
            safe->refreshModulation();
        });
    }
}
