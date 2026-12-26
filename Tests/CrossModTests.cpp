#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <iostream>
#include <cassert>
#include "../Source/CrossMod/UI/EnvelopeGraph.h"
#include "ABCompareTest.h"
#include "UndoTest.h"
#include "PresetBoxTest.h"
#include "CrossModWindowTest.h"
#include <cmath>

#include "../Source/CrossMod/DSP/CrossModVoice.h"
#include "../Source/CrossMod/DSP/CrossModEngine.h"
#include "../Source/CrossMod/DSP/VintageFilter.h"
#include "../Source/CrossMod/DSP/ModMatrix.h"
#include "../Source/CrossMod/Presets/FactoryPresets.h"
#include "../Source/CrossMod/Presets/PresetManager.h"
#include "../Source/CrossMod/MIDI/MidiLearnManager.h"
#include "../Source/CrossMod/CrossModProcessor.h"
#include "../Source/CrossMod/UI/CrossModKnob.h"

static int g_testFailures = 0;

#define TEST_ASSERT(cond, msg) \
    do { \
        if (!(cond)) { \
            std::cerr << "FAIL: " << msg << " (" << __FILE__ << ":" << __LINE__ << ")\n"; \
            g_testFailures++; \
        } else { \
            std::cout << "PASS: " << msg << "\n"; \
        } \
    } while (0)

void testCrossModVoiceStability()
{
    std::cout << "\n=== Testing CrossModVoice Stability & Cross-Modulation ===\n";
    CrossModVoice voice;
    voice.setSampleRate(48000.0);
    voice.setEnvelopes(0.001f, 0.1f, 0.8f, 0.1f,
                       0.001f, 0.1f, 0.8f, 0.1f,
                       0.001f, 0.1f, 0.8f, 0.1f);

    TEST_ASSERT(!voice.isActive(), "Voice starts inactive");

    voice.noteOn(60, 0.9f, false);
    TEST_ASSERT(voice.isActive(), "Voice is active after noteOn");
    TEST_ASSERT(voice.getActiveMidiNote() == 60, "Voice records MIDI note 60");

    // Render with heavy bidirectional cross modulation and filter drive
    ModDestinationOffsets offsets;
    float outL = 0.0f, outR = 0.0f;
    bool hasNonZero = false;
    bool allFinite = true;

    for (int i = 0; i < 4800; ++i)
    {
        voice.renderNextSample(outL, outR, offsets,
                               0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f, 0.1f, 0.75f,
                               CrossModMode::FM,
                               OscWaveform::Sine, 0, 0.0f, 0.8f,
                               OscWaveform::Sine, 7, 0.0f, 0.8f,
                               OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                               0.85f, 0.9f, // Extreme cross-mod 1->2 and 2->1
                               0.0f,
                               2500.0f, 0.75f, FilterType::Lowpass24,
                               0.5f, 0.3f, 0.4f,
                               0.8f, 0.0f, 0.2f);

        if (!std::isfinite(outL) || !std::isfinite(outR))
        {
            allFinite = false;
            break;
        }

        if (std::abs(outL) > 0.0001f || std::abs(outR) > 0.0001f)
            hasNonZero = true;
    }

    TEST_ASSERT(allFinite, "All audio samples remain strictly finite under extreme cross-mod");
    TEST_ASSERT(hasNonZero, "Voice produces audio output signal");

    voice.noteOff();
    // Render until release completes
    for (int i = 0; i < 48000; ++i)
    {
        voice.renderNextSample(outL, outR, offsets,
                               0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f, 0.1f, 0.75f,
                               CrossModMode::FM,
                               OscWaveform::Sine, 0, 0.0f, 0.8f,
                               OscWaveform::Sine, 7, 0.0f, 0.8f,
                               OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                               0.0f, 0.0f, 0.0f,
                               10000.0f, 0.1f, FilterType::Lowpass24,
                               0.0f, 0.0f, 0.0f, 0.8f, 0.0f, 0.0f);
        if (!voice.isActive())
            break;
    }
    TEST_ASSERT(!voice.isActive(), "Voice returns to idle after release");
}

void testVintageFilter()
{
    std::cout << "\n=== Testing VintageFilter Modes & Stability ===\n";
    VintageFilter filter;
    filter.setSampleRate(44100.0);

    // Test Lowpass 24
    filter.setParameters(1000.0f, 0.5f, FilterType::Lowpass24, 0.2f);
    bool stable = true;
    for (int i = 0; i < 1000; ++i)
    {
        float in = (i % 2 == 0) ? 0.5f : -0.5f;
        float out = filter.processSample(in);
        if (!std::isfinite(out) || std::abs(out) > 10.0f)
        {
            stable = false;
            break;
        }
    }
    TEST_ASSERT(stable, "Filter LP24 is stable");

    // Test Self-oscillation stability under extreme resonance
    filter.setParameters(440.0f, 0.98f, FilterType::Lowpass24, 0.5f);
    for (int i = 0; i < 1000; ++i)
    {
        float in = (i == 0) ? 1.0f : 0.0f; // impulse
        float out = filter.processSample(in);
        if (!std::isfinite(out))
        {
            stable = false;
            break;
        }
    }
    TEST_ASSERT(stable, "Filter remains stable under high resonance impulse");
}

void testModMatrixRouting()
{
    std::cout << "\n=== Testing Modulation Matrix Routing & Scaling ===\n";
    ModMatrix matrix;

    // Slot 0: LFO 1 -> Filter Cutoff with +0.5 amount
    matrix.setSlot(0, ModSource::LFO1, ModDestination::FilterCutoff, 0.5f);
    // Slot 1: Mod Env -> Osc 1 Pitch with +0.25 amount
    matrix.setSlot(1, ModSource::ModEnv, ModDestination::Osc1Pitch, 0.25f);
    // Slot 2: Velocity -> CrossMod 1->2 with +0.8 amount
    matrix.setSlot(2, ModSource::Velocity, ModDestination::CrossMod1to2, 0.8f);

    ModSourceValues sources;
    sources.lfo1 = 1.0f;
    sources.modEnv = 0.8f;
    sources.velocity = 0.5f;

    ModDestinationOffsets offsets;
    matrix.evaluate(sources, offsets);

    // LFO1 (1.0) * 0.5 * 5.0 octaves = 2.5 octaves
    TEST_ASSERT(std::abs(offsets.filterCutoffOctaves - 2.5f) < 0.001f,
                "Filter cutoff modulation scaled accurately");

    // ModEnv (0.8) * 0.25 * 24.0 st = 4.8 semitones
    TEST_ASSERT(std::abs(offsets.osc1PitchSemis - 4.8f) < 0.001f,
                "Osc 1 pitch modulation scaled accurately");

    // Velocity (0.5) * 0.8 = 0.4 cross-mod
    TEST_ASSERT(std::abs(offsets.crossMod1to2 - 0.4f) < 0.001f,
                "Cross-mod 1->2 modulation scaled accurately");

    // Test FX parameter modulation in matrix
    matrix.setSlot(3, ModSource::LFO2, ModDestination::DelayFxTime, 0.5f);
    matrix.setSlot(4, ModSource::ModWheel, ModDestination::ReverbFxDecay, 0.5f);
    sources.lfo2 = 1.0f;
    sources.modWheel = 1.0f;
    matrix.evaluate(sources, offsets);

    // LFO2 (1.0) * 0.5 * 0.8s = 0.4s delay time mod
    TEST_ASSERT(std::abs(offsets.delayFxTime - 0.4f) < 0.001f, "Delay time modulation scaled accurately");
    // ModWheel (1.0) * 0.5 * 4.0s = 2.0s reverb decay mod
    TEST_ASSERT(std::abs(offsets.reverbFxDecay - 2.0f) < 0.001f, "Reverb decay modulation scaled accurately");

    // Test Glide & Width modulation
    matrix.setSlot(5, ModSource::Velocity, ModDestination::Osc1Glide, 0.4f);
    matrix.setSlot(6, ModSource::KeyTrack, ModDestination::Osc2Glide, -0.3f);
    matrix.setSlot(7, ModSource::ModWheel, ModDestination::StereoWidth, 0.6f);
    sources.velocity = 0.5f;
    sources.keyTrack = 1.0f;
    sources.modWheel = 0.8f;
    matrix.evaluate(sources, offsets);
    TEST_ASSERT(std::abs(offsets.osc1Glide - 0.2f) < 0.001f, "Osc 1 glide modulation routed accurately");
    TEST_ASSERT(std::abs(offsets.osc2Glide - (-0.3f)) < 0.001f, "Osc 2 glide modulation routed accurately");
    TEST_ASSERT(std::abs(offsets.stereoWidth - 0.48f) < 0.001f, "Stereo width modulation routed accurately");
}

void testEnginePolyphonyModes()
{
    std::cout << "\n=== Testing Engine Voice Modes (Mono, Poly, Voice Cross-Mod) ===\n";
    CrossModEngine engine;
    engine.prepare(44100.0, 512);

    juce::AudioBuffer<float> buffer(2, 256);

    // Mode 1: Mono Mode note priority stack & legato
    engine.noteOn(60, 0.8f);
    TEST_ASSERT((engine.getActiveVoiceMask() & 1u) != 0, "Voice 0 active in mono mode for note 60");

    engine.noteOn(67, 0.8f); // Legato to note 67
    TEST_ASSERT((engine.getActiveVoiceMask() & 1u) != 0, "Voice 0 remains active for legato note 67");

    engine.noteOff(67); // Releasing 67 should fall back to 60
    TEST_ASSERT((engine.getActiveVoiceMask() & 1u) != 0, "Voice 0 returns to note 60 in note stack");

    engine.noteOff(60);
    // Render release
    buffer.clear();
    engine.processBlock(buffer, VoiceMode::Mono, CrossModMode::FM, 0.05f, 0.05f, 0.0f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.0f, 0.0f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 0.75f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);

    // Mode 2: Poly Multi-Mono
    engine.reset();
    engine.setVoiceMode(VoiceMode::PolyMultiMono);
    engine.noteOn(60, 0.8f);
    engine.noteOn(64, 0.8f);
    engine.noteOn(67, 0.8f);
    uint32_t mask3 = engine.getActiveVoiceMask();
    int activeCount = 0;
    for (int v = 0; v < 16; ++v)
        if (mask3 & (1u << v)) activeCount++;
    TEST_ASSERT(activeCount == 3, "Poly Multi-Mono mode allocated 3 distinct voices");

    // Render Poly Multi-Mono
    buffer.clear();
    engine.processBlock(buffer, VoiceMode::PolyMultiMono, CrossModMode::FM, 0.05f, 0.05f, 0.0f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.2f, 0.2f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 0.75f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);
    float energyMultiMono = buffer.getMagnitude(0, 0, 256);
    TEST_ASSERT(energyMultiMono > 0.001f, "Poly Multi-Mono renders audio block");

    // Mode 3: Poly Voice-CrossMod (CyclicRing)
    buffer.clear();
    engine.setVoiceMode(VoiceMode::CyclicRing);
    engine.processBlock(buffer, VoiceMode::CyclicRing, CrossModMode::FM, 0.05f, 0.05f, 0.6f, // Active inter-voice cross-mod!
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, 7, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.3f, 0.3f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 0.75f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);
    float energyXVoice = buffer.getMagnitude(0, 0, 256);
    TEST_ASSERT(energyXVoice > 0.001f, "Poly Voice-CrossMod renders coupled voice audio block");
    TEST_ASSERT(std::isfinite(energyXVoice), "Inter-voice cross-modulation is strictly numerically stable");
}

void testFxChain()
{
    std::cout << "\n=== Testing Studio Multi-FX Chain (Modulation, Delay, Reverb, Order) ===\n";
    FxChain chain;
    chain.prepare(44100.0);

    constexpr int N = 512;
    std::vector<float> l(N, 0.0f);
    std::vector<float> r(N, 0.0f);

    // Feed a burst into Left and Right
    for (int i = 0; i < 64; ++i)
    {
        l[i] = std::sin((float)i * 0.2f);
        r[i] = std::cos((float)i * 0.2f);
    }

    // Process with Chorus, Tape Delay, and Hall Reverb
    chain.process(l.data(), r.data(), N,
                  FxOrder::Mod_Dly_Rvb,
                  ModFxType::Chorus, 1.5f, 0.7f, 0.3f, 0.5f,
                  DelayFxType::Tape, 0.25f, 0.5f, 0.6f, 0.5f,
                  ReverbFxType::Hall, 3.0f, 0.4f, 0.7f, 0.4f);

    bool allFinite = true;
    float sumEnergy = 0.0f;
    for (int i = 0; i < N; ++i)
    {
        if (!std::isfinite(l[i]) || !std::isfinite(r[i]))
        {
            allFinite = false;
            break;
        }
        sumEnergy += std::abs(l[i]) + std::abs(r[i]);
    }

    TEST_ASSERT(allFinite, "FX Chain outputs strictly finite samples");
    TEST_ASSERT(sumEnergy > 0.01f, "FX Chain processes signal through all stages");

    // Test different FX orders
    chain.reset();
    for (int i = 0; i < 64; ++i) { l[i] = 0.5f; r[i] = 0.5f; }
    chain.process(l.data(), r.data(), N,
                  FxOrder::Rvb_Dly_Mod, // Reverse order
                  ModFxType::Flanger, 2.0f, 0.8f, 0.5f, 0.5f,
                  DelayFxType::PingPong, 0.15f, 0.6f, 0.7f, 0.5f,
                  ReverbFxType::Plate, 1.5f, 0.2f, 0.8f, 0.5f);
    TEST_ASSERT(std::isfinite(l[0]) && std::isfinite(r[0]), "Reverse FX Order (Rvb > Dly > Mod) is stable");
}

