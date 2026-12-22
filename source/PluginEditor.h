#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/Theme.h"
#include "ui/ModMatrix.h"
#include "ui/ParamSection.h"
#include "ui/Displays.h"
#include "ui/DragChip.h"
#include "ui/PatchBay.h"
#include "ui/PresetBar.h"
#include "ui/EasyPage.h"
#include "ui/Widgets.h"
#include "ui/Panels.h"
#include "ui/FxPanels.h"

// Editor. Everything is laid out once at a fixed design size (1280 x 820) and
// the whole page is scaled to the window, so every size looks the same.
//
//   header:  logo, preset bar, page tabs, voices, output meter, master
//   left:    macro rail (all pages except Easy)
//   Synth:   3 oscillator panels, 2 filters + routing, modulators, voice
//   FX:      effects rack + arpeggiator
//   Patch:   the modulation matrix as a patch bay (16 cables)
//   Easy:    big display + 8 macros
//   bottom:  pitch / mod wheels and keyboard
class LumenEditor final : public juce::AudioProcessorEditor,
                          public juce::DragAndDropContainer,
                          private juce::Timer
{
public:
    static constexpr int designWidth = 1280, designHeight = 820;

    explicit LumenEditor (LumenProcessor&);
    ~LumenEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // Page indices are stored in projects (lastEditorPage) and used by the screenshot tool.
    enum Page { easy, main, effects, matrixPage, numPages };

    struct Content final : juce::Component
    {
        std::function<void (juce::Graphics&)> onPaint;
        void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
    };

    void timerCallback() override;
    void showPage (int page);
    void loadSample (int osc, const juce::File& file);
    void chooseImpulseResponse();
    void paintContent (juce::Graphics&);
    void layoutContent();

    LumenProcessor& processor;
    lumen::theme::LookAndFeel lnf;
    lumen::ModMatrix matrix;
    lumen::UiContext ctx;
    juce::TooltipWindow tooltips { this, 700 };

    Content content;

    // Header
    lumen::PresetBar presetBar;
    std::array<juce::TextButton, numPages> tabs;
    lumen::Meter meter;
    lumen::ModKnob masterKnob;
    juce::AudioProcessorValueTreeState::SliderAttachment masterAttachment;
    int shownVoices = -1;

    // Pages
    lumen::MacroRail rail;
    juce::Component mainPage, fxPage;
    std::vector<std::unique_ptr<lumen::OscPanel>> oscPanels;
    std::vector<std::unique_ptr<lumen::FilterPanel>> filterPanels;
    lumen::RoutingPanel routing;
    lumen::ModPanel modPanel;
    lumen::VoicePanel voicePanel;
    std::vector<std::unique_ptr<lumen::FxCard>> fxCards;
    std::unique_ptr<lumen::PatchBay> patchBay;
    std::unique_ptr<juce::FileChooser> irChooser;
    std::unique_ptr<lumen::EasyPage> easyPage;

    // Performance strip
    lumen::Wheel bendWheel { true, lumen::theme::oscA }, modWheel { false, lumen::theme::forSource (lumen::param::srcModWheel) };
    juce::MidiKeyboardComponent keyboard;
    int currentPage = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumenEditor)
};
