#include "PresetManager.h"
#include "PluginProcessor.h"

namespace lumen
{
    PresetManager::PresetManager (LumenProcessor& p) : processor (p) {}

    juce::File PresetManager::userFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Lumen").getChildFile ("Presets");
    }

    int PresetManager::getNumFactoryPresets() const        { return (int) factoryPresets().size(); }
    juce::String PresetManager::getFactoryName (int i) const
    {
        const auto& f = factoryPresets();
        return juce::isPositiveAndBelow (i, (int) f.size()) ? f[(size_t) i].name : juce::String();
    }

    juce::Array<PresetManager::Entry> PresetManager::getAll() const
    {
        juce::Array<Entry> all;
        const auto& f = factoryPresets();
        for (int i = 0; i < (int) f.size(); ++i)
            all.add ({ f[(size_t) i].name, f[(size_t) i].category, i, {} });

        auto files = userFolder().findChildFiles (juce::File::findFiles, false, "*.lumenpreset");
        files.sort();
        for (const auto& file : files)
            all.add ({ file.getFileNameWithoutExtension(), "User", -1, file });
        return all;
    }

    void PresetManager::loadFactory (int index)
    {
        const auto& f = factoryPresets();
        if (! juce::isPositiveAndBelow (index, (int) f.size()))
            return;
        const auto& preset = f[(size_t) index];
        auto& state = processor.apvts;

        // Start from defaults so presets only list what they change.
        for (auto* p : processor.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                rp->setValueNotifyingHost (rp->getDefaultValue());

        for (const auto& [id, value] : preset.values)
        {
            auto* rp = state.getParameter (id);
            jassert (rp != nullptr);   // typo in a factory preset
            if (rp != nullptr)
                rp->setValueNotifyingHost (rp->convertTo0to1 (value));
        }

        for (int i = 0; i < (int) preset.macroNames.size(); ++i)
            state.state.setProperty (param::macroNameProperty (i),
                                     preset.macroNames[(size_t) i].isNotEmpty() ? preset.macroNames[(size_t) i] : "Macro " + juce::String (i + 1),
                                     nullptr);
        state.state.setProperty (param::presetNameProperty, preset.name, nullptr);
        state.state.setProperty (param::presetCategoryProperty, preset.category, nullptr);
        processor.clearResynth();
    }

    void PresetManager::load (const Entry& e)
    {
        if (e.factoryIndex >= 0)
        {
            loadFactory (e.factoryIndex);
            return;
        }
        if (auto xml = juce::parseXML (e.file))
        {
            processor.applyStateXml (*xml);
            processor.apvts.state.setProperty (param::presetNameProperty, e.name, nullptr);
            processor.apvts.state.setProperty (param::presetCategoryProperty, "User", nullptr);
        }
    }

    bool PresetManager::saveUser (const juce::String& rawName)
    {
        const auto name = juce::File::createLegalFileName (rawName.trim());
        if (name.isEmpty())
            return false;

        auto folder = userFolder();
        if (! folder.createDirectory())
            return false;

        processor.apvts.state.setProperty (param::presetNameProperty, name, nullptr);
        processor.apvts.state.setProperty (param::presetCategoryProperty, "User", nullptr);

        auto xml = processor.createStateXml();
        return xml != nullptr && xml->writeTo (folder.getChildFile (name + ".lumenpreset"));
    }

    void PresetManager::step (int delta)
    {
        const auto all = getAll();
        if (all.isEmpty())
            return;

        int current = -1;
        const auto name = getCurrentName();
        for (int i = 0; i < all.size(); ++i)
            if (all[i].name == name)
                current = i;

        const int next = ((current < 0 ? (delta > 0 ? -1 : 0) : current) + delta + all.size()) % all.size();
        load (all[next]);
    }

    juce::String PresetManager::getCurrentName() const
    {
        return processor.apvts.state.getProperty (param::presetNameProperty, "Init").toString();
    }

    juce::String PresetManager::getCurrentCategory() const
    {
        return processor.apvts.state.getProperty (param::presetCategoryProperty, "").toString();
    }
}
