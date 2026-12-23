#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "../DSP/NoteTuning.h"

/** Opens the tuning menu: built-in scales, Scala files and MTS-ESP */
class TuningButton : public juce::TextButton
{
public:
    explicit TuningButton(NoteTuning& tuningToUse, const juce::String& text = "TUNE") : juce::TextButton(text), tuning(tuningToUse)
    {
        setTooltip("Tuning: built-in scales, Scala files or MTS-ESP");
        onClick = [this] { showMenu(); };
    }

    std::function<void()> onTuningChanged;

    void addTo(juce::PopupMenu& menu)
    {
        const auto current = tuning.getName();
        const auto set = [safe = juce::Component::SafePointer<TuningButton>(this)](std::function<void(NoteTuning&)> change)
        {
            return [safe, change] { if (safe != nullptr) { change(safe->tuning); safe->changed(); } };
        };
        menu.addSectionHeader("Tuning: " + current + (tuning.hasKeyboardMap() ? " with keyboard map" : ""));
        menu.addItem("Standard", true, current == "Standard" && !tuning.hasKeyboardMap(), set([](NoteTuning& t) { t.setStandard(); }));
        for (const auto& scale : NoteTuning::getBuiltIns())
            menu.addItem(scale.name, true, current == scale.name,
                         set([&scale](NoteTuning& t) { t.setStandard(); t.setScale(NoteTuning::toScale(scale), scale.name); }));
        juce::PopupMenu equal;
        for (const int notes : { 5, 7, 17, 19, 22, 24, 31, 53 })
        {
            const auto label = juce::String(notes) + " equal steps";
            equal.addItem(label, true, current == label, set([notes, label](NoteTuning& t) { t.setStandard(); t.setScale(NoteTuning::getEqualScale(notes), label); }));
        }
        menu.addSubMenu("Equal divisions", equal);
        menu.addSeparator();
        menu.addItem("Load Scala scale (.scl)...", [safe = juce::Component::SafePointer<TuningButton>(this)] { if (safe != nullptr) safe->load(true); });
        menu.addItem("Load keyboard map (.kbm)...", [safe = juce::Component::SafePointer<TuningButton>(this)] { if (safe != nullptr) safe->load(false); });
        menu.addSeparator();
        menu.addItem(tuning.isMtsConnected() ? "Follow MTS-ESP (connected)" : "Follow MTS-ESP when available", true, tuning.followsMts(),
                     set([](NoteTuning& t) { t.setFollowsMts(!t.followsMts()); }));
    }

private:
    void showMenu()
    {
        juce::PopupMenu menu;
        addTo(menu);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this));
    }

    void load(bool isScale)
    {
        chooser = std::make_unique<juce::FileChooser>(isScale ? "Load a Scala scale" : "Load a Scala keyboard map", juce::File(), isScale ? "*.scl" : "*.kbm");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [safe = juce::Component::SafePointer<TuningButton>(this), isScale](const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (safe == nullptr || !file.existsAsFile())
                return;
            const auto text = file.getSize() < 1024 * 1024 ? file.loadFileAsString() : juce::String();
            const auto error = isScale ? safe->tuning.setScale(text, file.getFileNameWithoutExtension()) : safe->tuning.setKeyboardMap(text);
            if (error.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not load " + file.getFileName(), error);
            else
                safe->changed();
        });
    }

    void changed()
    {
        setToggleState(tuning.getName() != "Standard" || tuning.hasKeyboardMap(), juce::dontSendNotification);
        if (onTuningChanged) onTuningChanged();
    }

    NoteTuning& tuning;
    std::unique_ptr<juce::FileChooser> chooser;
};
