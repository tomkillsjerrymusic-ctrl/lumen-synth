#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class LumenProcessor;

namespace lumen
{
    // Factory presets (defined in code, FactoryPresets.cpp) and user presets
    // (full plug-in state as XML in %APPDATA%/Lumen/Presets).
    class PresetManager
    {
    public:
        struct Entry
        {
            juce::String name, category;
            int factoryIndex = -1;   // >= 0 for factory presets
            juce::File file;         // user presets
        };

        explicit PresetManager (LumenProcessor& processor);

        static juce::File userFolder();

        int getNumFactoryPresets() const;
        juce::String getFactoryName (int index) const;

        juce::Array<Entry> getAll() const;   // factory first, then user presets
        void load (const Entry&);
        void loadFactory (int index);
        bool saveUser (const juce::String& name);
        void step (int delta);               // previous / next

        juce::String getCurrentName() const;
        juce::String getCurrentCategory() const;

    private:
        LumenProcessor& processor;
    };

    // ---- Factory preset data --------------------------------------------------
    struct FactoryPreset
    {
        juce::String name, category;
        std::vector<std::pair<juce::String, float>> values;   // parameter id -> real value
        std::array<juce::String, 8> macroNames;
    };
    const std::vector<FactoryPreset>& factoryPresets();
}
