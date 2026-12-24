#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Engine/MidiChainProcessor.h"
#include <array>
#include <functional>
#include <vector>

namespace MidiFlux
{

class MidiMonitorComponent : public juce::Component, public juce::SettableTooltipClient, public juce::Timer
{
public:
    MidiMonitorComponent(MidiChainProcessor& chain);
    ~MidiMonitorComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void timerCallback() override;
    void mouseUp(const juce::MouseEvent& e) override;

    /** A click switches between the strip and a piano roll of the last seconds */
    bool isRollShown() const noexcept { return rollShown; }
    void setRollShown(bool shouldBeShown);
    std::function<void()> onToggleRoll;

private:
    MidiChainProcessor& chainProcessor;

    // Track active pitch states (0.0 to 1.0 glow intensity)
    std::array<float, 128> inputGlow;
    std::array<float, 128> outputGlow;

    struct RollNote
    {
        int number = 60;
        bool isOutput = false;
        double start = 0.0, end = -1.0; // seconds; -1 while it sounds
    };

    void addToRoll(const MidiActivityEvent& ev, double now);
    void paintRoll(juce::Graphics& g);

    static constexpr double rollSeconds = 8.0;
    std::vector<RollNote> roll;
    bool rollShown = false;
};

} // namespace MidiFlux
