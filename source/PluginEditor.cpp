#include "PluginEditor.h"
#include "dsp/ImpulseResponses.h"

using namespace lumen;

namespace
{
    constexpr int margin = 10, gap = 8;
    constexpr int headerH = 36, keyboardH = 72, railW = 92;
}

LumenEditor::LumenEditor (LumenProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      matrix (p.apvts),
      ctx { p.apvts, matrix, p.getModDisplay() },
      presetBar (p.getPresets()),
      masterKnob (-1, theme::global, matrix, p.getModDisplay()),
      masterAttachment (p.apvts, param::masterGain, masterKnob),
      rail (ctx),
      routing (ctx),
      modPanel (ctx),
      voicePanel (ctx),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    auto& s = processor.apvts;

    addAndMakeVisible (content);
    content.onPaint = [this] (juce::Graphics& g) { paintContent (g); };

    // ---- Header -----------------------------------------------------------------
    content.addAndMakeVisible (presetBar);

    const char* tabNames[] = { "EASY", "SYNTH", "FX", "PATCH" };
    const char* tabIds[]   = { "easyTab", "mainTab", "fxTab", "matrixTab" };
    for (int i = 0; i < numPages; ++i)
    {
        auto& tab = tabs[(size_t) i];
        tab.setButtonText (tabNames[i]);
        tab.setComponentID (tabIds[i]);
        tab.setClickingTogglesState (true);
        tab.setRadioGroupId (1);
        tab.setColour (juce::TextButton::textColourOnId, theme::oscA);
        tab.onClick = [this, i] { showPage (i); };
        content.addAndMakeVisible (tab);
    }

    masterKnob.setTitle ("Master");
    masterKnob.setTooltip ("Master volume (double-click to reset)");
    masterKnob.setDoubleClickReturnValue (true, -6.0);
    content.addAndMakeVisible (masterKnob);
    content.addAndMakeVisible (meter);

    // ---- Synth page ---------------------------------------------------------------
    content.addChildComponent (rail);
    content.addChildComponent (mainPage);
    content.addChildComponent (fxPage);

    for (int i = 0; i < param::numOscs; ++i)
    {
        oscPanels.push_back (std::make_unique<OscPanel> (ctx, processor.getWavetables(), i));
        mainPage.addAndMakeVisible (*oscPanels.back());
    }
    for (int i = 0; i < param::numFilters; ++i)
    {
        filterPanels.push_back (std::make_unique<FilterPanel> (ctx, i));
        mainPage.addAndMakeVisible (*filterPanels.back());
    }
    mainPage.addAndMakeVisible (routing);
    mainPage.addAndMakeVisible (modPanel);
    mainPage.addAndMakeVisible (voicePanel);
    modPanel.select (processor.lastModTab);

    // ---- FX page ------------------------------------------------------------------
    fxCards = makeFxCards (ctx, { [this] { chooseImpulseResponse(); }, [this] { processor.clearLoop(); } });
    for (auto& card : fxCards)
        fxPage.addAndMakeVisible (*card);

    // ---- Easy + Matrix pages --------------------------------------------------------
    easyPage = std::make_unique<EasyPage> (s, processor.getWavetables(), matrix, ctx.display);
    content.addChildComponent (*easyPage);
    patchBay = std::make_unique<PatchBay> (s, matrix);
    content.addChildComponent (*patchBay);

    // ---- Resynthesis sample loading (every oscillator display) ----------------------
    std::vector<HeroDisplay*> displays { &easyPage->getHero() };
    for (auto& o : oscPanels)
        displays.push_back (&o->getDisplay());
    for (auto* h : displays)
    {
        h->getResynth = [this] (int osc) { return processor.getResynth (osc); };
        h->onLoadFile = [this] (int osc, const juce::File& file) { loadSample (osc, file); };
    }

    // ---- Wheels + keyboard ----------------------------------------------------------
    bendWheel.setTooltip ("Pitch bend (range: Bend in the Voice panel)");
    modWheel.setTooltip ("Mod wheel: drag the MW chip in the Voice panel onto a knob to use it");
    bendWheel.onChange = [this] (float v) { processor.uiPitchBend.store (juce::roundToInt (v * 16383.0f)); };
    modWheel.onChange  = [this] (float v) { processor.uiModWheel.store (juce::roundToInt (v * 127.0f)); };
    content.addAndMakeVisible (bendWheel);
    content.addAndMakeVisible (modWheel);

    keyboard.setAvailableRange (24, 108);   // C1..C8
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::oscA.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::oscA.withAlpha (0.25f));
    content.addAndMakeVisible (keyboard);

    layoutContent();

    // ---- Window ---------------------------------------------------------------------
    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio ((double) designWidth / (double) designHeight);
        c->setSizeLimits (960, 960 * designHeight / designWidth, 2240, 2240 * designHeight / designWidth);
    }
    const int w = processor.lastEditorWidth >= 960 ? juce::jmin (processor.lastEditorWidth, 2240) : designWidth;
    setSize (w, w * designHeight / designWidth);

    showPage (processor.lastEditorPage);
    startTimerHz (30);
}

