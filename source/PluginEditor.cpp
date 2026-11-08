#include "PluginEditor.h"

using namespace lumen;

LumenEditor::LumenEditor (LumenProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      matrix (p.apvts),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    auto& s = processor.apvts;
    const auto& md = processor.getModDisplay();

    // ---- Tabs -----------------------------------------------------------------
    for (auto* tab : { &mainTab, &matrixTab })
    {
        tab->setClickingTogglesState (true);
        tab->setRadioGroupId (1);
        addAndMakeVisible (*tab);
    }
    matrixTab.setComponentID ("matrixTab");
    mainTab.onClick   = [this] { showPage (false); };
    matrixTab.onClick = [this] { showPage (true); };
    addAndMakeVisible (mainPage);

    // ---- Hero display -----------------------------------------------------------
    hero = std::make_unique<HeroDisplay> (s, processor.getWavetables(), md);
    hero->onOscSelected = [this] (int i) { selectOsc (i); };
    mainPage.addAndMakeVisible (*hero);

    // ---- Oscillators ----------------------------------------------------------
    for (int i = 0; i < param::numOscs; ++i)
    {
        const auto letter = juce::String::charToString ((juce::juce_wchar) ('A' + i));
        juce::StringArray ids;
        for (auto* n : { "on", "table", "pos", "level", "pan", "oct", "semi", "fine", "unison", "detune" })
            ids.add (param::osc (i, n));

        auto& sec = addSection (std::make_unique<ParamSection> ("Osc " + letter, theme::forOsc (i), s, matrix, md, ids, 11, "Osc " + letter + " "));
        sec.onHeaderClicked = [this, i] { selectOsc (i); };
        oscRow.push_back (&sec);

        // Spectral strip for this oscillator (shown under the hero when selected)
        juce::StringArray spIds;
        for (auto* n : { "mode", "spectral", "harmonics", "tilt", "even", "stretch", "blur",
                         "specFilter", "specCut", "specRes", "harmonize", "harmMix" })
            spIds.add (param::osc (i, n));
        spectralStrips.push_back (&addSection (std::make_unique<ParamSection> ("Osc " + letter + "  Spectral", theme::forOsc (i),
                                                                             s, matrix, md, spIds, 8, "Osc " + letter + " ")));
    }

    // ---- Filters + global -----------------------------------------------------
    for (int i = 0; i < param::numFilters; ++i)
    {
        juce::StringArray ids;
        for (auto* n : { "on", "type", "cutoff", "res", "drive", "env", "key" })
            ids.add (param::filter (i, n));
        const auto name = "Filter " + juce::String (i + 1);
        filterRow.push_back (&addSection (std::make_unique<ParamSection> (name, theme::filter, s, matrix, md, ids, 8, name + " ")));
    }
    {
        auto& global = addSection (std::make_unique<ParamSection> ("Global", theme::global, s, matrix, md,
            juce::StringArray { param::filterRouting, param::pitch, param::bendRange, param::masterGain }, 5, ""));
        addChip (global, param::srcModWheel, "MW");
        addChip (global, param::srcVelocity, "VEL");
        filterRow.push_back (&global);
    }

    // ---- Envelopes + LFOs -----------------------------------------------------
    const char* envTitles[] = { "Amp Env", "Filter Env", "Mod Env" };
    const int envSources[]  = { -1, param::srcFilterEnv, param::srcModEnv };
    for (int i = 0; i < param::numEnvs; ++i)
    {
        juce::StringArray ids;
        for (auto* n : { "attack", "decay", "sustain", "release" })
            ids.add (param::env (i, n));

        const auto colour = envSources[i] >= 0 ? theme::forSource (envSources[i]) : theme::env;
        auto& sec = addSection (std::make_unique<ParamSection> (envTitles[i], colour, s, matrix, md, ids, 4, juce::String (envTitles[i]) + " "));
        envDisplays.push_back (std::make_unique<EnvDisplay> (s, i, colour));
        sec.setDisplay (envDisplays.back().get(), 46);
        if (envSources[i] >= 0)
            addChip (sec, envSources[i], i == 1 ? "FLT ENV" : "MOD ENV");
        modRow.push_back (&sec);
    }
    for (int i = 0; i < param::numLfos; ++i)
    {
        const auto name = "LFO " + juce::String (i + 1);
        const int src = param::srcLfo1 + i;
        auto& sec = addSection (std::make_unique<ParamSection> (name, theme::forSource (src), s, matrix, md,
                                                               juce::StringArray { param::lfo (i, "shape"), param::lfo (i, "rate") }, 3, name + " "));
        lfoDisplays.push_back (std::make_unique<LfoDisplay> (s, md, i, theme::forSource (src)));
        sec.setDisplay (lfoDisplays.back().get(), 46);
        addChip (sec, src, "LFO " + juce::String (i + 1));
        modRow.push_back (&sec);
    }

    // ---- Matrix page ------------------------------------------------------------
    matrixView = std::make_unique<MatrixView> (s, matrix);
    addChildComponent (*matrixView);

    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::oscA.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::oscA.withAlpha (0.25f));
    addAndMakeVisible (keyboard);

    selectOsc (0);
    mainTab.setToggleState (true, juce::dontSendNotification);

    setResizable (true, true);
    setResizeLimits (1040, 680, 1900, 1240);
    setSize (1200, 780);

    startTimerHz (30);
}

