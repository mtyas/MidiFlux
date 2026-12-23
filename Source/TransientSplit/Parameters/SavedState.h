#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include "ParameterIDs.h"

/** Differences between versions of saved projects and presets */
namespace SavedState
{
    inline const juce::Identifier version { "stateVersion" };
    constexpr int currentVersion = 2;

    inline void stamp(juce::ValueTree& state) { state.setProperty(version, currentVersion, nullptr); }

    inline void upgrade(juce::ValueTree& state)
    {
        // Before version 2 the output routing menu did nothing, and every project behaved like "Auto"
        if (static_cast<int>(state.getProperty(version, 1)) < 2)
        {
            auto routing = state.getChildWithProperty("id", IDs::outputRoutingMode.getParamID());
            if (routing.isValid())
                routing.setProperty("value", 2.0f, nullptr);
        }
        stamp(state);
    }
}
