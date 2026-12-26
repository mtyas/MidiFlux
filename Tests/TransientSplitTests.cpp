#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "ABCompareTest.h"
#include "UndoTest.h"
#include "PresetBoxTest.h"
#include "../Source/TransientSplit/Parameters/SavedState.h"
#include "../Source/TransientSplit/DSP/TransientExtractor.h"
#include "../Source/TransientSplit/DSP/EffectChain.h"
#include "../Source/TransientSplit/DSP/TransientSplitEngine.h"
#include "../Source/TransientSplit/DSP/Modulation/ModLFO.h"
#include "../Source/TransientSplit/DSP/Modulation/ModEnvelopeFollower.h"
#include "../Source/TransientSplit/DSP/Modulation/ModTuringMachine.h"
#include "../Source/TransientSplit/DSP/Modulation/ModMatrix.h"
#include "../Source/TransientSplit/DSP/Modulation/ModEngine.h"
#include "../Source/TransientSplit/DSP/Effects/ReverbShimmerEffect.h"
#include "../Source/TransientSplit/DSP/Effects/DelayTapeEchoEffect.h"
#include "../Source/TransientSplit/DSP/Effects/TapeEffect.h"
#include "../Source/TransientSplit/DSP/Effects/DelayStereoEffect.h"
#include "../Source/TransientSplit/DSP/Effects/DelayPingPongEffect.h"
#include "../Source/TransientSplit/Parameters/ParameterIDs.h"
#include "../Source/TransientSplit/Presets/FactoryPresets.h"
#include "../Source/TransientSplit/TransientSplitProcessor.h"
#include <iostream>
#include "AllocationCounter.h"
#include <cassert>
#include <functional>
#include <cmath>

void testTransientExtractorComplementarySum()
{
    std::cout << "[TEST] TransientExtractor Complementary Sum Reconstruction... ";

    TransientExtractor extractor;
    extractor.prepare(48000.0, 512);

    extractor.setParameters(
        20.0f,  // attackMs
        150.0f, // releaseMs
        1.0f,   // sensitivity
        -30.0f, // thresholdDb
        DetectionMode::Transient,
        64,     // lookahead
        0.0f,   // transGainDb
        0.0f,   // sustGainDb
        0.0f,   // transPan
        0.0f,   // sustPan
        SplitSoloMode::Normal
    );

    const int numSamples = 1024;
    std::vector<float> inL(numSamples, 0.0f);
    std::vector<float> inR(numSamples, 0.0f);
    std::vector<float> tL(numSamples, 0.0f);
    std::vector<float> tR(numSamples, 0.0f);
    std::vector<float> sL(numSamples, 0.0f);
    std::vector<float> sR(numSamples, 0.0f);
    std::vector<float> dryL(numSamples, 0.0f);
    std::vector<float> dryR(numSamples, 0.0f);

    for (int i = 0; i < numSamples; ++i)
    {
        float env = std::exp(-static_cast<float>(i) * 0.005f);
        float spike = (i == 100 || i == 300 || i == 600) ? 0.9f : 0.0f;
        float sig = std::sin(static_cast<float>(i) * 0.1f) * env * 0.5f + spike;
        inL[i] = sig;
        inR[i] = sig * 0.8f;
    }

    extractor.process(inL.data(), inR.data(), tL.data(), tR.data(), sL.data(), sR.data(), numSamples, dryL.data(), dryR.data());

    for (int i = 70; i < numSamples - 10; ++i)
    {
        const float sumL = tL[i] + sL[i];
        const float sumR = tR[i] + sR[i];

        const float delayedInL = inL[i - 64];
        const float delayedInR = inR[i - 64];

        const float diffL = std::abs(sumL - delayedInL);
        const float diffR = std::abs(sumR - delayedInR);

        if (diffL > 0.01f || diffR > 0.01f)
        {
            std::cerr << "Mismatch at sample " << i << ": sumL=" << sumL << " delayedInL=" << delayedInL << " diff=" << diffL << std::endl;
            assert(false);
        }

        assert(std::abs(dryL[i] - delayedInL) < 1e-5f);
        assert(std::abs(dryR[i] - delayedInR) < 1e-5f);
    }

    std::cout << "PASSED!" << std::endl;
}

void testChannelDryLevelDirectPassAndSlotInGains()
{
    std::cout << "[TEST] Master Dry/Wet Crossfade & Gating... ";

    TransientSplitEngine engine;
    engine.prepare(48000.0, 256);
    engine.setEngineMode(0); // Split Mode

    // 1. When all slots are bypassed and Master Dry/Wet is 100% Wet (1.0), output is silence
    engine.setMasterParameters(0.0f, 1.0f, 0.0f, false);
    juce::AudioBuffer<float> buf(2, 256);
    for (int i = 0; i < 256; ++i)
    {
        buf.setSample(0, i, 0.5f);
        buf.setSample(1, i, 0.5f);
    }
    engine.process(buf);
    for (int i = 0; i < 256; ++i)
        assert(std::abs(buf.getSample(0, i)) < 1e-4f);

    // 2. When Master Dry/Wet is 100% Dry (0.0), dry audio passes cleanly
    engine.setMasterParameters(0.0f, 0.0f, 0.0f, false);
    for (int i = 0; i < 256; ++i)
    {
        buf.setSample(0, i, 0.5f);
        buf.setSample(1, i, 0.5f);
    }
    engine.process(buf);
    for (int i = 0; i < 256; ++i)
        assert(std::abs(buf.getSample(0, i) - 0.5f) < 1e-3f);

    std::cout << "PASSED!" << std::endl;
}

void testModularSlotBypassMutingAndActiveRouting()
{
    std::cout << "[TEST] Modular FX Mode Bypassed Slots Mute & Active Slots Route... ";

    for (int testSlot = 0; testSlot < 8; ++testSlot)
    {
        TransientSplitEngine engine;
        engine.prepare(48000.0, 256);
        engine.setEngineMode(1); // Modular FX
        engine.setMasterParameters(0.0f, 1.0f, 0.0f, false);
        engine.setChannelGains(0.0f, 0.0f); // Unity bank gains

        EffectChain& chain = (testSlot < 4) ? engine.getTransientChain() : engine.getSustainChain();
        const int slotInChain = (testSlot < 4) ? testSlot : (testSlot - 4);

        // 1. When testSlot is switched off, it must output silence
        chain.setSlotBypass(slotInChain, true);
        engine.setSlotInputSource(testSlot, 1); // Stereo In (1)
        engine.setSlotRouting(testSlot, 1);     // Bus 1 Main Out (1)

        juce::AudioBuffer<float> buf(2, 256);
        for (int i = 0; i < 256; ++i)
        {
            buf.setSample(0, i, 0.5f);
            buf.setSample(1, i, 0.5f);
        }

        engine.process(buf);

        for (int i = 0; i < 256; ++i)
        {
            const float outVal = buf.getSample(0, i);
            assert(std::abs(outVal) < 1e-5f); // Bypassed slot is muted
        }

        // 2. When testSlot is active (e.g. Overdrive), it outputs audio
        chain.setSlotBypass(slotInChain, false);
        chain.setSlotType(slotInChain, EffectType::Overdrive);
        chain.setSlotParameters(slotInChain, 0.5f, 0.5f, 0.0f, 0.0f, 0.5f, 1.0f);

        for (int i = 0; i < 256; ++i)
        {
            buf.setSample(0, i, 0.5f);
            buf.setSample(1, i, 0.5f);
        }

        engine.process(buf);

        for (int i = 0; i < 256; ++i)
        {
            const float outVal = buf.getSample(0, i);
            assert(std::abs(outVal) > 0.01f); // Active slot processes and routes sound
            assert(!std::isnan(outVal));
        }
    }

    std::cout << "PASSED!" << std::endl;
}

