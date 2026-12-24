#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include "MidiChainProcessor.h"
#include <vector>
#include <functional>

namespace MidiFlux
{

class UndoHistoryManager
{
public:
    UndoHistoryManager(int maxHistory = 50);

    void reset(const juce::ValueTree& initialState);
    /** States with the same name that follow each other quickly, such as turns of a mouse wheel, become one step */
    void pushState(const juce::ValueTree& state, const juce::String& name = {});

    bool canUndo() const;
    bool canRedo() const;

    bool undo(MidiChainProcessor& chain);
    bool redo(MidiChainProcessor& chain);

    std::function<void()> onHistoryChanged;

private:
    int maxHistorySteps;
    std::vector<juce::ValueTree> history;
    int currentIndex = -1;
    bool isPerformingUndoRedo = false;
    juce::String lastName;
    juce::uint32 lastTime = 0;
};

} // namespace MidiFlux
