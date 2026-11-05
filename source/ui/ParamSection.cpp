#include "ParamSection.h"
#include "Theme.h"

namespace lumen
{
    ParamSection::ParamSection (const juce::String& t, juce::Colour c,
                                juce::AudioProcessorValueTreeState& state,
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

            auto name = param->getName (64);
            if (name.startsWith (prefix))
                name = name.substring (prefix.length());

            // Short on-panel labels; hosts and the value pop-up keep the full name.
            static const std::map<juce::String, juce::String> shortNames {
                { "Resonance", "Res" }, { "Env Amount", "Env" }, { "Key Track", "Key" },
                { "Amount", "Amt" }, { "Destination", "Dest" }, { "Bend Range", "Bend" },
                { "Filter Routing", "Routing" }, { "Position", "Pos" }
            };
            if (auto it = shortNames.find (name); it != shortNames.end())
                name = it->second;
            ctl->label.setText (name, juce::dontSendNotification);
            ctl->label.setJustificationType (juce::Justification::centred);
            ctl->label.setFont (juce::FontOptions (12.0f));
            ctl->label.setColour (juce::Label::textColourId, theme::textDim);

            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
            {
                auto box = std::make_unique<juce::ComboBox>();
                box->addItemList (choice->choices, 1);
                box->setColour (juce::ComboBox::backgroundColourId, theme::background);
                box->setColour (juce::ComboBox::outlineColourId, theme::panelEdge);
                box->setColour (juce::ComboBox::arrowColourId, colour);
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
                auto slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
                slider->setColour (juce::Slider::rotarySliderFillColourId, colour);
                slider->setColour (juce::Slider::rotarySliderOutlineColourId, theme::panelEdge);
                slider->setColour (juce::Slider::thumbColourId, theme::text);
                slider->setPopupDisplayEnabled (true, true, nullptr);
                slider->setTitle (param->getName (64));
                ctl->sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, *slider);
                ctl->component = std::move (slider);
                ctl->isKnob = true;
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

    void ParamSection::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (r, 8.0f, 1.0f);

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
        std::vector<juce::Point<int>> slots;   // (column, row) per control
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
                                              cellW * span, cellH).reduced (4, 2);
            c.label.setBounds (cell.removeFromTop (15));

            if (c.isKnob)
            {
                const int size = juce::jmin (cell.getWidth(), cell.getHeight());
                c.component->setBounds (cell.withSizeKeepingCentre (size, size));
            }
            else if (dynamic_cast<juce::ComboBox*> (c.component.get()) != nullptr)
            {
                c.component->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), juce::jmin (24, cell.getHeight())));
            }
            else
            {
                c.component->setBounds (cell.withSizeKeepingCentre (juce::jmin (28, cell.getWidth()), juce::jmin (24, cell.getHeight())));
            }
        }
    }
}