void testSlotInOutGainLevels()
{
    std::cout << "[TEST] Slot In & Out Gain Level Staging Controls... ";

    EffectSlot slot;
    slot.prepare(48000.0, 256);
    slot.setType(EffectType::Bypass); // In Bypass, In & Out gains still scale signal

    // Test unity gain (0 dB in, 0 dB out)
    slot.setLevels(0.0f, 0.0f);
    std::vector<float> bufL(256, 0.5f), bufR(256, 0.5f);
    slot.process(bufL.data(), bufR.data(), 256);
    assert(std::abs(bufL[0] - 0.5f) < 1e-5f);

    // Test -6 dB In Gain (0.501187x) and +6 dB Out Gain (1.99526x) -> Net ~1.0x
    slot.setLevels(-6.0206f, 6.0206f);
    std::fill(bufL.begin(), bufL.end(), 0.5f);
    slot.process(bufL.data(), bufR.data(), 256);
    assert(std::abs(bufL[0] - 0.5f) < 0.01f);

    // Test silence cutoff (<= -23.5 dB -> 0.0 linear)
    slot.setLevels(-24.0f, 0.0f);
    std::fill(bufL.begin(), bufL.end(), 0.5f);
    slot.process(bufL.data(), bufR.data(), 256);
    assert(bufL[0] == 0.0f);

    std::cout << "PASSED!" << std::endl;
}

void testDelayFeedbackDefaultsAndSafety()
{
    std::cout << "[TEST] Delay Feedback 0% Default & Safety Capping (<= 0.95)... ";

    // 1. Verify default param info for delays has Feedback = 0.0f
    assert(EffectSlot::getParamInfoForType(EffectType::DelayStereo, 1).defaultVal == 0.0f);
    assert(EffectSlot::getParamInfoForType(EffectType::DelayPingPong, 1).defaultVal == 0.0f);
    assert(EffectSlot::getParamInfoForType(EffectType::DelayTapeEcho, 1).defaultVal == 0.0f);

    // 2. Test safety under extreme input & max feedback
    DelayTapeEchoEffect tapeEcho;
    tapeEcho.prepare(48000.0, 256);
    tapeEcho.setParameters(0.2f, 1.0f, 0.5f, 0.5f, 0.5f, 1.0f); // Feedback knob at 1.0

    std::vector<float> bufL(256), bufR(256);
    for (int b = 0; b < 50; ++b)
    {
        for (int i = 0; i < 256; ++i)
        {
            bufL[i] = (b == 0 && i == 0) ? 1.0f : 0.0f; // Impulse
            bufR[i] = bufL[i];
        }

        tapeEcho.process(bufL.data(), bufR.data(), 256);

        for (int i = 0; i < 256; ++i)
        {
            assert(!std::isnan(bufL[i]));
            assert(!std::isinf(bufL[i]));
            assert(std::abs(bufL[i]) < 5.0f); // Bounded safely
        }
    }

    std::cout << "PASSED!" << std::endl;
}

void testArbitraryBackwardRoutingAndCyclePrevention()
{
    std::cout << "[TEST] Arbitrary Backward Inter-Slot Routing & Cycle Prevention... ";

    TransientSplitEngine engine;
    engine.prepare(48000.0, 256);
    engine.setEngineMode(1); // Modular FX

    // Self-routing cycle test
    assert(engine.wouldCreateCycle(2, 2) == true);

    // Chain: Slot 1 -> Slot 3 -> Slot 5
    engine.setSlotRouting(1, 7 + 3); // 1 -> 3
    engine.setSlotRouting(3, 7 + 5); // 3 -> 5

    // Routing 5 -> 1 would create 1 -> 3 -> 5 -> 1 cycle!
    assert(engine.wouldCreateCycle(5, 1) == true);
    // Routing 5 -> 3 would create 3 -> 5 -> 3 cycle!
    assert(engine.wouldCreateCycle(5, 3) == true);
    // Routing 5 -> 0 is valid!
    assert(engine.wouldCreateCycle(5, 0) == false);

    // Test Backward Routing Execution: Slot 6 -> Slot 2 -> Slot 0 -> Main Out
    engine.setSlotInputSource(6, 1); // Slot 6 <- Stereo In (1)
    engine.setSlotRouting(6, 7 + 2); // Slot 6 -> Slot 2 (backward!)
    engine.setSlotRouting(2, 7 + 0); // Slot 2 -> Slot 0 (backward!)
    engine.setSlotRouting(0, 1);     // Slot 0 -> Main Out (1)

    auto order = engine.getTopologicalExecutionOrder();
    auto it6 = std::find(order.begin(), order.end(), 6);
    auto it2 = std::find(order.begin(), order.end(), 2);
    auto it0 = std::find(order.begin(), order.end(), 0);

    assert(it6 < it2); // Slot 6 must execute before Slot 2
    assert(it2 < it0); // Slot 2 must execute before Slot 0

    // Set effects in the backward chain
    engine.getSustainChain().setSlotType(2, EffectType::Bitcrush); // Slot 6
    engine.getSustainChain().setSlotParameters(2, 0.5f, 0.5f, 0.0f, 0.0f, 0.5f, 1.0f);

    engine.getTransientChain().setSlotType(2, EffectType::Overdrive); // Slot 2
    engine.getTransientChain().setSlotParameters(2, 0.3f, 0.5f, 0.0f, 0.0f, 0.5f, 1.0f);

    engine.getTransientChain().setSlotType(0, EffectType::TapeSat); // Slot 0
    engine.getTransientChain().setSlotParameters(0, 0.4f, 0.5f, 0.0f, 0.0f, 0.5f, 1.0f);

    juce::AudioBuffer<float> buffer(2, 256);
    for (int i = 0; i < 256; ++i)
    {
        buffer.setSample(0, i, 0.3f);
        buffer.setSample(1, i, 0.3f);
    }

    engine.process(buffer);

    for (int i = 0; i < 256; ++i)
    {
        assert(!std::isnan(buffer.getSample(0, i)));
        assert(!std::isnan(buffer.getSample(1, i)));
    }

    std::cout << "PASSED!" << std::endl;
}

void testShimmerSemitonePitchShift()
{
    std::cout << "[TEST] Redesigned Dattorro Shimmer Reverb (-24 to +24 st)... ";

    ReverbShimmerEffect shimmer;
    shimmer.prepare(48000.0, 256);

    const std::vector<float> pitchKnobValues = { 0.0f, 0.25f, 0.5f, 0.6458f, 0.75f, 1.0f }; // -24st, -12st, 0st, +7st (5th), +12st, +24st

    for (float pVal : pitchKnobValues)
    {
        shimmer.reset();
        shimmer.setParameters(0.85f, pVal, 0.8f, 0.75f, 1.0f, 1.0f);

        std::vector<float> bufL(256), bufR(256);
        for (int b = 0; b < 20; ++b)
        {
            for (int i = 0; i < 256; ++i)
            {
                bufL[i] = (b == 0 && i == 0) ? 1.0f : 0.0f;
                bufR[i] = bufL[i];
            }

            shimmer.process(bufL.data(), bufR.data(), 256);

            for (int i = 0; i < 256; ++i)
            {
                assert(!std::isnan(bufL[i]));
                assert(!std::isnan(bufR[i]));
                assert(!std::isinf(bufL[i]));
                assert(!std::isinf(bufR[i]));
                assert(std::abs(bufL[i]) < 10.0f);
            }
        }
    }

    std::cout << "PASSED!" << std::endl;
}

void testDryWetPhaseCoherence()
{
    std::cout << "[TEST] Master Dry/Wet Phase Coherence Across All Mix Values... ";

    TransientSplitEngine engine;
    engine.prepare(48000.0, 256);

    const std::vector<float> mixValues = { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f };

    for (float mix : mixValues)
    {
        engine.reset();
        engine.setMasterParameters(0.0f, mix, 0.0f, false);

        juce::AudioBuffer<float> buffer(2, 256);
        for (int b = 0; b < 4; ++b)
        {
            for (int i = 0; i < 256; ++i)
            {
                float s = std::sin(static_cast<float>(i + b * 256) * 0.05f) * 0.6f;
                buffer.setSample(0, i, s);
                buffer.setSample(1, i, s * 0.7f);
            }

            engine.process(buffer);

            if (b >= 2)
            {
                for (int i = 10; i < 240; ++i)
                {
                    const float sOut = buffer.getSample(0, i);
                    assert(!std::isnan(sOut));
                    assert(std::abs(sOut) <= 0.61f);
                }
            }
        }
    }

    std::cout << "PASSED!" << std::endl;
}

