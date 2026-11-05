#include "PluginEditor.h"

namespace
{
    // Theme colours (see research/03-synth-design.md): A cyan, B amber, C magenta.
    const juce::Colour background { 0xff12141a };
    const juce::Colour panel      { 0xff1b1e27 };
    const juce::Colour textColour { 0xffe6e8ee };
    const juce::Colour accentCyan { 0xff35d0e0 };
}

LumenEditor::LumenEditor (LumenProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    lnf.setColour (juce::Slider::rotarySliderFillColourId, accentCyan);
    lnf.setColour (juce::Slider::rotarySliderOutlineColourId, panel.brighter (0.15f));
    lnf.setColour (juce::Slider::thumbColourId, textColour);
    lnf.setColour (juce::Slider::textBoxTextColourId, textColour);
    lnf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    lnf.setColour (juce::Label::textColourId, textColour);
    setLookAndFeel (&lnf);

    addKnob (lumen::param::cutoff,     "Cutoff");
    addKnob (lumen::param::attack,     "Attack");
    addKnob (lumen::param::decay,      "Decay");
    addKnob (lumen::param::sustain,    "Sustain");
    addKnob (lumen::param::release,    "Release");
    addKnob (lumen::param::masterGain, "Master");

    addAndMakeVisible (keyboard);

    setResizable (true, true);
    setResizeLimits (640, 360, 1600, 900);
    setSize (800, 450);
}

LumenEditor::~LumenEditor()
{
    setLookAndFeel (nullptr);
}

void LumenEditor::addKnob (const char* paramId, const juce::String& name)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramId, k->slider);

    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    knobs.push_back (std::move (k));
}

void LumenEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    auto area = getLocalBounds().reduced (12);
    auto header = area.removeFromTop (36);

    g.setColour (accentCyan);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("LUMEN", header, juce::Justification::centredLeft);

    g.setColour (textColour.withAlpha (0.5f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("v" JucePlugin_VersionString "  |  M0 skeleton", header, juce::Justification::centredRight);

    // Panel behind the knobs
    auto knobPanel = getLocalBounds().reduced (12).withTrimmedTop (44).withTrimmedBottom (getHeight() / 4 + 8);
    g.setColour (panel);
    g.fillRoundedRectangle (knobPanel.toFloat(), 8.0f);
}

void LumenEditor::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (44);

    keyboard.setBounds (area.removeFromBottom (getHeight() / 4));
    area.removeFromBottom (8);

    auto knobArea = area.reduced (16);
    const int w = knobArea.getWidth() / (int) knobs.size();

    for (auto& k : knobs)
    {
        auto cell = knobArea.removeFromLeft (w).reduced (6);
        k->label.setBounds (cell.removeFromTop (20));
        k->slider.setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), cell.getHeight()), cell.getHeight()));
    }
}
