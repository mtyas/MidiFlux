#pragma once

#include <array>
#include <bitset>
#include "../Common/MidiBlock.h"
#include "../Common/MidiBlockFactory.h"
#include "../Common/ScaleProgression.h"
#include "MidiLearnManager.h"
#include "MpeOutput.h"
#include <juce_core/juce_core.h>
#include <vector>
#include <memory>
#include <mutex>
#include <atomic>

namespace MidiFlux
{

struct MidiActivityEvent
{
    int noteNumber;
    uint8_t velocity;
    bool isNoteOn;
    bool isOutput;
};

class MidiChainProcessor;

/** Connects the rack to the host's automation. See HostParameters */
class ChainAutomation
{
public:
    static constexpr int NumSlots = 12;

    // Controls of a slot: three switches, then the module's own parameters
    enum Control { OnSwitch, SoloSwitch, ParallelSwitch, FirstModuleControl };
    static constexpr int MaxModuleControls = 12;
    static constexpr int NumControls = FirstModuleControl + MaxModuleControls;

    virtual ~ChainAutomation() = default;

    // Called with the chain locked; the first two from the audio thread
    virtual void applyHostChanges(MidiChainProcessor& chain) noexcept = 0;
    virtual void findOtherChanges(MidiChainProcessor& chain) noexcept = 0;
    virtual void rackChanged(MidiChainProcessor& chain) = 0;

    // Called from the window
    virtual void setGestureActive(int slot, int control, bool isActive) = 0;
    virtual juce::String getParameterName(int slot, int control) const = 0;
};

class MidiChainProcessor
{
public:
    MidiChainProcessor();
    ~MidiChainProcessor();

    void prepare(double sampleRate, int maxSamplesPerBlock);
    void reset();
    void panic(juce::MidiBuffer& outBuffer);

    /** Ends every sounding note at the start of the next block */
    void releaseHeldNotes() noexcept { heldNotesReleaseRequested.store(true); }

    // Audio thread processing
    void processMidi(juce::MidiBuffer& midiBuffer, BlockContext ctx);

    // Chain manipulation (thread-safe)
    int getNumBlocks();
    MidiBlock* getBlock(int index);
    std::shared_ptr<MidiBlock> shareBlock(int index) const;
    void addBlock(const juce::String& typeId);
    void insertBlock(int index, const juce::String& typeId);
    void removeBlock(int index);
    void moveBlock(int fromIndex, int toIndex);
    /** Adds a copy behind the block, with the same settings */
    void duplicateBlock(int index);
    void clearAllBlocks();
    void randomizeAll();
    void randomizeRack(bool randomizeModules = true);

    bool isDawPlaying() const { return isDawPlayingFlag.load(std::memory_order_relaxed); }
    void setIsDawPlaying(bool p) { isDawPlayingFlag.store(p, std::memory_order_relaxed); }

    // Global Key / Scale
    int getGlobalRootKey() const { return globalRootKey.load(std::memory_order_relaxed); }
    void setGlobalRootKey(int r) { globalRootKey.store(r, std::memory_order_relaxed); }

    int getGlobalScaleType() const { return globalScaleType.load(std::memory_order_relaxed); }
    void setGlobalScaleType(int s) { globalScaleType.store(s, std::memory_order_relaxed); }

    bool isMasterBypassed() const { return masterBypassed.load(std::memory_order_relaxed); }
    void setMasterBypassed(bool b) { masterBypassed.store(b, std::memory_order_relaxed); }

    /** While locked, random choices depend on the bar of the song, so every playback is the same.
        Each lock starts a new variation */
    bool isRandomLocked() const { return randomSeed.load(std::memory_order_relaxed) != 0; }
    void setRandomLocked(bool shouldBeLocked);
    /** For MPE controllers: every note goes out on a channel of its own, with the expression of its key */
    bool isMpe() const { return mpe.load(std::memory_order_relaxed); }
    void setMpe(bool shouldBeOn) { mpe.store(shouldBeOn, std::memory_order_relaxed); }

