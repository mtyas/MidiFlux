#pragma once

#include "EffectSlotComponent.h"

/** The way of the sound as a patch: splits on the left, the eight slots in the middle, outputs on the right. Cables are pulled
    from pin to pin, or picked up at their end to move or remove them. Dots run along a cable while sound does */
class AudioRoutingDiagramComponent : public juce::Component, public juce::TooltipClient, private omni::Moving
{
public:
    AudioRoutingDiagramComponent(omni::State& state, TransientSplitEngine& engineToUse);
    ~AudioRoutingDiagramComponent() override;

    /** Opens the menu with effects for a slot, under a button */
    std::function<void(int slot, juce::Component& button)> chooseEffect;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    juce::String getTooltip() override;

private:
    enum class Kind { none, split, slotIn, slotOut, bus };
    struct Pin
    {
        Kind kind = Kind::none;
        int index = -1;
        bool operator==(const Pin& other) const { return kind == other.kind && index == other.index; }
        bool isOut() const { return kind == Kind::split || kind == Kind::slotOut; }
        bool exists() const { return kind != Kind::none; }
    };
    struct Cable
    {
        Pin from, to;
        bool bySource = false, byDestination = false; // which setting makes it: the one of the slot it goes to, or it comes from
        bool heard = true;
        juce::Path path;
    };
    class Card;

    void tick() override;
    void makeCables();
    juce::Path makePath(juce::Point<float> a, juce::Point<float> b, int lane) const;
    juce::Point<float> positionOf(Pin pin) const;
    juce::Colour colourOf(Pin pin) const;
    juce::String nameOf(Pin pin) const;
    float levelOf(Pin pin) const;
    Pin pinAt(juce::Point<float> p, bool wholeBoxes) const;
    int cableAt(juce::Point<float> p) const;
    bool canConnect(Pin a, Pin b) const;
    void connect(Pin a, Pin b);
    void disconnect(const Cable& cable);
    void tidyUp();
    int setting(int slot, const char* what) const;
    void change(int slot, const char* what, int value);

    omni::State& state;
    TransientSplitEngine& engine;
    std::array<juce::Rectangle<float>, 16> splitBoxes;
    std::array<juce::Rectangle<float>, 4> busBoxes;
    juce::OwnedArray<Card> cards;
    std::vector<Cable> cables;
    juce::TextButton tidyButton { "Tidy up" };
    float phase = 0.0f;

    int hoveredCable = -1;
    Pin hoveredPin, dragFrom, dropOn;
    Cable moved; // the cable that was picked up at its end
    bool moving = false;
    juce::Point<float> dragPoint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioRoutingDiagramComponent)
};
