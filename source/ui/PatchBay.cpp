#include "PatchBay.h"

namespace lumen
{
    void BipolarBar::paint (juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (theme::well);
        g.fillRoundedRectangle (b, 4.0f);

        const float v = (float) getValue();
        const float cx = b.getCentreX();
        const float x = b.getX() + (float) valueToProportionOfLength (v) * b.getWidth();
        g.setColour (fill);
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (cx, x), b.getY() + 3.0f, std::abs (x - cx), b.getHeight() - 6.0f), 3.0f);

        g.setColour (theme::panelEdge.brighter (0.4f));
        g.drawVerticalLine ((int) cx, b.getY() + 2.0f, b.getBottom() - 2.0f);

        g.setColour (theme::text);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (getTextFromValue (v), b.reduced (7.0f, 0.0f), v < 0 ? juce::Justification::centredRight : juce::Justification::centredLeft);
    }

    namespace
    {
        constexpr float jackRadius = 11.0f, hitRadius = 17.0f;
        constexpr int gap = 8;

        juce::String sourceLabel (int s)
        {
            switch (s)
            {
                case param::srcLfo1:      return "LFO 1";
                case param::srcLfo2:      return "LFO 2";
                case param::srcFilterEnv: return "FLT ENV";
                case param::srcModEnv:    return "MOD ENV";
                case param::srcVelocity:  return "VELOCITY";
                case param::srcModWheel:  return "MOD WHL";
                default:                  return "MACRO " + juce::String (s - param::srcMacro1 + 1);
            }
        }
    }

    PatchBay::PatchBay (juce::AudioProcessorValueTreeState& s, ModMatrix& m) : state (s), matrix (m)
    {
        for (int i = 0; i < param::numModSlots; ++i)
        {
            auto row = std::make_unique<Row>();
            row->amount.setTitle ("Mod " + juce::String (i + 1) + " Amount");
            row->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, param::mod (i, "amt"), row->amount);
            row->amount.setDoubleClickReturnValue (true, 0.0);
            row->amount.textFromValueFunction = [] (double v) { return (v >= 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100.0)) + "%"; };
            row->remove.setTooltip ("Unplug this cable");
            row->remove.onClick = [this, i] { matrix.clear (i); };
            addChildComponent (row->amount);
            addChildComponent (row->remove);
            rows.push_back (std::move (row));
        }
        refresh();
    }

    PatchBay::~PatchBay() = default;

    // ---- Layout -------------------------------------------------------------------
    void PatchBay::resized()
    {
        modules.clear();
        jacks.clear();
        hoverJack = nullptr;

        auto area = getLocalBounds();
        const auto& targets = param::modTargets();

        // Lays a module's jacks out on rows, evenly spread.
        auto addModule = [this] (juce::Rectangle<int> bounds, const juce::String& title, juce::Colour colour,
                                 const std::vector<Jack>& moduleJacks, int perRow)
        {
            modules.push_back ({ bounds, title, colour });
            const int count = (int) moduleJacks.size();
            const int numRows = (count + perRow - 1) / perRow;
            const float rowH = (float) (bounds.getHeight() - 26) / (float) numRows;
            for (int i = 0; i < count; ++i)
            {
                const int row = i / perRow, col = i % perRow;
                const int inRow = juce::jmin (perRow, count - row * perRow);
                const float cellW = (float) (bounds.getWidth() - 16) / (float) perRow;
                const float x0 = (float) bounds.getX() + 8.0f + ((float) perRow - (float) inRow) * cellW * 0.5f;
                auto j = moduleJacks[(size_t) i];
                j.pos = { x0 + ((float) col + 0.5f) * cellW, (float) bounds.getY() + 26.0f + ((float) row + 0.5f) * rowH + 7.0f };
                jacks.push_back (j);
            }
        };

        // Sources along the top
        {
            std::vector<Jack> src;
            const auto names = param::modSourceNames();
            for (int s = param::srcLfo1; s < param::numModSources; ++s)
                src.push_back ({ true, s, {}, sourceLabel (s), names[s] });
            addModule (area.removeFromTop (92), "SOURCES  (outputs)", theme::text, src, (int) src.size());
            area.removeFromTop (gap);
        }

        // Oscillators
        {
            const char* fields[] = { "POSITION", "LEVEL", "PAN", "DETUNE", "FINE", "TILT", "SPEC CUT", "SPEC RES", "STRETCH", "BLUR", "HARM MIX" };
            auto row = area.removeFromTop (168);
            const int w = (row.getWidth() - 2 * gap) / 3;
            for (int o = 0; o < param::numOscs; ++o)
            {
                std::vector<Jack> in;
                for (int f = 0; f < param::tgt::numOscFields; ++f)
                {
                    const int t = param::tgt::osc (o, (param::tgt::OscField) f);
                    in.push_back ({ false, t, {}, fields[f], targets[(size_t) t].name });
                }
                addModule (o == param::numOscs - 1 ? row : row.removeFromLeft (w),
                           "OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + o)), theme::forOsc (o), in, 6);
                row.removeFromLeft (gap);
            }
            area.removeFromTop (gap);
        }

        // Filters + global
        {
            const char* fields[] = { "CUTOFF", "RESONANCE", "DRIVE", "ENV AMT" };
            auto row = area.removeFromTop (96);
            const int w = (row.getWidth() - 2 * gap) / 3;
            for (int f = 0; f < param::numFilters; ++f)
            {
                std::vector<Jack> in;
                for (int k = 0; k < param::tgt::numFltFields; ++k)
                {
                    const int t = param::tgt::flt (f, (param::tgt::FltField) k);
                    in.push_back ({ false, t, {}, fields[k], targets[(size_t) t].name });
                }
                addModule (row.removeFromLeft (w), "FILTER " + juce::String (f + 1), theme::filter, in, 4);
                row.removeFromLeft (gap);
            }
            std::vector<Jack> in;
            for (int l = 0; l < param::numLfos; ++l)
                in.push_back ({ false, param::tgt::lfoRate (l), {}, "LFO " + juce::String (l + 1) + " RATE", targets[(size_t) param::tgt::lfoRate (l)].name });
            in.push_back ({ false, param::tgt::pitch, {}, "PITCH", targets[(size_t) param::tgt::pitch].name });
            addModule (row, "GLOBAL", theme::global, in, 3);
            area.removeFromTop (gap);
        }

        // Cable list: two columns of eight
        listArea = area;
        auto list = area.reduced (12, 0).withTrimmedTop (30).withTrimmedBottom (8);
        const int colW = (list.getWidth() - 24) / 2;
        const int rowH = list.getHeight() / 8;
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            auto& r = *rows[(size_t) i];
            r.bounds = { list.getX() + (i / 8) * (colW + 24), list.getY() + (i % 8) * rowH, colW, rowH };
            auto b = r.bounds.reduced (0, 3);
            r.remove.setBounds (b.removeFromRight (24));
            b.removeFromRight (6);
            r.amount.setBounds (b.removeFromRight (210));
        }
    }

    // ---- Model --------------------------------------------------------------------
    const PatchBay::Jack* PatchBay::jackAt (juce::Point<float> p, int wantSource) const
    {
        for (const auto& j : jacks)
            if ((wantSource < 0 || (wantSource == 1) == j.isSource) && j.pos.getDistanceFrom (p) <= hitRadius)
                return &j;
        return nullptr;
    }

    const PatchBay::Jack* PatchBay::sourceJack (int source) const
    {
        for (const auto& j : jacks)
            if (j.isSource && j.index == source)
                return &j;
        return nullptr;
    }

    const PatchBay::Jack* PatchBay::targetJack (int target) const
    {
        for (const auto& j : jacks)
            if (! j.isSource && j.index == target)
                return &j;
        return nullptr;
    }

    int PatchBay::topCableOn (int target) const
    {
        for (int i = param::numModSlots - 1; i >= 0; --i)
            if (cableValid (cables[(size_t) i]) && cables[(size_t) i].target == target)
                return i;
        return -1;
    }

    void PatchBay::setTarget (int slot, int target)
    {
        auto* p = state.getParameter (param::mod (slot, "tgt"));
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) (target + 1)));
        p->endChangeGesture();
    }

    void PatchBay::refresh()
    {
        bool changed = false;
        for (int i = 0; i < param::numModSlots; ++i)
        {
            const Cable now { matrix.sourceOf (i), matrix.targetOf (i), matrix.amountOf (i) };
            auto& c = cables[(size_t) i];
            if (now.source != c.source || now.target != c.target || std::abs (now.amount - c.amount) > 0.0005f)
            {
                c = now;
                changed = true;
                auto& r = *rows[(size_t) i];
                const bool used = cableValid (c);
                r.amount.setVisible (used);
                r.remove.setVisible (used);
                r.amount.fill = theme::forSource (c.source).withAlpha (0.65f);
                r.amount.repaint();
            }
        }

        // Hovering a row in the list lights up its cable.
        int slot = -1;
        for (int i = 0; i < (int) rows.size(); ++i)
            if (rows[(size_t) i]->amount.isMouseOverOrDragging() || rows[(size_t) i]->remove.isMouseOver())
                slot = i;
        if (slot != hoverSlot)
        {
            hoverSlot = slot;
            changed = true;
        }

        if (messageTicks > 0 && --messageTicks == 0)
        {
            message.clear();
            changed = true;
        }
        if (changed)
            repaint();
    }

    // ---- Painting -----------------------------------------------------------------
    void PatchBay::drawJack (juce::Graphics& g, const Jack& j, bool hot, bool plugged) const
    {
        const auto ring = juce::Rectangle<float> (jackRadius * 2.0f, jackRadius * 2.0f).withCentre (j.pos);
        if (hot)
        {
            g.setColour (theme::text.withAlpha (0.18f));
            g.fillEllipse (ring.expanded (5.0f));
        }
        // Nut, sleeve, hole
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8089a0), j.pos.x, ring.getY(),
                                                 juce::Colour (0xff343a4a), j.pos.x, ring.getBottom(), false));
        g.fillEllipse (ring);
        g.setColour (juce::Colour (0xff1b1e28));
        g.fillEllipse (ring.reduced (3.0f));
        g.setColour (juce::Colour (0xff59607a));
        g.drawEllipse (ring.reduced (3.0f), 1.0f);
        g.setColour (plugged ? juce::Colours::black : juce::Colour (0xff05060a));
        g.fillEllipse (ring.reduced (6.0f));

        g.setColour (hot ? theme::text : theme::textDim);
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.drawFittedText (j.label, juce::Rectangle<float> (64.0f, 12.0f).withCentre ({ j.pos.x, j.pos.y - jackRadius - 9.0f }).toNearestInt(),
                          juce::Justification::centred, 1, 0.8f);
    }

    void PatchBay::drawCable (juce::Graphics& g, juce::Point<float> from, juce::Point<float> to, juce::Colour colour,
                              float amount, bool hot, int lane) const
    {
        // A hanging cable: the further apart the ends, the deeper the sag.
        const float dx = std::abs (to.x - from.x);
        const float sag = juce::jlimit (24.0f, 150.0f, 26.0f + dx * 0.16f + (float) (lane % 4) * 12.0f);
        const float lowest = (float) listArea.getY() - 6.0f;   // never hang over the cable list
        juce::Point<float> control ((from.x + to.x) * 0.5f, juce::jmin (lowest, juce::jmax (from.y, to.y) + sag));
        // A quadratic's lowest point is half-way between the ends and the control point.
        control.y = juce::jmin (control.y, 2.0f * lowest - juce::jmax (from.y, to.y));

        juce::Path p;
        p.startNewSubPath (from);
        p.quadraticTo (control, to);

        const auto round = [] (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
        const float strength = 0.5f + 0.5f * juce::jmin (1.0f, std::abs (amount) * 1.5f);
        const auto body = colour.withMultipliedSaturation (hot ? 1.0f : 0.9f).withAlpha (hot ? 1.0f : strength);

        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.strokePath (p, round (hot ? 8.0f : 6.5f), juce::AffineTransform::translation (0.0f, 2.5f));
        if (hot)
        {
            g.setColour (colour.withAlpha (0.25f));
            g.strokePath (p, round (11.0f));
        }
        g.setColour (body);
        g.strokePath (p, round (hot ? 5.0f : 4.2f));
        // Shine for a positive amount, a dark core for a negative (inverted) one.
        g.setColour (amount < 0.0f ? juce::Colours::black.withAlpha (0.55f) : juce::Colours::white.withAlpha (0.35f));
        g.strokePath (p, round (1.2f), juce::AffineTransform::translation (0.0f, amount < 0.0f ? 0.0f : -1.0f));

        for (auto end : { from, to })
        {
            g.setColour (colour.darker (0.2f));
            g.fillEllipse (juce::Rectangle<float> (15.0f, 15.0f).withCentre (end));
            g.setColour (colour.brighter (0.5f));
            g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (end.translated (-1.5f, -1.5f)));
        }
    }

    void PatchBay::paint (juce::Graphics& g)
    {
        for (const auto& m : modules)
        {
            const auto r = m.bounds.toFloat().reduced (0.5f);
            g.setGradientFill (juce::ColourGradient (theme::panel.brighter (0.05f), 0.0f, r.getY(), theme::panel.darker (0.12f), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (theme::panelEdge);
            g.drawRoundedRectangle (r, 6.0f, 1.0f);

            // Title strip and rack screws
            g.setColour (m.colour.withAlpha (0.10f));
            g.fillRoundedRectangle (r.withHeight (22.0f), 6.0f);
            g.setColour (m.colour);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (m.title, m.bounds.withHeight (22).withTrimmedLeft (22), juce::Justification::centredLeft);
            for (float sx : { r.getX() + 11.0f, r.getRight() - 11.0f })
            {
                const juce::Point<float> c (sx, r.getY() + 11.0f);
                g.setColour (juce::Colour (0xff3a4050));
                g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (c));
                g.setColour (juce::Colour (0xff12141b));
                g.drawLine (c.x - 2.5f, c.y - 2.5f, c.x + 2.5f, c.y + 2.5f, 1.2f);
            }
        }

        std::array<bool, 64> pluggedTarget {};
        std::array<bool, param::numModSources> pluggedSource {};
        for (const auto& c : cables)
            if (cableValid (c))
            {
                pluggedTarget[(size_t) juce::jlimit (0, 63, c.target)] = true;
                pluggedSource[(size_t) juce::jlimit (0, (int) param::numModSources - 1, c.source)] = true;
            }
        for (const auto& j : jacks)
            drawJack (g, j, &j == hoverJack, j.isSource ? pluggedSource[(size_t) j.index] : pluggedTarget[(size_t) juce::jlimit (0, 63, j.index)]);

        // ---- Cable list
        const auto r = listArea.toFloat().reduced (0.5f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        int used = 0;
        for (const auto& c : cables)
            used += cableValid (c) ? 1 : 0;
        auto header = listArea.withHeight (28).reduced (12, 0);
        g.setColour (theme::text);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("CABLES  " + juce::String (used) + " / " + juce::String (param::numModSlots), header, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (message.isNotEmpty() ? theme::oscB : theme::textDim);
        g.drawText (message.isNotEmpty() ? message
                        : juce::String ("Drag from jack to jack to plug a cable.  Drag a plugged input away to move or unplug it.  Mouse wheel on an input = amount."),
                    header.withTrimmedLeft (120), juce::Justification::centredRight);

        const auto sources = param::modSourceNames();
        const auto& targets = param::modTargets();
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const auto& c = cables[(size_t) i];
            auto b = rows[(size_t) i]->bounds;
            const bool usedRow = cableValid (c);
            const bool hot = usedRow && i == hoverSlot;

            if (hot)
            {
                g.setColour (theme::forSource (c.source).withAlpha (0.10f));
                g.fillRoundedRectangle (b.toFloat().expanded (4.0f, 0.0f), 4.0f);
            }
            g.setColour (usedRow ? theme::forSource (c.source) : theme::panelEdge);
            g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ (float) b.getX() + 6.0f, (float) b.getCentreY() }));
            g.setColour (theme::textDim);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String (i + 1), b.withTrimmedLeft (16).withWidth (18), juce::Justification::centredRight);

            auto text = b.withTrimmedLeft (42).withTrimmedRight (246);
            if (usedRow)
            {
                g.setColour (theme::forSource (c.source));
                g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
                const auto src = sources[c.source];
                const int w = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), src) + 6;
                g.drawText (src, text.removeFromLeft (w), juce::Justification::centredLeft);
                g.setColour (theme::textDim);
                g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x86\x92")), text.removeFromLeft (20), juce::Justification::centred);
                g.setColour (theme::text);
                g.setFont (juce::FontOptions (12.0f));
                g.drawFittedText (targets[(size_t) c.target].name, text, juce::Justification::centredLeft, 1, 0.8f);
            }
            else
            {
                g.setColour (theme::textDim.withAlpha (0.45f));
                g.setFont (juce::FontOptions (11.0f));
                g.drawText ("free", text, juce::Justification::centredLeft);
            }
        }
    }

    void PatchBay::paintOverChildren (juce::Graphics& g)
    {
        // Cables on a hovered jack or row are drawn last, on top.
        auto isHot = [this] (int slot)
        {
            const auto& c = cables[(size_t) slot];
            return slot == hoverSlot
                || (hoverJack != nullptr && ! dragging && (hoverJack->isSource ? hoverJack->index == c.source : hoverJack->index == c.target));
        };

        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < param::numModSlots; ++i)
            {
                const auto& c = cables[(size_t) i];
                if (! cableValid (c) || (dragging && i == dragSlot) || isHot (i) != (pass == 1))
                    continue;
                const auto* from = sourceJack (c.source);
                const auto* to = targetJack (c.target);
                if (from != nullptr && to != nullptr)
                    drawCable (g, from->pos, to->pos, theme::forSource (c.source), c.amount, pass == 1, i);
            }

        if (dragging)
        {
            const int source = dragFrom.isSource ? dragFrom.index : (hoverJack != nullptr && hoverJack->isSource ? hoverJack->index : 0);
            const auto colour = source > 0 ? theme::forSource (source) : theme::textDim;
            const auto end = hoverJack != nullptr && hoverJack->isSource != dragFrom.isSource ? hoverJack->pos : dragPos;
            drawCable (g, dragFrom.pos, end, colour, dragSlot >= 0 ? cables[(size_t) dragSlot].amount : 0.3f, true, 0);
        }
    }

    // ---- Interaction --------------------------------------------------------------
    juce::String PatchBay::getTooltip()
    {
        const auto* j = jackAt (getMouseXYRelative().toFloat());
        if (j == nullptr)
            return {};
        if (j->isSource)
            return j->fullName + " output: drag to an input jack to modulate that parameter";

        juce::StringArray lines;
        const auto sources = param::modSourceNames();
        for (const auto& c : cables)
            if (cableValid (c) && c.target == j->index)
                lines.add (sources[c.source] + "  " + (c.amount >= 0 ? "+" : "") + juce::String (juce::roundToInt (c.amount * 100.0f)) + "%");
        return j->fullName + (lines.isEmpty() ? juce::String (": nothing plugged in") : ":\n" + lines.joinIntoString ("\n"));
    }

    void PatchBay::mouseMove (const juce::MouseEvent& e)
    {
        const auto* j = jackAt (e.position);
        if (j != hoverJack)
        {
            hoverJack = j;
            setMouseCursor (j != nullptr ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void PatchBay::mouseExit (const juce::MouseEvent&)
    {
        if (hoverJack != nullptr && ! dragging)
        {
            hoverJack = nullptr;
            repaint();
        }
    }

    void PatchBay::mouseDown (const juce::MouseEvent& e)
    {
        const auto* j = jackAt (e.position);
        if (j == nullptr)
            return;

        dragging = true;
        dragPos = e.position;
        dragSlot = -1;
        dragFrom = *j;

        // Grabbing a plugged input picks up the end of its cable: the source end stays put.
        if (! j->isSource)
        {
            const int slot = topCableOn (j->index);
            if (slot >= 0)
                if (const auto* src = sourceJack (cables[(size_t) slot].source))
                {
                    dragSlot = slot;
                    dragFrom = *src;
                }
        }
        hoverJack = nullptr;
        repaint();
    }

    void PatchBay::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragging)
            return;
        dragPos = e.position;
        hoverJack = jackAt (e.position, dragFrom.isSource ? 0 : 1);   // only the other kind of jack accepts it
        repaint();
    }

    void PatchBay::mouseUp (const juce::MouseEvent& e)
    {
        if (! dragging)
            return;
        dragging = false;
        const auto* drop = jackAt (e.position, dragFrom.isSource ? 0 : 1);

        if (dragSlot >= 0)
        {
            const auto moved = cables[(size_t) dragSlot];
            if (drop == nullptr)
                matrix.clear (dragSlot);                       // dropped in space: unplug
            else if (drop->index != moved.target)
            {
                bool duplicate = false;
                for (const auto& c : cables)
                    duplicate |= cableValid (c) && c.source == moved.source && c.target == drop->index;
                if (duplicate) matrix.clear (dragSlot);        // that connection already exists
                else           setTarget (dragSlot, drop->index);
            }
        }
        else if (drop != nullptr)
        {
            const int source = dragFrom.isSource ? dragFrom.index : drop->index;
            const int target = dragFrom.isSource ? drop->index : dragFrom.index;
            if (matrix.assign (source, target) < 0)
            {
                message = "All 16 cables are in use: unplug one first.";
                messageTicks = 90;
            }
        }

        dragSlot = -1;
        hoverJack = jackAt (e.position);
        refresh();
        repaint();
    }

    void PatchBay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
    {
        const auto* j = jackAt (e.position, 0);
        const int slot = j != nullptr ? topCableOn (j->index) : -1;
        if (slot < 0 || wheel.deltaY == 0.0f)
            return;
        matrix.beginAmountGesture (slot);
        matrix.setAmount (slot, matrix.amountOf (slot) + (wheel.deltaY > 0.0f ? 0.05f : -0.05f));
        matrix.endAmountGesture (slot);
        refresh();
    }
}
