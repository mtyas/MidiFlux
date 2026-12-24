#pragma once

#include "BasicBlock.h"

namespace MidiFlux
{

/** Sends notes to several MIDI channels, so that they can play different instruments */
class ChannelSpreadBlock : public BasicBlock<4>
{
public:
    ChannelSpreadBlock() : BasicBlock(getDefinitions()) {}

    juce::String getTypeId() const override { return "channel_spread"; }
    juce::String getDisplayName() const override { return "Channel Spread"; }
    juce::String getCategory() const override { return "Utility"; }
    juce::Colour getAccentColor() const override { return juce::Colour(0xff22d3ee); }

    void seedRandom(uint64_t seed) override { rng.setSeed(seed); turn = 0; }

    void processBlock(const juce::MidiBuffer& inputMidi, juce::MidiBuffer& outputMidi, const BlockContext&) override
    {
        const int first = choice(1), count = juce::jmin(choice(2), 17 - first);
        for (const auto meta : inputMidi)
        {
            const auto msg = meta.getMessage();
            const int position = meta.samplePosition;
            if (msg.isNoteOn())
            {
                const int channel = first + pick(msg, first, count);
                play(outputMidi, msg, channel, msg.getNoteNumber(), position);
                lastChannel.store(channel, std::memory_order_relaxed);
            }
            else if (msg.isNoteOff())
            {
                if (!stop(outputMidi, msg, position))
                    outputMidi.addEvent(msg, position);
            }
            else if (msg.getChannel() > 0 && choice(3) == 1)
            {
                // Pedals, wheels and bends reach every instrument
                const auto* data = msg.getRawData();
                juce::uint8 copy[3] = { data[0], msg.getRawDataSize() > 1 ? data[1] : juce::uint8(0), msg.getRawDataSize() > 2 ? data[2] : juce::uint8(0) };
                for (int c = first; c < first + count; ++c)
                {
                    copy[0] = static_cast<juce::uint8>((data[0] & 0xf0) | (c - 1));
                    outputMidi.addEvent(copy, juce::jmin(3, msg.getRawDataSize()), position);
                }
            }
            else
            {
                outputMidi.addEvent(msg, position);
            }
        }
    }

    juce::String getStatusDescription() const override { return "Ch " + juce::String(lastChannel.load(std::memory_order_relaxed)); }

private:
    static const Definitions& getDefinitions()
    {
        static const Definitions defs = {{
            { "spreadMode",   "Mode", 0.0f, 3.0f, 0.0f, 1.0f, "", { "Take Turns", "Low to High", "Random", "Soft to Loud" } },
            { "firstChannel", "First Channel", 1.0f, 16.0f, 1.0f, 1.0f, "", {} },
            { "numChannels",  "Channels", 1.0f, 16.0f, 4.0f, 1.0f, "", {} },
            { "controllers",  "Controllers", 0.0f, 1.0f, 1.0f, 1.0f, "", { "As They Come", "To All" } }
        }};
        return defs;
    }

    int pick(const juce::MidiMessage& msg, int first, int count) noexcept
    {
        switch (choice(0))
        {
            case 1:  return juce::jlimit(0, count - 1, (msg.getNoteNumber() - 24) * count / 73); // C1 to C7
            case 2:  return rng.nextInt(0, count - 1);
            case 3:  return juce::jlimit(0, count - 1, (msg.getVelocity() - 1) * count / 127);
            default: break;
        }
        // The next channel that is free, or simply the next one
        for (int i = 0; i < count; ++i)
        {
            const int candidate = (turn + i) % count;
            const bool busy = std::any_of(played.begin(), played.end(), [&](const auto& e) { return e.second.channel == first + candidate; });
            if (!busy)
            {
                turn = (candidate + 1) % count;
                return candidate;
            }
        }
        const int next = turn % count;
        turn = (next + 1) % count;
        return next;
    }

    FastRandom rng;
    int turn = 0;
    std::atomic<int> lastChannel { 1 };
};

} // namespace MidiFlux
