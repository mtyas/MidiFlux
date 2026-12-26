#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

/** Changes one control, then another, and undoes at once, as a quick Ctrl+Z does. Returns the number of failures */
template <typename Processor>
int testUndoStraightAfterChange()
{
    const juce::ScopedJuceInitialiser_GUI init;
    auto owned = std::make_unique<Processor>();
    auto& p = *owned;
    p.prepareToPlay(48000.0, 256);

    std::vector<juce::RangedAudioParameter*> knobs;
    for (auto* q : p.getParameters())
        if (auto* f = dynamic_cast<juce::AudioParameterFloat*>(q))
            knobs.push_back(f);
    if (knobs.size() < 2)
    {
        std::cout << "  Undo: no controls to test - FAILED" << std::endl;
        return 1;
    }

    const auto turn = [&](juce::RangedAudioParameter& knob, float to)
    {
        p.getUndoManager().beginNewTransaction(); // as the window does when a control is grabbed
        knob.beginChangeGesture();
        knob.setValueNotifyingHost(to);
        knob.endChangeGesture();
    };
    auto& first = *knobs[0];
    auto& second = *knobs[1];
    turn(first, 0.2f);
    turn(second, 0.2f);
    p.getAPVTS().copyState(); // records both
    const float before = second.getValue();

    turn(first, 0.8f);
    p.getAPVTS().copyState();
    const float kept = first.getValue();
    turn(second, 0.7f); // not recorded yet
    p.undoLastChange();

    int failures = 0;
    if (std::abs(second.getValue() - before) > 0.002f)
    {
        std::cout << "  Undo: the change just made is still there - FAILED" << std::endl;
        ++failures;
    }
    if (std::abs(first.getValue() - kept) > 0.002f)
    {
        std::cout << "  Undo: the change before it was undone instead - FAILED" << std::endl;
        ++failures;
    }
    return failures;
}
