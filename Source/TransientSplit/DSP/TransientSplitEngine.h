#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "DisplayFeed.h"
#include "TransientExtractor.h"
#include "FilterBank3.h"
#include "PreProcessors/MidSideSplitter.h"
#include "PreProcessors/DynamicSplitter.h"
#include "PreProcessors/SpectralHarmonicSplitter.h"
#include "PreProcessors/SpectralFrameSplitter.h"
#include "PreProcessors/PhaseSpatialSplitter.h"
#include "EffectChain.h"
#include "Modulation/ModEngine.h"
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <vector>
#include <utility>

struct VisualizerPoint
{
    float input;
    float transient;
    float sustain;
    float output;
};

class TransientSplitEngine
{
public:
    static constexpr int VisualizerBufferSize = 1024;

    TransientSplitEngine()
    {
        visRingBuffer.assign(VisualizerBufferSize, { 0.0f, 0.0f, 0.0f, 0.0f });
        slotDestinations.fill(0); // Default: Bus 1 (Main Out)
        slotInputSources.fill(0); // Default: Stereo In
    }

    void prepare(double sampleRate, int maxBlockSize)
    {
        currentSampleRate = std::max(1000.0, sampleRate);
        currentMaxBlockSize = std::max(64, maxBlockSize);

        extractor.prepare(currentSampleRate, currentMaxBlockSize);
        filterBank.prepare(currentSampleRate, currentMaxBlockSize);
        midSideSplitter.prepare(currentSampleRate, currentMaxBlockSize);
        dynamicSplitter.prepare(currentSampleRate, currentMaxBlockSize);
        spectralSplitter.prepare(currentSampleRate, currentMaxBlockSize);
        frameSplitter.prepare(currentSampleRate);
        for (auto& line : frameDelay)
            line.assign(static_cast<size_t>(frameSplitter.getLatencySamples() + extractor.getMaxLookaheadSamples() + 1), 0.0f);
        for (auto& buffer : frameBuffers)
            buffer.resize(static_cast<size_t>(currentMaxBlockSize), 0.0f);
        phaseSpatialSplitter.prepare(currentSampleRate, currentMaxBlockSize);

        transientChain.prepare(currentSampleRate, currentMaxBlockSize);
        sustainChain.prepare(currentSampleRate, currentMaxBlockSize);
        modEngine.prepare(currentSampleRate);
        display.prepare(currentSampleRate);

        dryBufferL.resize(currentMaxBlockSize, 0.0f);
        dryBufferR.resize(currentMaxBlockSize, 0.0f);
        transBufferL.resize(currentMaxBlockSize, 0.0f);
        transBufferR.resize(currentMaxBlockSize, 0.0f);
        sustBufferL.resize(currentMaxBlockSize, 0.0f);
        sustBufferR.resize(currentMaxBlockSize, 0.0f);

        filt1BufferL.resize(currentMaxBlockSize, 0.0f);
        filt1BufferR.resize(currentMaxBlockSize, 0.0f);
        filt2BufferL.resize(currentMaxBlockSize, 0.0f);
        filt2BufferR.resize(currentMaxBlockSize, 0.0f);
        filt3BufferL.resize(currentMaxBlockSize, 0.0f);
        filt3BufferR.resize(currentMaxBlockSize, 0.0f);

        leftBufferL.resize(currentMaxBlockSize, 0.0f);
        leftBufferR.resize(currentMaxBlockSize, 0.0f);
        rightBufferL.resize(currentMaxBlockSize, 0.0f);
        rightBufferR.resize(currentMaxBlockSize, 0.0f);
        midBufferL.resize(currentMaxBlockSize, 0.0f);
        midBufferR.resize(currentMaxBlockSize, 0.0f);
        sideBufferL.resize(currentMaxBlockSize, 0.0f);
        sideBufferR.resize(currentMaxBlockSize, 0.0f);

        dynHighBufferL.resize(currentMaxBlockSize, 0.0f);
        dynHighBufferR.resize(currentMaxBlockSize, 0.0f);
        dynLowBufferL.resize(currentMaxBlockSize, 0.0f);
        dynLowBufferR.resize(currentMaxBlockSize, 0.0f);

        harmonicBufferL.resize(currentMaxBlockSize, 0.0f);
        harmonicBufferR.resize(currentMaxBlockSize, 0.0f);
        noiseBufferL.resize(currentMaxBlockSize, 0.0f);
        noiseBufferR.resize(currentMaxBlockSize, 0.0f);

        inPhaseBufferL.resize(currentMaxBlockSize, 0.0f);
        inPhaseBufferR.resize(currentMaxBlockSize, 0.0f);
        spatialBufferL.resize(currentMaxBlockSize, 0.0f);
        spatialBufferR.resize(currentMaxBlockSize, 0.0f);

        for (int i = 0; i < 8; ++i)
        {
            modularSlotBufferL[i].resize(currentMaxBlockSize, 0.0f);
            modularSlotBufferR[i].resize(currentMaxBlockSize, 0.0f);
        }

        bus1AccumL.resize(currentMaxBlockSize, 0.0f);
        bus1AccumR.resize(currentMaxBlockSize, 0.0f);
        bus2AccumL.resize(currentMaxBlockSize, 0.0f);
        bus2AccumR.resize(currentMaxBlockSize, 0.0f);
        bus3AccumL.resize(currentMaxBlockSize, 0.0f);
        bus3AccumR.resize(currentMaxBlockSize, 0.0f);
        bus4AccumL.resize(currentMaxBlockSize, 0.0f);
        bus4AccumR.resize(currentMaxBlockSize, 0.0f);

        reset();
    }