void testModulationEngineAndXYPad()
{
    std::cout << "[TEST] Modulation Engine, XY Pad & Expanded Destinations... ";

    ModEngine mod;
    mod.prepare(48000.0);
    mod.setBpm(120.0);

    mod.setXYPad1(0.75f, -0.60f);
    mod.setXYPad2(-0.50f, 0.40f);
    mod.setMacros(0.1f, 0.2f, 0.3f, 0.4f);

    mod.getMatrix().setSlot(0, ModSource::XY1_X, ModDest::XY1_Speed, 0.8f);
    mod.getMatrix().setSlot(1, ModSource::XY1_Y, ModDest::LFO1_Rate, 0.5f);
    mod.getMatrix().setSlot(2, ModSource::XY2_X, ModDest::SplitAttack, 0.4f);
    mod.getMatrix().setSlot(3, ModSource::Macro4, ModDest::Filt1Freq, 0.9f);

    float testIn[16] = { 0.5f };
    float testTrans[16] = { 0.8f };
    float testSust[16] = { 0.2f };
    float testFilt[16] = { 0.3f };
    mod.processBlock(testIn, nullptr, testTrans, nullptr, testSust, nullptr,
                     testFilt, nullptr, testFilt, nullptr, testFilt, nullptr,
                     testIn, nullptr, testIn, nullptr, testIn, nullptr, testIn, nullptr,
                     testIn, nullptr, testIn, nullptr, testIn, nullptr, testIn, nullptr,
                     testIn, nullptr, testIn, nullptr, 16);

    const float offSpeed = mod.getOffset(ModDest::XY1_Speed);
    const float offLfoRate = mod.getOffset(ModDest::LFO1_Rate);
    const float offAtt = mod.getOffset(ModDest::SplitAttack);
    const float offFilt1 = mod.getOffset(ModDest::Filt1Freq);

    assert(std::abs(offSpeed - (0.75f * 0.8f)) < 1e-4f);
    assert(std::abs(offLfoRate - (-0.60f * 0.5f)) < 1e-4f);
    assert(std::abs(offAtt - (-0.50f * 0.4f)) < 1e-4f);
    assert(std::abs(offFilt1 - (0.4f * 0.9f)) < 1e-4f);

    assert(mod.getXYPad1X() == 0.75f);
    assert(mod.getXYPad1Y() == -0.60f);
    assert(mod.getXYPad2X() == -0.50f);
    assert(mod.getXYPad2Y() == 0.40f);
    assert(mod.getMacro4() == 0.4f);

    std::cout << "PASSED!" << std::endl;
}

void testAllEffectTypesStability()
{
    std::cout << "[TEST] All 35 Modular Effect Types Stability & NaN Protection... ";

    const std::vector<EffectType> types = {
        EffectType::Bypass,
        EffectType::CompressorVCA,
        EffectType::CompressorOpto,
        EffectType::CompressorFET,
        EffectType::Gate,
        EffectType::EqualizerParametric,
        EffectType::EqualizerGraphic,
        EffectType::EqualizerTilt,
        EffectType::FilterDualHPLP,
        EffectType::FilterBandpass,
        EffectType::DistortionHardClip,
        EffectType::DistortionTube,
        EffectType::DistortionWavefolder,
        EffectType::FuzzGermanium,
        EffectType::FuzzOctave,
        EffectType::Overdrive,
        EffectType::TapeSat,
        EffectType::Bitcrush,
        EffectType::GlitchStutter,
        EffectType::GlitchTapeStop,
        EffectType::GlitchReverse,
        EffectType::GlitchGranular,
        EffectType::PitchShifter,
        EffectType::FrequencyShifter,
        EffectType::ModulationChorus,
        EffectType::ModulationFlanger,
        EffectType::ModulationPhaser,
        EffectType::ModulationTremolo,
        EffectType::DelayStereo,
        EffectType::DelayPingPong,
        EffectType::DelayTapeEcho,
        EffectType::ReverbRoom,
        EffectType::ReverbHall,
        EffectType::ReverbPlate,
        EffectType::ReverbSpring,
        EffectType::ReverbShimmer
    };

    EffectSlot slot;
    slot.prepare(48000.0, 256);

    const int blockSize = 256;
    std::vector<float> bufL(blockSize);
    std::vector<float> bufR(blockSize);

    for (auto type : types)
    {
        {
            // Automation and modulation change these on the audio thread, so nothing may allocate
            const AllocationCounter counter;
            slot.setType(type);
            for (int step = 0; step < 50; ++step)
            {
                const float v = static_cast<float>(step) / 49.0f;
                slot.setParameters(v, 1.0f - v, v, 1.0f - v, v, 0.5f);
                slot.process(bufL.data(), bufR.data(), blockSize);
            }
            if (counter.count() > 0)
                std::cout << "effect " << static_cast<int>(type) << ": " << counter.count() << " allocations ";
            assert(counter.count() == 0);
        }

        slot.reset();
        slot.setParameters(0.8f, 0.7f, 0.5f, 0.4f, 0.6f, 1.0f);

        for (int b = 0; b < 20; ++b)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                bufL[i] = std::sin(static_cast<float>(i + b * blockSize) * 0.05f) * 1.5f;
                bufR[i] = std::cos(static_cast<float>(i + b * blockSize) * 0.08f) * 1.5f;
            }

            slot.process(bufL.data(), bufR.data(), blockSize);

            for (int i = 0; i < blockSize; ++i)
            {
                assert(!std::isnan(bufL[i]));
                assert(!std::isnan(bufR[i]));
                assert(!std::isinf(bufL[i]));
                assert(!std::isinf(bufR[i]));
            }
        }
    }

    std::cout << "PASSED!" << std::endl;
}

void testSplitModeUnifiedModularRouting()
{
    std::cout << "[TEST] Split Mode Unified Modular DAG Routing & Slot Muting... ";

    TransientSplitEngine engine;
    engine.prepare(48000.0, 256);
    engine.setEngineMode(0); // Split Mode
    engine.setMasterParameters(0.0f, 1.0f, 0.0f, false);
    engine.setChannelGains(0.0f, 0.0f); // 0 dB bank gains

    // 1. By default with all slots on Bypass, output is silence
    juce::AudioBuffer<float> buf(2, 256);
    for (int i = 0; i < 256; ++i)
    {
        buf.setSample(0, i, (i == 0) ? 1.0f : 0.0f); // Transient impulse
        buf.setSample(1, i, (i == 0) ? 1.0f : 0.0f);
    }

    engine.process(buf);

    for (int i = 0; i < 256; ++i)
        assert(std::abs(buf.getSample(0, i)) < 1e-4f); // Muted when slots are OFF/bypassed

    // 2. Turn on Slot 1 (Transient Slot 0: Overdrive) and route to Main Out (1)
    engine.getTransientChain().setSlotType(0, EffectType::Overdrive);
    engine.getTransientChain().setSlotParameters(0, 0.5f, 0.5f, 0.0f, 0.0f, 0.5f, 1.0f);
    engine.setSlotInputSource(0, 2); // Attack (2)
    engine.setSlotRouting(0, 1);     // Main Out (1)

    for (int i = 0; i < 256; ++i)
    {
        buf.setSample(0, i, (i == 0) ? 1.0f : 0.0f);
        buf.setSample(1, i, (i == 0) ? 1.0f : 0.0f);
    }

    engine.process(buf);

    float peak = 0.0f;
    for (int i = 0; i < 256; ++i)
        peak = std::max(peak, std::abs(buf.getSample(0, i)));
    assert(peak > 0.01f); // Processed audio routed to Main Out

    std::cout << "PASSED!" << std::endl;
}

void testFactoryPresetsIntegrity()
{
    std::cout << "[TEST] Factory Presets Collection Integrity... ";

    auto presets = FactoryPresets::getPresets();
    assert(!presets.empty());
    assert(presets.size() >= 8);

    std::map<juce::String, int> categories;
    juce::StringArray names;
    for (const auto& p : presets)
    {
        assert(p.name.isNotEmpty());
        assert(p.category.isNotEmpty());
        assert(!names.contains(p.name)); // projects remember a preset by its name
        names.add(p.name);
        ++categories[p.category];
    }
    for (const auto& [category, count] : categories)
        assert(count >= 3);

    std::cout << "PASSED! (Found " << presets.size() << " presets)" << std::endl;
}

