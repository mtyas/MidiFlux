#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <utility>
#include "ParameterIDs.h"

/** Direct pointers to every parameter value the audio thread reads, looked up once at start-up */
struct OmniSplitRawParams
{
    using Value = std::atomic<float>*;

    explicit OmniSplitRawParams(const juce::AudioProcessorValueTreeState& state) : apvts(state) {}

private:
    const juce::AudioProcessorValueTreeState& apvts;

    Value find(const juce::ParameterID& id) const { return apvts.getRawParameterValue(id.getParamID()); }

    template <size_t Size, typename GetId>
    std::array<Value, Size> findAll(GetId&& getId) const
    {
        std::array<Value, Size> values {};
        for (size_t i = 0; i < Size; ++i)
            values[i] = find(getId(static_cast<int>(i)));
        return values;
    }

public:
    const Value engineMode = find(IDs::engineMode);
    const Value macro1 = find(IDs::macro1);
    const Value macro2 = find(IDs::macro2);
    const Value macro3 = find(IDs::macro3);
    const Value macro4 = find(IDs::macro4);
    const Value xy1_x = find(IDs::xy1_x);
    const Value xy1_y = find(IDs::xy1_y);
    const Value xy2_x = find(IDs::xy2_x);
    const Value xy2_y = find(IDs::xy2_y);
    const Value transientAttack = find(IDs::transientAttack);
    const Value transientRelease = find(IDs::transientRelease);
    const Value transientSensitivity = find(IDs::transientSensitivity);
    const Value transientThreshold = find(IDs::transientThreshold);
    const Value detectionMode = find(IDs::detectionMode);
    const Value lookahead = find(IDs::lookahead);
    const Value transientGain = find(IDs::transientGain);
    const Value sustainGain = find(IDs::sustainGain);
    const Value midSideWidth = find(IDs::midSideWidth);
    const Value midSideBalance = find(IDs::midSideBalance);
    const Value dynSplitThreshold = find(IDs::dynSplitThreshold);
    const Value dynSplitAttack = find(IDs::dynSplitAttack);
    const Value dynSplitRelease = find(IDs::dynSplitRelease);
    const Value dynSplitKnee = find(IDs::dynSplitKnee);
    const Value spectralHarmonicSens = find(IDs::spectralHarmonicSens);
    const Value spectralFocus = find(IDs::spectralFocus);
    const Value spectralSmoothing = find(IDs::spectralSmoothing);
    const Value phaseSpatialThresh = find(IDs::phaseSpatialThresh);
    const Value phaseSpatialWindow = find(IDs::phaseSpatialWindow);
    const Value phaseSpatialSpread = find(IDs::phaseSpatialSpread);
    const Value masterBalance = find(IDs::masterBalance);
    const Value masterDryWet = find(IDs::masterDryWet);
    const Value masterGain = find(IDs::masterGain);
    const Value masterLimiter = find(IDs::masterLimiter);
    const Value outputRoutingMode = find(IDs::outputRoutingMode);
    const Value listen = find(IDs::listen);
    const Value loudnessMatch = find(IDs::loudnessMatch);
    const Value difference = find(IDs::difference);
    const Value hqDistortion = find(IDs::hqDistortion);
    const Value splitSidechain = find(IDs::splitSidechain);
    const Value spectralHq = find(IDs::spectralHq);
    const std::array<Value, 2> xySpeed = { find(IDs::xy1_speed), find(IDs::xy2_speed) };
    const std::array<Value, 2> xyRecord = { find(IDs::xy1_rec), find(IDs::xy2_rec) };
    const std::array<Value, 2> xyPlay = { find(IDs::xy1_play), find(IDs::xy2_play) };
    const Value lfo1Wave = find(IDs::lfo1Wave);
    const Value lfo1Rate = find(IDs::lfo1Rate);
    const Value lfo1Sync = find(IDs::lfo1Sync);
    const Value lfo1Subdiv = find(IDs::lfo1Subdiv);
    const Value lfo1Smooth = find(IDs::lfo1Smooth);
    const Value lfo2Wave = find(IDs::lfo2Wave);
    const Value lfo2Rate = find(IDs::lfo2Rate);
    const Value lfo2Sync = find(IDs::lfo2Sync);
    const Value lfo2Subdiv = find(IDs::lfo2Subdiv);
    const Value lfo2Smooth = find(IDs::lfo2Smooth);
    const Value lfo3Wave = find(IDs::lfo3Wave);
    const Value lfo3Rate = find(IDs::lfo3Rate);
    const Value lfo3Sync = find(IDs::lfo3Sync);
    const Value lfo3Subdiv = find(IDs::lfo3Subdiv);
    const Value lfo3Smooth = find(IDs::lfo3Smooth);
    const Value env1Source = find(IDs::env1Source);
    const Value env1Attack = find(IDs::env1Attack);
    const Value env1Release = find(IDs::env1Release);
    const Value env1Gain = find(IDs::env1Gain);
    const Value env2Source = find(IDs::env2Source);
    const Value env2Attack = find(IDs::env2Attack);
    const Value env2Release = find(IDs::env2Release);
    const Value env2Gain = find(IDs::env2Gain);
    const Value env3Source = find(IDs::env3Source);
    const Value env3Attack = find(IDs::env3Attack);
    const Value env3Release = find(IDs::env3Release);
    const Value env3Gain = find(IDs::env3Gain);
    const Value turing1Prob = find(IDs::turing1Prob);
    const Value turing1Length = find(IDs::turing1Length);
    const Value turing1Sync = find(IDs::turing1Sync);
    const Value turing1Subdiv = find(IDs::turing1Subdiv);
    const Value turing1Rate = find(IDs::turing1Rate);
    const Value turing1Glide = find(IDs::turing1Glide);
    const Value turing2Prob = find(IDs::turing2Prob);
    const Value turing2Length = find(IDs::turing2Length);
    const Value turing2Sync = find(IDs::turing2Sync);
    const Value turing2Subdiv = find(IDs::turing2Subdiv);
    const Value turing2Rate = find(IDs::turing2Rate);
    const Value turing2Glide = find(IDs::turing2Glide);
    const Value transientPan = find(IDs::transientPan);
    const Value sustainPan = find(IDs::sustainPan);
    const Value transientSolo = find(IDs::transientSolo);
    const Value sustainSolo = find(IDs::sustainSolo);
    const Value transientMute = find(IDs::transientMute);
    const Value sustainMute = find(IDs::sustainMute);