    void reset()
    {
        extractor.reset();
        filterBank.reset();
        midSideSplitter.reset();
        dynamicSplitter.reset();
        spectralSplitter.reset();
        resetFrameSplitter();
        phaseSpatialSplitter.reset();
        transientChain.reset();
        sustainChain.reset();
        modEngine.reset();
        meterInput.store(0.0f);
        meterOutput.store(0.0f);
        meterTrans.store(0.0f);
        meterSust.store(0.0f);
    }

    void setEngineMode(int mode) noexcept { currentEngineMode = mode; }
    int getEngineMode() const noexcept { return currentEngineMode; }

    void setSplitParameters(float attackMs, float releaseMs, float sensitivity, float thresholdDb,
                            DetectionMode mode, float lookaheadMs)
    {
        baseAttackMs = attackMs;
        baseReleaseMs = releaseMs;
        baseSensitivity = sensitivity;
        baseThresholdDb = thresholdDb;
        currentDetectionMode = mode;
        currentLookaheadMs = lookaheadMs;
    }

    void setFilterParameters(int bandIndex, FilterBankType type, float freqHz, float q, float gainDb, float drive,
                             bool bypassed, bool solo, bool mute)
    {
        if (bandIndex >= 0 && bandIndex < 3)
        {
            baseFilterType[bandIndex] = type;
            baseFilterFreq[bandIndex] = freqHz;
            baseFilterQ[bandIndex] = q;
            baseFilterGain[bandIndex] = gainDb;
            baseFilterDrive[bandIndex] = drive;
            baseFilterBypass[bandIndex] = bypassed;
            baseFilterSolo[bandIndex] = solo;
            baseFilterMute[bandIndex] = mute;
        }
    }

    void setMidSideParameters(float widthPct, float balancePan) noexcept
    {
        midSideSplitter.setParameters(widthPct, balancePan);
    }

    void setDynamicSplitParameters(float threshDb, float attackMs, float releaseMs, float kneeDb) noexcept
    {
        dynamicSplitter.setParameters(threshDb, attackMs, releaseMs, kneeDb);
    }

    void setSpectralHarmonicParameters(float sens, float focus, float smoothingMs) noexcept
    {
        spectralSplitter.setParameters(sens, focus, smoothingMs);
        frameSplitter.setParameters(sens, focus, smoothingMs);
    }

    /** Splits tones from noise frequency by frequency. All sound is then late by the time that takes */
    void setHighQualitySpectral(bool on) noexcept { highQualitySpectral.store(on, std::memory_order_relaxed); }

    void setPhaseSpatialParameters(float thresh, float windowMs, float spread) noexcept
    {
        phaseSpatialSplitter.setParameters(thresh, windowMs, spread);
    }

    /** Levels of the Attack and Body streams, in dB (-60 = off) */
    void setChannelGains(float transDb, float sustDb) noexcept
    {
        transGainDb = transDb;
        sustGainDb = sustDb;
    }

    /** Positions of the Attack and Body streams, -1 (left) to 1 (right) */
    void setChannelPans(float transPan, float sustPan) noexcept
    {
        transientPan = transPan;
        sustainPan = sustPan;
    }

    void setChannelsAudible(bool trans, bool sust) noexcept
    {
        transientAudible = trans;
        sustainAudible = sust;
    }

    /** Delay added to everything so the splitter can react ahead of the sound */
    int getLookaheadSamples() const noexcept
    {
        return std::clamp(static_cast<int>(currentLookaheadMs * 0.001f * currentSampleRate),
                          0, extractor.getMaxLookaheadSamples());
    }

    /** What the host has to compensate for */
    int getLatencySamples() const noexcept
    {
        return getLookaheadSamples() + (highQualitySpectral.load(std::memory_order_relaxed) ? frameSplitter.getLatencySamples() : 0);
    }

    void setSlotInputSource(int slotIndex, int sourceChoice) noexcept
    {
        if (slotIndex >= 0 && slotIndex < 8)
            slotInputSources[slotIndex] = sourceChoice;
    }

    void setSlotRouting(int slotIndex, int destChoice) noexcept
    {
        if (slotIndex >= 0 && slotIndex < 8)
            slotDestinations[slotIndex] = destChoice;
    }

    bool wouldCreateCycle(int sourceSlot, int targetSlot) const
    {
        if (sourceSlot < 0 || sourceSlot >= 8 || targetSlot < 0 || targetSlot >= 8)
            return false;

        if (sourceSlot == targetSlot)
            return true;

        // Adding the link closes a loop anywhere if no complete order exists any more
        auto links = getSlotLinks();
        links[static_cast<size_t>(sourceSlot)] |= static_cast<uint8_t>(1u << targetSlot);
        std::array<int, 8> order;
        return sortSlots(links, order) < 8;
    }

    /** Order in which each slot comes after every slot that feeds it */
    std::array<int, 8> getTopologicalExecutionOrder() const
    {
        std::array<int, 8> order;
        sortSlots(getSlotLinks(), order);
        return order;
    }

    void setMasterParameters(float balance, float dryWet, float gainDb, bool limiter) noexcept
    {
        masterBalance = std::clamp(balance, -1.0f, 1.0f);
        masterDryWet = std::clamp(dryWet, 0.0f, 1.0f);
        masterGainLinear = std::pow(10.0f, gainDb * 0.05f);
        enableLimiter = limiter;
    }

    enum class OutputMode { StereoMix = 0, SplitDirect, Auto };

    /** StereoMix puts every bus on the main output. SplitDirect sends Attack to the main output and Body to
        the second one, without the effects. Auto uses whichever outputs the host has switched on. */
    void setOutputMode(int mode) noexcept { outputMode = static_cast<OutputMode>(std::clamp(mode, 0, 2)); }

    /** Plays one split on its own: 0 is off, 1 Attack, 2 Body, then in the order of the slot sources */
    void setListen(int split) noexcept { listenSplit = std::clamp(split, 0, 15); }

