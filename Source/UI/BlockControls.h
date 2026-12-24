#pragma once

#include "UiTools.h"
#include "ControlInfo.h"

namespace MidiFlux
{

/** Every change that the window makes to a module goes through here: it tells the host, and one gesture is one step to undo */
class BlockEdit
{
public:
    BlockEdit(MidiChainProcessor& c, std::shared_ptr<MidiBlock> b, int i) : chain(c), block(std::move(b)), index(i) {}
    ~BlockEdit() { end(); }

    MidiChainProcessor& chain;
    const std::shared_ptr<MidiBlock> block;
    int index;

    /** Called after a change. Changes with the same name that follow each other quickly are one step to undo */
    std::function<void(const juce::String& name)> onChanged;

    /** False for a moment after the rack was replaced, until the cards are renewed */
    bool isAlive() const { return chain.getBlock(index) == block.get(); }

    const ParameterDefinition& def(int param) const { return block->getParameterDef(param); }
    float get(int param) const { return block->getParameterValue(param); }
    int choice(int param) const { return juce::roundToInt(get(param)); }
    juce::String id(int param) const { return "block:" + juce::String(index) + ":param:" + juce::String(param); }

    void begin(int param);
    void set(int param, float value);
    void end();
    void setOnce(int param, float value);

    /** The menu of one control. `type` opens a field to type in, if there is one */
    void showMenu(int param, juce::Component& target, std::function<void()> type = {});

private:
    void setGesture(int param, bool active);
    juce::uint32 open = 0;
    bool changed = false;
};

/** Turn it, type into it, or double-click it to go back to the usual value */
class BlockKnob : public juce::Slider
{
public:
    BlockKnob(BlockEdit& e, int parameter);

    int getParameter() const { return param; }
    void showMenu();
    /** Follows changes that come from the host, a controller or a picture */
    void refresh();

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

private:
    void showValue();

    BlockEdit& edit;
    const int param;
    juce::Label value;
    juce::String shownText;
    juce::Rectangle<int> nameArea;
    juce::Rectangle<float> dial;
    juce::Point<float> last;
    double position = 0.0, wheel = 0.0;
    bool turning = false, learning = false;
};

/** A setting with a few choices: a menu, or a switch if it is on or off */
class BlockChoice : public juce::Component, public juce::SettableTooltipClient
{
public:
    BlockChoice(BlockEdit& e, int parameter);

    int getParameter() const { return param; }
    void refresh();
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

private:
    struct Box : juce::ComboBox
    {
        std::function<void()> onMenu;
        std::function<void(int)> onStep;
        void mouseDown(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) onMenu();
            else juce::ComboBox::mouseDown(e);
        }
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}
    };
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    void flip();

    BlockEdit& edit;
    const int param;
    const bool isSwitch;
    bool learning = false;
    int shown = -1;
    Box box;
};

} // namespace MidiFlux
