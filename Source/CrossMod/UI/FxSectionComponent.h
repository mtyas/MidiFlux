#pragma once

#include "CrossModKnob.h"

/** The three effects, side by side in the order that the sound runs through them */
class FxSectionComponent : public juce::Component, private cm::Moving
{
public:
    explicit FxSectionComponent(CrossModProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Effect : public juce::Component
    {
        explicit Effect(juce::String t) : title(std::move(t)) {}
        void paint(juce::Graphics&) override;
        void resized() override;
        const juce::String title;
        cm::ChoiceBox type;
        cm::Switch sync { "SYNC" };
        CrossModKnob knobs[4]; // the last one is the amount
        bool on = true;
    };

    void tick() override;
    void attachDelayTime();

    CrossModProcessor& processor;
    cm::ChoiceBox order;
    Effect modulation { "MODULATION" }, delay { "DELAY" }, reverb { "REVERB" };
    int shownOrder = -1;
    bool synced = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FxSectionComponent)
};
