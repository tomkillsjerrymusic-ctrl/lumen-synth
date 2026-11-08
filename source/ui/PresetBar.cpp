#include "PresetBar.h"
#include "Theme.h"

namespace lumen
{
    PresetBar::PresetBar (PresetManager& m) : manager (m)
    {
        prev.setTooltip ("Previous preset");
        next.setTooltip ("Next preset");
        name.setTooltip ("Browse presets");
        save.setTooltip ("Save the current sound as a user preset");

        prev.onClick = [this] { manager.step (-1); refresh(); };
        next.onClick = [this] { manager.step (1);  refresh(); };
        name.onClick = [this] { showMenu(); };
        save.onClick = [this] { showSaveDialog(); };

        for (auto* b : { &prev, &next, &name, &save })
            addAndMakeVisible (*b);
        refresh();
    }

    void PresetBar::refresh()
    {
        const auto category = manager.getCurrentCategory();
        const auto text = manager.getCurrentName() + (category.isNotEmpty() ? "   (" + category + ")" : "");
        if (text != shownName)
        {
            shownName = text;
            name.setButtonText (text);
        }
    }

    void PresetBar::showMenu()
    {
        const auto all = manager.getAll();
        const auto current = manager.getCurrentName();

        juce::PopupMenu menu;
        juce::StringArray categories;
        for (const auto& e : all)
            categories.addIfNotAlreadyThere (e.category);

        for (const auto& cat : categories)
        {
            juce::PopupMenu sub;
            for (int i = 0; i < all.size(); ++i)
                if (all[i].category == cat)
                    sub.addItem (i + 1, all[i].name, true, all[i].name == current);
            menu.addSubMenu (cat, sub);
        }
        if (! categories.contains ("User"))
            menu.addItem (-1, "(no user presets yet: click Save)", false);

        menu.addSeparator();
        menu.addItem (10001, "Save as...");
        menu.addItem (10002, "Open user preset folder");

        juce::Component::SafePointer<PresetBar> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&name), [safe, all] (int result)
        {
            if (safe == nullptr || result == 0)
                return;
            if (result == 10001)
                safe->showSaveDialog();
            else if (result == 10002)
            {
                auto folder = PresetManager::userFolder();
                folder.createDirectory();
                folder.startAsProcess();
            }
            else if (juce::isPositiveAndBelow (result - 1, all.size()))
            {
                safe->manager.load (all[result - 1]);
                safe->refresh();
            }
        });
    }

    void PresetBar::showSaveDialog()
    {
        auto* window = new juce::AlertWindow ("Save preset", "Name for the new user preset:", juce::MessageBoxIconType::NoIcon);
        window->addTextEditor ("name", manager.getCurrentCategory() == "User" ? manager.getCurrentName() : juce::String());
        window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        juce::Component::SafePointer<PresetBar> safe (this);
        window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result)
        {
            if (safe != nullptr && result == 1)
            {
                safe->manager.saveUser (window->getTextEditorContents ("name"));
                safe->refresh();
            }
        }), true);
    }

    void PresetBar::paint (juce::Graphics& g)
    {
        g.setColour (theme::background.brighter (0.03f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    }

    void PresetBar::resized()
    {
        auto r = getLocalBounds();
        prev.setBounds (r.removeFromLeft (28));
        r.removeFromLeft (4);
        save.setBounds (r.removeFromRight (52));
        r.removeFromRight (4);
        next.setBounds (r.removeFromRight (28));
        r.removeFromRight (4);
        name.setBounds (r);
    }
}