void testFactoryPresets()
{
    std::cout << "\n=== Testing Factory Presets ===\n";
    auto presets = FactoryPresets::getPresets();
    TEST_ASSERT(!presets.empty(), "Factory presets list is populated");
    TEST_ASSERT(presets.size() >= 11, "Has at least 11 handcrafted factory presets");

    for (const auto& p : presets)
    {
        TEST_ASSERT(!p.name.isEmpty(), "Preset has valid name: " + p.name.toStdString());
        TEST_ASSERT(!p.values.empty(), "Preset contains parameter values");
    }
}


class DummyTestProcessor : public juce::AudioProcessor
{
public:
    DummyTestProcessor() : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}
    const juce::String getName() const override { return "Dummy"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 0; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}
};

void testPresetManager()
{
    std::cout << "\n=== Testing PresetManager File Operations ===\n";
    DummyTestProcessor proc;
    juce::AudioProcessorValueTreeState apvts(proc, nullptr, "Parameters", ParameterFactory::createParameterLayout());
    PresetManager pm(apvts);
    pm.initialize();

    const auto& factory = FactoryPresets::getPresets();
    TEST_ASSERT(pm.getNumPresets() == (int) factory.size() && !pm.isOwn(0), "The built-in presets are there, without a file");
    TEST_ASSERT(pm.getPresetsDirectory().isDirectory(), "Presets directory exists on disk");
    TEST_ASSERT(pm.getCurrentPresetName() == "Init" && pm.getCurrentPresetIndex() == 0, "It starts with the first one");

    // Every preset only has parameters that exist, with values they can have
    juce::StringArray keys;
    for (const auto& preset : factory)
    {
        TEST_ASSERT(preset.category.isNotEmpty() && preset.note.isNotEmpty() && !keys.contains(preset.category + preset.name), "Preset " << preset.name.toStdString() << " has a category, a note and its own name");
        keys.add(preset.category + preset.name);
        for (const auto& [id, value] : preset.values)
        {
            const auto* parameter = apvts.getParameter(id);
            const bool fits = parameter != nullptr && std::abs(parameter->convertFrom0to1(parameter->convertTo0to1(value)) - value) <= 0.02f + 0.01f * std::abs(value);
            if (!fits)
                TEST_ASSERT(fits, preset.name.toStdString() << ": " << id.toStdString() << " can be " << value);
        }
    }

    // Saving, categories and renaming
    const int before = pm.getNumPresets();
    apvts.getParameter(CrossModIDs::filterResonance.getParamID())->setValueNotifyingHost(0.77f);
    TEST_ASSERT(pm.saveCurrentPreset("Test: one") && pm.saveCurrentPreset("Test two", "My folder"), "Presets are saved");
    TEST_ASSERT(pm.getNumPresets() == before + 2 && pm.getPreset(before).category == "User" && pm.getPreset(before + 1).category == "My folder" && pm.isOwn(before), "and listed after the others, by folder");
    TEST_ASSERT(pm.getCurrentPresetIndex() == before + 1 && pm.getOwnCategories().contains("My folder"), "The saved one is the current one");
    pm.loadPreset(3);
    TEST_ASSERT(pm.getCurrentPresetIndex() == 3 && pm.getCurrentPresetName() == factory[3].name, "Loading a built-in preset");
    pm.loadPreset(before + 1);
    TEST_ASSERT(std::abs(apvts.getRawParameterValue(CrossModIDs::filterResonance.getParamID())->load() - 0.77f) < 0.002f, "and the saved one again");
    TEST_ASSERT(pm.renamePreset(before + 1, "Test three") && pm.getCurrentPresetName() == "Test three" && pm.getPreset(before + 1).name == "Test three", "Presets can be renamed");
    TEST_ASSERT(!pm.renamePreset(3, "No") && !pm.deletePreset(3), "but not the built-in ones");

    // The files that older versions wrote are not listed twice, unless they were changed
    const auto writeOld = [&](const char* name, float resonance)
    {
        for (int i = 0; i < pm.getNumPresets(); ++i)
            if (pm.getPreset(i).category == "Version 1" && pm.getPresetName(i) == "BigBass")
                pm.loadPreset(i);
        auto state = apvts.copyState();
        if (resonance > 0.0f)
            state.getChildWithProperty("id", "filterResonance").setProperty("value", resonance, nullptr);
        state.createXml()->writeTo(pm.getPresetsDirectory().getChildFile(name));
        pm.rescanPresets();
    };
    writeOld("09 - BigBass.crossmod", 0.0f);
    TEST_ASSERT(pm.getNumPresets() == before + 2, "An old copy is left out");
    pm.setCurrentPresetName("09 - BigBass");
    TEST_ASSERT(pm.getCurrentPresetIndex() >= 0 && pm.getPresetName(pm.getCurrentPresetIndex()) == "BigBass", "An old project finds its preset");
    pm.getPresetsDirectory().getChildFile("09 - BigBass.crossmod").deleteFile();
    writeOld("10 - BigBass.crossmod", 0.9f);
    TEST_ASSERT(pm.getNumPresets() == before + 3, "A changed one is the user's own");

    for (const char* name : { "10 - BigBass.crossmod", "Test one.crossmod", "My folder/Test three.crossmod" })
        TEST_ASSERT(pm.getPresetsDirectory().getChildFile(name).deleteFile(), "Test file removed");
    pm.getPresetsDirectory().getChildFile("My folder").deleteFile();
}

void testBpmSync()
{
    std::cout << "\n=== Testing BPM Sync for LFO and Delay ===\n";

    LFO lfo;
    lfo.setSampleRate(44100.0);
    lfo.setShape(LFOShape::Sine);

    // 120 BPM:
    // 1/4 note (index 8) = 1 beat = 0.5s -> 2.0 Hz
    lfo.setBpmAndSync(120.0, true, 8);
    int zeroCrossings = 0;
    float lastVal = 0.0f;
    for (int i = 0; i < 44100; ++i)
    {
        float s = lfo.getNextSample();
        if (lastVal < 0.0f && s >= 0.0f) zeroCrossings++;
        lastVal = s;
    }
    TEST_ASSERT(zeroCrossings == 2, "LFO at 120 BPM synced to 1/4 note completes 2 cycles per second (2 Hz)");

    // 1/8 note (index 5) = 0.5 beat = 0.25s -> 4.0 Hz
    lfo.setBpmAndSync(120.0, true, 5);
    zeroCrossings = 0;
    lastVal = 0.0f;
    for (int i = 0; i < 44100; ++i)
    {
        float s = lfo.getNextSample();
        if (lastVal < 0.0f && s >= 0.0f) zeroCrossings++;
        lastVal = s;
    }
    TEST_ASSERT(zeroCrossings == 4, "LFO at 120 BPM synced to 1/8 note completes 4 cycles per second (4 Hz)");

    // Delay BPM Sync
    DelayEffect delay;
    delay.prepare(44100.0);
    delay.setBpmAndSync(120.0, true, 8); // 1/4 note = 500ms
    std::vector<float> l(256, 0.0f), r(256, 0.0f);
    l[0] = 1.0f;
    delay.process(l.data(), r.data(), 256, DelayFxType::Digital, 0.1f, 0.0f, 0.5f, 1.0f);
    TEST_ASSERT(std::isfinite(l[0]), "Delay operates cleanly with BPM sync enabled");
}

void testDualAndPolyGlide()
{
    std::cout << "\n=== Testing Dual Oscillator & Polyphonic Glide ===\n";

    CrossModEngine engine;
    engine.prepare(44100.0);
    engine.setVoiceMode(VoiceMode::PolyMultiMono);

    // 1. Play first note: C4 (60)
    engine.noteOn(60, 0.8f);
    juce::AudioBuffer<float> buffer(2, 512);
    buffer.clear();
    // Fast glide for Osc 1 (0.01s), Slow glide for Osc 2 (0.4s)
    engine.processBlock(buffer, VoiceMode::PolyMultiMono, CrossModMode::FM, 0.01f, 0.40f, 0.0f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.0f, 0.0f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 0.75f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);

    // 2. Play polyphonic second note: G4 (67)
    engine.noteOn(67, 0.8f);
    buffer.clear();
    engine.processBlock(buffer, VoiceMode::PolyMultiMono, CrossModMode::FM, 0.01f, 0.40f, 0.0f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.0f, 0.0f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 0.75f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);

    float mag = buffer.getMagnitude(0, 0, 512);
    TEST_ASSERT(mag > 0.001f, "Polyphonic glide audio renders smoothly");
    TEST_ASSERT(std::isfinite(mag), "Polyphonic glide is strictly finite");
}

void testStereoSeparationAndWidth()
{
    std::cout << "\n=== Testing Stereo Oscillator Panning & Width Control ===\n";

    CrossModEngine engine;
    engine.prepare(44100.0, 512);
    engine.setVoiceMode(VoiceMode::Mono);

    // Test 1: Full Stereo Width (1.0) with only Oscillator 1 active
    engine.reset();
    engine.noteOn(60, 1.0f);
    juce::AudioBuffer<float> bufOsc1(2, 512);
    bufOsc1.clear();
    engine.processBlock(bufOsc1, VoiceMode::Mono, CrossModMode::FM, 0.0f, 0.0f, 0.0f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, 0, 0.0f, 0.0f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.0f, 0.0f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 1.0f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);

    float magL1 = bufOsc1.getMagnitude(0, 0, 512);
    float magR1 = bufOsc1.getMagnitude(1, 0, 512);
    TEST_ASSERT(magL1 > 0.05f, "Oscillator 1 has strong signal on Left channel at 100% width");
    TEST_ASSERT(magR1 < 0.0001f, "Oscillator 1 is silent on Right channel at 100% width");

    // Test 2: Full Stereo Width (1.0) with only Oscillator 2 active
    engine.reset();
    engine.noteOn(60, 1.0f);
    juce::AudioBuffer<float> bufOsc2(2, 512);
    bufOsc2.clear();
    engine.processBlock(bufOsc2, VoiceMode::Mono, CrossModMode::FM, 0.0f, 0.0f, 0.0f,
                        OscWaveform::Sine, 0, 0.0f, 0.0f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.0f, 0.0f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 1.0f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);

    float magL2 = bufOsc2.getMagnitude(0, 0, 512);
    float magR2 = bufOsc2.getMagnitude(1, 0, 512);
    TEST_ASSERT(magR2 > 0.05f, "Oscillator 2 has strong signal on Right channel at 100% width");
    TEST_ASSERT(magL2 < 0.0001f, "Oscillator 2 is silent on Left channel at 100% width");

    // Test 3: Mono Width (0.0) -> Left and Right channels must be equal
    engine.reset();
    engine.noteOn(60, 1.0f);
    juce::AudioBuffer<float> bufMono(2, 512);
    bufMono.clear();
    engine.processBlock(bufMono, VoiceMode::Mono, CrossModMode::FM, 0.0f, 0.0f, 0.0f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.0f, 0.0f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 0.0f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);

    float magMonoL = bufMono.getMagnitude(0, 0, 512);
    float magMonoR = bufMono.getMagnitude(1, 0, 512);
    TEST_ASSERT(std::abs(magMonoL - magMonoR) < 0.0001f, "Mono width (0%) creates identical Left and Right output");
}