LumenEditor::~LumenEditor()
{
    stopTimer();
    processor.lastModTab = modPanel.getSelected();
    setLookAndFeel (nullptr);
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

void LumenEditor::chooseImpulseResponse()
{
    irChooser = std::make_unique<juce::FileChooser> ("Load an impulse response",
                                                     juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                     "*.wav;*.aif;*.aiff;*.flac;*.ogg");
    juce::Component::SafePointer<LumenEditor> safe (this);
    irChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                            [safe] (const juce::FileChooser& fc)
                            {
                                if (safe == nullptr || ! fc.getResult().existsAsFile())
                                    return;
                                juce::String error;
                                if (! safe->processor.loadConvolutionFile (fc.getResult(), error))
                                {
                                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't load impulse response", error);
                                    return;
                                }
                                // Switch the card to the file that was just loaded.
                                for (const auto& [id, value] : { std::pair<juce::String, float> { param::fx ("Conv", "space"), (float) ir::User },
                                                                 { param::fx ("Conv", "on"), 1.0f } })
                                {
                                    auto* p = safe->processor.apvts.getParameter (id);
                                    p->beginChangeGesture();
                                    p->setValueNotifyingHost (p->convertTo0to1 (value));
                                    p->endChangeGesture();
                                }
                            });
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
    patchBay->setVisible (page == matrixPage);
    rail.setVisible (page != easy);
}

void LumenEditor::timerCallback()
{
    presetBar.refresh();
    meter.push (processor.meterPeakL.exchange (0.0f), processor.meterPeakR.exchange (0.0f));

    if (const int v = processor.activeVoices.load(); v != shownVoices)
    {
        shownVoices = v;
        content.repaint (meter.getX() - 90, margin, 84, headerH);
    }
    if (! modWheel.isBeingDragged())
        modWheel.setValue (processor.getModDisplay().modWheel.load());

    if (currentPage != easy)
        rail.refresh();

    switch (currentPage)
    {
        case main:
            for (auto& o : oscPanels)    o->refresh();
            for (auto& f : filterPanels) f->refresh();
            modPanel.refresh();
            voicePanel.refresh();
            break;
        case effects:    for (auto& card : fxCards) card->refresh (1.0f / 30.0f); break;   // timer runs at 30 Hz
        case easy:       easyPage->refresh(); break;
        case matrixPage: patchBay->refresh(); break;
        default:         break;
    }
}

void LumenEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
}

