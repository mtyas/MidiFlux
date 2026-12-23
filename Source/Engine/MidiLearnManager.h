#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <vector>
#include <atomic>

namespace MidiFlux
{

class MidiChainProcessor;

struct MidiMapping
{
    juce::String paramID; // e.g. "block:0:param:1" or "block:0:power" or "global:rootKey"
    int channel = 0;      // 0 = Any / Omni, 1-16 = specific channel
    int cc = 0;           // 0-127
};

class MidiLearnManager
{
public:
    MidiLearnManager();
    ~MidiLearnManager() = default;

    // --- Learning State ---
    void startLearning(const juce::String& paramID);
    void cancelLearning();
    bool isLearning() const { return learningActive.load(std::memory_order_acquire); }
    bool isLearningParam(const juce::String& paramID) const;
    juce::String getLearningParamID() const;

    // --- Mappings Management ---
    void setMapping(const juce::String& paramID, int cc, int channel = 0);
    void removeMappingForParam(const juce::String& paramID);
    void removeMappingForCC(int cc, int channel = 0);
    void clearAllMappings();

    bool getMappingForParam(const juce::String& paramID, int& outCC, int& outChannel) const;
    std::vector<MidiMapping> getAllMappings() const;

    // Chain manipulation tracking
    void remapBlockMoved(int fromIndex, int toIndex);
    void remapBlockRemoved(int index);
    void remapBlockInserted(int index);

    // --- Audio Thread MIDI Controller Processing ---
    void processMidiController(const juce::MidiMessage& msg, MidiChainProcessor& chain);

    // --- Serialization ---
    juce::ValueTree getState() const;
    void setState(const juce::ValueTree& vt);

    // Global persistence
    static juce::File getDefaultMappingsFile();
    void saveDefaultMapToFile();
    void loadDefaultMapFromFile();


private:
    static constexpr int MAX_MAPPINGS = 256;

    /** A parameter ID such as "block:0:param:1" in a form the audio thread can use without strings */
    struct Target
    {
        enum Kind { None, Power, Routing, Param, RootKey, ScaleType, ScaleSeqEnable };
        Kind kind = None;
        int block = 0;
        int param = 0;

        bool operator==(const Target&) const = default;
        bool isInBlock() const noexcept { return kind == Power || kind == Routing || kind == Param; }
    };

    struct Entry
    {
        Target target;
        int channel = 0;
        int cc = 0;
    };

    static Target parseTarget(const juce::String& paramID);
    static juce::String formatTarget(const Target& target);
    static void applyParameterChange(const Target& target, int ccVal, MidiChainProcessor& chain);

    template <typename Predicate>
    void removeEntries(Predicate&& shouldRemove);
    void addEntry(const Entry& entry) noexcept;

    // Fixed storage, so holding the lock never involves memory allocation
    mutable juce::SpinLock lock;
    std::array<Entry, MAX_MAPPINGS> entries;
    int numEntries = 0;

    std::atomic<bool> learningActive{ false };
    Target learningTarget;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiLearnManager)
};

} // namespace MidiFlux