void testFilterBank3IndependentBandsAndOverlapping()
{
    std::cout << "[TEST] FilterBank3 Independent Processing & Overlapping Frequencies... ";

    FilterBank3 fb;
    fb.prepare(48000.0, 256);

    // Overlapping filters: Filter 1 = LP at 1000Hz, Filter 2 = BP at 1000Hz, Filter 3 = HP at 1000Hz
    fb.setFilterParameters(0, FilterBankType::LowPass24, 1000.0f, 0.707f, 0.0f, 1.0f, false, false, false);
    fb.setFilterParameters(1, FilterBankType::BandPass, 1000.0f, 1.5f, 0.0f, 1.0f, false, false, false);
    fb.setFilterParameters(2, FilterBankType::HighPass24, 1000.0f, 0.707f, 0.0f, 1.0f, false, false, false);

    std::vector<float> inL(256, 0.0f), inR(256, 0.0f);
    std::vector<float> f1L(256, 0.0f), f1R(256, 0.0f);
    std::vector<float> f2L(256, 0.0f), f2R(256, 0.0f);
    std::vector<float> f3L(256, 0.0f), f3R(256, 0.0f);

    for (int i = 0; i < 256; ++i)
    {
        inL[i] = std::sin(2.0 * 3.14159 * 200.0 * i / 48000.0); // 200 Hz tone (low)
        inR[i] = inL[i];
    }

    fb.process(inL.data(), inR.data(), 256,
               f1L.data(), f1R.data(),
               f2L.data(), f2R.data(),
               f3L.data(), f3R.data());

    // 200 Hz tone should pass Filter 1 (Lowpass) strongly, and be attenuated by Filter 3 (Highpass)
    float peakF1 = 0.0f, peakF3 = 0.0f;
    for (int i = 64; i < 256; ++i)
    {
        peakF1 = std::max(peakF1, std::abs(f1L[i]));
        peakF3 = std::max(peakF3, std::abs(f3L[i]));
    }

    assert(peakF1 > 0.6f);
    assert(peakF3 < 0.15f);

    std::cout << "PASSED!" << std::endl;
}

void testUniversalSlotInputSourcesAndRouting()
{
    std::cout << "[TEST] Universal Slot Input Sources (Stereo, Transient, Sustain, Filters 1-3, Slots)... ";

    TransientSplitEngine engine;
    engine.prepare(48000.0, 256);
    engine.setChannelGains(-60.0f, -60.0f); // Mute direct dry pass

    // Slot 1 (index 0): In = Filter 1 (src = 4), Type = Overdrive, Out = Main Out (dest = 1)
    engine.setSlotInputSource(0, 4); // Filter 1 (4)
    engine.getTransientChain().setSlotType(0, EffectType::Overdrive);
    engine.getTransientChain().setSlotParameters(0, 0.5f, 0.5f, 0.0f, 0.0f, 0.5f, 1.0f);
    engine.setSlotRouting(0, 1);

    // Slot 2 (index 1): In = Slot 1 Out (src = 17), Type = Chorus, Out = Main Out (dest = 1)
    engine.setSlotInputSource(1, 17); // Slot 1 Out (17)
    engine.getTransientChain().setSlotType(1, EffectType::ModulationChorus);
    engine.getTransientChain().setSlotParameters(1, 0.5f, 0.5f, 0.5f, 0.0f, 0.0f, 1.0f);
    engine.setSlotRouting(1, 1);

    juce::AudioBuffer<float> buf(2, 256);
    for (int i = 0; i < 256; ++i)
    {
        buf.setSample(0, i, (i % 32 == 0) ? 0.8f : 0.0f);
        buf.setSample(1, i, (i % 32 == 0) ? 0.8f : 0.0f);
    }

    engine.process(buf);

    float peak = 0.0f;
    for (int i = 0; i < 256; ++i)
        peak = std::max(peak, std::abs(buf.getSample(0, i)));

    assert(peak > 0.01f);
    std::cout << "PASSED!" << std::endl;
}

void testMidSideSplitterDecomposition()
{
    std::cout << "[TEST] Mid/Side & L/R Decomposition Matrix... ";

    MidSideSplitter ms;
    ms.prepare(48000.0, 256);
    ms.setParameters(1.0f, 0.0f);

    std::vector<float> inL(256), inR(256);
    std::vector<float> leftL(256), leftR(256), rightL(256), rightR(256);
    std::vector<float> midL(256), midR(256), sideL(256), sideR(256);

    for (int i = 0; i < 256; ++i)
    {
        inL[i] = std::sin(i * 0.05f);
        inR[i] = std::cos(i * 0.05f) * 0.7f;
    }

    ms.process(inL.data(), inR.data(),
               leftL.data(), leftR.data(), rightL.data(), rightR.data(),
               midL.data(), midR.data(), sideL.data(), sideR.data(),
               256);

    const float invSqrt2 = 0.7071067811865475f;
    for (int i = 0; i < 256; ++i)
    {
        // Check L/R isolation
        assert(std::abs(leftL[i] - inL[i]) < 1e-5f);
        assert(std::abs(rightL[i] - inR[i]) < 1e-5f);

        // Check M/S exact reconstruction: L = (M + S) * invSqrt2, R = (M - S) * invSqrt2
        const float recL = (midL[i] + sideL[i]) * invSqrt2;
        const float recR = (midR[i] + sideR[i]) * invSqrt2;
        assert(std::abs(recL - inL[i]) < 1e-4f);
        assert(std::abs(recR - inR[i]) < 1e-4f);
    }

    std::cout << "PASSED!" << std::endl;
}

void testDynamicSplitterComplementarySum()
{
    std::cout << "[TEST] Dynamic Splitter (Loud vs Quiet) Soft-Knee Unity Sum... ";

    DynamicSplitter dyn;
    dyn.prepare(48000.0, 512);
    dyn.setParameters(-20.0f, 5.0f, 50.0f, 6.0f);

    std::vector<float> inL(512), inR(512);
    std::vector<float> highL(512), highR(512), lowL(512), lowR(512);

    for (int i = 0; i < 512; ++i)
    {
        float amp = (i > 100 && i < 300) ? 0.9f : 0.02f;
        inL[i] = std::sin(i * 0.1f) * amp;
        inR[i] = std::cos(i * 0.1f) * amp;
    }

    dyn.process(inL.data(), inR.data(), highL.data(), highR.data(), lowL.data(), lowR.data(), 512);

    for (int i = 0; i < 512; ++i)
    {
        // Unity sum: High + Low = Input
        const float sumL = highL[i] + lowL[i];
        const float sumR = highR[i] + lowR[i];
        assert(std::abs(sumL - inL[i]) < 1e-5f);
        assert(std::abs(sumR - inR[i]) < 1e-5f);
    }

    std::cout << "PASSED!" << std::endl;
}

void testSpectralHarmonicSplitterDecomposition()
{
    std::cout << "[TEST] Spectral & Harmonic (Tonal vs Noise) Decomposition Unity Sum... ";

    SpectralHarmonicSplitter spec;
    spec.prepare(48000.0, 512);
    spec.setParameters(0.5f, 0.5f, 10.0f);

    std::vector<float> inL(512), inR(512);
    std::vector<float> harmL(512), harmR(512), noiseL(512), noiseR(512);

    for (int i = 0; i < 512; ++i)
    {
        inL[i] = std::sin(i * 0.08f) * 0.6f + ((i % 7 == 0) ? 0.2f : -0.2f);
        inR[i] = std::sin(i * 0.12f) * 0.5f + ((i % 11 == 0) ? 0.2f : -0.2f);
    }

    spec.process(inL.data(), inR.data(), harmL.data(), harmR.data(), noiseL.data(), noiseR.data(), 512);

    for (int i = 0; i < 512; ++i)
    {
        // Unity sum: Harmonic + Noise = Input
        const float sumL = harmL[i] + noiseL[i];
        const float sumR = harmR[i] + noiseR[i];
        assert(std::abs(sumL - inL[i]) < 1e-5f);
        assert(std::abs(sumR - inR[i]) < 1e-5f);
    }

    std::cout << "PASSED!" << std::endl;
}