void testCrossModModesAndKeyTrack()
{
    std::cout << "\n=== Testing 1V/Oct Key Tracking, Audio-Rate LFOs & Cross-Mod Modes ===\n";

    // 1. Test 1V/Oct Filter Key Tracking at Track = 0.5
    {
        CrossModVoice voice;
        voice.setSampleRate(48000.0);
        voice.setEnvelopes(0.001f, 0.1f, 1.0f, 0.1f,
                           0.001f, 0.1f, 1.0f, 0.1f,
                           0.001f, 0.1f, 1.0f, 0.1f);
        ModDestinationOffsets offsets;

        // Note 60 (C4)
        voice.noteOn(60, 1.0f, false);
        float outL = 0.0f, outR = 0.0f;
        int zeroCrossings60 = 0;
        float lastL = 0.0f;
        for (int i = 0; i < 48000; ++i)
        {
            voice.renderNextSample(outL, outR, offsets,
                                   0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                   CrossModMode::FM,
                                   OscWaveform::Sine, 0, 0.0f, 0.0f,
                                   OscWaveform::Sine, 0, 0.0f, 0.0f,
                                   OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                                   0.0f, 0.0f, 0.0f,
                                   440.0f, 1.0f, FilterType::Lowpass24,
                                   0.1f, 0.5f, 0.0f, // 0.5 KeyTrack = 1V/Oct
                                   1.0f, 0.0f, 0.0f);
            if (i > 9600 && lastL < 0.0f && outL >= 0.0f)
                zeroCrossings60++;
            lastL = outL;
        }

        // Note 72 (C5 -> 1 octave higher -> 2x frequency expected)
        voice.reset();
        voice.noteOn(72, 1.0f, false);
        int zeroCrossings72 = 0;
        lastL = 0.0f;
        for (int i = 0; i < 48000; ++i)
        {
            voice.renderNextSample(outL, outR, offsets,
                                   0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                   CrossModMode::FM,
                                   OscWaveform::Sine, 0, 0.0f, 0.0f,
                                   OscWaveform::Sine, 0, 0.0f, 0.0f,
                                   OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                                   0.0f, 0.0f, 0.0f,
                                   440.0f, 1.0f, FilterType::Lowpass24,
                                   0.1f, 0.5f, 0.0f, // 0.5 KeyTrack = 1V/Oct
                                   1.0f, 0.0f, 0.0f);
            if (i > 9600 && lastL < 0.0f && outL >= 0.0f)
                zeroCrossings72++;
            lastL = outL;
        }

        float freqRatio = (float)zeroCrossings72 / (float)zeroCrossings60;
        TEST_ASSERT(std::abs(freqRatio - 2.0f) < 0.05f,
                    "Self-oscillating filter key tracking at Track=0.5 doubles frequency (+1 octave) over 12 semitones");
    }

    // 2. Test 1V/Oct LFO Pitch Tracking via Mod Matrix and Audio-Rate Range (up to 2000 Hz)
    {
        LFO lfo;
        lfo.setSampleRate(48000.0);
        lfo.setShape(LFOShape::Sine);
        lfo.setRateHz(440.0f);

        int zc60 = 0;
        float lastVal = 0.0f;
        for (int i = 0; i < 48000; ++i)
        {
            float s = lfo.getNextSample(0.0f);
            if (lastVal < 0.0f && s >= 0.0f) zc60++;
            lastVal = s;
        }
        TEST_ASSERT(std::abs(zc60 - 440) <= 1, "Base audio-rate LFO runs cleanly at 440 Hz");

        // At note 72: offset = 0.5 -> 2.0x -> 880 Hz
        int zc72 = 0;
        lastVal = 0.0f;
        lfo.resetPhase();
        for (int i = 0; i < 48000; ++i)
        {
            float s = lfo.getNextSample(0.5f);
            if (lastVal < 0.0f && s >= 0.0f) zc72++;
            lastVal = s;
        }
        TEST_ASSERT(std::abs(zc72 - 880) <= 1, "LFO key tracking in Mod Matrix with amount=0.5 tracks exact 1V/Oct pitch (880 Hz at C5)");

        // Audio-rate upper limit test: 2000 Hz
        lfo.setRateHz(2000.0f);
        int zc2000 = 0;
        lastVal = 0.0f;
        for (int i = 0; i < 48000; ++i)
        {
            float s = lfo.getNextSample(0.0f);
            if (lastVal < 0.0f && s >= 0.0f) zc2000++;
            lastVal = s;
        }
        TEST_ASSERT(zc2000 == 2000, "LFO reaches full 2000 Hz audio rate");
    }

    // 3. Test All 5 Cross-Modulation Modes (FM, PhaseMod, ThroughZeroFM, AM, RingMod)
    {
        CrossModVoice voice;
        voice.setSampleRate(48000.0);
        voice.setEnvelopes(0.001f, 0.1f, 0.8f, 0.1f,
                           0.001f, 0.1f, 0.8f, 0.1f,
                           0.001f, 0.1f, 0.8f, 0.1f);
        ModDestinationOffsets offsets;

        std::vector<CrossModMode> modes = {
            CrossModMode::FM,
            CrossModMode::PhaseMod,
            CrossModMode::ThroughZeroFM,
            CrossModMode::AM,
            CrossModMode::RingMod
        };

        for (auto mode : modes)
        {
            voice.reset();
            voice.noteOn(60, 0.9f, false);
            float outL = 0.0f, outR = 0.0f;
            bool finite = true;
            float totalMag = 0.0f;

            for (int i = 0; i < 2400; ++i)
            {
                voice.renderNextSample(outL, outR, offsets,
                                       0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.75f,
                                       mode,
                                       OscWaveform::Sine, 0, 0.0f, 0.8f,
                                       OscWaveform::Sine, 7, 0.0f, 0.8f,
                                       OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                                       0.75f, 0.75f,
                                       0.0f,
                                       12000.0f, 0.2f, FilterType::Lowpass24,
                                       0.1f, 0.5f, 0.0f,
                                       0.8f, 0.0f, 0.2f);
                if (!std::isfinite(outL) || !std::isfinite(outR))
                {
                    finite = false;
                    break;
                }
                totalMag += std::abs(outL) + std::abs(outR);
            }
            TEST_ASSERT(finite, "CrossModMode " + std::to_string(static_cast<int>(mode)) + " is strictly numerically finite");
            TEST_ASSERT(totalMag > 1.0f, "CrossModMode " + std::to_string(static_cast<int>(mode)) + " generates audio energy");
        }
    }

    // 4. Test All 4 Voice Cross-Modulation Algorithms (CyclicRing, SympatheticAll, RootDriver, ChaosDiffuse)
    {
        CrossModEngine engine;
        engine.prepare(48000.0, 512);

        std::vector<VoiceMode> algos = {
            VoiceMode::CyclicRing,
            VoiceMode::SympatheticAll,
            VoiceMode::RootDriver,
            VoiceMode::ChaosDiffuse
        };

        for (auto algo : algos)
        {
            engine.reset();
            engine.setVoiceMode(algo);
            engine.noteOn(48, 0.9f);
            engine.noteOn(52, 0.9f);
            engine.noteOn(55, 0.9f);

            juce::AudioBuffer<float> buf(2, 512);
            buf.clear();
            engine.processBlock(buf, algo, CrossModMode::FM,
                                0.0f, 0.0f, 0.75f,
                                OscWaveform::Sine, 0, 0.0f, 0.8f,
                                OscWaveform::Sine, 12, 0.0f, 0.8f,
                                OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                                0.3f, 0.3f,
                                12000.0f, 0.2f, FilterType::Lowpass24,
                                0.1f, 0.5f, 0.0f,
                                0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                                1.0f, LFOShape::Sine, false, 0, false,
                                1.0f, LFOShape::Sine, false, 0, false,
                                0.8f, 0.0f, 0.75f, 0.0f,
                                FxOrder::Mod_Dly_Rvb,
                                ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                                DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                                ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);

            float magL = buf.getMagnitude(0, 0, 512);
            float magR = buf.getMagnitude(1, 0, 512);
            TEST_ASSERT(std::isfinite(magL) && std::isfinite(magR),
                        "VoiceMode algorithm " + std::to_string(static_cast<int>(algo)) + " produces strictly finite audio");
            TEST_ASSERT(magL > 0.01f && magR > 0.01f,
                        "VoiceMode algorithm " + std::to_string(static_cast<int>(algo)) + " generates active coupled stereo sound");
        }
    }
}

void testOscWaveformsAndSubOsc()
{
    std::cout << "\n=== Testing Oscillator Waveforms (Sine, Tri, Saw, Square) & Sub Oscillator ===\n";

    CrossModVoice voice;
    voice.setSampleRate(48000.0);
    voice.setEnvelopes(0.001f, 0.1f, 1.0f, 0.1f,
                       0.001f, 0.1f, 1.0f, 0.1f,
                       0.001f, 0.1f, 1.0f, 0.1f);
    ModDestinationOffsets offsets;

    // 1. Test that all waveforms for Osc 1 and Osc 2 render cleanly and are finite
    std::vector<OscWaveform> shapes = {
        OscWaveform::Sine,
        OscWaveform::Triangle,
        OscWaveform::Saw,
        OscWaveform::Square
    };

    for (auto shape1 : shapes)
    {
        for (auto shape2 : shapes)
        {
            voice.reset();
            voice.noteOn(60, 0.8f, false);
            float outL = 0.0f, outR = 0.0f;
            float totalEnergy = 0.0f;
            bool finite = true;

            for (int i = 0; i < 500; ++i)
            {
                voice.renderNextSample(outL, outR, offsets,
                                       0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f,
                                       CrossModMode::FM,
                                       shape1, 0, 0.0f, 0.8f,
                                       shape2, 0, 0.0f, 0.8f,
                                       OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                                       0.2f, 0.2f, 0.0f,
                                       10000.0f, 0.1f, FilterType::Lowpass24,
                                       0.0f, 0.0f, 0.0f,
                                       0.8f, 0.0f, 0.0f);

                if (!std::isfinite(outL) || !std::isfinite(outR))
                {
                    finite = false;
                    break;
                }
                totalEnergy += std::abs(outL) + std::abs(outR);
            }

            TEST_ASSERT(finite, "Osc1 shape " + std::to_string((int)shape1) + " and Osc2 shape " + std::to_string((int)shape2) + " are strictly finite");
            TEST_ASSERT(totalEnergy > 0.1f, "Osc1 shape " + std::to_string((int)shape1) + " and Osc2 shape " + std::to_string((int)shape2) + " produce sound");
        }
    }

    // 2. Test Sub Oscillator Isolation & Pitch (-1 Octave, -2 Octaves)
    // When Osc 1 and Osc 2 level are 0, Sub Osc alone produces signal
    {
        voice.reset();
        voice.noteOn(60, 1.0f, false);
        float outL = 0.0f, outR = 0.0f;
        int subZeroCrossingsMinus1 = 0;
        float lastL = 0.0f;

        // Sub Osc at -1 Octave (Middle C 60 -> C3: 130.81 Hz at 48kHz)
        for (int i = 0; i < 48000; ++i)
        {
            voice.renderNextSample(outL, outR, offsets,
                                   0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                   CrossModMode::FM,
                                   OscWaveform::Sine, 0, 0.0f, 0.0f, // Osc1 silent
                                   OscWaveform::Sine, 0, 0.0f, 0.0f, // Osc2 silent
                                   OscWaveform::Sine, SubOscOctave::OctaveMinus1, 1.0f, // Sub active!
                                   0.9f, 0.9f, 0.0f, // High cross-mod to prove Sub is isolated
                                   20000.0f, 0.0f, FilterType::Lowpass24,
                                   0.0f, 0.0f, 0.0f,
                                   1.0f, 0.0f, 0.0f);

            if (i > 4800 && lastL < 0.0f && outL >= 0.0f)
                subZeroCrossingsMinus1++;
            lastL = outL;
        }

        TEST_ASSERT(subZeroCrossingsMinus1 > 100, "Sub Oscillator renders audio when main oscillators are muted");

        // Sub Osc at -2 Octaves (C2: 65.4 Hz -> half the zero crossings of -1 Octave)
        voice.reset();
        voice.noteOn(60, 1.0f, false);
        int subZeroCrossingsMinus2 = 0;
        lastL = 0.0f;

        for (int i = 0; i < 48000; ++i)
        {
            voice.renderNextSample(outL, outR, offsets,
                                   0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                   CrossModMode::FM,
                                   OscWaveform::Sine, 0, 0.0f, 0.0f,
                                   OscWaveform::Sine, 0, 0.0f, 0.0f,
                                   OscWaveform::Sine, SubOscOctave::OctaveMinus2, 1.0f,
                                   0.9f, 0.9f, 0.0f,
                                   20000.0f, 0.0f, FilterType::Lowpass24,
                                   0.0f, 0.0f, 0.0f,
                                   1.0f, 0.0f, 0.0f);

            if (i > 4800 && lastL < 0.0f && outL >= 0.0f)
                subZeroCrossingsMinus2++;
            lastL = outL;
        }

        float octRatio = (float)subZeroCrossingsMinus1 / (float)subZeroCrossingsMinus2;
        TEST_ASSERT(std::abs(octRatio - 2.0f) < 0.05f, "Sub Osc Octave -2 is exactly one octave below Octave -1 (ratio ~ 2.0)");
    }

    // 3. Test Mod Matrix routing to SubOscLevel
    {
        ModMatrix matrix;
        matrix.setSlot(0, ModSource::ModWheel, ModDestination::SubOscLevel, 0.75f);
        ModSourceValues src;
        src.modWheel = 1.0f;
        ModDestinationOffsets dst;
        matrix.evaluate(src, dst);
        TEST_ASSERT(std::abs(dst.subOscLevel - 0.75f) < 0.001f, "SubOscLevel modulation in ModMatrix routes accurately");
    }
}

