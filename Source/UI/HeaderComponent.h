#pragma once

#include "UiTools.h"
#include "PresetBox.h"
#include "../Engine/PresetManager.h"
#include "../Engine/UndoHistoryManager.h"

namespace MidiFlux
{

/** Everything that concerns the whole plugin: undo, key, presets and the switches of the window */
class HeaderComponent : public juce::Component, private Moving
{
public:
    HeaderComponent(MidiChainProcessor& chain, UndoHistoryManager& history);

    void paint(juce::Graphics&) override;
    void resized() override;

    std::function<void()> onUndo, onRedo, onPanic, onChanged;
    std::function<void(juce::Component&)> onAddModule;

    juce::TextButton timeline { "Timeline" }, keyboard { "Keys" };

private:
    /** Boxes and buttons with MIDI learn on a right-click */
    template <typename Base>
    struct Learnable : Base
    {
        using Base::Base;
        std::function<void()> onMenu;
        void mouseDown(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && onMenu) onMenu();
            else Base::mouseDown(e);
        }
    };

    void tick() override;
    void setUpButton(juce::Button&, const juce::String& title, const juce::String& help);
    void listPresets();
    void showPresetName();
    void stepPreset(int by);
    void choosePreset(int index);
    int findPreset() const;
    void showPresetMenu();
    void askForName();
    void savePresetFile();
    void loadPresetFile();
    void learnMenu(juce::Component& target, const juce::String& title, const juce::String& id);

    MidiChainProcessor& chain;
    UndoHistoryManager& history;

    IconButton undo { IconButton::Icon::Undo, "Undo", "Takes back the last change" }, redo { IconButton::Icon::Redo, "Redo", "Makes the change again" };
    Learnable<juce::ComboBox> key, scale;
    IconButton previous { IconButton::Icon::Left, "Previous preset", "Loads the preset before this one" }, next { IconButton::Icon::Right, "Next preset", "Loads the preset after this one" };
    PresetBox presets { "MidiFlux" };
    juce::TextButton file { "File" }, add { "+ Module" }, lock { "Lock" }, mpe { "MPE" }, panic { "Panic" };
    juce::TextButton bypass { "Bypass" };
    IconButton dice { IconButton::Icon::Dice, "Random rack", "Builds a new rack at random. Undo brings the old one back" };
    juce::Array<int> dividers;
    juce::String shownPreset { "?" }, learning;
    std::unique_ptr<juce::FileChooser> chooser;
};

} // namespace MidiFlux