void testPhaseSpatialSplitterDecomposition()
{
    std::cout << "[TEST] Phase & Spatial (In-Phase vs Spatial Diffuse) Decomposition... ";

    PhaseSpatialSplitter ps;
    ps.prepare(48000.0, 512);
    ps.setParameters(0.5f, 20.0f, 1.0f);

    std::vector<float> inL(512), inR(512);
    std::vector<float> inPhaseL(512), inPhaseR(512), spatialL(512), spatialR(512);

    for (int i = 0; i < 512; ++i)
    {
        inL[i] = std::sin(i * 0.05f) * 0.7f;
        inR[i] = -std::sin(i * 0.05f) * 0.7f; // 180 deg out of phase
    }

    ps.process(inL.data(), inR.data(), inPhaseL.data(), inPhaseR.data(), spatialL.data(), spatialR.data(), 512);

    for (int i = 0; i < 512; ++i)
    {
        // Unity sum with spread = 1.0: In-Phase + Spatial = Input
        const float sumL = inPhaseL[i] + spatialL[i];
        const float sumR = inPhaseR[i] + spatialR[i];
        assert(std::abs(sumL - inL[i]) < 1e-5f);
        assert(std::abs(sumR - inR[i]) < 1e-5f);
    }

    std::cout << "PASSED!" << std::endl;
}

void testStreamControlsAndLookahead()
{
    std::cout << "[TEST] Attack/Body level, solo, mute, balance and lookahead timing... ";

    const auto run = [](const std::function<void(TransientSplitEngine&)>& setUp)
    {
        TransientSplitEngine engine;
        engine.prepare(48000.0, 128);
        setUp(engine);

        juce::AudioBuffer<float> buffer(2, 128);
        std::array<double, 2> energy {};
        juce::Random random(3);
        for (int b = 0; b < 200; ++b)
        {
            for (int i = 0; i < 128; ++i)
            {
                const float burst = (b % 40) < 2 ? 0.8f : 0.1f;
                const float v = (random.nextFloat() * 2.0f - 1.0f) * burst;
                buffer.setSample(0, i, v);
                buffer.setSample(1, i, v);
            }
            engine.process(buffer);
            if (b >= 40)
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 128; ++i)
                        energy[(size_t) ch] += buffer.getSample(ch, i) * buffer.getSample(ch, i);
        }
        return energy;
    };

    // Attack stream into slot 1 (an empty, switched-on slot), nothing else
    const auto attackOnly = [](TransientSplitEngine& e)
    {
        for (int s = 0; s < 8; ++s)
            e.setSlotRouting(s, 0);
        e.setSlotInputSource(0, 2);
        e.setSlotRouting(0, 1);
        e.setMasterParameters(0.0f, 1.0f, 0.0f, false);
    };

    const auto plain = run(attackOnly);
    assert(plain[0] > 0.0);
    const auto quieter = run([&](auto& e) { attackOnly(e); e.setChannelGains(-6.0f, 0.0f); });
    assert(std::abs(quieter[0] / plain[0] - 0.2512) < 0.01);
    const auto muted = run([&](auto& e) { attackOnly(e); e.setChannelsAudible(false, true); });
    assert(muted[0] < plain[0] * 0.001);
    const auto panned = run([&](auto& e) { attackOnly(e); e.setChannelPans(-1.0f, 0.0f); });
    assert(panned[1] < panned[0] * 0.001);
    const auto toBody = run([&](auto& e) { attackOnly(e); e.setMasterParameters(1.0f, 1.0f, 0.0f, false); });
    assert(toBody[0] < plain[0] * 0.001);

    // With lookahead the Attack stream, the Body stream and the plain input must all be delayed alike:
    // Attack + Body - Input cancels, and the output is the input moved by the reported latency
    const float busHeadroom = std::sqrt(0.5f); // two slots feed the bus
    for (const float lookaheadMs : { 0.0f, 3.0f, 10.0f })
    {
        TransientSplitEngine engine;
        engine.prepare(48000.0, 128);
        for (int s = 0; s < 8; ++s)
            engine.setSlotRouting(s, 0);
        for (int s = 0; s < 2; ++s)
        {
            engine.setSlotInputSource(s, 2 + s);
            engine.setSlotRouting(s, 1);
        }
        engine.setSplitParameters(5.0f, 80.0f, 0.5f, -40.0f, static_cast<DetectionMode>(0), lookaheadMs);
        engine.setMasterParameters(0.0f, 1.0f, 0.0f, false);

        const int latency = engine.getLookaheadSamples();
        assert(latency == static_cast<int>(lookaheadMs * 48.0f + 0.01f));

        std::vector<float> in(128 * 60), out;
        juce::Random random(5);
        for (auto& v : in) v = random.nextFloat() * 0.4f - 0.2f;
        for (size_t pos = 0; pos < in.size(); pos += 128)
        {
            juce::AudioBuffer<float> buffer(2, 128);
            buffer.copyFrom(0, 0, in.data() + pos, 128);
            buffer.copyFrom(1, 0, in.data() + pos, 128);
            engine.process(buffer);
            out.insert(out.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + 128);
        }
        for (size_t i = 2048; i < in.size(); ++i)
            assert(std::abs(out[i] - in[i - (size_t) latency] * busHeadroom) < 0.001f);
    }

    std::cout << "PASSED!" << std::endl;
}

void testOutputModesListenAndCompare()
{
    std::cout << "Testing output routing, Listen, loudness match and difference... ";
    TransientSplitEngine engine;
    juce::Random random(11);

    struct Result { double main, aux, mainError; };
    // Runs noise through one effect-free slot on bus 2 and measures the outputs; mainError compares the
    // main output with the input times expected
    const auto run = [&](float expected, bool withAux)
    {
        engine.prepare(48000.0, 256);
        for (int s = 0; s < 8; ++s)
        {
            engine.setSlotInputSource(s, s == 0 ? 1 : 0);
            engine.setSlotRouting(s, s == 0 ? 2 : 0);
            auto& chain = s < 4 ? engine.getTransientChain() : engine.getSustainChain();
            chain.setSlotBypass(s % 4, s != 0);
        }
        Result r { 0.0, 0.0, 0.0 };
        for (int block = 0; block < 1500; ++block)
        {
            juce::AudioBuffer<float> main(2, 256), aux(2, 256), in(2, 256);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                    in.setSample(ch, i, random.nextFloat() * 0.2f - 0.1f);
            main.makeCopyOf(in);
            aux.clear();
            engine.process(main, withAux ? &aux : nullptr);
            if (block < 1400) continue;
            for (int i = 0; i < 256; ++i)
            {
                r.main += std::abs(main.getSample(0, i));
                r.aux += std::abs(aux.getSample(0, i));
                r.mainError = std::max(r.mainError, (double) std::abs(main.getSample(0, i) - expected * in.getSample(0, i)));
            }
        }
        return r;
    };

    engine.setMasterParameters(0.0f, 1.0f, 0.0f, false);

    engine.setOutputMode(2); // Auto: the slot plays on the aux output only
    auto r = run(0.0f, true);
    assert(r.main < 1.0e-3 && r.aux > 1.0);
    r = run(1.0f, false); // and on the main output when the host has no other outputs
    assert(r.mainError < 1.0e-3);

    engine.setOutputMode(0); // Stereo Mix: on the main output even though aux is on
    r = run(1.0f, true);
    assert(r.mainError < 1.0e-3 && r.aux < 1.0e-6);

    engine.setOutputMode(1); // Split Direct: Attack and Body, which add up to the input
    r = run(1.0f, false);
    assert(r.mainError < 1.0e-3);
    r = run(1.0f, true);
    assert(r.aux > 1.0 && r.main > 0.0);

    engine.setOutputMode(2);
    engine.setListen(8); // Mid of two unrelated channels is their average
    r = run(0.0f, true);
    assert(r.main > 1.0 && r.aux < 1.0e-6);
    engine.setListen(0);

    engine.getTransientChain().setSlotLevels(0, 0.0f, -12.0f);
    engine.setCompare(true, false);
    r = run(1.0f, false);
    assert(r.mainError < 0.004); // 12 dB quieter, brought back level
    assert(std::abs(engine.getMatchGainDb() - 12.0f) < 0.3f);

    engine.getTransientChain().setSlotLevels(0, 0.0f, 0.0f);
    engine.setCompare(false, true);
    r = run(0.0f, false);
    assert(r.mainError < 1.0e-3); // nothing changed, so the difference is silence

    std::cout << "PASSED!" << std::endl;
}