    /** Level-matches the processed sound to the input, and optionally outputs only what was changed */
    void setCompare(bool matchLoudness, bool differenceOnly) noexcept
    {
        loudnessMatch = matchLoudness;
        outputDifference = differenceOnly;
    }

    /** Runs the distortion effects at four times the sample rate, which removes most aliasing */
    void setHighQualityDistortion(bool on)
    {
        for (int i = 0; i < EffectChain::NumSlots; ++i)
        {
            transientChain.getSlot(i).setHighQuality(on);
            sustainChain.getSlot(i).setHighQuality(on);
        }
    }

    float getMatchGainDb() const noexcept { return 20.0f * std::log10(matchGainShown.load(std::memory_order_relaxed)); }

    void setHostBpm(double bpm)
    {
        modEngine.setBpm(bpm);
        display.setBpm(bpm);
    }
    void syncToHostPosition(double ppqPosition, bool isPlaying) { modEngine.syncToHostPosition(ppqPosition, isPlaying); }

    void process(juce::AudioBuffer<float>& mainBuffer,
                 juce::AudioBuffer<float>* aux1Buffer = nullptr,
                 juce::AudioBuffer<float>* aux2Buffer = nullptr,
                 juce::AudioBuffer<float>* aux3Buffer = nullptr,
                 const float* const* sidechain = nullptr)
    {
        const int numSamples = mainBuffer.getNumSamples();
        const int numChannels = mainBuffer.getNumChannels();
        if (numSamples <= 0) return;

        if (numSamples > currentMaxBlockSize)
            prepare(currentSampleRate, numSamples);

        const float* inL = mainBuffer.getReadPointer(0);
        const float* inR = (numChannels > 1) ? mainBuffer.getReadPointer(1) : inL;

        const bool useFrames = highQualitySpectral.load(std::memory_order_relaxed);
        if (useFrames)
        {
            if (!framesRunning)
                resetFrameSplitter();
            delayForFrames(inL, inR, sidechain, numSamples);
            inL = frameBuffers[0].data();
            inR = frameBuffers[1].data();
            if (sidechain)
                sidechain = delayedSidechain;
        }
        framesRunning = useFrames;

        // Apply Pre-Processor Modulations
        const float modAttack = modEngine.getOffset(ModDest::SplitAttack);
        const float modRelease = modEngine.getOffset(ModDest::SplitRelease);
        const float modSens = modEngine.getOffset(ModDest::SplitSensitivity);
        const float modThresh = modEngine.getOffset(ModDest::SplitThreshold);

        extractor.setParameters(
            std::clamp(baseAttackMs + modAttack * 50.0f, 1.0f, 100.0f),
            std::clamp(baseReleaseMs + modRelease * 200.0f, 10.0f, 500.0f),
            std::clamp(baseSensitivity + modSens, 0.0f, 1.0f),
            std::clamp(baseThresholdDb + modThresh * 20.0f, -60.0f, 0.0f),
            currentDetectionMode, getLookaheadSamples(),
            transGainDb, sustGainDb, transientPan, sustainPan, SplitSoloMode::Normal);

        // Run Transient Extractor
        extractor.process(inL, (numChannels > 1) ? inR : nullptr,
                          transBufferL.data(), transBufferR.data(),
                          sustBufferL.data(), sustBufferR.data(),
                          numSamples, dryBufferL.data(), dryBufferR.data(),
                          sidechain ? sidechain[0] : nullptr, sidechain ? sidechain[1] : nullptr);
        if (numChannels == 1)
            std::copy_n(dryBufferL.data(), numSamples, dryBufferR.data());

        applySplitBalance(numSamples);
        meterTrans.store(extractor.getTransientMeterLevel(), std::memory_order_relaxed);
        meterSust.store(extractor.getSustainMeterLevel(), std::memory_order_relaxed);

        // Everything from here on uses the delayed input, so it stays in time with the Attack and
        // Body streams when lookahead is on
        inL = dryBufferL.data();
        inR = dryBufferR.data();

        // Apply Filter Bank Modulations
        const ModDest fFreqDests[3] = { ModDest::Filt1Freq, ModDest::Filt2Freq, ModDest::Filt3Freq };
        const ModDest fQDests[3]    = { ModDest::Filt1Q, ModDest::Filt2Q, ModDest::Filt3Q };
        const ModDest fGainDests[3] = { ModDest::Filt1Gain, ModDest::Filt2Gain, ModDest::Filt3Gain };
        const ModDest fDrDests[3]   = { ModDest::Filt1Drive, ModDest::Filt2Drive, ModDest::Filt3Drive };

        for (int b = 0; b < 3; ++b)
        {
            const float mFreq = modEngine.getOffset(fFreqDests[b]);
            const float mQ    = modEngine.getOffset(fQDests[b]);
            const float mGain = modEngine.getOffset(fGainDests[b]);
            const float mDr   = modEngine.getOffset(fDrDests[b]);

            const float moddedFreq = std::clamp(baseFilterFreq[b] * std::pow(2.0f, mFreq * 3.0f), 20.0f, 20000.0f);
            const float moddedQ    = std::clamp(baseFilterQ[b] + mQ * 5.0f, 0.1f, 10.0f);
            const float moddedGain = std::clamp(baseFilterGain[b] + mGain * 18.0f, -18.0f, 18.0f);
            const float moddedDr   = std::clamp(baseFilterDrive[b] + mDr * 2.0f, 1.0f, 4.0f);

            filterBank.setFilterParameters(b, baseFilterType[b], moddedFreq, moddedQ, moddedGain, moddedDr,
                                           baseFilterBypass[b], baseFilterSolo[b], baseFilterMute[b]);
        }

        // Run 3-Band ZDF Filter Bank
        filterBank.process(inL, (numChannels > 1) ? inR : nullptr, numSamples,
                           filt1BufferL.data(), filt1BufferR.data(),
                           filt2BufferL.data(), filt2BufferR.data(),
                           filt3BufferL.data(), filt3BufferR.data());

        // Run Mid/Side Splitter
        midSideSplitter.process(inL, (numChannels > 1) ? inR : nullptr,
                                leftBufferL.data(), leftBufferR.data(),
                                rightBufferL.data(), rightBufferR.data(),
                                midBufferL.data(), midBufferR.data(),
                                sideBufferL.data(), sideBufferR.data(),
                                numSamples);

        // Run Dynamic Splitter (Loud vs Quiet)
        dynamicSplitter.process(inL, (numChannels > 1) ? inR : nullptr,
                                dynHighBufferL.data(), dynHighBufferR.data(),
                                dynLowBufferL.data(), dynLowBufferR.data(),
                                numSamples,
                                sidechain ? sidechain[0] : nullptr, sidechain ? sidechain[1] : nullptr);

        // Run Spectral & Harmonic Decomposition
        if (useFrames)
        {
            const float* const undelayed[2] = { frameBuffers[4].data(), frameBuffers[5].data() };
            float* const harmonic[2] = { harmonicBufferL.data(), harmonicBufferR.data() };
            frameSplitter.process(undelayed, harmonic, numSamples);
            for (int i = 0; i < numSamples; ++i)
            {
                noiseBufferL[i] = inL[i] - harmonicBufferL[i];
                noiseBufferR[i] = inR[i] - harmonicBufferR[i];
            }
        }
        else
        {
            spectralSplitter.process(inL, (numChannels > 1) ? inR : nullptr,
                                     harmonicBufferL.data(), harmonicBufferR.data(),
                                     noiseBufferL.data(), noiseBufferR.data(),
                                     numSamples);
        }

        // Run Phase & Spatial Splitting
        phaseSpatialSplitter.process(inL, (numChannels > 1) ? inR : nullptr,
                                     inPhaseBufferL.data(), inPhaseBufferR.data(),
                                     spatialBufferL.data(), spatialBufferR.data(),
                                     numSamples);

        const bool watched = display.isWatched();
        if (watched)
            showSplits(inL, inR, numSamples);

        // Clear Output Bus Accumulators
        std::fill(bus1AccumL.begin(), bus1AccumL.begin() + numSamples, 0.0f);
        std::fill(bus1AccumR.begin(), bus1AccumR.begin() + numSamples, 0.0f);
        std::fill(bus2AccumL.begin(), bus2AccumL.begin() + numSamples, 0.0f);
        std::fill(bus2AccumR.begin(), bus2AccumR.begin() + numSamples, 0.0f);
        std::fill(bus3AccumL.begin(), bus3AccumL.begin() + numSamples, 0.0f);
        std::fill(bus3AccumR.begin(), bus3AccumR.begin() + numSamples, 0.0f);
        std::fill(bus4AccumL.begin(), bus4AccumL.begin() + numSamples, 0.0f);
        std::fill(bus4AccumR.begin(), bus4AccumR.begin() + numSamples, 0.0f);

        // Populate root input feeds for each slot (choices 1..16)
        for (int s = 0; s < 8; ++s)
        {
            const int inChoice = slotInputSources[s];
            if (inChoice >= 1 && inChoice <= 16)
            {
                const auto [rootL, rootR] = getSplit(inChoice, inL, inR);
                std::copy_n(rootL, numSamples, modularSlotBufferL[s].begin());
                std::copy_n(rootR, numSamples, modularSlotBufferR[s].begin());
            }
            else
            {
                // Disconnected (0) or Inter-slot (17..24, populated in topological execution order)
                std::fill_n(modularSlotBufferL[s].begin(), numSamples, 0.0f);
                std::fill_n(modularSlotBufferR[s].begin(), numSamples, 0.0f);
            }
        }

        // Advance Modulation Engine with audio envelope tracking
        modEngine.processBlock(inL, (numChannels > 1) ? inR : nullptr,
                               transBufferL.data(), transBufferR.data(),
                               sustBufferL.data(), sustBufferR.data(),
                               filt1BufferL.data(), filt1BufferR.data(),
                               filt2BufferL.data(), filt2BufferR.data(),
                               filt3BufferL.data(), filt3BufferR.data(),
                               leftBufferL.data(), leftBufferR.data(),
                               rightBufferL.data(), rightBufferR.data(),
                               midBufferL.data(), midBufferR.data(),
                               sideBufferL.data(), sideBufferR.data(),
                               dynHighBufferL.data(), dynHighBufferR.data(),
                               dynLowBufferL.data(), dynLowBufferR.data(),
                               harmonicBufferL.data(), harmonicBufferR.data(),
                               noiseBufferL.data(), noiseBufferR.data(),
                               inPhaseBufferL.data(), inPhaseBufferR.data(),
                               spatialBufferL.data(), spatialBufferR.data(),
                               numSamples);

        int bus1Feeds = 0, bus2Feeds = 0, bus3Feeds = 0, bus4Feeds = 0;
        auto execOrder = getTopologicalExecutionOrder();

        // Process each slot in topological dependency order
        for (int s : execOrder)
        {
            EffectSlot& slot = (s < 4) ? transientChain.getSlot(s) : sustainChain.getSlot(s - 4);

            // Pull input from upstream slot if configured as Inter-Slot (17..24)
            if (slotInputSources[s] >= 17 && slotInputSources[s] <= 24)
            {
                int upSlot = slotInputSources[s] - 17;
                if (upSlot >= 0 && upSlot < 8)
                {
                    std::copy_n(modularSlotBufferL[upSlot].begin(), numSamples, modularSlotBufferL[s].begin());
                    std::copy_n(modularSlotBufferR[upSlot].begin(), numSamples, modularSlotBufferR[s].begin());
                }
            }

            if (watched)
                display.setSlotIn(s, DisplayFeed::peak(modularSlotBufferL[s].data(), modularSlotBufferR[s].data(), numSamples));

            if (slot.getBypassed())
            {
                if (watched)
                    display.setSlotOut(s, 0.0f);
                std::fill(modularSlotBufferL[s].begin(), modularSlotBufferL[s].begin() + numSamples, 0.0f);
                std::fill(modularSlotBufferR[s].begin(), modularSlotBufferR[s].begin() + numSamples, 0.0f);
                continue;
            }

            slot.process(modularSlotBufferL[s].data(), modularSlotBufferR[s].data(), numSamples);
            if (watched)
                display.setSlotOut(s, DisplayFeed::peak(modularSlotBufferL[s].data(), modularSlotBufferR[s].data(), numSamples));

            const int dest = slotDestinations[s];
            const float* outSlotL = modularSlotBufferL[s].data();
            const float* outSlotR = modularSlotBufferR[s].data();

            switch (dest)
            {
                case 0: // Disconnected
                    break;
                case 1: // Bus 1 (Main Out)
                    bus1Feeds++;
                    for (int i = 0; i < numSamples; ++i) { bus1AccumL[i] += outSlotL[i]; bus1AccumR[i] += outSlotR[i]; }
                    break;
                case 2: // Bus 2 (Aux 1 Out)
                    bus2Feeds++;
                    for (int i = 0; i < numSamples; ++i) { bus2AccumL[i] += outSlotL[i]; bus2AccumR[i] += outSlotR[i]; }
                    break;
                case 3: // Bus 3 (Aux 2 Out)
                    bus3Feeds++;
                    for (int i = 0; i < numSamples; ++i) { bus3AccumL[i] += outSlotL[i]; bus3AccumR[i] += outSlotR[i]; }
                    break;
                case 4: // Bus 4 (Aux 3 Out)
                    bus4Feeds++;
                    for (int i = 0; i < numSamples; ++i) { bus4AccumL[i] += outSlotL[i]; bus4AccumR[i] += outSlotR[i]; }
                    break;
                case 5: // All Buses (1+2+3+4)
                    bus1Feeds++; bus2Feeds++; bus3Feeds++; bus4Feeds++;
                    for (int i = 0; i < numSamples; ++i)
                    {
                        bus1AccumL[i] += outSlotL[i]; bus1AccumR[i] += outSlotR[i];
                        bus2AccumL[i] += outSlotL[i]; bus2AccumR[i] += outSlotR[i];
                        bus3AccumL[i] += outSlotL[i]; bus3AccumR[i] += outSlotR[i];
                        bus4AccumL[i] += outSlotL[i]; bus4AccumR[i] += outSlotR[i];
                    }
                    break;
                case 6: // Next Slot
                    if (s < 7)
                    {
                        for (int i = 0; i < numSamples; ++i)
                        {
                            modularSlotBufferL[s + 1][i] += outSlotL[i];
                            modularSlotBufferR[s + 1][i] += outSlotR[i];
                        }
                    }
                    else
                    {
                        bus1Feeds++;
                        for (int i = 0; i < numSamples; ++i) { bus1AccumL[i] += outSlotL[i]; bus1AccumR[i] += outSlotR[i]; }
                    }
                    break;
                default: // -> Slot 1..8 (7..14)
                    if (dest >= 7 && dest <= 14)
                    {
                        int targetSlot = dest - 7;
                        if (targetSlot != s && !wouldCreateCycle(s, targetSlot))
                        {
                            for (int i = 0; i < numSamples; ++i)
                            {
                                modularSlotBufferL[targetSlot][i] += outSlotL[i];
                                modularSlotBufferR[targetSlot][i] += outSlotR[i];
                            }
                        }
                        else
                        {
                            bus1Feeds++;
                            for (int i = 0; i < numSamples; ++i) { bus1AccumL[i] += outSlotL[i]; bus1AccumR[i] += outSlotR[i]; }
                        }
                    }
                    break;
            }
        }

        // Headroom normalization per bus
        auto normalizeBus = [numSamples](std::vector<float>& accL, std::vector<float>& accR, int count)
        {
            if (count > 1)
            {
                const float norm = 1.0f / std::sqrt(static_cast<float>(count));
                for (int i = 0; i < numSamples; ++i) { accL[i] *= norm; accR[i] *= norm; }
            }
        };

        normalizeBus(bus1AccumL, bus1AccumR, bus1Feeds);
        normalizeBus(bus2AccumL, bus2AccumR, bus2Feeds);
        normalizeBus(bus3AccumL, bus3AccumR, bus3Feeds);
        normalizeBus(bus4AccumL, bus4AccumR, bus4Feeds);

        const bool hasAuxBuses = (aux1Buffer != nullptr || aux2Buffer != nullptr || aux3Buffer != nullptr);

        if (outputMode == OutputMode::SplitDirect)
        {
            std::copy_n(transBufferL.data(), numSamples, bus1AccumL.data());
            std::copy_n(transBufferR.data(), numSamples, bus1AccumR.data());
            std::copy_n(sustBufferL.data(), numSamples, bus2AccumL.data());
            std::copy_n(sustBufferR.data(), numSamples, bus2AccumR.data());
            for (auto* bus : { &bus3AccumL, &bus3AccumR, &bus4AccumL, &bus4AccumR })
                std::fill_n(bus->data(), numSamples, 0.0f);
        }

        // Sum all 4 buses into Bus 1 when the host has no other outputs on, or when asked to
        const bool sumToMain = !hasAuxBuses || outputMode == OutputMode::StereoMix;
        if (sumToMain)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                bus1AccumL[i] += bus2AccumL[i] + bus3AccumL[i] + bus4AccumL[i];
                bus1AccumR[i] += bus2AccumR[i] + bus3AccumR[i] + bus4AccumR[i];
            }
        }

        // Listen replaces everything with one split
        if (listenSplit > 0)
        {
            const auto [splitL, splitR] = getSplit(listenSplit + 1, inL, inR);
            std::copy_n(splitL, numSamples, bus1AccumL.data());
            std::copy_n(splitR, numSamples, bus1AccumR.data());
        }
        if (sumToMain || listenSplit > 0)
            for (auto* bus : { &bus2AccumL, &bus2AccumR, &bus3AccumL, &bus3AccumR, &bus4AccumL, &bus4AccumR })
                std::fill_n(bus->data(), numSamples, 0.0f);

        // Split Direct and Listen are heard as they are: dry signal would only be mixed back in
        const float wetMix = (outputMode == OutputMode::SplitDirect || listenSplit > 0) ? 1.0f : masterDryWet;
        const float dryMix = 1.0f - wetMix;
        const float matchTarget = updateLoudnessMatch(numSamples);
        const float matchStep = (matchTarget - matchGain) / static_cast<float>(numSamples);
        const float differenceDry = (outputDifference && listenSplit == 0) ? 1.0f : 0.0f;

        float* outMainL = mainBuffer.getWritePointer(0);
        float* outMainR = (numChannels > 1) ? mainBuffer.getWritePointer(1) : outMainL;

        float peakIn = 0.0f;
        float peakOut = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float drySampleL = dryBufferL[i];
            const float drySampleR = dryBufferR[i];

            // Master Dry/Wet & Gain for Bus 1 (Main)
            matchGain += matchStep;
            const float wetGain = wetMix * matchGain;
            const float dryGain = dryMix - differenceDry;
            float finalL = (drySampleL * dryGain + bus1AccumL[i] * wetGain) * masterGainLinear;
            float finalR = (drySampleR * dryGain + bus1AccumR[i] * wetGain) * masterGainLinear;

            if (enableLimiter)
            {
                finalL = std::tanh(finalL);
                finalR = std::tanh(finalR);
            }

            outMainL[i] = finalL;
            if (numChannels > 1) outMainR[i] = finalR;

            peakIn = std::max(peakIn, (std::abs(drySampleL) + std::abs(drySampleR)) * 0.5f);
            peakOut = std::max(peakOut, (std::abs(finalL) + std::abs(finalR)) * 0.5f);

            if ((i % 4) == 0)
            {
                int wIdx = visWriteIndex.load(std::memory_order_relaxed);
                visRingBuffer[wIdx] = {
                    (drySampleL + drySampleR) * 0.5f,
                    (transBufferL[i] + transBufferR[i]) * 0.5f,
                    (sustBufferL[i] + sustBufferR[i]) * 0.5f,
                    (finalL + finalR) * 0.5f
                };
                visWriteIndex.store((wIdx + 1) % VisualizerBufferSize, std::memory_order_relaxed);
            }
        }

        matchGain = matchTarget;
        matchGainShown.store(matchTarget, std::memory_order_relaxed);

        // Render Aux Buses if DAW requested them
        auto renderAuxBus = [numSamples, this](juce::AudioBuffer<float>* buf, const std::vector<float>& accL, const std::vector<float>& accR)
        {
            if (buf == nullptr) return;
            float* wL = buf->getWritePointer(0);
            float* wR = (buf->getNumChannels() > 1) ? buf->getWritePointer(1) : wL;
            for (int i = 0; i < numSamples; ++i)
            {
                float aL = accL[i] * masterGainLinear;
                float aR = accR[i] * masterGainLinear;
                if (enableLimiter) { aL = std::tanh(aL); aR = std::tanh(aR); }
                wL[i] = aL;
                if (wR) wR[i] = aR;
            }
        };

        renderAuxBus(aux1Buffer, bus2AccumL, bus2AccumR);
        renderAuxBus(aux2Buffer, bus3AccumL, bus3AccumR);
        renderAuxBus(aux3Buffer, bus4AccumL, bus4AccumR);

        meterInput.store(peakIn, std::memory_order_relaxed);
        meterOutput.store(peakOut, std::memory_order_relaxed);
    }

    DisplayFeed& getDisplay() noexcept { return display; }
    TransientExtractor& getExtractor() noexcept { return extractor; }
    FilterBank3& getFilterBank() noexcept { return filterBank; }
    EffectChain& getTransientChain() noexcept { return transientChain; }
    EffectChain& getSustainChain() noexcept { return sustainChain; }
    ModEngine& getModEngine() noexcept { return modEngine; }

    float getInputMeterLevel() const noexcept { return meterInput.load(std::memory_order_relaxed); }
    float getOutputMeterLevel() const noexcept { return meterOutput.load(std::memory_order_relaxed); }
    float getTransMeterLevel() const noexcept { return meterTrans.load(std::memory_order_relaxed); }
    float getSustMeterLevel() const noexcept { return meterSust.load(std::memory_order_relaxed); }

    const std::vector<VisualizerPoint>& getVisualizerPoints() const noexcept { return visRingBuffer; }
    void getVisualizerSnapshot(std::vector<VisualizerPoint>& outSnapshot) const { outSnapshot = visRingBuffer; }
    int getVisualizerWriteIndex() const noexcept { return visWriteIndex.load(std::memory_order_relaxed); }