    const std::array<Value, 8> modSlotSource = findAll<8>(IDs::getModSlotSource);
    const std::array<Value, 8> modSlotDest = findAll<8>(IDs::getModSlotDest);
    const std::array<Value, 8> modSlotDepth = findAll<8>(IDs::getModSlotDepth);
    const std::array<Value, 3> filterType = findAll<3>(IDs::getFilterType);
    const std::array<Value, 3> filterFreq = findAll<3>(IDs::getFilterFreq);
    const std::array<Value, 3> filterQ = findAll<3>(IDs::getFilterQ);
    const std::array<Value, 3> filterGain = findAll<3>(IDs::getFilterGain);
    const std::array<Value, 3> filterDrive = findAll<3>(IDs::getFilterDrive);
    const std::array<Value, 3> filterBypass = findAll<3>(IDs::getFilterBypass);
    const std::array<Value, 3> filterSolo = findAll<3>(IDs::getFilterSolo);
    const std::array<Value, 3> filterMute = findAll<3>(IDs::getFilterMute);
    const std::array<Value, 4> transSlotSrc = findAll<4>(IDs::getTransSlotSrc);
    const std::array<Value, 4> transSlotType = findAll<4>(IDs::getTransSlotType);
    const std::array<Value, 4> transSlotBypass = findAll<4>(IDs::getTransSlotBypass);
    const std::array<Value, 4> transSlotP1 = findAll<4>(IDs::getTransSlotP1);
    const std::array<Value, 4> transSlotP2 = findAll<4>(IDs::getTransSlotP2);
    const std::array<Value, 4> transSlotP3 = findAll<4>(IDs::getTransSlotP3);
    const std::array<Value, 4> transSlotP4 = findAll<4>(IDs::getTransSlotP4);
    const std::array<Value, 4> transSlotP5 = findAll<4>(IDs::getTransSlotP5);
    const std::array<Value, 4> transSlotMix = findAll<4>(IDs::getTransSlotMix);
    const std::array<Value, 4> transSlotInGain = findAll<4>(IDs::getTransSlotInGain);
    const std::array<Value, 4> transSlotOutGain = findAll<4>(IDs::getTransSlotOutGain);
    const std::array<Value, 4> transSlotDest = findAll<4>(IDs::getTransSlotDest);
    const std::array<Value, 4> sustSlotSrc = findAll<4>(IDs::getSustSlotSrc);
    const std::array<Value, 4> sustSlotType = findAll<4>(IDs::getSustSlotType);
    const std::array<Value, 4> sustSlotBypass = findAll<4>(IDs::getSustSlotBypass);
    const std::array<Value, 4> sustSlotP1 = findAll<4>(IDs::getSustSlotP1);
    const std::array<Value, 4> sustSlotP2 = findAll<4>(IDs::getSustSlotP2);
    const std::array<Value, 4> sustSlotP3 = findAll<4>(IDs::getSustSlotP3);
    const std::array<Value, 4> sustSlotP4 = findAll<4>(IDs::getSustSlotP4);
    const std::array<Value, 4> sustSlotP5 = findAll<4>(IDs::getSustSlotP5);
    const std::array<Value, 4> sustSlotMix = findAll<4>(IDs::getSustSlotMix);
    const std::array<Value, 4> sustSlotInGain = findAll<4>(IDs::getSustSlotInGain);
    const std::array<Value, 4> sustSlotOutGain = findAll<4>(IDs::getSustSlotOutGain);
    const std::array<Value, 4> sustSlotDest = findAll<4>(IDs::getSustSlotDest);
};
