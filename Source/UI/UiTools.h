#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CustomLookAndFeel.h"
#include "../Common/ScaleTheory.h"
#include "../Engine/MidiChainProcessor.h"

/** Small things that every part of the window shares */
namespace MidiFlux
{

using Look = CustomLookAndFeel;
using Col = CustomLookAndFeel::Colours;

/** One clock for everything that moves */
class Ticker : private juce::Timer
{
public:
    static constexpr int rate = 30;
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void tick() = 0;
    };
    void add(Listener* l)    { listeners.add(l); startTimerHz(rate); }
    void remove(Listener* l) { listeners.remove(l); if (listeners.isEmpty()) stopTimer(); }

private:
    void timerCallback() override { listeners.call([](Listener& l) { l.tick(); }); }
    juce::ListenerList<Listener> listeners;
};

class Moving : private Ticker::Listener
{
public:
    Moving() { ticker->add(this); }
    ~Moving() override { ticker->remove(this); }
    Moving(const Moving&) = delete;
    Moving& operator=(const Moving&) = delete;

protected:
    void tick() override = 0;

private:
    juce::SharedResourcePointer<Ticker> ticker;
};

/** The key and scale the modules work in right now: that of the timeline while it is on */
struct ActiveScale
{
    int root = 0, type = 0;
    static ActiveScale of(MidiChainProcessor& chain)
    {
        if (chain.getScaleProgression().isEnabled())
        {
            const auto state = chain.getLastPlaybackState();
            if (state.activeBlockIndex >= 0)
                return { state.activeRootKey, state.activeScaleType };
            const auto first = chain.getScaleProgression().getBlock(0);
            return { first.rootKey, first.scaleType };
        }
        return { chain.getGlobalRootKey(), chain.getGlobalScaleType() };
    }
    bool has(int note) const { return ScaleTheory::isNoteInScale(note, root, type); }
};

inline bool isBlackKey(int note)
{
    const int n = ((note % 12) + 12) % 12;
    return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

/** The menu entries for MIDI learn of one control */
void addLearnItems(juce::PopupMenu&, MidiChainProcessor&, const juce::String& paramID, juce::Component& owner);

/** Shows a glowing frame while the control waits for a controller */
inline void drawLearnFrame(juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour(Col::input);
    g.drawRoundedRectangle(area.reduced(1.0f), 4.0f, 1.6f);
    const auto badge = juce::Rectangle<float>(46.0f, 15.0f).withCentre(area.getCentre());
    g.fillRoundedRectangle(badge, 3.0f);
    g.setColour(Col::background);
    g.setFont(Look::bold(10.0f));
    g.drawText("LEARN", badge, juce::Justification::centred);
}

/** A button with a small drawing instead of a word */
class IconButton : public juce::Button
{
public:
    enum class Icon { Undo, Redo, Dice, Close, More, Left, Right, Loop };

    IconButton(Icon i, const juce::String& title, const juce::String& help, bool frame = true) : juce::Button(title), icon(i), framed(frame)
    {
        setTitle(title);
        setTooltip(help);
        setWantsKeyboardFocus(false);
    }
    void paintButton(juce::Graphics& g, bool over, bool down) override;

private:
    Icon icon;
    bool framed;
};

} // namespace MidiFlux
