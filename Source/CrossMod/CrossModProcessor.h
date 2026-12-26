#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP/CrossModEngine.h"
#include "DSP/Arpeggiator.h"
#include "Parameters/ParameterIDs.h"
#include "Parameters/RawParams.h"
#include "Presets/FactoryPresets.h"
#include "Presets/PresetManager.h"
#include "MIDI/MidiLearnManager.h"
#include "UI/ABCompare.h"

class CrossModProcessor : public juce::AudioProcessor, public juce::VST3ClientExtensions, private juce::ValueTree::Listener
{
public:
    CrossModProcessor();
    ~CrossModProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    // The input is a sidechain, not something the synth plays through
    bool getPluginHasMainInput() const override { return false; }
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return this; }

    /** How loud the audio input is as a modulation source, 0 to 1 */
    float getInputLevel() const noexcept { return inputLevel.load(std::memory_order_relaxed); }

    const juce::String getName() const override { return "CrossMod"; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    CrossModEngine& getEngine() { return engine; }
    juce::MidiKeyboardState& getKeyboardState() { return keyboardState; }
    juce::UndoManager& getUndoManager() { return undoManager; }
    /** Takes back the last change. Changes made with the controls are only recorded a moment later, so record them first */
    bool undoLastChange() { apvts.copyState(); return undoManager.undo(); }
    ABCompare& getABCompare() { return abCompare; }
    PresetManager& getPresetManager() { return presetManager; }
    MidiLearnManager& getMidiLearnManager() { return midiLearnManager; }

    /** The drawn wave of an oscillator (0 or 1). Saved with projects and presets, and undoable */
    WaveFrames getDrawnWave(int oscillator) const;
    /** Changes when the wave does */
    juce::String getDrawnWaveText(int oscillator) const { return apvts.state.getProperty(getWaveProperty(oscillator)).toString(); }
    void setDrawnWave(int oscillator, const WaveFrames& wave);
    /** Hear a wave while it is being drawn, without storing it */
    void previewDrawnWave(int oscillator, const WaveFrames& wave);

    void loadPreset(int presetIndex);
    int getNumFactoryPresets() const;
    juce::String getFactoryPresetName(int index) const;

    void savePresetToFile(const juce::File& file);
    bool loadPresetFromFile(const juce::File& file);

    std::atomic<int> editorWidth { 0 }; // of the window when it was last open; 0 is the standard size

private:
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    CrossModRawParams raw { apvts };

    struct ModSlotParams
    {
        std::atomic<float>* source = nullptr;
        std::atomic<float>* destination = nullptr;
        std::atomic<float>* amount = nullptr;
        std::atomic<float>* curve = nullptr;
    };
    std::array<ModSlotParams, (size_t) CrossModIDs::NUM_MOD_SLOTS> modSlots;

    void handleMidiMessage(const juce::MidiMessage& msg);
    void renderRange(juce::AudioBuffer<float>& buffer, int start, int end);
    void renderPart(juce::AudioBuffer<float>& buffer);

    Arpeggiator arpeggiator;
    bool arpActive = false, seqFollowsHost = false;
    std::array<std::atomic<float>*, 16> seqSteps {};
    std::atomic<float> inputLevel { 0.0f };
    void updateClocks(double bpm, bool playing, double quarterNotes);
    void playArpeggiator();
    void startNote(int note, float velocity, int channel);

    static juce::Identifier getWaveProperty(int oscillator) { return oscillator == 0 ? "osc1Wave" : "osc2Wave"; }
    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeRedirected(juce::ValueTree&) override;
    void loadDrawnWave(int oscillator);
    std::array<juce::String, 2> loadedWaves;
    juce::CriticalSection waveLock;

    PresetManager presetManager;
    MidiLearnManager midiLearnManager;
    ABCompare abCompare { *this, { "MidiMappings" } };
    juce::MidiKeyboardState keyboardState;
    CrossModEngine engine;
    int currentProgramIndex = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossModProcessor)
};
