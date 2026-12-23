#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "MidiChainProcessor.h"
#include <atomic>
#include <vector>

namespace MidiFlux
{

/**
    Lets the host automate the rack.

    A host needs a fixed list of parameters, but modules come and go. So the list holds a fixed number
    of slots, each with On, Solo, Parallel and the module's own controls. Parameter names follow the
    module in the slot, and a module keeps its slot when it is moved, so automation moves with it.

    Host changes are applied at the start of each block. Changes made anywhere else (the window, MIDI
    learn, presets) are found at the end of the block and reported to the host from a timer.
*/
class HostParameters : public ChainAutomation,
                       private juce::Timer
{
public:
    HostParameters(juce::AudioProcessor& owner, MidiChainProcessor& chain);
    ~HostParameters() override;

    juce::AudioProcessorParameter* getBypassParameter() const noexcept;

    /** Applies host changes that are still waiting because no audio is running */
    void applyWaitingChanges();

    /** Call after the host itself has loaded a state: it reads the values again without being told */
    void hostHasLoadedState();

    // ChainAutomation, called with the chain locked
    void applyHostChanges(MidiChainProcessor& chain) noexcept override;
    void findOtherChanges(MidiChainProcessor& chain) noexcept override;
    void rackChanged(MidiChainProcessor& chain) override;

    // ChainAutomation, called from the window
    void setGestureActive(int slot, int control, bool isActive) override;
    juce::String getParameterName(int slot, int control) const override;

    /** Reports changes to the host. Runs from a timer; public for the tests */
    void timerCallback() override;

private:
    class Param;

    Param* find(int slot, int control) const noexcept;
    void readValues(MidiChainProcessor& chain, bool tellHost) noexcept;

    juce::AudioProcessor& processor;
    MidiChainProcessor& chainProcessor;
    std::vector<Param*> params; // owned by the processor: globals first, then slot by slot
    std::atomic<bool> namesChanged{ false }, rackWasReplaced{ false };
    std::atomic<uint32_t> blocksProcessed{ 0 };
    uint32_t blocksProcessedAtLastTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HostParameters)
};

} // namespace MidiFlux
