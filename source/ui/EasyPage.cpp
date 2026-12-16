#include "EasyPage.h"
#include "Parameters.h"
#include "Theme.h"

namespace lumen
{
    EasyPage::EasyPage (juce::AudioProcessorValueTreeState& s, const WavetableBank& bank, ModMatrix& matrix, const ModDisplay& display)
        : state (s), hero (s, bank, display)
    {
        addAndMakeVisible (hero);

        const auto mint = theme::forSource (param::srcMacro1);
        for (int i = 0; i < param::numMacros; ++i)
        {
            auto m = std::make_unique<Macro>();
            m->knob = std::make_unique<ModKnob> (-1, mint, matrix, display);
            m->knob->setTitle ("Macro " + juce::String (i + 1));
            m->knob->setTooltip ("Macro " + juce::String (i + 1) + ": drag the M" + juce::String (i + 1)
                                 + " handle in the macro rail onto any knob to assign it.");
            m->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, param::macro (i), *m->knob);

            m->name.setJustificationType (juce::Justification::centred);
            m->name.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            m->name.setColour (juce::Label::textColourId, theme::text);
            m->name.setEditable (false, true, false);
            m->name.setTooltip ("Double-click to rename");
            m->name.onTextChange = [this, i, label = &m->name]
            {
                state.state.setProperty (param::macroNameProperty (i), label->getText().trim(), nullptr);
            };

            addAndMakeVisible (*m->knob);
            addAndMakeVisible (m->name);
            macros.push_back (std::move (m));
        }
        refresh();
    }

    EasyPage::~EasyPage() = default;

    void EasyPage::refresh()
    {
        hero.refresh();
        for (int i = 0; i < (int) macros.size(); ++i)
        {
            auto& m = *macros[(size_t) i];
            auto text = state.state.getProperty (param::macroNameProperty (i)).toString();
            if (text.isEmpty())
                text = "Macro " + juce::String (i + 1);
            if (text != m.shownName && ! m.name.isBeingEdited())
            {
                m.shownName = text;
                m.name.setText (text, juce::dontSendNotification);
            }
        }
    }

    void EasyPage::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        auto macroArea = r.withTrimmedTop (r.getHeight() * 0.6f + 8.0f).reduced (1.0f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (macroArea, 8.0f);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (macroArea, 8.0f, 1.0f);

        g.setColour (theme::forSource (param::srcMacro1));
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText ("MACROS", macroArea.reduced (14.0f, 6.0f).removeFromTop (20.0f), juce::Justification::centredLeft);
        g.setColour (theme::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("double-click a name to rename   |   assign with the M1-M8 handles in the macro rail (other pages)",
                    macroArea.reduced (14.0f, 6.0f).removeFromTop (20.0f), juce::Justification::centredRight);
    }

    void EasyPage::resized()
    {
        auto r = getLocalBounds();
        hero.setBounds (r.removeFromTop ((int) ((float) r.getHeight() * 0.6f)));
        r.removeFromTop (8);
        r = r.reduced (12, 6);
        r.removeFromTop (22);

        const int w = r.getWidth() / (int) macros.size();
        for (auto& m : macros)
        {
            auto cell = r.removeFromLeft (w).reduced (6, 0);
            m->name.setBounds (cell.removeFromBottom (24));
            const int size = juce::jmin (cell.getWidth(), cell.getHeight(), 110);
            m->knob->setBounds (cell.withSizeKeepingCentre (size, size));
        }
    }
}
