#pragma once

#include "UI/PresetBox.h"

/** Checks the preset browser: categories, search, favourites, the last used, stepping and loading. check(bool, const char*) */
template <typename Check>
void testPresetBox(Check&& check)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("presetBox", "");
    {
        juce::Component window;
        window.setSize(600, 400);
        PresetBox box("test"), second("test");
        box.favouritesFile = second.favouritesFile = folder.getChildFile("test favourites.txt");
        box.setBounds(200, 10, 160, 24);
        window.addAndMakeVisible(box);
        box.addSectionHeading("Bass");
        box.addItem("Deep One", 1);
        box.addItem("Warm Sub", 2);
        box.addSectionHeading("Pads");
        box.addItem("Warm Air", 3);
        box.addSectionHeading("User");
        box.addItem("Mine", 4);
        box.isOwn = [](int id) { return id == 4; };
        box.describe = [](int id) { return id == 1 ? juce::String("Rumbles") : juce::String(); };
        box.setSelectedId(1, juce::dontSendNotification);
        int loaded = 0;
        box.onChange = [&] { ++loaded; };

        check(PresetBox::followMoved({ "Old/Warm Sub", "Pads/Warm Air", "Gone/Nothing" }, box.getEntries()) == juce::StringArray({ "Bass/Warm Sub", "Pads/Warm Air", "Gone/Nothing" }),
              "presets that changed category keep their star");

        juce::Component* browser = nullptr;
        juce::TextEditor* search = nullptr;
        juce::ListBox *list = nullptr, *sections = nullptr;
        juce::TextButton* random = nullptr;
        const auto open = [&]
        {
            box.showPopup();
            browser = window.findChildWithID("presetBrowser");
            search = browser == nullptr ? nullptr : dynamic_cast<juce::TextEditor*>(browser->findChildWithID("presetSearch"));
            list = browser == nullptr ? nullptr : dynamic_cast<juce::ListBox*>(browser->findChildWithID("presetList"));
            sections = browser == nullptr ? nullptr : dynamic_cast<juce::ListBox*>(browser->findChildWithID("presetSections"));
            random = browser == nullptr ? nullptr : dynamic_cast<juce::TextButton*>(browser->findChildWithID("presetRandom"));
            return search != nullptr && list != nullptr && sections != nullptr && random != nullptr;
        };
        const bool opened = open();
        check(opened, "preset browser opens in the window");
        if (! opened)
            return;
        const auto rows = [&] { return list->getListBoxModel()->getNumRows(); };
        const auto name = [&](int row) { return list->getListBoxModel()->getNameForRow(row); };
        const auto type = [&](const char* text) { search->setText(text); search->onTextChange(); };
        const auto choose = [&](const char* section)
        {
            for (int i = 0; i < sections->getListBoxModel()->getNumRows(); ++i)
                if (sections->getListBoxModel()->getNameForRow(i) == section)
                {
                    sections->selectRow(i);
                    return true;
                }
            return false;
        };
        check(rows() == 4 && list->getSelectedRow() == 0 && loaded == 0, "preset browser shows all and marks the current one without loading it");
        check(window.getLocalBounds().contains(browser->getBounds()) && list->getHeight() > 60 && ! sections->getBounds().intersects(list->getBounds()), "preset browser fits the window");
        type("WARM");
        check(rows() == 2 && loaded == 0, "preset search finds names");
        type("warm pads");
        check(rows() == 1 && name(0) == "Warm Air", "preset search takes categories and several words");
        type("rumble");
        check(rows() == 1 && name(0) == "Deep One", "preset search reads the descriptions");
        type("warm air");
        list->selectRow(0);
        check(box.getSelectedId() == 3 && loaded == 1 && box.isBrowserOpen(), "choosing loads the preset and the browser stays open");
        type("xyz");
        check(rows() == 0 && box.getSelectedId() == 3, "preset search without a match changes nothing");
        type("");
        check(choose("Bass") && rows() == 2 && name(1) == "Warm Sub" && loaded == 1, "a category shows its presets only");
        box.step(1);
        check(box.getSelectedId() == 1, "the arrows stay in the category");
        box.step(-1);
        check(box.getSelectedId() == 2, "and go round at its ends");
        random->onClick();
        check(box.getSelectedId() == 1, "a random preset is another one of those shown");
        check(choose("Your presets") && rows() == 1 && name(0) == "Mine", "your own presets are together");
        check(choose("Last used") && rows() == 3 && name(0) == "Deep One" && name(1) == "Warm Sub" && name(2) == "Warm Air", "the last used presets come first, each once");

        box.setFavourite("Bass/Warm Sub", true);
        second.setFavourite("Pads/Warm Air", true);
        second.setFavourite("Pads/Warm Air", true);
        check(box.loadFavourites().size() == 2, "favourites are shared by all windows");
        second.setFavourite("Pads/Warm Air", false);
        open(); // afresh, with the new favourites
        check(choose("Favourites") && rows() == 1 && name(0) == "Warm Sub", "only the favourites are shown");
        folder.getChildFile("test favourites.txt").replaceWithText("/Warm Air");
        open();
        check(rows() == 1 && name(0) == "Warm Air", "favourites from before there were categories still count");
        box.setFavourite("Pads/Warm Air", false);
        check(box.loadFavourites().isEmpty(), "and can be taken back");
    }
    folder.deleteRecursively();
}
