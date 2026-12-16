#include "ParamSection.h"
#include "Theme.h"
#include <map>

namespace lumen
{
    ParamSection::ParamSection (const juce::String& t, juce::Colour c,
                                juce::AudioProcessorValueTreeState& state,
                                ModMatrix& matrix, const ModDisplay& modDisplay,
                                const juce::StringArray& ids, int cols, const juce::String& prefix)
        : title (t), colour (c), columns (juce::jmax (1, cols))
    {
        for (const auto& id : ids)
        {
            auto* param = state.getParameter (id);
            jassert (param != nullptr);
            if (param == nullptr)
                continue;

            auto ctl = std::make_unique<Control>();
            ctl->paramId = id;

            auto name = param->getName (64);
            if (name.startsWith (prefix))
                name = name.substring (prefix.length());

            // Short on-panel labels; hosts and the value pop-up keep the full name.
            static const std::map<juce::String, juce::String> shortNames {
                { "Resonance", "Res" }, { "Env Amount", "Env" }, { "Key Track", "Key" },
                { "Bend Range", "Bend" }, { "Filter Routing", "Routing" }, { "Position", "Pos" },
                { "Spec Filter", "Filter" }, { "Spec Cutoff", "Cutoff" }, { "Spec Res", "Res" },
                { "Harm Mix", "Mix" }, { "Harmonics", "Harm" },
                { "Ping-Pong", "Ping" }, { "Threshold", "Thresh" }
            };
            if (auto it = shortNames.find (name); it != shortNames.end())
                name = it->second;

            ctl->label.setText (name, juce::dontSendNotification);
            ctl->label.setJustificationType (juce::Justification::centred);
            ctl->label.setFont (juce::FontOptions (12.0f));
            ctl->label.setColour (juce::Label::textColourId, theme::textDim);
            ctl->label.setInterceptsMouseClicks (false, false);

            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
            {
                auto box = std::make_unique<juce::ComboBox>();
                box->addItemList (choice->choices, 1);
                box->setColour (juce::ComboBox::arrowColourId, colour);
                box->setTitle (param->getName (64));
                ctl->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, *box);
                ctl->component = std::move (box);
                ctl->span = 2;
            }
            else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
            {
                auto button = std::make_unique<juce::ToggleButton>();
                button->setColour (juce::ToggleButton::tickColourId, colour);
                button->setTitle (param->getName (64));
                ctl->buttonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, *button);
                ctl->component = std::move (button);
            }
            else
            {
                auto knob = std::make_unique<ModKnob> (param::modTargetChoiceFor (id) - 1, colour, matrix, modDisplay);
                knob->setTitle (param->getName (64));
                ctl->sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, *knob);
                knob->setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
                ctl->knob = knob.get();
                ctl->component = std::move (knob);
            }

            addAndMakeVisible (*ctl->component);
            addAndMakeVisible (ctl->label);
            controls.push_back (std::move (ctl));
        }
    }

    ParamSection::~ParamSection() = default;

    void ParamSection::setDisplay (juce::Component* d, int heightPx)
    {
        display = d;
        displayHeight = heightPx;
        if (display != nullptr)
            addAndMakeVisible (*display);
        resized();
    }

    void ParamSection::addHeaderItem (juce::Component& item, int widthPx)
    {
        headerItems.push_back ({ &item, widthPx });
        addAndMakeVisible (item);
        resized();
    }

    void ParamSection::setSelected (bool s)
    {
        if (selected != s)
        {
            selected = s;
            repaint();
        }
    }

    void ParamSection::refreshModulation()
    {
        for (auto& c : controls)
            if (c->knob != nullptr)
                c->knob->refreshModulation();
    }

    void ParamSection::setParamEnabled (const juce::String& id, bool enabled)
    {
        for (auto& c : controls)
            if (c->paramId == id && c->component->isEnabled() != enabled)
            {
                c->component->setEnabled (enabled);
                c->component->setAlpha (enabled ? 1.0f : 0.35f);
                c->label.setAlpha (enabled ? 1.0f : 0.35f);
            }
    }

    void ParamSection::mouseUp (const juce::MouseEvent& e)
    {
        if (onHeaderClicked != nullptr && e.getPosition().y < 26)
            onHeaderClicked();
    }

    void ParamSection::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (selected ? colour.withAlpha (0.8f) : theme::panelEdge);
        g.drawRoundedRectangle (r, 8.0f, selected ? 1.5f : 1.0f);

        // Coloured title + accent bar
        auto header = getLocalBounds().removeFromTop (24).reduced (10, 0);
        g.setColour (colour);
        g.fillRoundedRectangle (header.removeFromLeft (3).withSizeKeepingCentre (3, 12).toFloat(), 1.5f);
        header.removeFromLeft (6);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (title.toUpperCase(), header, juce::Justification::centredLeft);
    }

    void ParamSection::resized()
    {
        // Header items, right-aligned
        auto header = getLocalBounds().removeFromTop (24).reduced (8, 4);
        for (auto it = headerItems.rbegin(); it != headerItems.rend(); ++it)
        {
            it->first->setBounds (header.removeFromRight (it->second));
            header.removeFromRight (4);
        }

        auto area = getLocalBounds().reduced (8, 4);
        area.removeFromTop (20);

        if (display != nullptr)
        {
            display->setBounds (area.removeFromTop (displayHeight));
            area.removeFromTop (4);
        }

        if (controls.empty())
            return;

        // Row-major flow; a control that doesn't fit the rest of a row wraps.
        std::vector<juce::Point<int>> slots;
        int col = 0, row = 0;
        for (auto& c : controls)
        {
            const int span = juce::jmin (c->span, columns);
            if (col + span > columns) { col = 0; ++row; }
            slots.push_back ({ col, row });
            col += span;
        }
        const int rows = row + 1;

        const int cellW = area.getWidth() / columns;
        const int cellH = area.getHeight() / rows;

        for (size_t i = 0; i < controls.size(); ++i)
        {
            auto& c = *controls[i];
            const int span = juce::jmin (c.span, columns);
            auto cell = juce::Rectangle<int> (area.getX() + slots[i].x * cellW, area.getY() + slots[i].y * cellH,
                                              cellW * span, cellH).reduced (3, 1);

            // Control size, then label + control centred together as one group.
            constexpr int labelH = 15;
            const int avail = cell.getHeight() - labelH;
            juce::Point<int> size;
            if (c.knob != nullptr)
            {
                const int s = juce::jmin (cell.getWidth(), avail, maxKnobSize);
                size = { s, s };
            }
            else if (dynamic_cast<juce::ComboBox*> (c.component.get()) != nullptr)
                size = { cell.getWidth(), juce::jmin (24, avail) };
            else
                size = { juce::jmin (28, cell.getWidth()), juce::jmin (24, avail) };

            // Align all controls in a row to the same centre line as the knobs.
            const int groupH = labelH + juce::jmin (cellW - 6, avail, maxKnobSize);   // one column: same for every control
            auto group = cell.withSizeKeepingCentre (cell.getWidth(), groupH);
            c.label.setBounds (group.removeFromBottom (labelH));
            c.component->setBounds (group.withSizeKeepingCentre (size.x, size.y));
        }
    }
}
