#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Displays.h"
#include "ModKnob.h"

namespace lumen
{
    // "Easy" page: the hero display plus the 8 macro knobs. Macro names are
    // editable (double-click) and saved with the project / preset.
    class EasyPage final : public juce::Component
    {
    public:
        EasyPage (juce::AudioProcessorValueTreeState& state, const WavetableBank& bank,
                  ModMatrix& matrix, const ModDisplay& display);
        ~EasyPage() override;

        void refresh();
        HeroDisplay& getHero() noexcept { return hero; }
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Macro
        {
            std::unique_ptr<ModKnob> knob;
            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
            juce::Label name;
            juce::String shownName;
        };

        juce::AudioProcessorValueTreeState& state;
        HeroDisplay hero;
        std::vector<std::unique_ptr<Macro>> macros;
    };
}
