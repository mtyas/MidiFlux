#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <clap-juce-extensions/clap-juce-extensions.h>
#include "Engine/MidiChainProcessor.h"
#include "Engine/HostParameters.h"
#include "Common/MidiCapture.h"
#include <mutex>

namespace MidiFlux
{

class MidiFluxAudioProcessor : public juce::AudioProcessor,
                               public clap_juce_extensions::clap_properties
{
public:
    MidiFluxAudioProcessor();
    ~MidiFluxAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>& audioBuffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return hostParameters.getBypassParameter(); }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    MidiChainProcessor& getChain() { return chain; }
    const MidiCapture& getOutputCapture() const { return outputCapture; }

    // Queue virtual keyboard MIDI messages from UI thread
    void injectVirtualMidi(const juce::MidiMessage& msg);

    void triggerPanic();

    // What the window looked like, saved with the project
    std::atomic<int> windowWidth { 1240 }, windowHeight { 800 };
    std::atomic<int> windowPanels { 4 }; // 1: timeline, 2: piano roll, 4: keyboard

private:
    MidiChainProcessor chain;
    HostParameters hostParameters{ *this, chain };
    MidiCapture outputCapture;

    // Lock-free / mutex queue for UI virtual keyboard notes
    std::mutex virtualMidiMutex;
    juce::MidiBuffer virtualMidiQueue;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiFluxAudioProcessor)
};

} // namespace MidiFlux
