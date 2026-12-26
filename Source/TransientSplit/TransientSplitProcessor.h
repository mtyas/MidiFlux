#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP/TransientSplitEngine.h"
#include "Parameters/ParameterIDs.h"
#include "Parameters/RawParams.h"
#include "Presets/PresetManager.h"
#include "UI/ABCompare.h"

class TransientSplitProcessor : public juce::AudioProcessor,
                                private juce::Timer,
                                private juce::ValueTree::Listener
{
public:
    TransientSplitProcessor();
    ~TransientSplitProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TransientSplit"; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    TransientSplitEngine& getEngine() noexcept { return engine; }
    PresetManager& getPresetManager() noexcept { return presetManager; }
    juce::UndoManager& getUndoManager() noexcept { return undoManager; }
    /** Takes back the last change. Changes made with the controls are only recorded a moment later, so record them first */
    bool undoLastChange() { apvts.copyState(); return undoManager.undo(); }
    ABCompare& getABCompare() noexcept { return abCompare; }

    std::atomic<int> editorWidth { 0 }; // of the window when it was last open; 0 is the standard size

private:
    static constexpr int MaxStep = 128; // short steps keep modulation smooth at any host buffer size
    juce::AudioBuffer<float> sidechain { 2, MaxStep };

    using RawValue = OmniSplitRawParams::Value;

    void updateEngineParameters(int numSamples = 0);
    void updateXYPad(int pad, float x, float y, float speedOffset, double seconds);
    void recordXYMotion();
    void loadXYMotion();

    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected(juce::ValueTree&) override;
    void timerCallback() override;

    juce::UndoManager undoManager;
    ABCompare abCompare { *this, {} };
    juce::AudioProcessorValueTreeState apvts;
    OmniSplitRawParams raw { apvts };
    PresetManager presetManager;
    TransientSplitEngine engine;

    int currentProgramIndex = 0;
    double currentSampleRate = 48000.0;

    std::array<std::vector<XYMotionPoint>, 2> recordedMotion;
    std::array<bool, 2> wasRecording {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransientSplitProcessor)
};
