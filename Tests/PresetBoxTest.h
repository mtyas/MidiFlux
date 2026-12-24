#pragma once

#include "UI/PresetBox.h"

/** Checks the preset list: search, favourites and loading. check(bool, const char*) */
template <typename Check>
void testPresetBox(Check&& check)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("presetBox", "");
    {
        juce::Component window;
        window.setSize(600, 400);
        PresetBox box("test"), second("test");
        box.favouritesFile = second.favouritesFile = folder.getChildFile("favourites.txt");
        box.setBounds(200, 10, 160, 24);
        window.addAndMakeVisible(box);
        box.addSectionHeading("Bass");
        box.addItem("Deep One", 1);
        box.addItem("Warm Sub", 2);
        box.addSectionHeading("Pads");
        box.addItem("Warm Air", 3);
        box.setSelectedId(1, juce::dontSendNotification);
        int loaded = 0;
        box.onChange = [&] { ++loaded; };

        box.showPopup();
        auto* browser = window.findChildWithID("presetBrowser");
        juce::TextEditor* search = nullptr;
        juce::ListBox* list = nullptr;
        juce::TextButton* starred = nullptr;
        if (browser != nullptr)
            for (auto* c : browser->getChildren())
            {
                if (auto* t = dynamic_cast<juce::TextEditor*>(c)) search = t;
                if (auto* l = dynamic_cast<juce::ListBox*>(c)) list = l;
                if (auto* b = dynamic_cast<juce::TextButton*>(c)) starred = b;
            }
        check(search != nullptr && list != nullptr && starred != nullptr, "preset list opens in the window");
        if (search == nullptr || list == nullptr || starred == nullptr)
            return;
        auto* model = dynamic_cast<juce::ListBoxModel*>(browser);
        const auto rows = [&] { return model->getNumRows(); };
        check(rows() == 3 && list->getSelectedRow() == 0 && loaded == 0, "preset list shows all and marks the current one without loading it");
        check(window.getLocalBounds().contains(browser->getBounds()) && list->getHeight() > 60, "preset list fits the window");
        search->setText("WARM");
        search->onTextChange();
        check(rows() == 2 && loaded == 0, "preset search finds names");
        search->setText("warm pads");
        search->onTextChange();
        check(rows() == 1 && model->getNameForRow(0) == "Warm Air", "preset search takes categories and several words");
        list->selectRow(0);
        check(box.getSelectedId() == 3 && loaded == 1 && box.isBrowserOpen(), "choosing loads the preset and the list stays open");
        search->setText("xyz");
        search->onTextChange();
        check(rows() == 0 && box.getSelectedId() == 3, "preset search without a match changes nothing");
        search->setText("");
        search->onTextChange();
        box.setFavourite("Bass/Warm Sub", true);
        second.setFavourite("Pads/Warm Air", true);
        second.setFavourite("Pads/Warm Air", true);
        check(box.loadFavourites().size() == 2, "favourites are shared by all windows");
        second.setFavourite("Pads/Warm Air", false);
        box.showPopup(); // opens afresh, with the new favourites
        browser = window.findChildWithID("presetBrowser");
        for (auto* c : browser->getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*>(c))
                b->setToggleState(true, juce::dontSendNotification), b->onClick();
        model = dynamic_cast<juce::ListBoxModel*>(browser);
        check(rows() == 1 && model->getNameForRow(0) == "Warm Sub", "only the favourites are shown");
    }
    folder.deleteRecursively();
}