void testXYMotionLoop()
{
    std::cout << "Testing recorded XY motion... ";
    std::vector<XYMotionPoint> points;
    for (int i = 0; i < 60; ++i)
        points.push_back({ i / 30.0f - 1.0f, 1.0f - i / 30.0f });

    const auto restored = XYMotionLoop::fromText(XYMotionLoop::toText(points));
    assert(restored.size() == points.size());
    for (size_t i = 0; i < points.size(); ++i)
        assert(std::abs(restored[i].x - points[i].x) < 1.0e-4f && std::abs(restored[i].y - points[i].y) < 1.0e-4f);
    assert(XYMotionLoop::fromText("not base64 !!").empty() && XYMotionLoop::fromText({}).empty());

    XYMotionLoop loop;
    XYMotionPoint p { 0.3f, 0.4f };
    assert(!loop.advance(true, 0.01, 1.0f, p) && p.x == 0.3f); // nothing recorded: the pad keeps its place
    loop.setPoints(restored);
    assert(loop.advance(true, 0.5, 1.0f, p) && std::abs(p.x) < 0.01f); // half way through one second
    assert(loop.advance(true, 0.125, 2.0f, p) && std::abs(p.x - 0.5f) < 0.01f); // speed doubles the step
    assert(loop.advance(true, 0.5, 1.0f, p) && std::abs(p.x + 0.5f) < 0.01f); // and it starts again
    assert(!loop.advance(false, 0.01, 1.0f, p));
    std::cout << "PASSED!" << std::endl;
}

void testOldProjectsKeepTheirRouting()
{
    std::cout << "Testing that older projects keep their routing... ";
    juce::ValueTree routing("PARAM", { { "id", "output_routing_mode" }, { "value", 0.0f } });
    juce::ValueTree old("Parameters", {}, { routing });
    SavedState::upgrade(old);
    assert((float) old.getChild(0)["value"] == 2.0f);
    old.getChild(0).setProperty("value", 0.0f, nullptr);
    SavedState::upgrade(old); // already current: the user's own choice stays
    assert((float) old.getChild(0)["value"] == 0.0f);
    std::cout << "PASSED!" << std::endl;
}

/** Level of everything that is not a multiple of the played frequency, relative to the played note */
static double measureAliasing(EffectType type, bool hq, double frequency)
{
    const double sampleRate = 48000.0;
    EffectSlot slot;
    slot.prepare(sampleRate, 128);
    slot.setBypassed(false);
    slot.setHighQuality(hq);
    slot.setType(type);
    slot.setLevels(0.0f, 0.0f);

    constexpr int order = 14, size = 1 << order;
    const int cycles = juce::roundToInt(frequency * size / sampleRate); // whole cycles, so harmonics fall on single bins
    std::vector<float> left(size * 2), right(size * 2), spectrum(size * 2, 0.0f);
    for (int i = 0; i < size * 2; ++i)
        left[(size_t) i] = right[(size_t) i] = 0.5f * (float) std::sin(juce::MathConstants<double>::twoPi * cycles * i / size);
    for (int pos = 0; pos < size * 2; pos += 128)
    {
        slot.setParameters(0.7f, 1.0f, 0.5f, 0.3f, 0.5f, 1.0f);
        slot.process(left.data() + pos, right.data() + pos, 128);
    }
    std::copy_n(left.begin() + size, size, spectrum.begin());
    juce::dsp::FFT(order).performFrequencyOnlyForwardTransform(spectrum.data());

    double wanted = 0.0, other = 0.0;
    for (int bin = 8; bin < size * 18000 / 48000; ++bin)
        (bin % cycles == 0 ? wanted : other) += spectrum[(size_t) bin] * spectrum[(size_t) bin];
    return 10.0 * std::log10(other / wanted + 1.0e-20);
}

void testHighQualityDistortion()
{
    std::cout << "Testing HQ distortion..." << std::endl;
    for (const auto type : { EffectType::DistortionHardClip, EffectType::DistortionTube, EffectType::DistortionWavefolder,
                             EffectType::FuzzGermanium, EffectType::FuzzOctave, EffectType::Overdrive })
    {
        const double normal = measureAliasing(type, false, 5273.0), hq = measureAliasing(type, true, 5273.0);
        std::cout << "  - " << EffectSlot::getEffectName(type) << ": aliasing " << normal << " dB, with HQ " << hq << " dB" << std::endl;
        assert(hq < normal - 6.0 || hq < -60.0);
    }

    // Low notes keep their level, and other effects are not touched
    const auto level = [](EffectType type, bool hq)
    {
        EffectSlot slot;
        slot.prepare(48000.0, 128);
        slot.setBypassed(false);
        slot.setHighQuality(hq);
        slot.setType(type);
        double sum = 0.0;
        for (int block = 0; block < 200; ++block)
        {
            float left[128], right[128];
            for (int i = 0; i < 128; ++i)
                left[i] = right[i] = 0.3f * (float) std::sin((block * 128 + i) * 0.02);
            slot.setParameters(0.5f, 0.6f, 0.5f, 0.3f, 0.5f, 1.0f);
            slot.process(left, right, 128);
            if (block > 50)
                for (const float x : left) sum += x * x;
        }
        return 10.0 * std::log10(sum);
    };
    for (int t = 10; t <= 16; ++t)
        assert(std::abs(level(static_cast<EffectType>(t), true) - level(static_cast<EffectType>(t), false)) < 0.6);
    assert(level(EffectType::EqualizerTilt, true) == level(EffectType::EqualizerTilt, false));
    std::cout << "PASSED!" << std::endl;
}

void testDistortionsLeaveNoOffset()
{
    std::cout << "[TEST] No distortion adds a constant offset, playing or silent... ";
    for (const bool hq : { false, true })
        for (const auto type : { EffectType::DistortionHardClip, EffectType::DistortionTube, EffectType::DistortionWavefolder,
                                 EffectType::FuzzGermanium, EffectType::FuzzOctave, EffectType::Overdrive })
        {
            juce::Random random(static_cast<int>(type));
            for (int setting = 0; setting < 12; ++setting)
            {
                std::array<float, 5> p {};
                for (int i = 0; i < 5; ++i)
                    p[static_cast<size_t>(i)] = setting == 0 ? EffectSlot::getParamInfoForType(type, i).defaultVal
                                              : setting < 6  ? random.nextFloat() : (random.nextBool() ? 1.0f : 0.0f);
                EffectSlot slot;
                slot.prepare(48000.0, 480);
                slot.setHighQuality(hq);
                slot.setType(type);
                slot.setParameters(p[0], p[1], p[2], p[3], p[4], 1.0f);

                std::array<float, 480> left {}, right {};
                float silentPeak = 0.0f;
                for (int b = 0; b < 10; ++b) // from the very first sample: no thump either
                {
                    left.fill(0.0f);
                    right.fill(0.0f);
                    slot.process(left.data(), right.data(), 480);
                    for (float v : left)
                        silentPeak = std::max(silentPeak, std::abs(v));
                }
                double sum = 0.0;
                for (int b = 0; b < 200; ++b) // 200 Hz: two whole periods in a block
                {
                    for (int i = 0; i < 480; ++i)
                        left[static_cast<size_t>(i)] = right[static_cast<size_t>(i)] = 0.5f * static_cast<float>(std::sin(6.283185307 * 200.0 * i / 48000.0));
                    slot.process(left.data(), right.data(), 480);
                    if (b >= 100)
                        for (float v : left)
                            sum += v;
                }
                if (silentPeak > 0.0001f || std::abs(sum / 48000.0) > 0.002)
                    throw std::runtime_error((EffectSlot::getEffectName(type) + " leaves an offset: silent " + juce::String(silentPeak, 5)
                                              + ", playing " + juce::String(sum / 48000.0, 5)).toStdString());
            }
        }
    std::cout << "PASSED" << std::endl;
}

