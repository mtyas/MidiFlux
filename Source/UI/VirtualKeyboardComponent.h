#pragma once

#include "UiTools.h"
#include <array>
#include <set>
#include <vector>

namespace MidiFlux
{

/** All 88 keys. They light up for the notes that come in and go out, and can be played with the mouse or the computer's keyboard */
class VirtualKeyboardComponent : public juce::Component, public juce::SettableTooltipClient, private Moving
{
public:
    explicit VirtualKeyboardComponent(MidiChainProcessor& chain);
    ~VirtualKeyboardComponent() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    void add(const std::vector<MidiActivityEvent>&);

    /** The computer's keys, from the window. True if they were used */
    bool typeKey(const juce::KeyPress&);
    bool releaseKeys();

    void releaseAll();
    /** After panic: nothing sounds any more */
    void clear();

    std::function<void(int note, int velocity)> onNoteOn;
    std::function<void(int note)> onNoteOff;

    juce::Rectangle<float> getKeyArea(int note) const;

private:
    void tick() override;
    int findKey(juce::Point<float>) const;
    void play(int note, int velocity);
    void stop(int note);
    void press(juce::Point<float>);

    static constexpr int lowest = 21, highest = 108;
    MidiChainProcessor& chain;
    juce::TextButton hold { "Hold" }, release { "Release" };
    IconButton down { IconButton::Icon::Left, "Octave down", "Moves the computer's keys down an octave" }, up { IconButton::Icon::Right, "Octave up", "Moves the computer's keys up an octave" };
    juce::Rectangle<float> keys, octaveArea;
    float white = 20.0f;
    std::set<int> playing, sounding[2];
    std::array<float, 128> glow[2] {};
    int underMouse = -1, base = 48;
    int shownScale = -1;
    bool wasLit = false;
};

} // namespace MidiFlux