private:
    /** The left and right signal of a slot source, 1 (Stereo In) to 16 (Spatial) */
    std::pair<const float*, const float*> getSplit(int choice, const float* inL, const float* inR) const noexcept
    {
        switch (choice)
        {
            case 2:  return { transBufferL.data(), transBufferR.data() };
            case 3:  return { sustBufferL.data(), sustBufferR.data() };
            case 4:  return { filt1BufferL.data(), filt1BufferR.data() };
            case 5:  return { filt2BufferL.data(), filt2BufferR.data() };
            case 6:  return { filt3BufferL.data(), filt3BufferR.data() };
            case 7:  return { leftBufferL.data(), leftBufferR.data() };
            case 8:  return { rightBufferL.data(), rightBufferR.data() };
            case 9:  return { midBufferL.data(), midBufferR.data() };
            case 10: return { sideBufferL.data(), sideBufferR.data() };
            case 11: return { dynHighBufferL.data(), dynHighBufferR.data() };
            case 12: return { dynLowBufferL.data(), dynLowBufferR.data() };
            case 13: return { harmonicBufferL.data(), harmonicBufferR.data() };
            case 14: return { noiseBufferL.data(), noiseBufferR.data() };
            case 15: return { inPhaseBufferL.data(), inPhaseBufferR.data() };
            case 16: return { spatialBufferL.data(), spatialBufferR.data() };
            default: return { inL, inR };
        }
    }

    void showSplits(const float* inL, const float* inR, int numSamples) noexcept
    {
        display.beginBlock(numSamples);
        std::array<float, DisplayFeed::numSplits> levels {};
        for (int choice = 1; choice < DisplayFeed::numSplits; ++choice)
        {
            const auto [l, r] = getSplit(choice, inL, inR);
            levels[static_cast<size_t>(choice)] = DisplayFeed::peak(l, r, numSamples);
            display.setSplit(choice, levels[static_cast<size_t>(choice)]);
        }
        display.addSound(inL, inR, harmonicBufferL.data(), noiseBufferL.data(), numSamples);
        display.addHistory({ levels[1], levels[2], levels[3], levels[11], levels[12], dynamicSplitter.getLevel(), phaseSpatialSplitter.getCorrelation() }, numSamples);
    }

    void resetFrameSplitter() noexcept
    {
        frameSplitter.reset();
        for (auto& line : frameDelay)
            std::fill(line.begin(), line.end(), 0.0f);
        frameDelayPos = 0;
    }

    /** Fills frameBuffers: 0 and 1 are the input as late as the frame splitter's output, 2 and 3 the sidechain, and
        4 and 5 the input for the frame splitter, which is only as late as the lookahead */
    void delayForFrames(const float* inL, const float* inR, const float* const* sidechain, int numSamples) noexcept
    {
        const float* const in[4] = { inL, inR, sidechain ? sidechain[0] : nullptr, sidechain ? sidechain[1] : nullptr };
        const int length = static_cast<int>(frameDelay[0].size());
        const int late = frameSplitter.getLatencySamples(), lookahead = getLookaheadSamples();
        for (int c = 0; c < 4; ++c)
        {
            int pos = frameDelayPos;
            for (int i = 0; i < numSamples; ++i)
            {
                frameDelay[c][pos] = in[c] ? in[c][i] : 0.0f;
                frameBuffers[c][i] = frameDelay[c][(pos + length - late) % length];
                if (c < 2)
                    frameBuffers[4 + c][i] = frameDelay[c][(pos + length - lookahead) % length];
                if (++pos == length)
                    pos = 0;
            }
            if (c == 3)
                frameDelayPos = pos;
        }
        delayedSidechain[0] = frameBuffers[2].data();
        delayedSidechain[1] = sidechain && sidechain[1] ? frameBuffers[3].data() : nullptr;
    }

    /** Follows the average power of the input and the processed sound over about a second, and returns the
        gain that makes them equal. Holds its value in silence. */
    float updateLoudnessMatch(int numSamples) noexcept
    {
        if (!loudnessMatch || listenSplit > 0)
        {
            matchDryPower = matchWetPower = 0.0;
            return 1.0f;
        }

        double dry = 0.0, wet = 0.0;
        for (int i = 0; i < numSamples; ++i)
        {
            dry += dryBufferL[i] * dryBufferL[i] + dryBufferR[i] * dryBufferR[i];
            wet += bus1AccumL[i] * bus1AccumL[i] + bus1AccumR[i] * bus1AccumR[i];
        }
        const double blockTime = numSamples / currentSampleRate;
        if (dry / numSamples > 1.0e-7)
        {
            const double keep = std::exp(-blockTime / 0.8);
            matchDryPower += (dry - matchDryPower * numSamples) * (1.0 - keep) / numSamples;
            matchWetPower += (wet - matchWetPower * numSamples) * (1.0 - keep) / numSamples;
        }
        if (matchDryPower < 1.0e-9 || matchWetPower < 1.0e-9)
            return matchGain;

        const float wanted = std::clamp(static_cast<float>(std::sqrt(matchDryPower / matchWetPower)), 0.0631f, 15.85f);
        return matchGain + (wanted - matchGain) * static_cast<float>(1.0 - std::exp(-blockTime / 0.15));
    }

    using SlotLinks = std::array<uint8_t, 8>; // for each slot, one bit per slot it feeds

    SlotLinks getSlotLinks() const noexcept
    {
        SlotLinks links {};
        const auto link = [&links](int from, int to)
        {
            if (from != to)
                links[static_cast<size_t>(from)] |= static_cast<uint8_t>(1u << to);
        };

        for (int s = 0; s < 8; ++s)
        {
            const int source = slotInputSources[s];
            if (source >= 17 && source <= 24) // from slot 1..8
                link(source - 17, s);

            const int dest = slotDestinations[s];
            if (dest >= 7 && dest <= 14) // to slot 1..8
                link(s, dest - 7);
            else if (dest == 6 && s < 7) // to the next slot
                link(s, s + 1);
        }
        return links;
    }

    /** Fills order and returns how many slots could be placed; the rest, which feed each other in a
        loop, follow in number order */
    static int sortSlots(const SlotLinks& links, std::array<int, 8>& order) noexcept
    {
        uint32_t placed = 0;
        int count = 0;
        for (bool progress = true; progress;)
        {
            progress = false;
            for (int s = 0; s < 8; ++s)
            {
                if ((placed >> s) & 1u) continue;

                bool waiting = false;
                for (int from = 0; from < 8; ++from)
                    waiting = waiting || (!((placed >> from) & 1u) && ((links[static_cast<size_t>(from)] >> s) & 1u));
                if (waiting) continue;

                placed |= 1u << s;
                order[static_cast<size_t>(count++)] = s;
                progress = true;
            }
        }

        const int sorted = count;
        for (int s = 0; s < 8; ++s)
            if (!((placed >> s) & 1u))
                order[static_cast<size_t>(count++)] = s;
        return sorted;
    }

    /** Split Balance: -1 keeps only the Attack stream, 1 only the Body stream, 0 both in full */
    void applySplitBalance(int numSamples) noexcept
    {
        const auto apply = [numSamples](std::vector<float>& left, std::vector<float>& right, float& level, float target)
        {
            if (level == 1.0f && target == 1.0f) return;

            const float step = (target - level) / static_cast<float>(numSamples);
            for (int i = 0; i < numSamples; ++i)
            {
                level += step;
                left[i] *= level;
                right[i] *= level;
            }
            level = target;
        };
        apply(transBufferL, transBufferR, smoothedTransLevel, transientAudible ? std::min(1.0f, 1.0f - masterBalance) : 0.0f);
        apply(sustBufferL, sustBufferR, smoothedSustLevel, sustainAudible ? std::min(1.0f, 1.0f + masterBalance) : 0.0f);
    }

    double currentSampleRate = 48000.0;
    int currentMaxBlockSize = 512;
    int currentEngineMode = 0;

    TransientExtractor extractor;
    FilterBank3 filterBank;
    MidSideSplitter midSideSplitter;
    DynamicSplitter dynamicSplitter;
    SpectralHarmonicSplitter spectralSplitter;
    PhaseSpatialSplitter phaseSpatialSplitter;

    EffectChain transientChain;
    EffectChain sustainChain;
    ModEngine modEngine;

    float baseAttackMs = 15.0f;
    float baseReleaseMs = 80.0f;
    float baseSensitivity = 0.5f;
    float baseThresholdDb = -24.0f;
    DetectionMode currentDetectionMode = DetectionMode::Transient;
    float currentLookaheadMs = 0.0f;

    std::array<FilterBankType, 3> baseFilterType = { FilterBankType::LowPass12, FilterBankType::BandPass, FilterBankType::HighPass12 };
    std::array<float, 3> baseFilterFreq = { 250.0f, 1500.0f, 5000.0f };
    std::array<float, 3> baseFilterQ = { 0.707f, 1.0f, 0.707f };
    std::array<float, 3> baseFilterGain = { 0.0f, 0.0f, 0.0f };
    std::array<float, 3> baseFilterDrive = { 1.0f, 1.0f, 1.0f };
    std::array<bool, 3> baseFilterBypass = { false, false, false };
    std::array<bool, 3> baseFilterSolo = { false, false, false };
    std::array<bool, 3> baseFilterMute = { false, false, false };

    float transGainDb = 0.0f;
    float sustGainDb = 0.0f;
    float transientPan = 0.0f;
    float sustainPan = 0.0f;
    bool transientAudible = true;
    bool sustainAudible = true;
    float smoothedTransLevel = 1.0f;
    float smoothedSustLevel = 1.0f;

    std::array<int, 8> slotInputSources;
    std::array<int, 8> slotDestinations;

    float masterBalance = 0.0f;
    float masterDryWet = 1.0f;
    float masterGainLinear = 1.0f;
    bool enableLimiter = true;

    OutputMode outputMode = OutputMode::Auto;
    int listenSplit = 0;
    bool loudnessMatch = false;
    bool outputDifference = false;
    double matchDryPower = 0.0;
    double matchWetPower = 0.0;
    float matchGain = 1.0f;
    std::atomic<float> matchGainShown { 1.0f };

    std::vector<float> dryBufferL, dryBufferR;
    std::vector<float> transBufferL, transBufferR;
    std::vector<float> sustBufferL, sustBufferR;
    std::vector<float> filt1BufferL, filt1BufferR;
    std::vector<float> filt2BufferL, filt2BufferR;
    std::vector<float> filt3BufferL, filt3BufferR;
    std::vector<float> leftBufferL, leftBufferR;
    std::vector<float> rightBufferL, rightBufferR;
    std::vector<float> midBufferL, midBufferR;
    std::vector<float> sideBufferL, sideBufferR;
    std::vector<float> dynHighBufferL, dynHighBufferR;
    std::vector<float> dynLowBufferL, dynLowBufferR;
    std::vector<float> harmonicBufferL, harmonicBufferR;
    std::vector<float> noiseBufferL, noiseBufferR;
    std::vector<float> inPhaseBufferL, inPhaseBufferR;
    std::vector<float> spatialBufferL, spatialBufferR;
    std::array<std::vector<float>, 8> modularSlotBufferL;
    std::array<std::vector<float>, 8> modularSlotBufferR;

    std::vector<float> bus1AccumL, bus1AccumR;
    std::vector<float> bus2AccumL, bus2AccumR;
    std::vector<float> bus3AccumL, bus3AccumR;
    std::vector<float> bus4AccumL, bus4AccumR;

    std::atomic<float> meterInput { 0.0f };

    SpectralFrameSplitter frameSplitter;
    std::atomic<bool> highQualitySpectral { false };
    bool framesRunning = false;
    std::array<std::vector<float>, 4> frameDelay;
    std::array<std::vector<float>, 6> frameBuffers;
    int frameDelayPos = 0;
    const float* delayedSidechain[2] {};
    std::atomic<float> meterOutput { 0.0f };
    std::atomic<float> meterTrans { 0.0f };
    std::atomic<float> meterSust { 0.0f };

    std::vector<VisualizerPoint> visRingBuffer;
    std::atomic<int> visWriteIndex { 0 };
    DisplayFeed display;
};
