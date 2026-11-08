#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PresetManager.h"

namespace lumen
{
    // Header preset browser: < [ name ] > Save. Click the name for a menu of
    // all presets grouped by category.
    class PresetBar final : public juce::Component
    {
    public:
        explicit PresetBar (PresetManager& manager);

        void refresh();
        void resized() override;
        void paint (juce::Graphics&) override;

    private:
        void showMenu();
        void showSaveDialog();

        PresetManager& manager;
        juce::TextButton prev { "<" }, next { ">" }, name, save { "Save" };
        juce::String shownName;
    };
}
