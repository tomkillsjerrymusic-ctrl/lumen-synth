#include "Widgets.h"

namespace lumen
{
    juce::String formatParamValue (const juce::RangedAudioParameter& p)
    {
        const auto& range = p.getNormalisableRange();
        const float v = range.convertFrom0to1 (p.getValue());
        const auto unit = p.getLabel();
        const juce::String plus = v > 0.0f ? "+" : "";

        if (dynamic_cast<const juce::AudioParameterInt*> (&p) != nullptr)
            return (range.start < 0.0f ? plus : juce::String()) + juce::String (juce::roundToInt (v));
        if (unit == "Hz")
            return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz"
                 : v >= 100.0f  ? juce::String (juce::roundToInt (v)) + " Hz"
                                : juce::String (v, 2) + " Hz";
        if (unit == "s")   return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s";
        if (unit == "dB")  return juce::String (v, 1) + " dB";
        if (unit == "ct")  return plus + juce::String (juce::roundToInt (v)) + " ct";
        if (unit == "st")  return plus + juce::String (v, 1) + " st";
        if (unit == "x")   return juce::String (v, 2) + "x";
        if (range.interval >= 1.0f)                      return juce::String (juce::roundToInt (v));
        if (range.start == 0.0f && range.end == 1.0f)    return juce::String (juce::roundToInt (v * 100.0f)) + "%";
        if (range.start == -1.0f && range.end == 1.0f)   return plus + juce::String (juce::roundToInt (v * 100.0f)) + "%";
        return juce::String (v, 2);
    }

    void paintPanel (juce::Graphics& g, juce::Rectangle<int> bounds, juce::Colour accent, const juce::String& title, int titleX)
    {
        const auto r = bounds.toFloat().reduced (0.5f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (r, 7.0f, 1.0f);

        if (title.isNotEmpty())
        {
            g.setColour (accent);
            g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
            g.drawText (title, bounds.withTrimmedLeft (titleX).removeFromTop (26), juce::Justification::centredLeft);
        }
    }

    // =========================================================================
    // KnobCell
    // =========================================================================
    KnobCell::KnobCell (const UiContext& ctx, const juce::String& paramId, const juce::String& label, juce::Colour colour)
        : knob (param::modTargetChoiceFor (paramId) - 1, colour, ctx.matrix, ctx.display),
          param (*ctx.state.getParameter (paramId)),
          name (label),
          attachment (ctx.state, paramId, knob)
    {
        knob.setTitle (param.getName (64));
        knob.setPopupDisplayEnabled (false, false, nullptr);   // the label shows the value instead
        knob.setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
        knob.onValueChange = [this] { if (hover) repaint(); };
        knob.addMouseListener (this, false);
        addAndMakeVisible (knob);
    }

    KnobCell::~KnobCell()
    {
        knob.removeMouseListener (this);
    }

    void KnobCell::updateHover()
    {
        const bool now = knob.isMouseOverOrDragging();
        if (now != hover)
        {
            hover = now;
            repaint();
        }
    }

    void KnobCell::setActive (bool active)
    {
        if (knob.isEnabled() != active)
        {
            knob.setEnabled (active);
            setAlpha (active ? 1.0f : 0.3f);
        }
    }

    void KnobCell::paint (juce::Graphics& g)
    {
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (hover ? theme::text : theme::textDim);
        g.drawFittedText (hover ? formatParamValue (param) : name, getLocalBounds().removeFromBottom (13), juce::Justification::centred, 1, 0.75f);
    }

    void KnobCell::resized()
    {
        auto r = getLocalBounds();
        r.removeFromBottom (13);
        const int size = juce::jmin (r.getWidth(), r.getHeight());
        knob.setBounds (r.withSizeKeepingCentre (size, size));
    }

    // =========================================================================
    // NumberBox
    // =========================================================================
    NumberBox::NumberBox (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& c)
        : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox),
          param (*state.getParameter (paramId)), caption (c)
    {
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, *this);
        setTitle (param.getName (64));
        setTooltip (param.getName (64) + ": drag up or down");
        setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
        setMouseDragSensitivity (140);
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    void NumberBox::setActive (bool active)
    {
        if (isEnabled() != active)
        {
            setEnabled (active);
            setAlpha (active ? 1.0f : 0.3f);
        }
    }

