#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ParameterIDs.h"

/** Differences between versions of saved projects and presets */
namespace SavedState
{
    inline const juce::Identifier version { "stateVersion" };
    constexpr int currentVersion = 2;

    inline void stamp(juce::ValueTree& state) { state.setProperty(version, currentVersion, nullptr); }

    /** Parameters that did not exist yet when the state was saved get their default. Without this they would
        keep whatever value they have at the moment */
    inline void fillMissing(juce::ValueTree& state, const juce::AudioProcessorValueTreeState& apvts)
    {
        for (auto* p : apvts.processor.getParameters())
            if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*>(p))
                if (!state.getChildWithProperty("id", parameter->getParameterID()).isValid())
                    state.appendChild(juce::ValueTree("PARAM", { { "id", parameter->getParameterID() },
                                                                 { "value", parameter->convertFrom0to1(parameter->getDefaultValue()) } }), nullptr);
    }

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
