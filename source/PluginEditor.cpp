#include "PluginEditor.h"

using namespace lumen;

LumenEditor::LumenEditor (LumenProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      matrix (p.apvts),
      presetBar (p.getPresets()),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    auto& s = processor.apvts;
    const auto& md = processor.getModDisplay();

    addAndMakeVisible (presetBar);

    // ---- Tabs -----------------------------------------------------------------
    const char* tabNames[] = { "EASY", "MAIN", "FX", "MOD MATRIX" };
    const char* tabIds[]   = { "easyTab", "mainTab", "fxTab", "matrixTab" };
    for (int i = 0; i < numPages; ++i)
    {
        auto& tab = tabs[(size_t) i];
        tab.setButtonText (tabNames[i]);
        tab.setComponentID (tabIds[i]);
        tab.setClickingTogglesState (true);
        tab.setRadioGroupId (1);
        tab.onClick = [this, i] { showPage (i); };
        addAndMakeVisible (tab);
    }
    addChildComponent (mainPage);
    addChildComponent (fxPage);

    // ---- Macro chips (header, Main page only) -----------------------------------
    for (int i = 0; i < param::numMacros; ++i)
    {
        macroChips.push_back (std::make_unique<DragChip> (param::srcMacro1 + i, "M" + juce::String (i + 1)));
        addChildComponent (*macroChips.back());
    }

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

        auto& sec = addSection (mainPage, std::make_unique<ParamSection> ("Osc " + letter, theme::forOsc (i), s, matrix, md, ids, 11, "Osc " + letter + " "));
        sec.onHeaderClicked = [this, i] { selectOsc (i); };
        oscRow.push_back (&sec);

        // Spectral strip for this oscillator (shown under the hero when selected)
        juce::StringArray spIds;
        for (auto* n : { "mode", "spectral", "harmonics", "tilt", "even", "stretch", "blur", "speed",
                         "specFilter", "specCut", "specRes", "harmonize", "harmMix", "playback" })
            spIds.add (param::osc (i, n));
        spectralStrips.push_back (&addSection (mainPage, std::make_unique<ParamSection> ("Osc " + letter + "  Spectral", theme::forOsc (i),
                                                                                       s, matrix, md, spIds, 9, "Osc " + letter + " ")));
    }

    // ---- Filters + global -----------------------------------------------------
    for (int i = 0; i < param::numFilters; ++i)
    {
        juce::StringArray ids;
        for (auto* n : { "on", "type", "cutoff", "res", "drive", "env", "key" })
            ids.add (param::filter (i, n));
        const auto name = "Filter " + juce::String (i + 1);
        filterRow.push_back (&addSection (mainPage, std::make_unique<ParamSection> (name, theme::filter, s, matrix, md, ids, 8, name + " ")));
    }
    {
        auto& global = addSection (mainPage, std::make_unique<ParamSection> ("Global", theme::global, s, matrix, md,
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
        auto& sec = addSection (mainPage, std::make_unique<ParamSection> (envTitles[i], colour, s, matrix, md, ids, 4, juce::String (envTitles[i]) + " "));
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
        auto& sec = addSection (mainPage, std::make_unique<ParamSection> (name, theme::forSource (src), s, matrix, md,
                                                                         juce::StringArray { param::lfo (i, "shape"), param::lfo (i, "rate") }, 3, name + " "));
        lfoDisplays.push_back (std::make_unique<LfoDisplay> (s, md, i, theme::forSource (src)));
        sec.setDisplay (lfoDisplays.back().get(), 46);
        addChip (sec, src, "LFO " + juce::String (i + 1));
        modRow.push_back (&sec);
    }

    // ---- FX page ------------------------------------------------------------------
    {
        using param::fx;
        const juce::Colour fxColour (0xffffa07a), arpColour (0xff6ff0c4);
        auto fxSection = [&] (const char* title, juce::StringArray ids, int columns, const char* prefix, juce::Colour c)
        {
            fxSections.push_back (&addSection (fxPage, std::make_unique<ParamSection> (title, c, s, matrix, md, ids, columns, prefix)));
        };
        fxSection ("Distortion", { fx ("Dist", "on"), fx ("Dist", "type"), fx ("Dist", "drive"), fx ("Dist", "mix") }, 5, "Distortion ", fxColour);
        fxSection ("EQ", { fx ("Eq", "on"), fx ("Eq", "low"), fx ("Eq", "mid"), fx ("Eq", "midFreq"), fx ("Eq", "high") }, 5, "EQ ", fxColour);
        fxSection ("Chorus", { fx ("Chorus", "on"), fx ("Chorus", "rate"), fx ("Chorus", "depth"), fx ("Chorus", "mix") }, 4, "Chorus ", fxColour);
        fxSection ("Phaser", { fx ("Phaser", "on"), fx ("Phaser", "rate"), fx ("Phaser", "depth"), fx ("Phaser", "feedback"), fx ("Phaser", "mix") }, 5, "Phaser ", fxColour);
        fxSection ("Delay", { fx ("Delay", "on"), fx ("Delay", "time"), fx ("Delay", "feedback"), fx ("Delay", "mix"), fx ("Delay", "pingpong") }, 6, "Delay ", fxColour);
        fxSection ("Reverb", { fx ("Reverb", "on"), fx ("Reverb", "size"), fx ("Reverb", "damping"), fx ("Reverb", "width"), fx ("Reverb", "mix") }, 5, "Reverb ", fxColour);
        fxSection ("Compressor", { fx ("Comp", "on"), fx ("Comp", "threshold"), fx ("Comp", "ratio"), fx ("Comp", "makeup") }, 4, "Compressor ", fxColour);
        fxSection ("Arpeggiator", { param::arp ("on"), param::arp ("mode"), param::arp ("rate"), param::arp ("octaves"), param::arp ("gate") }, 7, "Arp ", arpColour);
    }

    // ---- Easy + Matrix pages --------------------------------------------------------
    easyPage = std::make_unique<EasyPage> (s, processor.getWavetables(), matrix, md);
    addChildComponent (*easyPage);

    // ---- Resynthesis sample loading (both hero displays) ---------------------------------
    for (auto* h : { hero.get(), &easyPage->getHero() })
    {
        h->getResynth = [this] (int osc) { return processor.getResynth (osc); };
        h->onLoadFile = [this] (int osc, const juce::File& file) { loadSample (osc, file); };
    }
    matrixView = std::make_unique<MatrixView> (s, matrix);
    addChildComponent (*matrixView);

    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::oscA.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::oscA.withAlpha (0.25f));
    addAndMakeVisible (keyboard);

    selectOsc (0);

    setResizable (true, true);
    setResizeLimits (1120, 700, 1900, 1240);
    setSize (1200, 780);

    showPage (processor.lastEditorPage);
    startTimerHz (30);
}