    void NumberBox::paint (juce::Graphics& g)
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (theme::well);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (isMouseOverOrDragging() ? theme::panelEdge.brighter (0.4f) : theme::panelEdge);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);

        auto area = getLocalBounds().reduced (6, 0);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (theme::textDim);
        g.drawText (caption, area, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (theme::text);
        g.drawText (formatParamValue (param), area, juce::Justification::centredRight);
    }

    // =========================================================================
    // ChoiceSwitch
    // =========================================================================
    ChoiceSwitch::ChoiceSwitch (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, juce::Colour c, juce::StringArray l)
        : labels (std::move (l)), colour (c),
          attachment (*state.getParameter (paramId), [this] (float v) { current = juce::roundToInt (v); repaint(); })
    {
        if (labels.isEmpty())
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId)))
                labels = choice->choices;
        setTitle (state.getParameter (paramId)->getName (64));
        attachment.sendInitialUpdate();
    }

    void ChoiceSwitch::paint (juce::Graphics& g)
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (theme::well);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);

        const int n = juce::jmax (1, labels.size());
        const float w = r.getWidth() / (float) n;
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        for (int i = 0; i < n; ++i)
        {
            const auto seg = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.0f);
            if (i == current)
            {
                g.setColour (colour.withAlpha (0.22f));
                g.fillRoundedRectangle (seg, 3.5f);
                g.setColour (colour.withAlpha (0.7f));
                g.drawRoundedRectangle (seg, 3.5f, 1.0f);
            }
            g.setColour (i == current ? colour.brighter (0.3f) : theme::textDim);
            g.drawFittedText (labels[i], seg.toNearestInt(), juce::Justification::centred, 1, 0.75f);
        }
    }

    void ChoiceSwitch::mouseDown (const juce::MouseEvent& e)
    {
        const int n = juce::jmax (1, labels.size());
        const int i = juce::jlimit (0, n - 1, e.x * n / juce::jmax (1, getWidth()));
        if (i != current)
            attachment.setValueAsCompleteGesture ((float) i);
    }

    // =========================================================================
    // ChoiceBox
    // =========================================================================
    ChoiceBox::ChoiceBox (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, juce::Colour c, const juce::String& cap)
        : choice (dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId))), colour (c), caption (cap),
          attachment (*state.getParameter (paramId), [this] (float v) { current = juce::roundToInt (v); repaint(); })
    {
        jassert (choice != nullptr);
        setTitle (choice->getName (64));
        attachment.sendInitialUpdate();
    }

    void ChoiceBox::setActive (bool active)
    {
        if (isEnabled() != active)
        {
            setEnabled (active);
            setAlpha (active ? 1.0f : 0.3f);
        }
    }

    void ChoiceBox::paint (juce::Graphics& g)
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (theme::well);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (isMouseOver() ? theme::panelEdge.brighter (0.4f) : theme::panelEdge);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);

        auto area = getLocalBounds().reduced (6, 0);
        auto arrowArea = area.removeFromRight (10).toFloat();
        juce::Path arrow;
        const float cx = arrowArea.getCentreX(), cy = arrowArea.getCentreY();
        arrow.startNewSubPath (cx - 3.5f, cy - 1.5f);
        arrow.lineTo (cx, cy + 2.0f);
        arrow.lineTo (cx + 3.5f, cy - 1.5f);
        g.setColour (colour);
        g.strokePath (arrow, juce::PathStrokeType (1.5f));

        if (caption.isNotEmpty())
        {
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.setColour (theme::textDim);
            const int w = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), caption) + 6;
            g.drawText (caption, area.removeFromLeft (w), juce::Justification::centredLeft);
        }
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (theme::text);
        g.drawFittedText (choice->choices[current], area, caption.isNotEmpty() ? juce::Justification::centredRight : juce::Justification::centredLeft, 1, 0.75f);
    }

    void ChoiceBox::mouseDown (const juce::MouseEvent&)
    {
        juce::PopupMenu menu;
        for (int i = 0; i < choice->choices.size(); ++i)
            menu.addItem (i + 1, choice->choices[i], true, i == current);

        juce::Component::SafePointer<ChoiceBox> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                            [safe] (int result)
                            {
                                if (safe != nullptr && result > 0)
                                    safe->attachment.setValueAsCompleteGesture ((float) (result - 1));
                            });
    }

    void ChoiceBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
    {
        if (wheel.deltaY == 0.0f)
            return;
        const int next = juce::jlimit (0, choice->choices.size() - 1, current + (wheel.deltaY > 0.0f ? -1 : 1));
        if (next != current)
            attachment.setValueAsCompleteGesture ((float) next);
    }

    // =========================================================================
    // PowerButton / TextToggle
    // =========================================================================
    PowerButton::PowerButton (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, juce::Colour c)
        : juce::Button (state.getParameter (paramId)->getName (64)), colour (c),
          attachment (state, paramId, *this)
    {
        setClickingTogglesState (true);
        setTooltip (getName());
    }

    void PowerButton::paintButton (juce::Graphics& g, bool over, bool)
    {
        const bool on = getToggleState();
        const auto b = getLocalBounds().toFloat();
        const float size = juce::jmin (b.getWidth(), b.getHeight()) - 3.0f;
        const auto c = b.getCentre();
        const auto col = on ? colour : theme::textDim.withAlpha (over ? 0.9f : 0.6f);

        if (on)
        {
            g.setColour (colour.withAlpha (0.18f));
            g.fillEllipse (juce::Rectangle<float> (size + 2.0f, size + 2.0f).withCentre (c));
        }
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, size * 0.36f, size * 0.36f, 0.0f, 0.6f, juce::MathConstants<float>::twoPi - 0.6f, true);
        g.setColour (col);
        g.strokePath (arc, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (c.x, c.y - size * 0.46f, c.x, c.y - size * 0.08f, 1.7f);
    }

    TextToggle::TextToggle (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& text, juce::Colour c)
        : juce::Button (text), colour (c), attachment (state, paramId, *this)
    {
        setClickingTogglesState (true);
        setTitle (state.getParameter (paramId)->getName (64));
    }

    void TextToggle::setActive (bool active)
    {
        if (isEnabled() != active)
        {
            setEnabled (active);
            setAlpha (active ? 1.0f : 0.3f);
        }
    }

    void TextToggle::paintButton (juce::Graphics& g, bool over, bool)
    {
        const bool on = getToggleState();
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (on ? colour.withAlpha (0.22f) : theme::well);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on ? colour.withAlpha (0.8f) : (over ? theme::panelEdge.brighter (0.4f) : theme::panelEdge));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.setColour (on ? colour.brighter (0.3f) : theme::textDim);
        g.drawText (getName(), getLocalBounds(), juce::Justification::centred);
    }

    // =========================================================================
    // Wheel
    // =========================================================================
    Wheel::Wheel (bool springsBack, juce::Colour c) : spring (springsBack), colour (c), value (springsBack ? 0.5f : 0.0f)
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    void Wheel::setValue (float v)
    {
        v = juce::jlimit (0.0f, 1.0f, v);
        if (std::abs (v - value) > 0.002f)
        {
            value = v;
            repaint();
        }
    }

    void Wheel::paint (juce::Graphics& g)
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (theme::well);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);

        const auto track = r.reduced (4.0f, 6.0f);
        const float y = track.getBottom() - value * track.getHeight();
        const float origin = spring ? track.getCentreY() : track.getBottom();
        g.setColour (colour.withAlpha (0.25f));
        g.fillRoundedRectangle (juce::Rectangle<float> (track.getX(), juce::jmin (y, origin), track.getWidth(), std::abs (origin - y)), 2.0f);

        // Ridges, then the thumb
        g.setColour (theme::panelEdge.withAlpha (0.7f));
        for (int i = 1; i < 6; ++i)
            g.drawHorizontalLine ((int) (track.getY() + track.getHeight() * (float) i / 6.0f), track.getX() + 2.0f, track.getRight() - 2.0f);
        g.setColour (dragging ? colour.brighter (0.3f) : colour);
        g.fillRoundedRectangle (juce::Rectangle<float> (track.getWidth(), 5.0f).withCentre ({ track.getCentreX(), y }), 2.0f);
    }

    void Wheel::mouseDown (const juce::MouseEvent&)
    {
        dragging = true;
        startValue = value;
        repaint();
    }

    void Wheel::mouseDrag (const juce::MouseEvent& e)
    {
        const float v = juce::jlimit (0.0f, 1.0f, startValue - (float) e.getDistanceFromDragStartY() / juce::jmax (1.0f, (float) getHeight() - 12.0f));
        if (v != value)
        {
            value = v;
            if (onChange) onChange (value);
            repaint();
        }
    }

    void Wheel::mouseUp (const juce::MouseEvent&)
    {
        dragging = false;
        if (spring)
        {
            value = 0.5f;
            if (onChange) onChange (value);
        }
        repaint();
    }

    // =========================================================================
    // Meter
    // =========================================================================
    void Meter::push (float l, float r)
    {
        const float in[2] { l, r };
        bool changed = false;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float next = juce::jmax (in[ch], level[ch] * 0.82f);          // ~30 Hz: fast fall
            const float held = juce::jmax (in[ch], hold[ch] * 0.985f);          // slow peak marker
            changed |= std::abs (next - level[ch]) > 1.0e-4f || std::abs (held - hold[ch]) > 1.0e-4f;
            level[ch] = next < 1.0e-5f ? 0.0f : next;
            hold[ch]  = held < 1.0e-5f ? 0.0f : held;
        }
        if (l > 1.0f || r > 1.0f)   clip = 45;       // ~1.5 s
        else if (clip > 0)          { --clip; changed = true; }
        if (changed)
            repaint();
    }

    void Meter::paint (juce::Graphics& g)
    {
        auto area = getLocalBounds().toFloat();
        auto toX = [&area] (float linear)
        {
            const float db = juce::Decibels::gainToDecibels (linear, -60.0f);
            return area.getX() + juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 54.0f) * area.getWidth();
        };

        const float barH = (area.getHeight() - 3.0f) * 0.5f;
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto bar = juce::Rectangle<float> (area.getX(), area.getY() + (float) ch * (barH + 3.0f), area.getWidth(), barH);
            g.setColour (theme::well);
            g.fillRoundedRectangle (bar, 2.0f);

            const float x = toX (level[ch]);
            if (x > bar.getX() + 0.5f)
            {
                juce::ColourGradient grad (theme::env, bar.getX(), 0.0f, juce::Colour (0xffff5c5c), bar.getRight(), 0.0f, false);
                grad.addColour (0.78, theme::env);
                grad.addColour (0.89, theme::oscB);
                g.setGradientFill (grad);
                g.fillRoundedRectangle (bar.withRight (x), 2.0f);
            }
            if (hold[ch] > 0.0f)
            {
                g.setColour (theme::text.withAlpha (0.8f));
                g.fillRect (juce::Rectangle<float> (toX (hold[ch]) - 1.0f, bar.getY(), 1.5f, bar.getHeight()));
            }
        }

        // 0 dB mark, clip light
        g.setColour (clip > 0 ? juce::Colour (0xffff5c5c) : theme::panelEdge.brighter (0.5f));
        g.fillRect (juce::Rectangle<float> (toX (1.0f), area.getY(), 1.0f, area.getHeight()));
    }
}
