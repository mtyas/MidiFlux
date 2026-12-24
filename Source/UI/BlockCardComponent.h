#pragma once

#include "BlockPicture.h"

namespace MidiFlux
{

/** One module of the rack: a picture of what it does, with its settings below */
class BlockCardComponent : public juce::Component
{
public:
    BlockCardComponent(MidiChainProcessor& chain, std::shared_ptr<MidiBlock> block, int index);
    ~BlockCardComponent() override;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;

    /** Called 30 times a second */
    void refresh();

    enum class Action { MoveLeft, MoveRight, Duplicate, Remove };
    std::function<void(int index, Action)> onAction;
    std::function<void(const juce::String& name)> onChanged;

    int getBlockIndex() const { return edit.index; }
    void setBlockIndex(int);
    const std::shared_ptr<MidiBlock>& getBlock() const { return edit.block; }
    BlockPicture& getPicture() { return picture; }

    static constexpr int headerHeight = 28;

private:
    /** Power, solo and routing, drawn by hand so that they stay small */
    class Toggle : public juce::Button
    {
    public:
        enum class Kind { Power, Word };
        Toggle(Kind k, const juce::String& title) : juce::Button(title), kind(k) { setTitle(title); setWantsKeyboardFocus(false); }
        juce::String word;
        std::function<void()> onMenu;
        void paintButton(juce::Graphics&, bool over, bool down) override;
        void mouseDown(const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); } else juce::Button::mouseDown(e); }

    private:
        Kind kind;
    };

    void changed(const juce::String& name = {});
    void showMenu();
    void showSwitchMenu(Toggle&, const juce::String& control);
    juce::String learnId(const juce::String& control) const { return "block:" + juce::String(edit.index) + ":" + control; }

    BlockEdit edit;
    BlockPicture picture;
    Toggle power { Toggle::Kind::Power, "On" }, routing { Toggle::Kind::Word, "Routing" }, solo { Toggle::Kind::Word, "Solo" };
    IconButton dice { IconButton::Icon::Dice, "Random settings", "Sets all controls of this module at random", false },
               more { IconButton::Icon::More, "More", "Move, copy or reset this module", false },
               remove { IconButton::Icon::Close, "Remove", "Removes this module from the rack", false };
    std::vector<std::unique_ptr<BlockKnob>> knobs;
    std::vector<std::unique_ptr<BlockChoice>> choices;
    juce::Rectangle<int> nameArea;
    bool shownBypassed = false;
    float glow = 0.0f;
    juce::String learning;
};

} // namespace MidiFlux