void testMidiLearn()
{
    std::cout << "\n=== Testing MidiLearnManager Real-Time Mapping & Persistence ===\n";
    MidiLearnManager mlm;

    TEST_ASSERT(!mlm.isLearning(), "MidiLearnManager starts not learning");

    // 1. Start learning mode
    mlm.startLearning("filterCutoff");
    TEST_ASSERT(mlm.isLearning(), "MidiLearnManager is in learning mode");
    TEST_ASSERT(mlm.isLearningParam("filterCutoff"), "isLearningParam correctly reports target param");
    TEST_ASSERT(mlm.getLearningParamID() == "filterCutoff", "getLearningParamID matches target");

    // Mock AudioProcessor with parameter
    struct TestAudioProcessor : public juce::AudioProcessor
    {
        TestAudioProcessor()
            : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
              apvts(*this, nullptr, "Parameters", createLayout())
        {}
        static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
        {
            std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID("filterCutoff", 1), "Cutoff", 20.0f, 20000.0f, 1000.0f));
            params.push_back(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID("crossMod1to2", 1), "CrossMod", 0.0f, 1.0f, 0.0f));
            return { params.begin(), params.end() };
        }
        void prepareToPlay(double, int) override {}
        void releaseResources() override {}
        void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
        juce::AudioProcessorEditor* createEditor() override { return nullptr; }
        bool hasEditor() const override { return false; }
        const juce::String getName() const override { return "Test"; }
        bool acceptsMidi() const override { return true; }
        bool producesMidi() const override { return false; }
        double getTailLengthSeconds() const override { return 0.0; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram(int) override {}
        const juce::String getProgramName(int) override { return ""; }
        void changeProgramName(int, const juce::String&) override {}
        void getStateInformation(juce::MemoryBlock&) override {}
        void setStateInformation(const void*, int) override {}

        juce::AudioProcessorValueTreeState apvts;
    };

    TestAudioProcessor testProc;

    // 2. Intercept CC message during learning
    auto learnMsg = juce::MidiMessage::controllerEvent(1, 74, 64);
    mlm.processMidiController(learnMsg, testProc.apvts);

    TEST_ASSERT(!mlm.isLearning(), "Learning mode finishes after CC event");
    int cc = -1, ch = -1;
    bool mapped = mlm.getMappingForParam("filterCutoff", cc, ch);
    TEST_ASSERT(mapped && cc == 74, "filterCutoff successfully mapped to CC 74");

    // 3. Process normal CC control updates
    auto ctrlMsg = juce::MidiMessage::controllerEvent(1, 74, 127);
    mlm.processMidiController(ctrlMsg, testProc.apvts);
    float val = testProc.apvts.getRawParameterValue("filterCutoff")->load();
    TEST_ASSERT(val > 19000.0f, "Incoming CC 74 at max (127) scales parameter to top of range");

    // 4. Map another parameter explicitly
    mlm.setMapping("crossMod1to2", 71, 0);
    int cc2 = -1, ch2 = -1;
    TEST_ASSERT(mlm.getMappingForParam("crossMod1to2", cc2, ch2) && cc2 == 71, "Explicit mapping sets CC 71 for crossMod1to2");

    // 5. XML Serialization & Deserialization
    juce::XmlElement xml("State");
    mlm.saveToXml(xml);

    MidiLearnManager mlmRestored;
    mlmRestored.loadFromXml(xml);
    int restCC1 = -1, restCh1 = -1;
    int restCC2 = -1, restCh2 = -1;
    TEST_ASSERT(mlmRestored.getMappingForParam("filterCutoff", restCC1, restCh1) && restCC1 == 74,
                "Restored manager has filterCutoff mapped to CC 74");
    TEST_ASSERT(mlmRestored.getMappingForParam("crossMod1to2", restCC2, restCh2) && restCC2 == 71,
                "Restored manager has crossMod1to2 mapped to CC 71");

    // Older versions could save an outdated copy of the map before the current one
    juce::XmlElement twice("State");
    MidiLearnManager outdated;
    outdated.setMapping("filterCutoff", 20, 0);
    outdated.saveToXml(twice);
    mlm.saveToXml(twice);
    MidiLearnManager fromOldProject;
    fromOldProject.loadFromXml(twice);
    TEST_ASSERT(fromOldProject.getMappingForParam("filterCutoff", restCC1, restCh1) && restCC1 == 74,
                "A project with an outdated copy of the map loads the current one");

    // 6. Unassign and Clear
    mlm.removeMappingForParam("filterCutoff");
    TEST_ASSERT(!mlm.getMappingForParam("filterCutoff", cc, ch), "removeMappingForParam unmaps filterCutoff");
    mlm.clearAllMappings();
    TEST_ASSERT(mlm.getAllMappings().empty(), "clearAllMappings empties all mappings");
}

void testMonoUnison()
{
    std::cout << "\n=== Testing Mono Unison Mode (8 Voices, Detune & Stereo Spread) ===\n";
    CrossModEngine engine;
    engine.prepare(44100.0, 512);
    engine.setVoiceMode(VoiceMode::MonoUnison);

    // 1. Note On triggers 8 unison voices
    engine.noteOn(60, 0.9f);
    uint32_t mask = engine.getActiveVoiceMask();
    int count = 0;
    for (int v = 0; v < 16; ++v)
        if (mask & (1u << v)) count++;
    TEST_ASSERT(count == 8, "Mono Unison mode allocates exactly 8 unison voices (mask 0xFF)");

    // 2. Render with unison detune controlled by voiceCrossMod
    juce::AudioBuffer<float> buf(2, 512);
    buf.clear();
    engine.processBlock(buf, VoiceMode::MonoUnison, CrossModMode::FM, 0.01f, 0.01f, 0.8f, // 0.8 voiceCrossMod = detune
                        OscWaveform::Saw, 0, 0.0f, 0.8f,
                        OscWaveform::Saw, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.0f, 0.0f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 0.75f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);

    float magL = buf.getMagnitude(0, 0, 512);
    float magR = buf.getMagnitude(1, 0, 512);
    TEST_ASSERT(std::isfinite(magL) && std::isfinite(magR), "Mono Unison renders strictly finite audio");
    TEST_ASSERT(magL > 0.05f && magR > 0.05f, "Mono Unison produces lush wide stereo sound");

    // 3. Legato handling in Mono Unison
    engine.noteOn(67, 0.8f);
    TEST_ASSERT((engine.getActiveVoiceMask() & 0xFF) == 0xFF, "All 8 unison voices remain active on legato transition to note 67");

    engine.noteOff(67);
    TEST_ASSERT((engine.getActiveVoiceMask() & 0xFF) == 0xFF, "All 8 unison voices fall back to note 60 in note stack");

    // 4. Release note
    engine.noteOff(60);
    // Render release
    buf.clear();
    for (int i = 0; i < 50; ++i)
    {
        engine.processBlock(buf, VoiceMode::MonoUnison, CrossModMode::FM, 0.01f, 0.01f, 0.8f,
                            OscWaveform::Saw, 0, 0.0f, 0.8f,
                            OscWaveform::Saw, 0, 0.0f, 0.8f,
                            OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                            0.0f, 0.0f,
                            10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                            0.01f, 0.01f, 0.0f, 0.01f, 0.01f, 0.01f, 0.0f, 0.01f, 0.01f, 0.01f, 0.0f, 0.01f,
                            1.0f, LFOShape::Sine, false, 0, false,
                            1.0f, LFOShape::Sine, false, 0, false,
                            0.8f, 0.0f, 0.75f, 0.0f,
                            FxOrder::Mod_Dly_Rvb,
                            ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                            DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                            ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);
    }
    TEST_ASSERT(engine.getActiveVoiceMask() == 0, "All 8 unison voices return to idle after note off and release");
}

void testPolyToMonoSwitch()
{
    std::cout << "\n=== Testing Poly to Mono Mode Switching Reliability ===\n";
    CrossModEngine engine;
    engine.prepare(44100.0, 512);

    // 1. Play chords in Poly mode
    engine.setVoiceMode(VoiceMode::PolyMultiMono);
    engine.noteOn(60, 0.8f);
    engine.noteOn(64, 0.8f);
    engine.noteOn(67, 0.8f);
    juce::AudioBuffer<float> buf(2, 256);
    buf.clear();
    engine.processBlock(buf, VoiceMode::PolyMultiMono, CrossModMode::FM, 0.0f, 0.0f, 0.0f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.0f, 0.0f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 0.75f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);
    TEST_ASSERT(buf.getMagnitude(0, 0, 256) > 0.01f, "Poly mode produces audio output");

    // 2. Switch to Mono mode
    engine.setVoiceMode(VoiceMode::Mono);

    // 3. Play single note in Mono mode
    engine.noteOn(62, 0.8f);
    buf.clear();
    engine.processBlock(buf, VoiceMode::Mono, CrossModMode::FM, 0.0f, 0.0f, 0.0f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                        0.0f, 0.0f,
                        10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                        0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                        1.0f, LFOShape::Sine, false, 0, false,
                        1.0f, LFOShape::Sine, false, 0, false,
                        0.8f, 0.0f, 0.75f, 0.0f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                        ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);
    float monoMag = buf.getMagnitude(0, 0, 256);
    TEST_ASSERT(monoMag > 0.01f, "Mono mode immediately and reliably emits sound after switching from Poly mode");
}

void testPolyXModAlgorithmsDiversity()
{
    std::cout << "\n=== Testing Polyphonic Cross-Modulation Algorithms Diversity ===\n";
    CrossModEngine engine;
    engine.prepare(44100.0, 512);

    auto renderChordWithMode = [&](VoiceMode mode, std::vector<float>& outSignal) {
        engine.reset();
        engine.setVoiceMode(mode);
        engine.noteOn(48, 0.9f); // C3
        engine.noteOn(55, 0.9f); // G3
        engine.noteOn(64, 0.9f); // E4

        juce::AudioBuffer<float> b(2, 512);
        b.clear();
        engine.processBlock(b, mode, CrossModMode::FM, 0.0f, 0.0f, 0.85f,
                            OscWaveform::Sine, 0, 0.0f, 0.8f,
                            OscWaveform::Sine, 0, 0.0f, 0.8f,
                            OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.0f,
                            0.0f, 0.0f,
                            10000.0f, 0.1f, FilterType::Lowpass24, 0.0f, 0.0f, 0.0f,
                            0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f, 0.01f, 0.1f, 0.8f, 0.01f,
                            1.0f, LFOShape::Sine, false, 0, false,
                            1.0f, LFOShape::Sine, false, 0, false,
                            0.8f, 0.0f, 0.75f, 0.0f,
                            FxOrder::Mod_Dly_Rvb,
                            ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.0f,
                            DelayFxType::Tape, 0.3f, 0.4f, 0.6f, 0.0f, false, 8,
                            ReverbFxType::Plate, 2.0f, 0.3f, 0.7f, 0.0f);
        outSignal.resize(512);
        for (int i = 0; i < 512; ++i)
            outSignal[i] = b.getSample(0, i);
    };

    std::vector<float> sigRing, sigSymp, sigRoot, sigChaos;
    renderChordWithMode(VoiceMode::CyclicRing, sigRing);
    renderChordWithMode(VoiceMode::SympatheticAll, sigSymp);
    renderChordWithMode(VoiceMode::RootDriver, sigRoot);
    renderChordWithMode(VoiceMode::ChaosDiffuse, sigChaos);

    auto computeDiff = [](const std::vector<float>& a, const std::vector<float>& b) {
        float sumSq = 0.0f;
        for (size_t i = 0; i < a.size(); ++i)
            sumSq += (a[i] - b[i]) * (a[i] - b[i]);
        return std::sqrt(sumSq / (float)a.size());
    };

    float diffRingSymp = computeDiff(sigRing, sigSymp);
    float diffRingChaos = computeDiff(sigRing, sigChaos);
    float diffSympRoot = computeDiff(sigSymp, sigRoot);
    float diffRootChaos = computeDiff(sigRoot, sigChaos);

    TEST_ASSERT(diffRingSymp > 0.01f, "CyclicRing and SympatheticAll have distinct acoustic signatures");
    TEST_ASSERT(diffRingChaos > 0.01f, "CyclicRing and ChaosDiffuse have distinct acoustic signatures");
    TEST_ASSERT(diffSympRoot > 0.01f, "SympatheticAll and RootDriver have distinct acoustic signatures");
    TEST_ASSERT(diffRootChaos > 0.01f, "RootDriver and ChaosDiffuse have distinct acoustic signatures");
}

