#pragma once

#include "UiTools.h"
#include <set>
#include <vector>

namespace MidiFlux
{

/** Names the notes that come in and go out. A click on it opens a piano roll of the last seconds */
class MidiMonitorComponent : public juce::Component, public juce::SettableTooltipClient, private Moving
{
public:
    MidiMonitorComponent();

    void paint(juce::Graphics&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void add(const std::vector<MidiActivityEvent>&);
    void clear();

    bool rollShown = false;
    std::function<void()> onToggleRoll;

    static constexpr int stripHeight = 26, rollHeight = 128;

private:
    struct RollNote
    {
        int number = 60;
        bool out = false;
        double start = 0.0, end = -1.0; // seconds; -1 while it sounds
    };
    void tick() override;
    void paintRoll(juce::Graphics&, juce::Rectangle<float>);

    static constexpr double rollSeconds = 8.0;
    std::vector<RollNote> roll;
    std::set<int> held[2];
    juce::String names[2];
    int namesAge[2] {};
};

} // namespace MidiFlux
