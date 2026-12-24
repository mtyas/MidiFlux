#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "ParameterIDs.h"

/** Direct pointers to the parameter values used while rendering, looked up once at start-up */
struct CrossModRawParams
{
    using Value = std::atomic<float>*;

    explicit CrossModRawParams(const juce::AudioProcessorValueTreeState& state) : apvts(state) {}

private:
    const juce::AudioProcessorValueTreeState& apvts;

    Value find(const juce::ParameterID& id) const { return apvts.getRawParameterValue(id.getParamID()); }

public:
    const Value voiceMode = find(CrossModIDs::voiceMode);
    const Value osc1Glide = find(CrossModIDs::osc1Glide);
    const Value osc2Glide = find(CrossModIDs::osc2Glide);
    const Value voiceCrossMod = find(CrossModIDs::voiceCrossMod);
    const Value osc1Waveform = find(CrossModIDs::osc1Waveform);
    const Value osc1Coarse = find(CrossModIDs::osc1Coarse);
    const Value osc1Fine = find(CrossModIDs::osc1Fine);
    const Value osc1Level = find(CrossModIDs::osc1Level);
    const Value crossModMode = find(CrossModIDs::crossModMode);
    const Value crossMod1to2 = find(CrossModIDs::crossMod1to2);
    const Value crossMod2to1 = find(CrossModIDs::crossMod2to1);
    const Value osc2Waveform = find(CrossModIDs::osc2Waveform);
    const Value osc2Coarse = find(CrossModIDs::osc2Coarse);
    const Value osc2Fine = find(CrossModIDs::osc2Fine);
    const Value osc2Level = find(CrossModIDs::osc2Level);
    const Value subOscWaveform = find(CrossModIDs::subOscWaveform);
    const Value subOscOctave = find(CrossModIDs::subOscOctave);
    const Value subOscLevel = find(CrossModIDs::subOscLevel);
    const Value filterCutoff = find(CrossModIDs::filterCutoff);
    const Value filterResonance = find(CrossModIDs::filterResonance);
    const Value filterType = find(CrossModIDs::filterType);
    const Value filterDrive = find(CrossModIDs::filterDrive);
    const Value filterKeyTrack = find(CrossModIDs::filterKeyTrack);
    const Value filterEnvAmt = find(CrossModIDs::filterEnvAmt);
    const Value ampAttack = find(CrossModIDs::ampAttack);
    const Value ampDecay = find(CrossModIDs::ampDecay);
    const Value ampSustain = find(CrossModIDs::ampSustain);
    const Value ampRelease = find(CrossModIDs::ampRelease);
    const Value filterAttack = find(CrossModIDs::filterAttack);
    const Value filterDecay = find(CrossModIDs::filterDecay);
    const Value filterSustain = find(CrossModIDs::filterSustain);
    const Value filterRelease = find(CrossModIDs::filterRelease);
    const Value modAttack = find(CrossModIDs::modAttack);
    const Value modDecay = find(CrossModIDs::modDecay);
    const Value modSustain = find(CrossModIDs::modSustain);
    const Value modRelease = find(CrossModIDs::modRelease);
    const Value lfo1Rate = find(CrossModIDs::lfo1Rate);
    const Value lfo1Shape = find(CrossModIDs::lfo1Shape);
    const Value lfo1Sync = find(CrossModIDs::lfo1Sync);
    const Value lfo1SyncRate = find(CrossModIDs::lfo1SyncRate);
    const Value lfo1Retrig = find(CrossModIDs::lfo1Retrig);
    const Value lfo2Rate = find(CrossModIDs::lfo2Rate);
    const Value lfo2Shape = find(CrossModIDs::lfo2Shape);
    const Value lfo2Sync = find(CrossModIDs::lfo2Sync);
    const Value lfo2SyncRate = find(CrossModIDs::lfo2SyncRate);
    const Value lfo2Retrig = find(CrossModIDs::lfo2Retrig);
    const Value masterVolume = find(CrossModIDs::masterVolume);
    const Value masterPan = find(CrossModIDs::masterPan);
    const Value stereoWidth = find(CrossModIDs::stereoWidth);
    const Value vcaSaturation = find(CrossModIDs::vcaSaturation);
    const Value fxRoutingOrder = find(CrossModIDs::fxRoutingOrder);
    const Value modFxType = find(CrossModIDs::modFxType);
    const Value modFxRate = find(CrossModIDs::modFxRate);
    const Value modFxDepth = find(CrossModIDs::modFxDepth);
    const Value modFxFeedback = find(CrossModIDs::modFxFeedback);
    const Value modFxMix = find(CrossModIDs::modFxMix);
    const Value delayFxType = find(CrossModIDs::delayFxType);
    const Value delayFxTime = find(CrossModIDs::delayFxTime);
    const Value delayFxFeedback = find(CrossModIDs::delayFxFeedback);
    const Value delayFxTone = find(CrossModIDs::delayFxTone);
    const Value delayFxMix = find(CrossModIDs::delayFxMix);
    const Value delayFxSync = find(CrossModIDs::delayFxSync);
    const Value delayFxSyncRate = find(CrossModIDs::delayFxSyncRate);
    const Value reverbFxType = find(CrossModIDs::reverbFxType);
    const Value reverbFxDecay = find(CrossModIDs::reverbFxDecay);
    const Value reverbFxDamping = find(CrossModIDs::reverbFxDamping);
    const Value reverbFxTone = find(CrossModIDs::reverbFxTone);
    const Value reverbFxMix = find(CrossModIDs::reverbFxMix);
    const Value osc1Drawn = find(CrossModIDs::osc1Drawn);
    const Value osc1WavePos = find(CrossModIDs::osc1WavePos);
    const Value osc2Drawn = find(CrossModIDs::osc2Drawn);
    const Value osc2WavePos = find(CrossModIDs::osc2WavePos);
    const Value mpeOn = find(CrossModIDs::mpeOn);
    const Value mpeBendRange = find(CrossModIDs::mpeBendRange);
    const Value filterModel = find(CrossModIDs::filterModel);
    const Value unisonVoices = find(CrossModIDs::unisonVoices);
    const Value unisonDetune = find(CrossModIDs::unisonDetune);
    const Value unisonWidth = find(CrossModIDs::unisonWidth);
    const Value arpOn = find(CrossModIDs::arpOn);
    const Value arpMode = find(CrossModIDs::arpMode);
    const Value arpRate = find(CrossModIDs::arpRate);
    const Value arpOctaves = find(CrossModIDs::arpOctaves);
    const Value arpGate = find(CrossModIDs::arpGate);
    const Value arpHold = find(CrossModIDs::arpHold);
    const Value seqDest = find(CrossModIDs::seqDest);
    const Value seqAmount = find(CrossModIDs::seqAmount);
    const Value seqRate = find(CrossModIDs::seqRate);
    const Value seqLength = find(CrossModIDs::seqLength);
    const Value seqGlide = find(CrossModIDs::seqGlide);
    const Value inputGain = find(CrossModIDs::inputGain);
    const Value inputAttack = find(CrossModIDs::inputAttack);
    const Value inputRelease = find(CrossModIDs::inputRelease);
};