void testAudioRateFilterModulationStability()
{
    std::cout << "\n=== Testing Audio-Rate Filter Modulation & Cyclic Ring Stability ===\n";

    // 1. Direct VintageFilter Stress Test under 2000 Hz cutoff modulation & extreme resonance
    VintageFilter filter;
    filter.setSampleRate(44100.0);

    for (auto type : { FilterType::Lowpass24, FilterType::Lowpass12, FilterType::Bandpass12, FilterType::Highpass12 })
    {
        bool allFinite = true;
        bool hasSignal = false;
        filter.reset();

        for (int i = 0; i < 44100; ++i)
        {
            // Rapid audio rate modulation of cutoff frequency at 1200 Hz between 50 Hz and 18000 Hz
            float modLfo = std::sin(i * (2.0f * 3.14159265f * 1200.0f / 44100.0f));
            float cutoff = 1000.0f * std::pow(2.0f, modLfo * 4.0f); // sweeps 62.5 Hz to 16 kHz
            filter.setParameters(cutoff, 0.99f, type, 0.8f);

            float inSig = std::sin(i * (2.0f * 3.14159265f * 110.0f / 44100.0f)); // 110 Hz input
            float out = filter.processSample(inSig);

            if (!std::isfinite(out) || std::abs(out) > 15.0f)
            {
                allFinite = false;
                break;
            }
            if (std::abs(out) > 0.001f)
                hasSignal = true;
        }

        TEST_ASSERT(allFinite, "VintageFilter remains 100% stable under 1.2kHz audio-rate cutoff modulation");
        TEST_ASSERT(hasSignal, "VintageFilter outputs audio signal under audio-rate modulation");
    }

    // 2. Full Engine Stress Test: Low Chord + Cyclic Ring + Voice X-Mod 1.0 + 880 Hz LFO Filter Modulation
    CrossModEngine engine;
    engine.prepare(44100.0, 512);
    engine.setVoiceMode(VoiceMode::CyclicRing);

    // Set ModMatrix: LFO 1 -> FilterCutoff at +1.0 depth
    engine.setModMatrixSlot(0, ModSource::LFO1, ModDestination::FilterCutoff, 1.0f);

    // Play low chord: C2 (36), G2 (43), C3 (48), E3 (52)
    engine.noteOn(36, 0.9f);
    engine.noteOn(43, 0.9f);
    engine.noteOn(48, 0.9f);
    engine.noteOn(52, 0.9f);

    juce::AudioBuffer<float> block(2, 512);
    bool engineStable = true;
    bool engineHasSound = false;

    // Process 40 blocks (~0.46 seconds of audio) with voice cross-mod at 1.0 and audio-rate LFO at 880 Hz
    for (int b = 0; b < 40; ++b)
    {
        block.clear();
        engine.processBlock(block,
                            VoiceMode::CyclicRing,
                            CrossModMode::FM,
                            0.0f, 0.0f,
                            1.0f, // Maximum voice cross-mod depth
                            OscWaveform::Saw, 0, 0.0f, 0.8f,
                            OscWaveform::Square, 0, 0.0f, 0.8f,
                            OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.5f,
                            0.75f, 0.75f, // Internal cross-mod
                            1500.0f, 0.95f, FilterType::Lowpass24, // High resonance
                            0.6f, 0.5f, 0.0f,
                            0.005f, 0.1f, 0.9f, 0.05f, // Envelopes
                            0.005f, 0.1f, 0.9f, 0.05f,
                            0.005f, 0.1f, 0.9f, 0.05f,
                            880.0f, LFOShape::Sine, false, 0, false, // LFO1 at 880 Hz audio rate!
                            2.0f, LFOShape::Triangle, false, 0, false,
                            0.8f, 0.0f, 0.8f, 0.3f,
                            FxOrder::Mod_Dly_Rvb,
                            ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.2f,
                            DelayFxType::Tape, 0.3f, 0.4f, 0.5f, 0.2f, false, 8,
                            ReverbFxType::Hall, 2.5f, 0.4f, 0.7f, 0.2f);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float* p = block.getReadPointer(ch);
            for (int s = 0; s < 512; ++s)
            {
                if (!std::isfinite(p[s]) || std::abs(p[s]) > 20.0f)
                {
                    engineStable = false;
                    break;
                }
            }
        }

        if (block.getMagnitude(0, 0, 512) > 0.01f)
            engineHasSound = true;
    }

    TEST_ASSERT(engineStable, "Engine buffer is completely free of NaNs/Infs during Cyclic Ring + Audio-rate filter mod");
    TEST_ASSERT(engineHasSound, "Engine maintains continuous sound without audio dropouts or silence lockup");

    // 3. Verify Note Off and re-triggering recovers cleanly
    engine.allNotesOff();
    block.clear();
    for (int b = 0; b < 10; ++b)
    {
        engine.processBlock(block, VoiceMode::CyclicRing, CrossModMode::FM, 0.0f, 0.0f, 1.0f,
                            OscWaveform::Saw, 0, 0.0f, 0.8f,
                            OscWaveform::Square, 0, 0.0f, 0.8f,
                            OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.5f,
                            0.75f, 0.75f, 1500.0f, 0.95f, FilterType::Lowpass24,
                            0.6f, 0.5f, 0.0f,
                            0.005f, 0.1f, 0.9f, 0.01f,
                            0.005f, 0.1f, 0.9f, 0.01f,
                            0.005f, 0.1f, 0.9f, 0.01f,
                            880.0f, LFOShape::Sine, false, 0, false,
                            2.0f, LFOShape::Triangle, false, 0, false,
                            0.8f, 0.0f, 0.8f, 0.3f,
                            FxOrder::Mod_Dly_Rvb,
                            ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.2f,
                            DelayFxType::Tape, 0.3f, 0.4f, 0.5f, 0.2f, false, 8,
                            ReverbFxType::Hall, 2.5f, 0.4f, 0.7f, 0.2f);
    }

    // Retrigger a note
    engine.noteOn(60, 0.8f);
    block.clear();
    engine.processBlock(block, VoiceMode::CyclicRing, CrossModMode::FM, 0.0f, 0.0f, 1.0f,
                        OscWaveform::Saw, 0, 0.0f, 0.8f,
                        OscWaveform::Square, 0, 0.0f, 0.8f,
                        OscWaveform::Sine, SubOscOctave::OctaveMinus1, 0.5f,
                        0.75f, 0.75f, 1500.0f, 0.95f, FilterType::Lowpass24,
                        0.6f, 0.5f, 0.0f,
                        0.005f, 0.1f, 0.9f, 0.05f,
                        0.005f, 0.1f, 0.9f, 0.05f,
                        0.005f, 0.1f, 0.9f, 0.05f,
                        880.0f, LFOShape::Sine, false, 0, false,
                        2.0f, LFOShape::Triangle, false, 0, false,
                        0.8f, 0.0f, 0.8f, 0.3f,
                        FxOrder::Mod_Dly_Rvb,
                        ModFxType::Chorus, 1.0f, 0.5f, 0.2f, 0.2f,
                        DelayFxType::Tape, 0.3f, 0.4f, 0.5f, 0.2f, false, 8,
                        ReverbFxType::Hall, 2.5f, 0.4f, 0.7f, 0.2f);

    TEST_ASSERT(block.getMagnitude(0, 0, 512) > 0.01f, "Engine cleanly sounds new notes after stress recovery");
}

void testSustainPedalAndRepeatability()
{
    std::cout << "\n=== Testing Sustain Pedal, Note-Start Settings & Repeatable Renders ===\n";

    const auto render = [](CrossModEngine& engine, juce::AudioBuffer<float>& buf, VoiceMode mode, float delayMix = 0.0f)
    {
        buf.clear();
        engine.processBlock(buf, mode, CrossModMode::FM, 0.0f, 0.0f, 0.0f,
                            OscWaveform::Saw, 0, 0.0f, 0.8f, OscWaveform::Square, 0, 5.0f, 0.5f,
                            OscWaveform::Square, SubOscOctave::OctaveMinus1, 0.2f, 0.2f, 0.1f,
                            2000.0f, 0.3f, FilterType::Lowpass24, 0.2f, 0.5f, 0.3f,
                            0.001f, 0.1f, 0.8f, 0.01f, 0.01f, 0.2f, 0.5f, 0.1f, 0.01f, 0.2f, 0.5f, 0.1f,
                            5.0f, LFOShape::SampleAndHold, false, 6, true, 1.0f, LFOShape::Sine, false, 6, false,
                            0.7f, 0.0f, 0.5f, 0.2f, FxOrder::Mod_Dly_Rvb,
                            ModFxType::Chorus, 0.5f, 0.5f, 0.0f, 0.0f,
                            DelayFxType::Digital, 0.1f, 0.5f, 0.8f, delayMix, false, 6,
                            ReverbFxType::Hall, 1.0f, 0.5f, 0.5f, 0.0f);
        return buf.getMagnitude(0, buf.getNumSamples());
    };

    for (auto mode : { VoiceMode::PolyMultiMono, VoiceMode::Mono, VoiceMode::MonoUnison })
    {
        auto engine = std::make_unique<CrossModEngine>();
        engine->prepare(44100.0, 512);
        juce::AudioBuffer<float> buf(2, 512);

        // The very first note, straight after loading in any voice mode, must sound
        engine->setNoteStartParameters(mode, 0.0f, 0.0f, true, false);
        engine->setSustainPedal(true);
        engine->noteOn(60, 0.9f);
        TEST_ASSERT(render(*engine, buf, mode) > 0.01f, "First note after loading sounds");

        engine->noteOff(60);
        for (int i = 0; i < 40; ++i) render(*engine, buf, mode);
        TEST_ASSERT(render(*engine, buf, mode) > 0.01f, "Sustain pedal holds a released note");

        engine->setSustainPedal(false);
        for (int i = 0; i < 40; ++i) render(*engine, buf, mode);
        TEST_ASSERT(render(*engine, buf, mode) < 0.001f, "Lifting the pedal releases it");
    }

    // Two engines given the same notes must sound identical, random modulation included
    const auto bounce = [&]
    {
        auto engine = std::make_unique<CrossModEngine>();
        engine->prepare(44100.0, 4096);
        engine->setModMatrixSlot(0, ModSource::RandomSH, ModDestination::FilterCutoff, 0.5f);
        engine->setModMatrixSlot(1, ModSource::LFO1, ModDestination::Osc1Pitch, 0.3f);
        engine->noteOn(48, 0.9f);
        engine->noteOn(55, 0.7f);
        juce::AudioBuffer<float> buf(2, 4096);
        render(*engine, buf, VoiceMode::PolyMultiMono);
        return buf;
    };
    const auto first = bounce(), second = bounce();
    float difference = 0.0f;
    for (int i = 0; i < first.getNumSamples(); ++i)
        difference = std::max(difference, std::abs(first.getSample(0, i) - second.getSample(0, i)));
    TEST_ASSERT(difference == 0.0f, "Same notes give an identical render");

    // Turning the delay back on after a long pause must not replay old echoes
    auto engine = std::make_unique<CrossModEngine>();
    engine->prepare(44100.0, 512);
    juce::AudioBuffer<float> buf(2, 512);
    engine->noteOn(60, 1.0f);
    for (int i = 0; i < 20; ++i) render(*engine, buf, VoiceMode::PolyMultiMono, 0.5f);
    engine->noteOff(60);
    for (int i = 0; i < 300; ++i) render(*engine, buf, VoiceMode::PolyMultiMono, 0.0f);
    float replayed = 0.0f;
    for (int i = 0; i < 60; ++i) replayed = std::max(replayed, render(*engine, buf, VoiceMode::PolyMultiMono, 0.5f));
    TEST_ASSERT(replayed < 0.0001f, "No old echoes when the delay is turned back on");
}

void testDrawnWaves()
{
    std::cout << "\n--- Testing Drawn Waves ---" << std::endl;
    const WaveTable table(WaveFrames::getDefault());
    TEST_ASSERT(table.getNumFrames() == 4, "Default wave has four frames");

    float sineError = 0.0f;
    for (int i = 0; i < 1000; ++i)
        sineError = std::max(sineError, std::abs(table.read((float) i * 0.0123f, 0.0f, 0) * 1.0f - std::sin((float) i * 0.0123f) * table.read(1.5707963f, 0.0f, 0)));
    TEST_ASSERT(sineError < 0.002f, "The sine frame reads back as a sine");

    // No harmonic above half the sample rate at any pitch
    bool bandlimited = true;
    for (float cycles = 0.0002f; cycles < 0.49f; cycles *= 1.07f)
    {
        const int harmonics = 1024 >> WaveTable::getLevel(cycles);
        bandlimited = bandlimited && (harmonics * cycles <= 0.5f || harmonics == 1);
        bandlimited = bandlimited && (harmonics == 1024 || harmonics * cycles >= 0.124f); // and not duller than needed
    }
    TEST_ASSERT(bandlimited, "High notes use a bandwidth that does not alias");

    const auto original = WaveFrames::getDefault();
    const auto copy = WaveFrames::fromText(original.toText());
    float difference = copy.frames.size() == original.frames.size() ? 0.0f : 1.0f;
    for (size_t f = 0; f < copy.frames.size(); ++f)
        for (size_t i = 0; i < (size_t) WaveFrames::size; ++i)
            difference = std::max(difference, std::abs(copy.frames[f][i] - original.frames[f][i]));
    TEST_ASSERT(difference < 1.0e-4f, "Waves survive saving");
    TEST_ASSERT(WaveFrames::fromText("rubbish").frames.empty() && WaveFrames::fromText({}).frames.empty(), "Damaged saved waves are refused");

    TEST_ASSERT(WaveFrames::fromSamples(std::vector<float>(600, 0.5f)).frames.size() == 1, "A short file is one cycle");
    TEST_ASSERT(WaveFrames::fromSamples(std::vector<float>(2048 * 5, 0.5f)).frames.size() == 5, "A long file is a wavetable");
    TEST_ASSERT(WaveFrames::fromSamples(std::vector<float>(2048 * 256, 0.5f)).frames.size() == 64, "Large wavetables are thinned to 64 frames");
}

static float setAndGet(CrossModProcessor& p, const juce::ParameterID& id, float value)
{
    auto* parameter = p.getAPVTS().getParameter(id.getParamID());
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    return p.getAPVTS().getRawParameterValue(id.getParamID())->load();
}

/** Plays MIDI from the first sample and returns the left channel */
static std::vector<float> renderNotes(CrossModProcessor& p, const std::vector<juce::MidiMessage>& start, int blocks, int skip = 0)
{
    std::vector<float> result;
    juce::AudioBuffer<float> buffer(2, 256);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
            for (const auto& m : start) midi.addEvent(m, 0);
        p.processBlock(buffer, midi);
        if (b >= skip)
            result.insert(result.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + 256);
    }
    return result;
}

static double amountAt(const std::vector<float>& x, double frequency)
{
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double window = 0.5 - 0.5 * std::cos(6.283185307179586 * (double) i / (double) x.size());
        re += window * x[i] * std::cos(6.283185307179586 * frequency * (double) i / 48000.0);
        im += window * x[i] * std::sin(6.283185307179586 * frequency * (double) i / 48000.0);
    }
    return std::sqrt(re * re + im * im) / (double) x.size();
}

