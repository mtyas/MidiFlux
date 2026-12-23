#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>

struct MidiMapping
{
    juce::String paramID;
    int channel = 0; // 0 = Any / Omni, 1-16 = specific channel
    int cc = 0;      // 0-127
};

/**
 * Maps MIDI controllers to parameters.
 *
 * Every mapping is one atomic per parameter, so processMidiController() can run on the audio
 * thread without locking or allocating.
 */
class MidiLearnManager
{
public:
    MidiLearnManager();
    ~MidiLearnManager() = default;

    /** Connects to the plugin's parameters. Call once, before audio starts. */
    void attach(juce::AudioProcessorValueTreeState& apvts);

    void startLearning(const juce::String& paramID);
    void cancelLearning();
    bool isLearning() const { return learningActive.load(std::memory_order_acquire); }
    bool isLearningParam(const juce::String& paramID) const;
    juce::String getLearningParamID() const;

    void setMapping(const juce::String& paramID, int cc, int channel = 0);
    void removeMappingForParam(const juce::String& paramID);
    void removeMappingForCC(int cc, int channel = 0);
    void clearAllMappings();

    bool getMappingForParam(const juce::String& paramID, int& outCC, int& outChannel) const;
    std::vector<MidiMapping> getAllMappings() const;

    // Called on audio thread or MIDI handler
    void processMidiController(const juce::MidiMessage& msg, juce::AudioProcessorValueTreeState& apvts);

    void saveToXml(juce::XmlElement& xml) const;
    void loadFromXml(const juce::XmlElement& xml);

    static juce::File getDefaultMappingsFile();
    void saveDefaultMapToFile();
    void loadDefaultMapFromFile();

private:
    static constexpr int MAX_PARAMS = 512;
    static constexpr int UNMAPPED = -1;

    static int pack(int cc, int channel) noexcept { return channel * 128 + cc; }

    int indexOf(const juce::String& paramID) const;
    void store(const juce::String& paramID, int cc, int channel);
    void unmapController(int cc, int channel) noexcept;

    juce::AudioProcessorValueTreeState* attachedTo = nullptr;
    std::vector<juce::RangedAudioParameter*> params;
    std::array<std::atomic<int>, MAX_PARAMS> slots; // channel * 128 + cc, or UNMAPPED
    std::vector<MidiMapping> pending;               // loaded before attach()

    std::atomic<bool> learningActive { false };
    std::atomic<int> learningTarget { -1 };
    juce::String unresolvedTarget; // asked for before attach()
};
