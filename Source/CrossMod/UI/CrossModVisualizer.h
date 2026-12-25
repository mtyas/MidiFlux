#pragma once

#include "CrossModKnob.h"
#include <array>

/** The scope in the middle. MODEL shows how the two oscillators bend each other: drag it sideways for 1 > 2 and up for 2 > 1.
    DRY and WET show the sound before and after the effects, left against right */
class CrossModVisualizer : public juce::Component, public juce::SettableTooltipClient, private cm::Moving
{
public:
    CrossModVisualizer(CrossModProcessor&, CrossModKnob& depth1to2, CrossModKnob& depth2to1);

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;

private:
    enum Mode { model, dry, wet };
    static constexpr int points = 256, tabHeight = 18;

    juce::Rectangle<int> getTab(int i) const;
    void setMode(Mode);
    void tick() override;

    CrossModProcessor& processor;
    CrossModKnob &knob12, &knob21;
    Mode mode = model;
    bool dragging = false, wasSounding = false;
    juce::Point<float> last;
    float depth12 = 0.0f, depth21 = 0.0f, between = 0.0f, ratio = 1.0f, phase = 0.0f;
    std::array<float, points> left {}, right {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossModVisualizer)
};