void LumenEditor::paintContent (juce::Graphics& g)
{
    auto header = juce::Rectangle<int> (margin, margin, designWidth - 2 * margin, headerH);

    g.setColour (theme::oscA);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("LUMEN", header.withTrimmedLeft (4), juce::Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (juce::FontOptions (10.5f));
    g.drawText ("v" JucePlugin_VersionString, header.withTrimmedLeft (86).translated (0, 4), juce::Justification::centredLeft);

    // Voices read-out, left of the meter
    auto voices = juce::Rectangle<int> (meter.getX() - 90, margin, 80, headerH);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (theme::textDim);
    g.drawText ("VOICES", voices.removeFromLeft (46), juce::Justification::centredRight);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.setColour (shownVoices > 0 ? theme::text : theme::textDim);
    g.drawText (juce::String (juce::jmax (0, shownVoices)), voices.withTrimmedLeft (6), juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (theme::textDim);
    g.drawText ("MASTER", juce::Rectangle<int> (masterKnob.getX() - 52, margin, 48, headerH), juce::Justification::centredRight);
}

void LumenEditor::resized()
{
    const float scale = (float) getWidth() / (float) designWidth;
    content.setTransform (juce::AffineTransform::scale (scale));
    content.setBounds (0, 0, designWidth, designHeight);
    if (isShowing())
        processor.lastEditorWidth = getWidth();
}

void LumenEditor::layoutContent()
{
    auto area = juce::Rectangle<int> (designWidth, designHeight).reduced (margin);

    // ---- Header: logo | presets | tabs ............ voices | meter | master
    auto header = area.removeFromTop (headerH);
    header.removeFromLeft (132);
    presetBar.setBounds (header.removeFromLeft (340).reduced (0, 4));
    header.removeFromLeft (16);
    for (int page : { (int) main, (int) effects, (int) matrixPage, (int) easy })
    {
        tabs[(size_t) page].setBounds (header.removeFromLeft (82).reduced (0, 4));
        header.removeFromLeft (6);
    }
    masterKnob.setBounds (header.removeFromRight (headerH).reduced (1));
    header.removeFromRight (56);
    meter.setBounds (header.removeFromRight (150).withSizeKeepingCentre (150, 14));
    area.removeFromTop (gap);

    // ---- Wheels + keyboard
    auto strip = area.removeFromBottom (keyboardH);
    bendWheel.setBounds (strip.removeFromLeft (26));
    strip.removeFromLeft (4);
    modWheel.setBounds (strip.removeFromLeft (26));
    strip.removeFromLeft (gap);
    keyboard.setBounds (strip);
    keyboard.setKeyWidth ((float) strip.getWidth() / 50.0f);   // 50 white keys, C1..C8
    area.removeFromBottom (gap);

    // ---- Pages
    easyPage->setBounds (area);
    rail.setBounds (area.removeFromLeft (railW));
    area.removeFromLeft (gap);
    mainPage.setBounds (area);
    fxPage.setBounds (area);
    patchBay->setBounds (area);

    // Synth page: oscillators | filters on top, modulators | voice below
    auto page = mainPage.getLocalBounds();
    auto top = page.removeFromTop (OscPanel::height);
    for (auto& o : oscPanels)
    {
        o->setBounds (top.removeFromLeft (OscPanel::width));
        top.removeFromLeft (gap);
    }
    for (auto& f : filterPanels)
    {
        f->setBounds (top.removeFromTop (FilterPanel::height));
        top.removeFromTop (gap);
    }
    routing.setBounds (top);

    page.removeFromTop (gap);
    modPanel.setBounds (page.removeFromLeft (ModPanel::width));
    page.removeFromLeft (gap);
    voicePanel.setBounds (page);

    // FX page: 2 rows x 5 cards: effects in signal order, then looper and arpeggiator
    auto fxArea = fxPage.getLocalBounds();
    constexpr int fxCols = 5, fxRows = 2;
    const int cardW = (fxArea.getWidth() - (fxCols - 1) * gap) / fxCols;
    const int cardH = (fxArea.getHeight() - (fxRows - 1) * gap) / fxRows;
    for (int i = 0; i < (int) fxCards.size(); ++i)
        fxCards[(size_t) i]->setBounds (fxArea.getX() + (i % fxCols) * (cardW + gap),
                                        fxArea.getY() + (i / fxCols) * (cardH + gap), cardW, cardH);
}