LumenEditor::~LumenEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

ParamSection& LumenEditor::addSection (juce::Component& page, std::unique_ptr<ParamSection> section)
{
    page.addAndMakeVisible (*section);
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

void LumenEditor::loadSample (int osc, const juce::File& file)
{
    juce::String error;
    if (! processor.loadResynthFile (osc, file, error))
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't load sample", error);
        return;
    }

    // Switch the oscillator to Resynth and make sure it is on.
    auto set = [this] (const juce::String& id, float value)
    {
        auto* p = processor.apvts.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    };
    set (param::osc (osc, "mode"), (float) spectral::Mode::Resynth);
    set (param::osc (osc, "on"), 1.0f);
    set (param::osc (osc, "pos"), 0.0f);   // play from the start of the new sample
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

void LumenEditor::showPage (int page)
{
    page = juce::jlimit (0, numPages - 1, page);
    currentPage = page;
    processor.lastEditorPage = page;

    tabs[(size_t) page].setToggleState (true, juce::dontSendNotification);
    easyPage->setVisible (page == easy);
    mainPage.setVisible (page == main);
    fxPage.setVisible (page == effects);
    matrixView->setVisible (page == matrixPage);
    for (auto& c : macroChips)
        c->setVisible (page == main);
}

void LumenEditor::timerCallback()
{
    presetBar.refresh();

    switch (currentPage)
    {
        case main:
            updateEnabledStates();
            for (auto& sec : sections)
                sec->refreshModulation();
            hero->refresh();
            for (auto& d : envDisplays) d->refresh();
            for (auto& d : lfoDisplays) d->refresh();
            break;
        case easy:       easyPage->refresh(); break;
        case matrixPage: matrixView->refresh(); break;
        default:         break;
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
        const bool resynth   = mode == (int) spectral::Mode::Resynth;
        const bool spectralOn = ! wavetable || s.getRawParameterValue (param::osc (i, "spectral"))->load() > 0.5f;

        oscRow[(size_t) i]->setParamEnabled (param::osc (i, "table"), wavetable);
        oscRow[(size_t) i]->setParamEnabled (param::osc (i, "pos"), ! additive);
        spectralStrips[(size_t) i]->setParamEnabled (param::osc (i, "speed"), resynth);
        spectralStrips[(size_t) i]->setParamEnabled (param::osc (i, "playback"), resynth);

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
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("v" JucePlugin_VersionString, header.withTrimmedLeft (90), juce::Justification::centredLeft);
}

void LumenEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    auto header = area.removeFromTop (34);

    header.removeFromLeft (140);   // logo + version
    presetBar.setBounds (header.removeFromLeft (330).reduced (0, 3));
    header.removeFromLeft (16);

    auto tabArea = header.removeFromLeft (4 * 92 + 3 * 6);
    for (auto& tab : tabs)
    {
        tab.setBounds (tabArea.removeFromLeft (92).reduced (0, 3));
        tabArea.removeFromLeft (6);
    }

    // Macro chips, right-aligned
    auto chipArea = header.reduced (0, 7);
    for (int i = (int) macroChips.size() - 1; i >= 0; --i)
    {
        macroChips[(size_t) i]->setBounds (chipArea.removeFromRight (28));
        chipArea.removeFromRight (3);
    }
    area.removeFromTop (6);

    keyboard.setBounds (area.removeFromBottom (juce::jmax (56, getHeight() / 12)));
    area.removeFromBottom (8);

    easyPage->setBounds (area);
    mainPage.setBounds (area);
    fxPage.setBounds (area);
    matrixView->setBounds (area);

    layoutMainPage();
    layoutFxPage();
}

namespace
{
    void layoutRow (juce::Rectangle<int> row, const std::vector<ParamSection*>& items, const std::vector<int>& weights, int gap)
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
    }
}

void LumenEditor::layoutMainPage()
{
    auto page = mainPage.getLocalBounds();
    const int gap = 8;
    const int total = page.getHeight() - 2 * gap;
    auto top    = page.removeFromTop (total * 52 / 100); page.removeFromTop (gap);
    auto middle = page.removeFromTop (total * 21 / 100); page.removeFromTop (gap);
    auto bottom = page;

    // Top: oscillator strips (left) + hero and spectral strip (right)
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

    layoutRow (middle, filterRow, { 8, 8, 5 }, gap);
    layoutRow (bottom, modRow,    { 4, 4, 4, 3, 3 }, gap);
}

void LumenEditor::layoutFxPage()
{
    // 4 rows x 2: signal order left to right, top to bottom; arpeggiator last.
    auto page = fxPage.getLocalBounds();
    const int gap = 8;
    const int rowH = (page.getHeight() - 3 * gap) / 4;
    for (int row = 0; row < 4; ++row)
    {
        auto r = page.removeFromTop (rowH);
        page.removeFromTop (gap);
        layoutRow (r, { fxSections[(size_t) (row * 2)], fxSections[(size_t) (row * 2 + 1)] }, { 1, 1 }, gap);
    }
}