static void makePlainSine(CrossModProcessor& p)
{
    p.setPlayConfigDetails(0, 2, 48000.0, 256);
    p.prepareToPlay(48000.0, 256);
    for (auto* parameter : p.getParameters())
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
    setAndGet(p, CrossModIDs::osc1Waveform, 0.0f);
    setAndGet(p, CrossModIDs::osc2Level, 0.0f);
    setAndGet(p, CrossModIDs::subOscLevel, 0.0f);
    setAndGet(p, CrossModIDs::crossMod1to2, 0.0f);
    setAndGet(p, CrossModIDs::crossMod2to1, 0.0f);
    setAndGet(p, CrossModIDs::voiceCrossMod, 0.0f);
    setAndGet(p, CrossModIDs::filterCutoff, 20000.0f);
    setAndGet(p, CrossModIDs::filterEnvAmt, 0.0f);
    setAndGet(p, CrossModIDs::ampSustain, 1.0f);
    setAndGet(p, CrossModIDs::vcaSaturation, 0.0f);
    setAndGet(p, CrossModIDs::stereoWidth, 0.0f);
}

void testDrawnWavesInPlugin()
{
    std::cout << "\n--- Testing Drawn Waves, Matrix, MPE and Tuning in the Plugin ---" << std::endl;
    CrossModProcessor p;
    makePlainSine(p);
    using M = juce::MidiMessage;
    const M on = M::noteOn(1, 69, 1.0f), off = M::noteOff(1, 69);

    // A drawn wave with only the 3rd harmonic
    WaveFrames wave;
    wave.frames.resize(1);
    for (int i = 0; i < WaveFrames::size; ++i)
        wave.frames[0][(size_t) i] = std::sin(6.2831853f * 3.0f * (float) i / (float) WaveFrames::size);
    p.setDrawnWave(0, wave);
    auto plain = renderNotes(p, { on }, 80, 20);
    TEST_ASSERT(amountAt(plain, 440.0) > 20.0 * amountAt(plain, 1320.0), "The normal wave plays until the drawn one is switched on");
    renderNotes(p, { off }, 300);
    setAndGet(p, CrossModIDs::osc1Drawn, 1.0f);
    auto drawn = renderNotes(p, { on }, 80, 20);
    TEST_ASSERT(amountAt(drawn, 1320.0) > 20.0 * amountAt(drawn, 440.0), "The drawn wave is what is heard");
    renderNotes(p, { off }, 300);

    // Saved with the project, and undoable
    juce::MemoryBlock saved;
    p.getStateInformation(saved);
    p.getUndoManager().beginNewTransaction();
    p.setDrawnWave(0, WaveFrames::getDefault());
    p.getUndoManager().undo();
    TEST_ASSERT(p.getDrawnWave(0).frames.size() == 1, "Drawing can be undone");
    {
        CrossModProcessor second;
        second.prepareToPlay(48000.0, 256);
        second.setStateInformation(saved.getData(), (int) saved.getSize());
        const auto again = renderNotes(second, { on }, 80, 20);
        TEST_ASSERT(amountAt(again, 1320.0) > 20.0 * amountAt(again, 440.0), "A reopened project plays the drawn wave");
    }

    // Matrix: a dragged source fills the next free slot, also beyond the old eight
    setAndGet(p, CrossModIDs::osc1Drawn, 0.0f);
    for (int i = 0; i < 8; ++i)
    {
        setAndGet(p, CrossModIDs::modSlotSource(i), (float) ModSource::LFO1);
        setAndGet(p, CrossModIDs::modSlotDest(i), (float) ModDestination::VCAPan);
    }
    TEST_ASSERT(cm::Routes::connect(p.getAPVTS(), (int) ModSource::ModWheel, ModDestination::Osc1Pitch) == 8, "The ninth route gets slot 9");
    TEST_ASSERT(cm::Routes::connect(p.getAPVTS(), (int) ModSource::ModWheel, ModDestination::Osc1Pitch) == 8, "The same route is not added twice");
    setAndGet(p, CrossModIDs::modSlotAmount(8), 0.5f); // 12 semitones at full wheel
    auto wheel = renderNotes(p, { M::controllerEvent(1, 1, 127), on }, 80, 20);
    TEST_ASSERT(amountAt(wheel, 880.0) > 20.0 * amountAt(wheel, 440.0), "Slot 9 modulates");
    renderNotes(p, { off, M::controllerEvent(1, 1, 0) }, 300);
    TEST_ASSERT(ParameterFactory::getModDestinationFor("filterCutoff") == ModDestination::FilterCutoff
                    && ParameterFactory::getModDestinationFor("ampAttack") == ModDestination::None, "Knobs know their matrix destination");

    ModMatrixSlot slot;
    slot.curve = ModCurve::Exponential;
    TEST_ASSERT(slot.shape(-0.5f) == -0.25f, "The exponential curve keeps the sign");
    bool curvesMeet = true;
    for (int c = 0; c < 5; ++c)
    {
        slot.curve = static_cast<ModCurve>(c);
        curvesMeet = curvesMeet && slot.shape(0.0f) == 0.0f && std::abs(slot.shape(1.0f) - 1.0f) < 1.0e-6f && std::abs(slot.shape(-1.0f) + 1.0f) < 1.0e-6f;
    }
    TEST_ASSERT(curvesMeet, "All curves reach the same ends");

    // MPE: a bend on one channel moves only that key
    setAndGet(p, CrossModIDs::mpeOn, 1.0f);
    setAndGet(p, CrossModIDs::mpeBendRange, 12.0f);
    auto mpe = renderNotes(p, { M::pitchWheel(3, 16383), M::noteOn(2, 57, 1.0f), M::noteOn(3, 69, 1.0f) }, 80, 20);
    TEST_ASSERT(amountAt(mpe, 220.0) > 0.01 && amountAt(mpe, 880.0) > 0.01 && amountAt(mpe, 440.0) < 0.1 * amountAt(mpe, 880.0), "MPE bends one key alone");
    // Its channel is reused while it fades: the old key must not move
    setAndGet(p, CrossModIDs::ampRelease, 2.0f);
    auto reused = renderNotes(p, { M::noteOff(3, 69), M::pitchWheel(3, 8192), M::noteOn(3, 71, 1.0f) }, 60);
    TEST_ASSERT(amountAt(reused, 880.0) > 5.0 * amountAt(reused, 440.0), "A fading key keeps its bend");
    renderNotes(p, { M::noteOff(2, 57), M::noteOff(3, 71) }, 10);
    setAndGet(p, CrossModIDs::mpeOn, 0.0f);
    setAndGet(p, CrossModIDs::ampRelease, 0.05f);
    renderNotes(p, { M::allNotesOff(1) }, 2500);

    // Tuning, saved with the project
    auto& tuning = p.getEngine().getTuning();
    TEST_ASSERT(tuning.setScale("Quarter tones\n24\n" + NoteTuning::getEqualScale(24).fromFirstOccurrenceOf("\n24\n", false, false), "24").isEmpty(), "A Scala scale loads");
    auto quarter = renderNotes(p, { M::noteOn(1, 71, 1.0f) }, 80, 20); // two quarter tones above A
    TEST_ASSERT(amountAt(quarter, 466.164) > 10.0 * amountAt(quarter, 493.883), "Notes follow the scale");
    p.getStateInformation(saved);
    CrossModProcessor third;
    third.setStateInformation(saved.getData(), (int) saved.getSize());
    TEST_ASSERT(third.getEngine().getTuning().getName() == "24", "The tuning is saved with the project");
}

void testFilterModels()
{
    std::cout << "\n--- Testing Filter Models ---" << std::endl;
    // Level of a sine after the filter, in dB against what went in
    const auto gain = [](FilterModel model, FilterType type, float cutoff, float resonance, double hz)
    {
        VintageFilter filter;
        filter.setSampleRate(48000.0);
        filter.setModel(model);
        double in = 0.0, out = 0.0;
        for (int i = 0; i < 24000; ++i)
        {
            const float x = 0.05f * (float) std::sin(6.283185307179586 * hz * i / 48000.0);
            filter.setParameters(cutoff, resonance, type, 0.0f);
            const float y = filter.processSample(x);
            if (i >= 12000) { in += x * x; out += y * y; }
        }
        return 10.0 * std::log10(out / in + 1.0e-12);
    };
    const auto ladder = [&](FilterType type, double hz) { return gain(FilterModel::Ladder, type, 1000.0f, 0.0f, hz); };
    std::cout << "Ladder LP24 100/4000/8000 Hz: " << ladder(FilterType::Lowpass24, 100.0) << " " << ladder(FilterType::Lowpass24, 4000.0) << " " << ladder(FilterType::Lowpass24, 8000.0) << std::endl;
    TEST_ASSERT(std::abs(ladder(FilterType::Lowpass24, 100.0)) < 1.0, "The ladder passes lows");
    TEST_ASSERT(ladder(FilterType::Lowpass24, 4000.0) < -40.0, "Four poles two octaves up");
    TEST_ASSERT(ladder(FilterType::Lowpass12, 4000.0) > -30.0 && ladder(FilterType::Lowpass12, 4000.0) < -18.0, "Two poles two octaves up");
    TEST_ASSERT(ladder(FilterType::Highpass12, 100.0) < -30.0 && std::abs(ladder(FilterType::Highpass12, 10000.0)) < 1.5, "The ladder's high-pass");
    TEST_ASSERT(ladder(FilterType::Bandpass12, 1000.0) > ladder(FilterType::Bandpass12, 100.0) + 10.0
                    && ladder(FilterType::Bandpass12, 1000.0) > ladder(FilterType::Bandpass12, 10000.0) + 10.0, "The ladder's band-pass");
    TEST_ASSERT(gain(FilterModel::Ladder, FilterType::Lowpass24, 1000.0f, 0.9f, 1000.0) > gain(FilterModel::Ladder, FilterType::Lowpass24, 1000.0f, 0.0f, 1000.0) + 15.0, "Resonance peaks at the cutoff");

    TEST_ASSERT(gain(FilterModel::Notch, FilterType::Lowpass24, 1000.0f, 0.3f, 1000.0) < -28.0
                    && std::abs(gain(FilterModel::Notch, FilterType::Lowpass24, 1000.0f, 0.3f, 100.0)) < 1.0
                    && std::abs(gain(FilterModel::Notch, FilterType::Lowpass24, 1000.0f, 0.3f, 10000.0)) < 1.5, "The notch removes only its frequency");

    std::cout << "Notch 100/1000/10000 Hz: ";
    for (const double hz : { 100.0, 1000.0, 10000.0 }) std::cout << gain(FilterModel::Notch, FilterType::Lowpass24, 1000.0f, 0.3f, hz) << " ";
    std::cout << std::endl;
    const auto comb = [&](FilterType type, double hz) { return gain(FilterModel::Comb, type, 480.0f, 0.8f, hz); };
    TEST_ASSERT(comb(FilterType::Bandpass12, 480.0) > comb(FilterType::Bandpass12, 720.0) + 12.0
                    && comb(FilterType::Bandpass12, 960.0) > comb(FilterType::Bandpass12, 720.0) + 12.0, "The comb rings at its pitch and overtones");
    TEST_ASSERT(comb(FilterType::Highpass12, 240.0) > comb(FilterType::Highpass12, 480.0) + 12.0, "Inverted, it rings an octave lower on odd harmonics");

    const auto vowel = [&](float cutoff, double hz) { return gain(FilterModel::Vowel, FilterType::Lowpass24, cutoff, 0.5f, hz); };
    TEST_ASSERT(vowel(100.0f, 325.0) > vowel(100.0f, 1600.0) + 10.0, "U is dark");
    TEST_ASSERT(vowel(8000.0f, 2100.0) > vowel(100.0f, 2100.0) + 8.0, "I has its bright second formant");

    // The four that sing: silent below the edge, one steady tone above it, in tune everywhere, and as the picture shows
    const auto whistle = [](FilterModel model, FilterType type, float cutoff, float resonance, double& hz)
    {
        VintageFilter filter;
        filter.setSampleRate(48000.0);
        filter.setModel(model);
        float peak = 0.0f, last = 0.0f;
        double first = 0.0, latest = 0.0;
        int crossings = 0;
        for (int i = 0; i < 96000; ++i)
        {
            filter.setParameters(cutoff, resonance, type, 0.0f);
            const float y = filter.processSample(0.0f);
            if (i > 48000)
            {
                peak = std::max(peak, std::abs(y));
                if (last < 0.0f && y >= 0.0f)
                {
                    latest = i - 1 + last / (last - y);
                    if (crossings++ == 0) first = latest;
                }
            }
            last = y;
        }
        hz = crossings > 2 ? (crossings - 1) * 48000.0 / (latest - first) : 0.0;
        return peak;
    };
    for (const auto model : { FilterModel::Transistor, FilterModel::Diode, FilterModel::Cascade, FilterModel::Screamer })
    {
        const auto name = ParameterFactory::getFilterModelChoices()[(int) model].toStdString();
        double hz = 0.0, worst = 0.0;
        float quietest = 100.0f, loudest = 0.0f;
        TEST_ASSERT(whistle(model, FilterType::Lowpass24, 440.0f, 0.8f, hz) < 0.001f, name << " is silent at 80%");
        for (int type = 0; type < 4; ++type)
            for (const float cutoff : { 110.0f, 440.0f, 1760.0f, 7040.0f })
            {
                const float peak = whistle(model, static_cast<FilterType>(type), cutoff, 1.0f, hz);
                worst = std::max(worst, std::abs(1200.0 * std::log2(hz / cutoff)));
                quietest = std::min(quietest, peak);
                loudest = std::max(loudest, peak);
            }
        TEST_ASSERT(quietest > 0.25f && loudest < 2.2f, name << " whistles in every type (" << quietest << " to " << loudest << ")");
        TEST_ASSERT(worst < 8.0, name << " whistles in tune (within " << worst << " cents)");
        double off = 0.0;
        for (int type = 0; type < 4; ++type)
            for (const double at : { 100.0, 700.0, 1000.0, 3000.0 })
            {
                const double shown = 20.0 * std::log10(VintageFilter::getResponse(model, static_cast<FilterType>(type), 1000.0f, 0.5f, 48000.0, (float) at));
                if (shown > -30.0) // further down there is more distortion than sound
                    off = std::max(off, std::abs(gain(model, static_cast<FilterType>(type), 1000.0f, 0.5f, at) - shown));
            }
        TEST_ASSERT(off < 1.5, name << ": the picture shows what it does (within " << off << " dB)");
    }

    // Every model stays tame while everything moves at audio rate
    ModRandom random;
    for (int model = 0; model < VintageFilter::numModels; ++model)
        for (const double rate : { 44100.0, 192000.0 })
        {
            VintageFilter filter;
            filter.setSampleRate(rate);
            filter.setModel(static_cast<FilterModel>(model));
            float loudest = 0.0f;
            bool finite = true;
            for (int i = 0; i < 100000; ++i)
            {
                filter.setParameters(1000.0f * std::exp2(5.0f * random.nextBipolar()), 0.5f + 0.5f * random.nextBipolar(),
                                     static_cast<FilterType>((i / 5000) % 4), 1.0f);
                const float y = filter.processSample(random.nextBipolar() * 2.0f);
                finite = finite && std::isfinite(y);
                loudest = std::max(loudest, std::abs(y));
            }
            TEST_ASSERT(finite && loudest < 12.0f, "Model " << model << " is stable at " << rate << " Hz (peak " << loudest << ")");
        }
}

