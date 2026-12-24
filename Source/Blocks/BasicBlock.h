#pragma once

#include "../Common/MidiBlock.h"
#include "../Common/FixedContainers.h"

namespace MidiFlux
{

/** A block whose settings are a plain list, and that remembers which note it played for each key */
template <int NumParams>
class BasicBlock : public MidiBlock
{
public:
    using Definitions = std::array<ParameterDefinition, static_cast<size_t>(NumParams)>;

    explicit BasicBlock(const Definitions& d) : definitions(d)
    {
        for (int i = 0; i < NumParams; ++i)
            values[static_cast<size_t>(i)] = definitions[static_cast<size_t>(i)].defaultValue;
    }

    void prepare(double newSampleRate, int) override { sampleRate = newSampleRate; reset(); }
    void reset() override { played.clear(); }

    void allNotesOff(juce::MidiBuffer& outBuffer) override
    {
        for (const auto& [key, note] : played)
            outBuffer.addEvent(juce::MidiMessage::noteOff(note.channel, note.number), 0);
        reset();
        MidiBlock::allNotesOff(outBuffer);
    }

    int getNumParameters() const override { return NumParams; }
    const ParameterDefinition& getParameterDef(int index) const override { return definitions[clampIndex(index)]; }
    float getParameterValue(int index) const override { return juce::isPositiveAndBelow(index, NumParams) ? values[clampIndex(index)] : 0.0f; }
    void setParameterValue(int index, float value) override
    {
        if (juce::isPositiveAndBelow(index, NumParams))
            values[clampIndex(index)] = juce::jlimit(getParameterDef(index).minValue, getParameterDef(index).maxValue, value);
    }

protected:
    struct PlayedNote { int channel = 1, number = 0; };

    int choice(int index) const noexcept { return juce::roundToInt(values[clampIndex(index)]); }
    static int keyOf(const juce::MidiMessage& m) noexcept { return (m.getChannel() << 8) | (m.getNoteNumber() & 0x7f); }

    void play(juce::MidiBuffer& out, const juce::MidiMessage& on, int channel, int number, int position)
    {
        stop(out, on, position); // the key may already be sounding
        if (isPlayed(channel, number)) // so may the note, for another key: strike it again
            out.addEvent(juce::MidiMessage::noteOff(channel, number), position);
        played[keyOf(on)] = { channel, number };
        out.addEvent(juce::MidiMessage::noteOn(channel, number, on.getVelocity()), position);
        triggerActivity();
    }

    /** Ends what a key plays. False if this block did not play it */
    bool stop(juce::MidiBuffer& out, const juce::MidiMessage& message, int position)
    {
        auto* entry = played.find(keyOf(message));
        if (entry == played.end())
            return false;
        const auto note = entry->second;
        played.erase(entry);
        if (!isPlayed(note.channel, note.number))
            out.addEvent(juce::MidiMessage::noteOff(note.channel, note.number, message.getVelocity()), position);
        return true;
    }

    bool isPlayed(int channel, int number) noexcept
    {
        return std::any_of(played.begin(), played.end(), [=](const auto& e) { return e.second.channel == channel && e.second.number == number; });
    }

    HeldNoteMap<PlayedNote> played;
    double sampleRate = 44100.0;

private:
    static size_t clampIndex(int i) noexcept { return static_cast<size_t>(juce::jlimit(0, NumParams - 1, i)); }

    const Definitions& definitions;
    std::array<float, static_cast<size_t>(NumParams)> values {};
};

} // namespace MidiFlux