void testSidechainSplitting()
{
    std::cout << "Testing splitting from the sidechain... ";
    const juce::ScopedJuceInitialiser_GUI init;
    TransientSplitProcessor plugin;
    const auto set = [&](const juce::ParameterID& id, float value)
    {
        auto* p = plugin.getAPVTS().getParameter(id.getParamID());
        p->setValueNotifyingHost(p->convertTo0to1(value));
    };
    // A steady tone, and clicks on the sidechain every 0.25 s
    const auto attackEnergy = [&](juce::AudioChannelSet main, juce::AudioChannelSet side)
    {
        auto layout = plugin.getBusesLayout();
        layout.inputBuses.getReference(0) = main;
        layout.inputBuses.getReference(1) = side;
        const bool accepted = plugin.setBusesLayout(layout);
        assert(accepted);
        plugin.setRateAndBufferSizeDetails(48000.0, 500);
        plugin.prepareToPlay(48000.0, 500);
        const int mainIns = main.size(), channels = juce::jmax(plugin.getTotalNumInputChannels(), plugin.getTotalNumOutputChannels());
        juce::AudioBuffer<float> buffer(channels, 500);
        juce::MidiBuffer midi;
        double near = 0.0, far = 0.0;
        for (int pos = 0; pos < 96000; pos += 500)
        {
            buffer.clear();
            for (int i = 0; i < 500; ++i)
            {
                const int t = (pos + i) % 12000;
                for (int ch = 0; ch < mainIns; ++ch)
                    buffer.setSample(ch, i, 0.3f * (float) std::sin((pos + i) * 0.05));
                for (int ch = mainIns; ch < plugin.getTotalNumInputChannels(); ++ch)
                    buffer.setSample(ch, i, t < 2000 ? 0.8f * std::exp(-t / 300.0f) * (float) std::sin(t * 0.3) : 0.0f);
            }
            plugin.processBlock(buffer, midi);
            for (int i = 0; i < 500; ++i)
            {
                const int t = (pos + i) % 12000;
                const float x = buffer.getSample(1, i);
                if (pos >= 48000) (t < 1000 ? near : far) += x * x;
            }
        }
        return std::pair<double, double> { near, far };
    };
    set(IDs::listen, 1.0f); // Attack
    set(IDs::transientThreshold, -50.0f);
    const auto stereo = juce::AudioChannelSet::stereo(), mono = juce::AudioChannelSet::mono(), none = juce::AudioChannelSet::disabled();

    const auto off = attackEnergy(stereo, stereo);
    set(IDs::splitSidechain, 1.0f);
    const auto on = attackEnergy(stereo, stereo);
    assert(on.first > 20.0 * off.first && on.first > 5.0 * on.second); // the clicks cut the tone
    const auto monoSide = attackEnergy(stereo, mono), monoBoth = attackEnergy(mono, mono);
    assert(std::abs(monoSide.first / on.first - 1.0) < 1.0e-3);
    assert(std::abs(monoBoth.first / on.first - 1.0) < 1.0e-3);

    // Nothing connected: as if it were off
    const auto unconnected = attackEnergy(stereo, none);
    assert(std::abs(unconnected.first - off.first) <= 1.0e-6 + off.first * 1.0e-3);

    // The dynamic splitter follows it too
    set(IDs::listen, 10.0f); // Dynamic High
    set(IDs::dynSplitRelease, 10.0f);
    set(IDs::dynSplitThreshold, -26.0f);
    const auto loud = attackEnergy(stereo, stereo);
    assert(loud.first > 5.0 * loud.second);

    // A project from before these switches existed opens with them off
    juce::MemoryBlock saved;
    set(IDs::hqDistortion, 1.0f);
    auto state = plugin.getAPVTS().copyState();
    for (const auto& id : { IDs::hqDistortion, IDs::splitSidechain, IDs::spectralHq })
        state.removeChild(state.getChildWithProperty("id", id.getParamID()), nullptr);
    juce::AudioProcessor::copyXmlToBinary(*state.createXml(), saved);
    plugin.setStateInformation(saved.getData(), (int) saved.getSize());
    assert(plugin.getAPVTS().getRawParameterValue("hq_distortion")->load() == 0.0f);
    assert(plugin.getAPVTS().getRawParameterValue("split_sidechain")->load() == 0.0f);
    assert(plugin.getAPVTS().getRawParameterValue("listen")->load() == 10.0f);
    std::cout << "PASSED!" << std::endl;
}

void testHighQualityHarmonicSplit()
{
    std::cout << "Testing the HQ harmonic split..." << std::endl;
    // How far a mixture of steady tones and noise can be taken apart: the leftover error in dB
    juce::Random random(3);
    std::vector<float> tones, noise;
    for (int i = 0; i < 48000 * 3; ++i)
    {
        float tone = 0.0f;
        for (int h = 1; h <= 8; ++h)
            tone += std::sin(juce::MathConstants<float>::twoPi * std::fmod(110.0f * (float) h * (float) i / 48000.0f, 1.0f)) * 0.2f / (float) h;
        tones.push_back(tone);
        noise.push_back((random.nextFloat() - 0.5f) * 0.3f);
    }
    const auto split = [&](bool hq, int source, int blockSize, float lookaheadMs)
    {
        TransientSplitEngine engine;
        engine.prepare(48000.0, 512);
        for (int s = 0; s < 8; ++s)
            engine.setSlotRouting(s, 0);
        engine.setSlotInputSource(0, source);
        engine.setSlotRouting(0, 1);
        engine.setSplitParameters(5.0f, 80.0f, 0.5f, -40.0f, static_cast<DetectionMode>(0), lookaheadMs);
        engine.setSpectralHarmonicParameters(0.5f, 0.5f, 10.0f);
        engine.setMasterParameters(0.0f, 1.0f, 0.0f, false);
        engine.setHighQualitySpectral(hq);
        const auto late = (size_t) engine.getLatencySamples();
        std::vector<float> out;
        for (size_t pos = 0; pos < tones.size();)
        {
            const int n = juce::jmin(blockSize, (int) (tones.size() - pos));
            juce::AudioBuffer<float> buffer(2, n);
            for (int i = 0; i < n; ++i)
                for (int ch = 0; ch < 2; ++ch)
                    buffer.setSample(ch, i, tones[pos + (size_t) i] + noise[pos + (size_t) i]);
            engine.process(buffer);
            out.insert(out.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + n);
            pos += (size_t) n;
        }
        out.erase(out.begin(), out.begin() + (std::ptrdiff_t) late);
        return out;
    };
    const auto error = [](const std::vector<float>& out, const std::vector<float>& wanted)
    {
        double wrong = 0.0, all = 0.0;
        for (size_t i = 24000; i < out.size() - 8000; ++i)
        {
            wrong += juce::square(out[i] - wanted[i]);
            all += juce::square(wanted[i]);
        }
        return 10.0 * std::log10(wrong / all);
    };
    const auto harmonic = split(true, 13, 512, 0.0f), rest = split(true, 14, 512, 0.0f);
    const double normalTone = error(split(false, 13, 512, 0.0f), tones), hqTone = error(harmonic, tones), hqNoise = error(rest, noise);
    std::cout << "  - tones: error " << normalTone << " dB, with HQ " << hqTone << " dB; noise with HQ " << hqNoise << " dB" << std::endl;
    assert(hqTone < -12.0 && hqTone < normalTone - 8.0 && hqNoise < -7.0);

    // Nothing gets lost, and every other split is as late as this one, whatever the lookahead and the block size
    for (const float lookaheadMs : { 0.0f, 7.0f })
    {
        const auto a = split(true, 13, 100, lookaheadMs), b = split(true, 14, 512, lookaheadMs), input = split(true, 1, 512, lookaheadMs);
        const auto attack = split(true, 2, 512, lookaheadMs), body = split(true, 3, 33, lookaheadMs);
        for (size_t i = 0; i < a.size(); ++i)
        {
            assert(std::abs(a[i] - harmonic[i]) < 1.0e-5f || lookaheadMs > 0.0f);
            assert(std::abs(a[i] + b[i] - input[i]) < 1.0e-5f);
            assert(std::abs(attack[i] + body[i] - input[i]) < 1.0e-5f);
            assert(std::abs(input[i] - tones[i] - noise[i]) < 1.0e-5f);
        }
    }

    // The plugin tells the host, also when it is switched while running
    const juce::ScopedJuceInitialiser_GUI init;
    TransientSplitProcessor plugin;
    plugin.setRateAndBufferSizeDetails(48000.0, 256);
    plugin.prepareToPlay(48000.0, 256);
    const int before = plugin.getLatencySamples();
    plugin.getAPVTS().getParameter("spectral_hq")->setValueNotifyingHost(1.0f);
    plugin.prepareToPlay(48000.0, 256);
    assert(plugin.getLatencySamples() == before + 3584);
    std::cout << "PASSED!" << std::endl;
}