/** A released note must let go of the others little by little, not all at once when it falls silent */
void testReleasedNotesLetGo()
{
    std::cout << "\n--- Testing Released Notes in the X-Mod Modes ---" << std::endl;
    using M = juce::MidiMessage;
    const auto rms = [](const std::vector<float>& x, size_t from, size_t to) { double e = 0.0; for (size_t i = from; i < to; ++i) e += x[i] * x[i]; return std::sqrt(e / (double) (to - from)); };
    const auto rate = [](const std::vector<float>& x, size_t from, size_t to) { int n = 0; for (size_t i = from + 1; i < to; ++i) n += x[i - 1] < 0.0f && x[i] >= 0.0f; return (double) n; };
    for (const auto mode : { VoiceMode::CyclicRing, VoiceMode::SympatheticAll, VoiceMode::RootDriver, VoiceMode::ChaosDiffuse })
    {
        CrossModProcessor p;
        makePlainSine(p);
        setAndGet(p, CrossModIDs::voiceMode, (float) mode);
        setAndGet(p, CrossModIDs::crossModMode, (float) CrossModMode::FM);
        setAndGet(p, CrossModIDs::voiceCrossMod, 0.5f);
        setAndGet(p, CrossModIDs::ampRelease, 0.5f);
        renderNotes(p, { M::noteOn(1, 57, 1.0f), M::noteOn(1, 64, 1.0f) }, 100);
        // The lower note goes; the upper one stays
        std::vector<float> sound;
        size_t silentAt = 0;
        for (int block = 0; block < 700; ++block)
        {
            const auto part = block == 0 ? renderNotes(p, { M::noteOff(1, 57) }, 1) : renderNotes(p, {}, 1);
            sound.insert(sound.end(), part.begin(), part.end());
            const auto mask = p.getEngine().getActiveVoiceMask();
            if (silentAt == 0 && (mask & (mask - 1)) == 0)
                silentAt = sound.size();
        }
        const size_t half = 4800;
        TEST_ASSERT(silentAt > 3 * half && silentAt + 3 * half < sound.size(), "The released note rings out");
        const double levelBefore = rms(sound, silentAt - 2 * half, silentAt - half), levelAfter = rms(sound, silentAt + half, silentAt + 2 * half);
        const double pitchBefore = rate(sound, silentAt - 2 * half, silentAt - half), pitchAfter = rate(sound, silentAt + half, silentAt + 2 * half);
        TEST_ASSERT(std::abs(levelBefore / levelAfter - 1.0) < 0.03 && std::abs(pitchBefore - pitchAfter) < 2.0,
                    "Mode " << (int) mode << ": nothing changes when it falls silent (level " << levelBefore << " to " << levelAfter << ", pitch " << pitchBefore << " to " << pitchAfter << ")");
        renderNotes(p, { M::noteOff(1, 64) }, 700);
    }
}

void testNewChoicesKeepTheirPlaces()
{
    std::cout << "\n--- Testing Filter Models, Sub Octaves and Tracking in Old Projects ---" << std::endl;
    CrossModProcessor p;
    const auto choiceAt = [&](const juce::ParameterID& id, float place)
    {
        auto* parameter = p.getAPVTS().getParameter(id.getParamID());
        parameter->setValueNotifyingHost(place);
        TEST_ASSERT(std::abs(parameter->getValue() - place) < 0.13f, "The place read back is the one set");
        return parameter->getCurrentValueAsText();
    };
    TEST_ASSERT(choiceAt(CrossModIDs::filterModel, 0.0f) == "Classic" && choiceAt(CrossModIDs::filterModel, 0.25f) == "Ladder" && choiceAt(CrossModIDs::filterModel, 0.5f) == "Notch"
                    && choiceAt(CrossModIDs::filterModel, 0.75f) == "Comb" && choiceAt(CrossModIDs::filterModel, 1.0f) == "Vowel", "Automation of the five old filters still picks them");
    TEST_ASSERT(choiceAt(CrossModIDs::subOscOctave, 0.0f) == "-1 Octave" && choiceAt(CrossModIDs::subOscOctave, 1.0f) == "-2 Octaves", "and that of the two old octaves");
    for (const auto& id : { CrossModIDs::filterModel, CrossModIDs::subOscOctave })
    {
        auto* parameter = dynamic_cast<juce::AudioParameterChoice*>(p.getAPVTS().getParameter(id.getParamID()));
        for (int i = 0; i < parameter->choices.size(); ++i)
        {
            setAndGet(p, id, (float) i);
            TEST_ASSERT(parameter->getIndex() == i && parameter->getCurrentValueAsText() == parameter->choices[i], "Choice " << i << " can be reached");
        }
    }
    auto* track = p.getAPVTS().getParameter(CrossModIDs::filterKeyTrack.getParamID());
    TEST_ASSERT(track->getText(track->convertTo0to1(0.5f), 32) == "100%" && track->getText(1.0f, 32) == "200%" && std::abs(track->getValueForText("100%") - 0.5f) < 0.003f, "Tracking of 100% is in tune, and 200% the most");

    using M = juce::MidiMessage;
    makePlainSine(p);
    setAndGet(p, CrossModIDs::osc1Level, 0.0f);
    setAndGet(p, CrossModIDs::osc2Level, 0.0f);
    setAndGet(p, CrossModIDs::subOscLevel, 0.8f);
    const double wanted[] = { 220.0, 110.0, 440.0, 880.0, 1760.0 };
    for (int octave = 0; octave < 5; ++octave)
    {
        setAndGet(p, CrossModIDs::subOscOctave, (float) octave);
        const auto sound = renderNotes(p, { M::noteOn(1, 69, 1.0f) }, 100, 20);
        double others = 0.0;
        for (const double hz : wanted)
            if (hz != wanted[octave]) others = std::max(others, (double) amountAt(sound, hz));
        TEST_ASSERT(amountAt(sound, wanted[octave]) > 20.0 * others, "The sub oscillator plays " << ParameterFactory::getSubOscOctaveChoices()[octave].toStdString());
        renderNotes(p, { M::noteOff(1, 69) }, 400);
    }
}

void testUnisonAndSteps()
{
    std::cout << "\n--- Testing Unison and Step Modulator ---" << std::endl;
    using M = juce::MidiMessage;
    CrossModProcessor p;
    makePlainSine(p);
    setAndGet(p, CrossModIDs::voiceMode, (float) VoiceMode::PolyMultiMono);
    const auto voices = [&]() { int n = 0; for (auto m = p.getEngine().getActiveVoiceMask(); m != 0; m &= m - 1) ++n; return n; };

    const auto single = renderNotes(p, { M::noteOn(1, 69, 1.0f) }, 100, 20);
    TEST_ASSERT(voices() == 1, "One voice per note to begin with");
    renderNotes(p, { M::noteOff(1, 69) }, 400);
    setAndGet(p, CrossModIDs::unisonVoices, 3.0f);
    setAndGet(p, CrossModIDs::unisonDetune, 100.0f);
    setAndGet(p, CrossModIDs::unisonWidth, 0.0f);
    const auto three = renderNotes(p, { M::noteOn(1, 69, 1.0f) }, 100, 20);
    TEST_ASSERT(voices() == 3, "Three voices for one note");
    const double centre = amountAt(three, 440.0), low = amountAt(three, 415.305), high = amountAt(three, 466.164);
    TEST_ASSERT(std::abs(low / centre - 1.0) < 0.1 && std::abs(high / centre - 1.0) < 0.1, "A voice a semitone below, one above, one in the middle");
    TEST_ASSERT(std::abs(centre / amountAt(single, 440.0) - 0.577) < 0.03, "The loudness is evened out");
    renderNotes(p, { M::noteOff(1, 69) }, 400);
    TEST_ASSERT(voices() == 0, "All of them end with the key");
    renderNotes(p, { M::noteOn(1, 60, 1.0f), M::noteOn(1, 64, 1.0f), M::noteOn(1, 67, 1.0f), M::noteOn(1, 71, 1.0f), M::noteOn(1, 74, 1.0f), M::noteOn(1, 77, 1.0f) }, 10);
    TEST_ASSERT(voices() == 16, "Voices are shared when there are more than 16");
    renderNotes(p, { M::allNotesOff(1) }, 400);
    TEST_ASSERT(voices() == 0, "and none hangs");
    setAndGet(p, CrossModIDs::unisonVoices, 1.0f);

    // Two steps, one octave apart, a quarter note each at 120 BPM
    setAndGet(p, CrossModIDs::seqDest, (float) ModDestination::Osc1Pitch);
    setAndGet(p, CrossModIDs::seqAmount, 0.5f);
    setAndGet(p, CrossModIDs::seqRate, 8.0f);
    setAndGet(p, CrossModIDs::seqLength, 2.0f);
    setAndGet(p, CrossModIDs::seqStep(1), 1.0f);
    const auto steps = renderNotes(p, { M::noteOn(1, 57, 1.0f) }, 375); // 96000 samples: four steps
    const auto part = [&](int step) { return std::vector<float>(steps.begin() + step * 24000 + 2000, steps.begin() + (step + 1) * 24000 - 1000); };
    TEST_ASSERT(amountAt(part(0), 220.0) > 20.0 * amountAt(part(0), 440.0) && amountAt(part(1), 440.0) > 20.0 * amountAt(part(1), 220.0)
                    && amountAt(part(2), 220.0) > 20.0 * amountAt(part(2), 440.0), "The steps move the pitch in time, and start with the note");
    renderNotes(p, { M::noteOff(1, 57) }, 400);

    // Projects and presets from before these features open with their defaults, whatever is set now
    setAndGet(p, CrossModIDs::arpOn, 1.0f);
    setAndGet(p, CrossModIDs::filterModel, 3.0f);
    auto old = p.getAPVTS().copyState();
    for (int i = old.getNumChildren(); --i >= 0;)
    {
        const auto id = old.getChild(i)["id"].toString();
        if (id.startsWith("arp") || id.startsWith("seq") || id.startsWith("unison") || id == "filterModel")
            old.removeChild(i, nullptr);
    }
    juce::MemoryBlock data;
    juce::AudioProcessor::copyXmlToBinary(*old.createXml(), data);
    p.setStateInformation(data.getData(), (int) data.getSize());
    const auto value = [&](const juce::ParameterID& id) { return p.getAPVTS().getRawParameterValue(id.getParamID())->load(); };
    TEST_ASSERT(value(CrossModIDs::arpOn) == 0.0f && value(CrossModIDs::filterModel) == 0.0f && value(CrossModIDs::seqDest) == 0.0f, "Old projects open with the new features off");
}

struct TestPlayHead : juce::AudioPlayHead
{
    double beats = 0.0;
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm(120.0);
        info.setIsPlaying(playing);
        info.setPpqPosition(beats);
        return info;
    }
};

