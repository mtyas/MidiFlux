#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include <array>
#include <atomic>
#include <vector>
#include <memory>
#include "RandomUtils.h"
#include "ScaleTheory.h"

namespace MidiFlux
{

struct BlockContext
{
    double sampleRate = 44100.0;
    double bpm = 120.0;
    int timeSigNumerator = 4;
    int timeSigDenominator = 4;
    double ppqPosition = 0.0;
    bool isPlaying = false;
    int numSamples = 512;
    int rootKey = 0;   // 0 = C, 1 = C#, etc.
    int scaleType = 0; // ScaleType enum from ScaleTheory
    bool mpe = false;  // Every key has a channel of its own, which its notes should keep
};

struct ParameterDefinition
{
    juce::String id;
    juce::String name;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float defaultValue = 0.0f;
    float step = 0.01f;
    juce::String suffix = "";
    std::vector<juce::String> options = {}; // If discrete choices

    /** The value as shown to the user. Percentages are stored as fractions, so 0.8 reads "80 %"; notes read "C4" */
    juce::String toText(float value) const
    {
        juce::String text;
        if (suffix == "note")
            return ScaleTheory::noteName(juce::roundToInt(value));
        if (suffix == "%")
            text = juce::String(juce::roundToInt(value * 100.0f));
        else if (step >= 1.0f)
            text = juce::String(juce::roundToInt(value));
        else
            text = juce::String(value, 2);
        return suffix.isEmpty() ? text : text + " " + suffix;
    }

    /** The reverse of toText, for typed values */
    float fromText(const juce::String& text) const
    {
        const auto trimmed = text.trim();
        const float number = trimmed.getFloatValue();
        if (suffix == "note" && !trimmed.containsOnly("0123456789 "))
            return static_cast<float>(noteFromText(trimmed, juce::roundToInt(defaultValue)));
        return suffix == "%" ? number / 100.0f : number;
    }

    /** Reads "F#3", "gb2" or "C-1" */
    static int noteFromText(const juce::String& text, int fallback)
    {
        const auto t = text.toLowerCase();
        const int letter = juce::String("c d ef g a b").indexOfChar(t[0]);
        if (letter < 0 || t[0] == ' ')
            return fallback;
        int note = letter, i = 1;
        for (; t[i] == '#' || t[i] == 'b'; ++i)
            note += t[i] == '#' ? 1 : -1;
        const auto octave = t.substring(i).trim();
        return juce::jlimit(0, 127, note + 12 * ((octave.isEmpty() ? 4 : octave.getIntValue()) + 1));
    }
};

enum class RoutingMode
{
    Series = 0,   // Receives MIDI from previous module in chain
    Parallel = 1  // Receives raw MIDI from DAW input, merges output into chain
};

/** The last few notes that went through a place in the rack: written by the audio thread, read by the window */
class NoteTrail
{
public:
    struct Note { int number = 0, velocity = 0, channel = 1; };

    void add(const juce::MidiMessage& m) noexcept
    {
        const auto index = count.load(std::memory_order_relaxed);
        notes[index % size].store((m.getNoteNumber() << 16) | (m.getVelocity() << 8) | m.getChannel(), std::memory_order_relaxed);
        count.store(index + 1, std::memory_order_release);
    }
    void add(const juce::MidiBuffer& midi) noexcept
    {
        for (const auto event : midi)
            if (event.numBytes == 3 && (event.data[0] & 0xf0) == 0x90 && event.data[2] > 0)
                add(event.getMessage());
    }

    /** Calls the function for the notes since the last time; `seen` is the reader's own place */
    template <typename Function>
    void read(uint32_t& seen, Function&& use) const
    {
        const auto end = count.load(std::memory_order_acquire);
        if (end - seen > size)
            seen = end - size;
        for (; seen != end; ++seen)
        {
            const int packed = notes[seen % size].load(std::memory_order_relaxed);
            use(Note { packed >> 16, (packed >> 8) & 0xff, packed & 0xff });
        }
    }
    uint32_t getCount() const noexcept { return count.load(std::memory_order_acquire); }

private:
    static constexpr uint32_t size = 32;
    std::array<std::atomic<int>, size> notes {};
    std::atomic<uint32_t> count { 0 };
};

class MidiBlock
{
public:
    NoteTrail notesIn, notesOut;

    virtual ~MidiBlock() = default;

    virtual juce::String getTypeId() const = 0;
    virtual juce::String getDisplayName() const = 0;
    virtual juce::String getCategory() const = 0;
    virtual juce::Colour getAccentColor() const = 0;

    virtual void prepare(double sampleRate, int maxSamplesPerBlock) = 0;
    virtual void reset() = 0;
    virtual void allNotesOff(juce::MidiBuffer& outBuffer)
    {
        for (int ch = 1; ch <= 16; ++ch)
        {
            outBuffer.addEvent(juce::MidiMessage::allNotesOff(ch), 0);
            outBuffer.addEvent(juce::MidiMessage::allSoundOff(ch), 0);
        }
    }

    /** Restarts the block's random choices, so that the same notes give the same result again */
    virtual void seedRandom(uint64_t) {}

