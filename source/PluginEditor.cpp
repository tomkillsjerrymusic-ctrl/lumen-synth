#include "PluginEditor.h"
#include "ui/Theme.h"

using namespace lumen;

LumenEditor::LumenEditor (LumenProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    lnf.setColourScheme (juce::LookAndFeel_V4::getMidnightColourScheme());
    lnf.setColour (juce::PopupMenu::backgroundColourId, theme::panel);
    lnf.setColour (juce::BubbleComponent::backgroundColourId, theme::panel);
    lnf.setColour (juce::BubbleComponent::outlineColourId, theme::panelEdge);
    lnf.setColour (juce::TooltipWindow::textColourId, theme::text);
    lnf.setColour (juce::Label::textColourId, theme::text);
    setLookAndFeel (&lnf);

    auto& s = processor.apvts;

    // ---- Oscillators ----------------------------------------------------------
    for (int i = 0; i < param::numOscs; ++i)
    {
        const auto letter = juce::String::charToString ((juce::juce_wchar) ('A' + i));
        juce::StringArray ids;
        for (auto* n : { "on", "table", "pos", "level", "pan", "oct", "semi", "fine", "unison", "detune" })
            ids.add (param::osc (i, n));

        auto& sec = addSection (std::make_unique<ParamSection> ("Osc " + letter, theme::forOsc (i), s, ids, 6, "Osc " + letter + " "));
        auto display = std::make_unique<WaveDisplay> (s, processor.getWavetables(), i, theme::forOsc (i));
        sec.setDisplay (display.get(), 96);
        waveDisplays.push_back (std::move (display));
        oscRow.push_back (&sec);
    }

    // ---- Filters + global -----------------------------------------------------
    for (int i = 0; i < param::numFilters; ++i)
    {
        juce::StringArray ids;
        for (auto* n : { "on", "type", "cutoff", "res", "drive", "env", "key" })
            ids.add (param::filter (i, n));
        const auto name = "Filter " + juce::String (i + 1);
        filterRow.push_back (&addSection (std::make_unique<ParamSection> (name, theme::filter, s, ids, 8, name + " ")));
    }
    filterRow.push_back (&addSection (std::make_unique<ParamSection> ("Global", theme::global, s,
        juce::StringArray { param::filterRouting, param::bendRange, param::masterGain }, 4, "")));

    // ---- Envelopes + LFOs -----------------------------------------------------
    const char* envTitles[] = { "Amp Env", "Filter Env" };
    for (int i = 0; i < param::numEnvs; ++i)
    {
        juce::StringArray ids;
        for (auto* n : { "attack", "decay", "sustain", "release" })
            ids.add (param::env (i, n));
        modRow.push_back (&addSection (std::make_unique<ParamSection> (envTitles[i], theme::env, s, ids, 4, juce::String (envTitles[i]) + " ")));
    }
    for (int i = 0; i < param::numLfos; ++i)
    {
        juce::StringArray ids;
        for (auto* n : { "shape", "rate", "amount", "dest" })
            ids.add (param::lfo (i, n));
        const auto name = "LFO " + juce::String (i + 1);
        modRow.push_back (&addSection (std::make_unique<ParamSection> (name, theme::lfo, s, ids, 6, name + " ")));
    }

    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::oscA.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::oscA.withAlpha (0.25f));
    addAndMakeVisible (keyboard);

    setResizable (true, true);
    setResizeLimits (1000, 640, 1900, 1200);
    setSize (1160, 740);
}

LumenEditor::~LumenEditor()
{
    setLookAndFeel (nullptr);
}

ParamSection& LumenEditor::addSection (std::unique_ptr<ParamSection> section)
{
    addAndMakeVisible (*section);
    sections.push_back (std::move (section));
    return *sections.back();
}

void LumenEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    auto header = getLocalBounds().reduced (14, 0).removeFromTop (40);

    g.setColour (theme::oscA);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("LUMEN", header, juce::Justification::centredLeft);

    g.setColour (theme::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("v" JucePlugin_VersionString "  |  M1 wavetable engine", header, juce::Justification::centredRight);
}

void LumenEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    area.removeFromTop (34);

    keyboard.setBounds (area.removeFromBottom (juce::jmax (60, getHeight() / 10)));
    area.removeFromBottom (8);

    const int gap = 8;
    const int total = area.getHeight() - 2 * gap;
    auto oscArea    = area.removeFromTop (total * 46 / 100); area.removeFromTop (gap);
    auto filterArea = area.removeFromTop (total * 27 / 100); area.removeFromTop (gap);
    auto modArea    = area;

    auto layoutRow = [gap] (juce::Rectangle<int> row, const std::vector<ParamSection*>& items, const std::vector<int>& weights)
    {
        int sum = 0;
        for (auto w : weights) sum += w;
        const int width = row.getWidth() - gap * ((int) items.size() - 1);

        for (size_t i = 0; i < items.size(); ++i)
        {
            const int w = (i + 1 == items.size()) ? row.getWidth() : width * weights[i] / sum;
            items[i]->setBounds (row.removeFromLeft (w));
            row.removeFromLeft (gap);
        }
    };

    layoutRow (oscArea,    oscRow,    { 1, 1, 1 });
    layoutRow (filterArea, filterRow, { 8, 8, 4 });
    layoutRow (modArea,    modRow,    { 1, 1, 1, 1 });
}