void testArpeggiator()
{
    std::cout << "\n--- Testing Arpeggiator ---" << std::endl;
    // The pattern alone
    const auto pattern = [](Arpeggiator::Mode mode, int octaves, int steps, std::initializer_list<int> keys)
    {
        Arpeggiator arp;
        arp.configure(mode, octaves, 0.5f);
        arp.setClock(1000.0, false, 0.0);
        for (int k : keys) arp.noteOn(k, 1.0f, 0);
        juce::String text;
        bool ended = true;
        for (int i = 0; i < steps; ++i)
        {
            for (const auto& n : arp.takeStarting()) text << n.number << " ";
            arp.advance(arp.samplesUntilEvent());
            ended = ended && arp.takeEnding().count > 0;
            arp.advance(arp.samplesUntilEvent());
        }
        return ended ? text.trim() : juce::String("hanging note");
    };
    TEST_ASSERT(pattern(Arpeggiator::Up, 1, 4, { 67, 60, 64 }) == "60 64 67 60", "Up");
    TEST_ASSERT(pattern(Arpeggiator::Down, 1, 4, { 67, 60, 64 }) == "67 64 60 67", "Down");
    TEST_ASSERT(pattern(Arpeggiator::UpDown, 1, 6, { 67, 60, 64 }) == "60 64 67 64 60 64", "Up and down, ends not doubled");
    TEST_ASSERT(pattern(Arpeggiator::AsPlayed, 1, 4, { 67, 60, 64 }) == "67 60 64 67", "As played");
    TEST_ASSERT(pattern(Arpeggiator::Up, 2, 5, { 60, 64 }) == "60 64 72 76 60", "Two octaves");
    TEST_ASSERT(pattern(Arpeggiator::Chord, 2, 3, { 60, 64 }) == "60 64 72 76 60 64", "Chord");
    TEST_ASSERT(pattern(Arpeggiator::UpDown, 1, 3, { 60 }) == "60 60 60", "One key");

    // In the plugin, with the host playing: steps on the grid whatever the buffer size
    using M = juce::MidiMessage;
    for (const int block : { 64, 333, 1024 })
    {
        CrossModProcessor p;
        makePlainSine(p);
        setAndGet(p, CrossModIDs::arpOn, 1.0f);
        setAndGet(p, CrossModIDs::arpRate, 5.0f); // eighths: 12000 samples
        setAndGet(p, CrossModIDs::arpGate, 0.3f);
        setAndGet(p, CrossModIDs::ampAttack, 0.001f);
        setAndGet(p, CrossModIDs::ampRelease, 0.005f);
        TestPlayHead head;
        head.playing = true;
        p.setPlayHead(&head);
        std::vector<float> all;
        for (int at = 0; at < 100000; at += block)
        {
            juce::AudioBuffer<float> buffer(2, block);
            juce::MidiBuffer midi;
            if (at <= 5000 && at + block > 5000)
            {
                midi.addEvent(M::noteOn(1, 69, 1.0f), 5000 - at);
                midi.addEvent(M::noteOn(1, 81, 1.0f), 5000 - at);
            }
            if (at <= 70000 && at + block > 70000)
            {
                midi.addEvent(M::noteOff(1, 69), 70000 - at);
                midi.addEvent(M::noteOff(1, 81), 70000 - at);
            }
            head.beats = at / 24000.0;
            p.processBlock(buffer, midi);
            all.insert(all.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + block);
        }
        std::vector<int> starts;
        int quiet = 1000;
        for (int i = 0; i < (int) all.size(); ++i)
        {
            if (std::abs(all[(size_t) i]) > 0.002f) { if (quiet > 900) starts.push_back(i); quiet = 0; }
            else ++quiet;
        }
        bool onGrid = starts.size() == 6;
        const int expected[6] = { 5000, 12000, 24000, 36000, 48000, 60000 };
        for (size_t i = 0; onGrid && i < starts.size(); ++i)
            onGrid = std::abs(starts[i] - expected[i]) < 200;
        TEST_ASSERT(onGrid, "Block size " << block << ": " << starts.size() << " notes, each on its step");
        const std::vector<float> first(all.begin() + 12500, all.begin() + 17500), second(all.begin() + 24500, all.begin() + 29500);
        TEST_ASSERT((amountAt(first, 880.0) > 5.0 * amountAt(first, 440.0)) != (amountAt(second, 880.0) > 5.0 * amountAt(second, 440.0)), "The notes take turns");
        TEST_ASSERT(std::abs(all.back()) < 1.0e-4f, "It stops when the keys are released");
    }

    // Hold, and switching off while it plays
    CrossModProcessor p;
    makePlainSine(p);
    setAndGet(p, CrossModIDs::arpOn, 1.0f);
    setAndGet(p, CrossModIDs::arpHold, 1.0f);
    renderNotes(p, { M::noteOn(1, 60, 1.0f) }, 20);
    const auto held = renderNotes(p, { M::noteOff(1, 60) }, 400, 300);
    TEST_ASSERT(amountAt(held, 261.63) > 0.005, "Hold keeps it playing");
    setAndGet(p, CrossModIDs::arpOn, 0.0f);
    renderNotes(p, {}, 600);
    TEST_ASSERT(p.getEngine().getActiveVoiceMask() == 0, "Switching it off leaves no note hanging");
}

void testAudioIn()
{
    std::cout << "Testing Audio Input Modulation..." << std::endl;
    using M = juce::MidiMessage;
    CrossModProcessor p;
    TEST_ASSERT(p.getBusCount(true) == 1 && !p.getBus(true, 0)->isEnabled(), "The audio input is there, and off to begin with");
    for (const auto& input : { juce::AudioChannelSet::disabled(), juce::AudioChannelSet::mono(), juce::AudioChannelSet::stereo() })
        TEST_ASSERT(p.checkBusesLayoutSupported({ { input }, { juce::AudioChannelSet::stereo() } }), "Any usual input will do");

    makePlainSine(p);
    const auto play = [&p](float inputLevel, int inputChannels, int blockSize)
    {
        p.setBusesLayout({ { inputChannels == 0 ? juce::AudioChannelSet::disabled() : juce::AudioChannelSet::canonicalChannelSet(inputChannels) }, { juce::AudioChannelSet::stereo() } });
        p.setRateAndBufferSizeDetails(48000.0, blockSize);
        p.prepareToPlay(48000.0, blockSize);
        std::vector<float> out;
        juce::MidiBuffer midi;
        midi.addEvent(M::noteOn(1, 69, 1.0f), 0);
        while (out.size() < 48000)
        {
            juce::AudioBuffer<float> buffer(2, blockSize);
            buffer.clear();
            for (int c = 0; c < inputChannels; ++c)
                for (int i = 0; i < blockSize; ++i)
                    buffer.setSample(c, i, inputLevel * std::sin(0.7f * (float) ((int) out.size() + i)));
            p.processBlock(buffer, midi);
            midi.clear();
            out.insert(out.end(), buffer.getReadPointer(0), buffer.getReadPointer(0) + blockSize);
        }
        return std::vector<float>(out.end() - 24000, out.end());
    };

    // The input itself is never heard
    const auto quiet = play(0.0f, 2, 256);
    const auto unrouted = play(0.5f, 2, 256);
    TEST_ASSERT(amountAt(unrouted, 0.7 * 48000.0 / 6.283185307) < 1.0e-5, "The input itself is not heard");
    TEST_ASSERT(std::abs(amountAt(unrouted, 440.0) / amountAt(quiet, 440.0) - 1.0) < 0.01, "Without a route it does nothing");
    TEST_ASSERT(p.getInputLevel() > 0.8f, "But its level shows");

    // Down to nothing at full level
    setAndGet(p, CrossModIDs::modSlotSource(0), (float) (int) ModSource::AudioIn);
    setAndGet(p, CrossModIDs::modSlotDest(0), (float) (int) ModDestination::VCALevel);
    setAndGet(p, CrossModIDs::modSlotAmount(0), -1.0f);
    const double open = amountAt(play(0.0f, 2, 256), 440.0);
    const double ducked = amountAt(play(0.6f, 2, 256), 440.0);
    TEST_ASSERT(open > 0.01 && ducked < open * 0.2, "A loud input ducks the synth");
    TEST_ASSERT(amountAt(play(0.6f, 1, 256), 440.0) < open * 0.2, "So does a mono one");
    TEST_ASSERT(std::abs(amountAt(play(0.6f, 0, 256), 440.0) / open - 1.0) < 0.01, "Nothing connected leaves it alone");
    const auto small = play(0.08f, 2, 64), large = play(0.08f, 2, 2048);
    TEST_ASSERT(amountAt(small, 440.0) < open * 0.95 && amountAt(small, 440.0) > open * 0.1 && std::abs(amountAt(small, 440.0) / amountAt(large, 440.0) - 1.0) < 0.03, "The buffer size makes no difference to a gentle push");

    // Nonsense in the input can't get out
    const auto wild = play(std::numeric_limits<float>::infinity(), 2, 256);
    TEST_ASSERT(std::all_of(wild.begin(), wild.end(), [](float x) { return std::isfinite(x) && std::abs(x) < 4.0f; }), "Broken input samples do no harm");
    const auto after = play(0.0f, 2, 256);
    TEST_ASSERT(std::abs(amountAt(after, 440.0) / open - 1.0) < 0.01, "And leave nothing behind");

    // Attack and release
    InputFollower follower;
    follower.prepare(48000.0, 512);
    follower.configure(0.0f, 10.0f, 100.0f);
    std::vector<float> one(480, 1.0f), zero(4800, 0.0f);
    follower.process(one.data(), nullptr, 480);
    TEST_ASSERT(std::abs(follower.getLevel() - 0.632f) < 0.01f, "The attack takes as long as it says");
    for (int i = 0; i < 40; ++i) follower.process(one.data(), nullptr, 480);
    const float full = follower.getLevel();
    for (int i = 0; i < 10; ++i) follower.process(zero.data(), nullptr, 480);
    TEST_ASSERT(full > 0.99f && std::abs(follower.getLevel() - 0.368f) < 0.01f, "So does the release");
}

static void testEnvelopeGraph()
{
    std::cout << "\n--- Envelope graph ---\n";
    const juce::ScopedJuceInitialiser_GUI init;
    CrossModProcessor p;
    p.prepareToPlay(48000.0, 256);
    EnvelopeGraph graph(p, 0);
    graph.setBounds(0, 0, 196, 84);
    const auto value = [&](const juce::ParameterID& id) { return p.getAPVTS().getRawParameterValue(id.getParamID())->load(); };
    const auto drag = [&](int handle, juce::Point<float> by)
    {
        const auto from = graph.getHandle(handle), to = from + by;
        const auto now = juce::Time::getCurrentTime();
        const auto event = [&](juce::Point<float> at) { return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &graph, &graph, now, from, now, 1, true); };
        graph.mouseDown(event(from));
        graph.mouseDrag(event(to));
        graph.mouseUp(event(to));
        return graph.getHandle(handle) - from;
    };
    const float attack = value(CrossModIDs::ampAttack), decay = value(CrossModIDs::ampDecay), sustain = value(CrossModIDs::ampSustain), release = value(CrossModIDs::ampRelease);
    const auto moved = drag(1, { 10.0f, 20.0f });
    TEST_ASSERT(moved.getDistanceFrom({ 10.0f, 20.0f }) < 1.0f, "The point goes where the mouse goes");
    TEST_ASSERT(value(CrossModIDs::ampDecay) > decay && value(CrossModIDs::ampSustain) < sustain && value(CrossModIDs::ampAttack) == attack && value(CrossModIDs::ampRelease) == release,
                "The middle point changes decay and sustain, and nothing else");
    drag(0, { 20.0f, 0.0f });
    drag(2, { 900.0f, 0.0f });
    TEST_ASSERT(value(CrossModIDs::ampAttack) > attack && value(CrossModIDs::ampRelease) > 9.99f, "The others change attack and release, up to the end of the range");

    juce::AudioBuffer<float> audio(juce::jmax(p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
    p.processBlock(audio, midi);
    const auto playing = p.getEngine().getEnvelopeState(0, 0);
    TEST_ASSERT(playing.state == Envelope::State::Attack && playing.level > 0.0f, "It sees the voice that plays");
}

int main()
{
    const juce::ScopedJuceInitialiser_GUI juceLibrary;
    std::cout << "========================================\n";
    std::cout << "Running CrossMod Synthesizer Unit Tests\n";
    std::cout << "========================================\n";

    testCrossModVoiceStability();
    testVintageFilter();
    testModMatrixRouting();
    testEnginePolyphonyModes();
    testMonoUnison();
    testPolyToMonoSwitch();
    testPolyXModAlgorithmsDiversity();
    testAudioRateFilterModulationStability();
    testFxChain();
    testFactoryPresets();
    testPresetManager();
    testBpmSync();
    testDualAndPolyGlide();
    testDrawnWaves();
    testDrawnWavesInPlugin();
    testFilterModels();
    testReleasedNotesLetGo();
    testNewChoicesKeepTheirPlaces();
    testUnisonAndSteps();
    testArpeggiator();
    testAudioIn();
    testEnvelopeGraph();
    std::cout << "\n--- Compare A and B ---\n";
    TEST_ASSERT(testABCompare<CrossModProcessor>() == 0, "Two versions of the sound");
    TEST_ASSERT(testUndoStraightAfterChange<CrossModProcessor>() == 0, "Undo takes back the change just made");
    testPresetBox([](bool ok, const char* what) { TEST_ASSERT(ok, what); });
    std::cout << "\n--- The window ---\n";
    testCrossModWindow([](bool ok, const char* what) { TEST_ASSERT(ok, what); });
    testStereoSeparationAndWidth();
    testCrossModModesAndKeyTrack();
    testOscWaveformsAndSubOsc();
    testMidiLearn();
    testSustainPedalAndRepeatability();

    std::cout << "\n========================================\n";
    if (g_testFailures == 0)
    {
        std::cout << "ALL TESTS PASSED SUCCESSFULLY!\n";
        return 0;
    }
    else
    {
        std::cerr << g_testFailures << " TEST(S) FAILED!\n";
        return 1;
    }
}