/** The slow movement of the tapes and the shimmer never jumps: what is left of a steady tone once everything smooth is taken away */
void testWobbleWithoutClicks()
{
    const auto roughest = [](auto& effect)
    {
        double worst = 0.0, last[4] = {};
        std::vector<float> l(256), r(256);
        for (int b = 0; b < 1200; ++b) // 6.4 seconds
        {
            for (int i = 0; i < 256; ++i)
                l[(size_t) i] = r[(size_t) i] = 0.2f * (float) std::sin(2.0 * 3.141592653589793 * 220.0 * (b * 256 + i) / 48000.0);
            effect.process(l.data(), r.data(), 256);
            for (int i = 0; i < 256; ++i)
            {
                const double x = r[(size_t) i];
                if (b > 280) // the start of the tone has died away
                    worst = std::max(worst, std::abs(x - 4 * last[0] + 6 * last[1] - 4 * last[2] + last[3]));
                last[3] = last[2]; last[2] = last[1]; last[1] = last[0]; last[0] = x;
            }
        }
        return worst;
    };
    TapeEffect tape;
    tape.prepare(48000.0, 256);
    tape.setParameters(0.3f, 1.0f, 1.0f, 0.5f, 0.0f, 1.0f);
    DelayTapeEchoEffect echo;
    echo.prepare(48000.0, 256);
    echo.setParameters(0.2f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f);
    ReverbShimmerEffect shimmer;
    shimmer.prepare(48000.0, 256);
    shimmer.setParameters(0.3f, 0.5f, 0.0f, 0.5f, 0.0f, 1.0f);
    const double a = roughest(tape), b = roughest(echo), c = roughest(shimmer);
    std::cout << "[TEST] Wobble without clicks: tape " << a << ", echo " << b << ", shimmer " << c << std::endl;
    if (a > 6.0e-4 || b > 6.0e-4 || c > 6.0e-4)
        throw std::runtime_error("an effect clicks at each turn of its wobble");
}

/** Every factory preset makes a sound, keeps its values when the window opens or is open, and every page can be drawn */
void testFactoryPresetsAndEditor()
{
    TransientSplitProcessor plugin;
    plugin.setPlayConfigDetails(2, 2, 48000.0, 512);
    plugin.prepareToPlay(48000.0, 512);
    const auto settings = [&plugin]
    {
        std::vector<float> all;
        for (auto* p : plugin.getParameters())
            all.push_back(p->getValue());
        return all;
    };
    auto& presets = plugin.getPresetManager();
    int tested = 0;
    for (int preset = 0; preset < presets.getNumPresets(); ++preset)
    {
        if (!presets.isPresetFactory(preset))
            continue;
        ++tested;
        presets.loadPreset(preset);
        assert(presets.getCurrentPresetName() == presets.getPresetName(preset));
        const auto loaded = settings();

        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi;
        double energy = 0.0;
        for (int block = 0; block < 100; ++block) // a drum hit twice a second
        {
            for (int i = 0; i < 512; ++i)
            {
                const double t = std::fmod((block * 512 + i) / 48000.0, 0.5);
                const float x = static_cast<float>(0.6 * std::exp(-t * 14.0) * std::sin(2.0 * juce::MathConstants<double>::pi * 180.0 * t));
                buffer.setSample(0, i, x);
                buffer.setSample(1, i, x);
            }
            plugin.processBlock(buffer, midi);
            energy += std::pow(buffer.getRMSLevel(0, 0, 512), 2.0);
        }
        assert(std::sqrt(energy / 100.0) > 0.01);

        std::unique_ptr<juce::AudioProcessorEditor> editor(plugin.createEditor());
        assert(settings() == loaded);
        presets.loadPreset((preset + 1) % 8);
        presets.loadPreset(preset); // with the window open
        assert(settings() == loaded);
        if (preset == 1)
            for (const int width : { 900, 1500 })
            {
                editor->setSize(width, width * 860 / 1320);
                assert(editor->createComponentSnapshot(editor->getLocalBounds()).isValid());
            }
    }
    assert(tested == static_cast<int>(FactoryPresets::getPresets().size()));

    // Every setting in a preset belongs to a parameter
    const juce::StringArray named { "splitAttack", "splitRelease", "splitSensitivity", "splitThreshold", "splitMode", "transientGain", "sustainGain", "masterBalance", "masterDryWet", "masterGain", "masterLimiter" };
    for (const auto& preset : FactoryPresets::getPresets())
        for (const auto& [id, value] : preset.paramValues)
        {
            auto* parameter = plugin.getAPVTS().getParameter(id);
            assert(parameter != nullptr || named.contains(id));
            assert(parameter == nullptr || parameter->getNormalisableRange().getRange().expanded(0.001f).contains(value));
        }

    // Projects from before the numbers went still show which preset they use
    plugin.getAPVTS().state.setProperty("presetName", "02 Punchy Drums", nullptr);
    assert(presets.getCurrentPresetName() == "Punchy Drums");
    plugin.getAPVTS().state.setProperty("presetName", "02 My Own", nullptr);
    assert(presets.getCurrentPresetName() == "02 My Own");

    // The size of the window is part of the project
    plugin.editorWidth = 1584;
    juce::MemoryBlock project;
    plugin.getStateInformation(project);
    TransientSplitProcessor reopened;
    reopened.setStateInformation(project.getData(), static_cast<int>(project.getSize()));
    std::unique_ptr<juce::AudioProcessorEditor> editor(reopened.createEditor());
    assert(editor->getWidth() == 1584);
    assert(reopened.getPresetManager().getCurrentPresetName() == plugin.getPresetManager().getCurrentPresetName());
    std::cout << "[PASS] Factory presets sound, and stay as they are with the window open" << std::endl;
}

int main()
{
    std::cout << "============================================" << std::endl;
    std::cout << "    OmniSplit Audio Plugin Test Suite       " << std::endl;
    std::cout << "============================================" << std::endl;

    try
    {
        testFilterBank3IndependentBandsAndOverlapping();
        testUniversalSlotInputSourcesAndRouting();
        testMidSideSplitterDecomposition();
        testDynamicSplitterComplementarySum();
        testSpectralHarmonicSplitterDecomposition();
        testPhaseSpatialSplitterDecomposition();
        testTransientExtractorComplementarySum();
        testChannelDryLevelDirectPassAndSlotInGains();
        testModularSlotBypassMutingAndActiveRouting();
        testSplitModeUnifiedModularRouting();
        testSlotInOutGainLevels();
        testDelayFeedbackDefaultsAndSafety();
        testArbitraryBackwardRoutingAndCyclePrevention();
        testShimmerSemitonePitchShift();
        testDryWetPhaseCoherence();
        testModulationEngineAndXYPad();
        testAllEffectTypesStability();
        testFactoryPresetsIntegrity();
        testStreamControlsAndLookahead();
        testOutputModesListenAndCompare();
        testXYMotionLoop();
        testOldProjectsKeepTheirRouting();
        testHighQualityDistortion();
        testDistortionsLeaveNoOffset();
        testSidechainSplitting();
        testHighQualityHarmonicSplit();
        testWobbleWithoutClicks();
        testFactoryPresetsAndEditor();
        if (testABCompare<TransientSplitProcessor>("Record") != 0) // a project never opens in the middle of a recording
            throw std::runtime_error("A/B compare");
        std::cout << "[PASS] Compare A and B" << std::endl;
        if (testUndoStraightAfterChange<TransientSplitProcessor>() != 0)
            throw std::runtime_error("Undo straight after a change");
        std::cout << "[PASS] Undo takes back the change just made" << std::endl;
        testPresetBox([](bool ok, const char* what) { if (! ok) throw std::runtime_error(what); });
        std::cout << "[PASS] Preset search and favourites" << std::endl;

        std::cout << "============================================" << std::endl;
        std::cout << "  ALL OMNISPLIT TESTS PASSED!               " << std::endl;
        std::cout << "============================================" << std::endl;
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "TEST EXCEPTION: " << e.what() << std::endl;
        return 1;
    }
}