LumenEditor::~LumenEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

ParamSection& LumenEditor::addSection (std::unique_ptr<ParamSection> section)
{
    mainPage.addAndMakeVisible (*section);
    sections.push_back (std::move (section));
    return *sections.back();
}

DragChip& LumenEditor::addChip (ParamSection& section, int source, const juce::String& text)
{
    chips.push_back (std::make_unique<DragChip> (source, text));
    auto& chip = *chips.back();
    section.addHeaderItem (chip, chip.getPreferredWidth());
    return chip;
}

void LumenEditor::selectOsc (int index)
{
    hero->setOsc (index);
    for (int i = 0; i < (int) oscRow.size(); ++i)
    {
        oscRow[(size_t) i]->setSelected (i == index);
        spectralStrips[(size_t) i]->setVisible (i == index);
    }
}

void LumenEditor::showPage (bool showMatrix)
{
    mainPage.setVisible (! showMatrix);
    matrixView->setVisible (showMatrix);
}

void LumenEditor::timerCallback()
{
    if (mainPage.isVisible())
    {
        updateEnabledStates();
        for (auto& sec : sections)
            sec->refreshModulation();
        hero->refresh();
        for (auto& d : envDisplays) d->refresh();
        for (auto& d : lfoDisplays) d->refresh();
    }
    else
    {
        matrixView->refresh();
    }
}

void LumenEditor::updateEnabledStates()
{
    auto& s = processor.apvts;
    for (int i = 0; i < param::numOscs; ++i)
    {
        const int mode = (int) s.getRawParameterValue (param::osc (i, "mode"))->load();
        const bool wavetable = mode == (int) spectral::Mode::Wavetable;
        const bool additive  = mode == (int) spectral::Mode::Additive;
        const bool spectralOn = ! wavetable || s.getRawParameterValue (param::osc (i, "spectral"))->load() > 0.5f;

        oscRow[(size_t) i]->setParamEnabled (param::osc (i, "table"), wavetable);
        oscRow[(size_t) i]->setParamEnabled (param::osc (i, "pos"), ! additive);

        auto* strip = spectralStrips[(size_t) i];
        strip->setParamEnabled (param::osc (i, "spectral"), wavetable);
        for (auto* n : { "harmonics", "tilt", "even" })
            strip->setParamEnabled (param::osc (i, n), additive);
        for (auto* n : { "stretch", "blur", "specFilter", "specCut", "specRes", "harmonize", "harmMix" })
            strip->setParamEnabled (param::osc (i, n), spectralOn);
    }
}

void LumenEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    auto header = getLocalBounds().reduced (14, 0).removeFromTop (44);

    g.setColour (theme::oscA);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("LUMEN", header, juce::Justification::centredLeft);

    g.setColour (theme::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("v" JucePlugin_VersionString "  |  M3 spectral engine", header, juce::Justification::centredRight);
}

void LumenEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    auto header = area.removeFromTop (34);
    auto tabs = header.withSizeKeepingCentre (240, 28);
    mainTab.setBounds (tabs.removeFromLeft (110));
    tabs.removeFromLeft (8);
    matrixTab.setBounds (tabs);
    area.removeFromTop (6);

    keyboard.setBounds (area.removeFromBottom (juce::jmax (56, getHeight() / 12)));
    area.removeFromBottom (8);

    matrixView->setBounds (area);
    mainPage.setBounds (area);

    // ---- Main page layout (local coordinates) ----------------------------------
    auto page = mainPage.getLocalBounds();
    const int gap = 8;
    const int total = page.getHeight() - 2 * gap;
    auto top    = page.removeFromTop (total * 52 / 100); page.removeFromTop (gap);
    auto middle = page.removeFromTop (total * 21 / 100); page.removeFromTop (gap);
    auto bottom = page;

    // Top: oscillator strips (left) + hero (right)
    auto oscArea = top.removeFromLeft (top.getWidth() * 60 / 100);
    top.removeFromLeft (gap);
    hero->setBounds (top.removeFromTop (top.getHeight() * 55 / 100));
    top.removeFromTop (gap);
    for (auto* strip : spectralStrips)
        strip->setBounds (top);

    const int oscH = (oscArea.getHeight() - 2 * gap) / 3;
    for (auto* sec : oscRow)
    {
        sec->setBounds (oscArea.removeFromTop (oscH));
        oscArea.removeFromTop (gap);
    }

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

    layoutRow (middle, filterRow, { 8, 8, 5 });
    layoutRow (bottom, modRow,    { 4, 4, 4, 3, 3 });
}