    int getRandomSeed() const { return randomSeed.load(std::memory_order_relaxed); }

    // Scale Progression Sequencer
    ScaleProgression& getScaleProgression() { return scaleProgression; }
    const ScaleProgression& getScaleProgression() const { return scaleProgression; }
    ScaleProgression::PlaybackState getLastPlaybackState() const;

    // MIDI Learn Manager
    MidiLearnManager& getMidiLearnManager() { return midiLearnManager; }
    const MidiLearnManager& getMidiLearnManager() const { return midiLearnManager; }

    // Host automation
    void setAutomation(ChainAutomation* newAutomation);
    ChainAutomation* getAutomation() const noexcept { return automation; }
    /** Moves changes between host and rack while no audio is running */
    void serviceAutomation();
    /** Only valid while the chain is locked */
    MidiBlock* findBlockInSlot(int slot) const noexcept;

    // Serialization to ValueTree
    juce::ValueTree getState() const;
    void setState(const juce::ValueTree& vt);

    // UI Activity polling
    int getPendingActivityEvents(std::vector<MidiActivityEvent>& dest);

    /** What the window shows as the name of the preset. It is saved with the project */
    juce::String getPresetName() const { const std::lock_guard<std::recursive_mutex> lock(chainMutex); return presetName; }
    void setPresetName(const juce::String& name) { const std::lock_guard<std::recursive_mutex> lock(chainMutex); presetName = name; }

    // Change listener callback for UI
    std::function<void()> onChainModified;

private:
    mutable std::recursive_mutex chainMutex;
    std::vector<std::shared_ptr<MidiBlock>> blocks; // shared with the window, which may still draw one that has just gone

    MidiLearnManager midiLearnManager;
    ChainAutomation* automation = nullptr;

    /** Call with the chain locked after adding, removing, moving or replacing blocks */
    void rackChanged();

    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    std::atomic<int> globalRootKey{ 0 };      // C
    std::atomic<int> globalScaleType{ 0 };    // Major
    std::atomic<bool> masterBypassed{ false };
    std::atomic<bool> isDawPlayingFlag{ false };
    std::atomic<int> randomSeed{ 0 };         // 0: not locked
    juce::int64 lastSeededBar = std::numeric_limits<juce::int64>::min();
    int lastSeed = 0;
    void seedBlocksForBar(const BlockContext& ctx);

    juce::String presetName;
    ScaleProgression scaleProgression;
    ScaleProgression::PlaybackState lastPlaybackState;

    // Real-time activity ring buffer for UI visualization
    static constexpr int activityBufferSize = 256;
    std::array<MidiActivityEvent, activityBufferSize> activityBuffer;
    std::atomic<int> activityWritePos{ 0 };
    int activityReadPos = 0;

    // Pre-allocated scratch buffers to guarantee zero heap allocations on audio thread
    juce::MidiBuffer mainInputBuffer;
    juce::MidiBuffer currentChainBuffer;
    juce::MidiBuffer nextBlockBuffer;
    juce::MidiBuffer deferredInput;
    juce::MidiBuffer outputBuffer;
    juce::MidiBuffer mpeBuffer;

    std::atomic<bool> mpe{ false };
    MpeOutput mpeOutput;

    // Notes this plugin has started and not yet ended, per channel
    std::array<std::bitset<128>, 16> soundingNotes;
    std::atomic<bool> heldNotesReleaseRequested{ false };
    uint64_t lastRoutingSignature = 0;

    uint64_t getRoutingSignature() const noexcept;
    void finishOutput(juce::MidiBuffer& midiBuffer, const juce::MidiBuffer& output, bool releaseHeldNotes);

    void pushActivityEvent(int note, uint8_t vel, bool isNoteOn, bool isOutput);
};

} // namespace MidiFlux