    virtual void processBlock(const juce::MidiBuffer& inputMidi,
                              juce::MidiBuffer& outputMidi,
                              const BlockContext& ctx) = 0;

    bool isBypassed() const { return bypassed.load(std::memory_order_relaxed); }
    void setBypassed(bool b) { bypassed.store(b, std::memory_order_relaxed); }

    void flushIfNewlyBypassed(juce::MidiBuffer& outBuffer)
    {
        bool b = isBypassed();
        if (b && !wasBypassedLast)
        {
            allNotesOff(outBuffer);
        }
        wasBypassedLast = b;
    }

    bool isSoloed() const { return soloed.load(std::memory_order_relaxed); }
    void setSoloed(bool s) { soloed.store(s, std::memory_order_relaxed); }

    /** The host automation slot this block answers to, or -1. Guarded by the chain's lock */
    int getAutomationSlot() const noexcept { return automationSlot; }
    void setAutomationSlot(int slot) noexcept { automationSlot = slot; }

    RoutingMode getRoutingMode() const { return routingMode.load(std::memory_order_relaxed); }
    void setRoutingMode(RoutingMode mode) { routingMode.store(mode, std::memory_order_relaxed); }

    void triggerActivity()
    {
        activityCount.store(15, std::memory_order_relaxed);
    }

    bool hasActivityAndDecay()
    {
        int current = activityCount.load(std::memory_order_relaxed);
        if (current > 0)
        {
            activityCount.store(current - 1, std::memory_order_relaxed);
            return true;
        }
        return false;
    }

    // Transport requirement (DAW playback)
    virtual bool requiresDawPlayback() const { return false; }

    // Dynamic contextual status description for UI
    virtual juce::String getStatusDescription() const { return {}; }

    // Real-time animation feedback (e.g. LFO curve, sequence step)
    virtual float getVisualizerValue() const { return 0.0f; }
    virtual float getVisualizerPhase() const { return 0.0f; }
    virtual int getVisualizerStep() const { return 0; }

    // Parameter abstraction
    virtual int getNumParameters() const = 0;
    virtual const ParameterDefinition& getParameterDef(int index) const = 0;
    virtual float getParameterValue(int index) const = 0;
    virtual void setParameterValue(int index, float value) = 0;

    virtual juce::String getParameterText(int index) const
    {
        if (index < 0 || index >= getNumParameters())
            return "";

        const auto& def = getParameterDef(index);
        float val = getParameterValue(index);

        if (!def.options.empty())
        {
            int optIdx = juce::jlimit(0, static_cast<int>(def.options.size()) - 1, static_cast<int>(std::round(val)));
            return def.options[optIdx];
        }

        return def.toText(val);
    }

    virtual void randomize()
    {
        FastRandom rng(static_cast<uint64_t>(juce::Time::getHighResolutionTicks()));
        for (int i = 0; i < getNumParameters(); ++i)
        {
            const auto& def = getParameterDef(i);
            if (!def.options.empty())
            {
                int opt = rng.nextInt(0, static_cast<int>(def.options.size()) - 1);
                setParameterValue(i, static_cast<float>(opt));
            }
            else
            {
                float r = rng.nextFloat(def.minValue, def.maxValue);
                if (def.step > 0.0f)
                    r = std::round((r - def.minValue) / def.step) * def.step + def.minValue;
                setParameterValue(i, r);
            }
        }
    }

    virtual juce::ValueTree getState() const
    {
        juce::ValueTree vt("Block");
        vt.setProperty("type", getTypeId(), nullptr);
        vt.setProperty("bypassed", isBypassed(), nullptr);
        vt.setProperty("routingMode", static_cast<int>(getRoutingMode()), nullptr);
        vt.setProperty("soloed", isSoloed(), nullptr);
        vt.setProperty("slot", automationSlot, nullptr);

        for (int i = 0; i < getNumParameters(); ++i)
        {
            const auto& def = getParameterDef(i);
            vt.setProperty(def.id, getParameterValue(i), nullptr);
        }
        return vt;
    }

    virtual void setState(const juce::ValueTree& vt)
    {
        if (vt.hasProperty("bypassed"))
            setBypassed(static_cast<bool>(vt.getProperty("bypassed")));

        if (vt.hasProperty("routingMode"))
            setRoutingMode(static_cast<RoutingMode>(static_cast<int>(vt.getProperty("routingMode"))));

        if (vt.hasProperty("soloed"))
            setSoloed(static_cast<bool>(vt.getProperty("soloed")));

        automationSlot = static_cast<int>(vt.getProperty("slot", -1));

        for (int i = 0; i < getNumParameters(); ++i)
        {
            const auto& def = getParameterDef(i);
            if (vt.hasProperty(def.id))
            {
                float val = static_cast<float>(vt.getProperty(def.id));
                setParameterValue(i, val);
            }
        }
    }

protected:
    std::atomic<bool> bypassed{ false };
    bool wasBypassedLast = false;
    std::atomic<bool> soloed{ false };
    std::atomic<RoutingMode> routingMode{ RoutingMode::Series };
    std::atomic<int> activityCount{ 0 };
    int automationSlot = -1;
};

} // namespace MidiFlux
