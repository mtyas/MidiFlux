#pragma once

#include <algorithm>
#include <array>
#include <bitset>
#include <juce_audio_basics/juce_audio_basics.h>
#include "../Common/FixedContainers.h"

namespace MidiFlux
{

/** The last stage of the rack for MPE controllers (lower zone: channel 1 for everything, 2 to 16 for single notes).

    Modules pass on the channel of the key a note came from. Here every note gets a channel of its own, and the
    bend, pressure and slide of its key go with it: to all notes of a chord, for as long as the key is held.
    Echoes and other notes that sound longer keep the expression they had when the key was let go. */
class MpeOutput
{
public:
    /** Notes that sound are forgotten, not ended */
    void clearNotes() noexcept
    {
        notes.clear();
        std::fill(sent.begin(), sent.end(), Expression { -1, -1, -1 }); // the synth may have been reset as well
    }

    /** Every block, also while the rack is bypassed */
    void followKeys(const juce::MidiBuffer& keys) noexcept
    {
        for (const auto meta : keys)
            followKey(meta.data, meta.numBytes);
    }

    void process(const juce::MidiBuffer& keys, const juce::MidiBuffer& rack, juce::MidiBuffer& out) noexcept
    {
        auto key = keys.begin();
        for (const auto meta : rack)
        {
            for (; key != keys.end() && (*key).samplePosition <= meta.samplePosition; ++key)
                followKey((*key).data, (*key).numBytes);
            handle(meta.data, meta.numBytes, meta.samplePosition, out);
        }
        for (; key != keys.end(); ++key)
            followKey((*key).data, (*key).numBytes);
    }

private:
    struct Expression
    {
        int bend = 8192, pressure = 0, slide = 64;
    };

    struct Key
    {
        std::bitset<128> held;
        juce::uint32 press = 0; // counts how often the channel was taken into use
        Expression expression;
    };

    struct Note
    {
        int source = 0, number = 0, channel = 0;
        juce::uint32 press = 0;
    };

    static constexpr int firstMember = 1, numChannels = 16; // counted from 0
    static size_t index(int i) noexcept { return static_cast<size_t>(i); }

    void followKey(const juce::uint8* data, int size) noexcept
    {
        if (size < 3)
            return;
        auto& k = keysByChannel[index(data[0] & 0x0f)];
        const int type = data[0] & 0xf0;
        if (type == 0x90 && data[2] > 0)
        {
            if (k.held.none())
                ++k.press;
            k.held.set(index(data[1] & 0x7f));
        }
        else if (type == 0x80 || type == 0x90)
            k.held.reset(index(data[1] & 0x7f));
        else if (type == 0xb0 && (data[1] == 120 || data[1] == 123))
            k.held.reset();
    }

    void handle(const juce::uint8* data, int size, int position, juce::MidiBuffer& out) noexcept
    {
        const int type = data[0] & 0xf0, channel = data[0] & 0x0f;
        if (type == 0xf0 || size < 2)
        {
            out.addEvent(data, size, position);
            return;
        }
        if (type == 0x90 && size > 2 && data[2] > 0)
            start(channel, data[1] & 0x7f, data[2], position, out);
        else if (type == 0x80 || type == 0x90)
            stop([=](const Note& n) { return n.source == channel && n.number == (data[1] & 0x7f); }, size > 2 && type == 0x80 ? data[2] : 0, position, out);
        else if (type == 0xb0 && size > 2 && (data[1] == 120 || data[1] == 123))
        {
            stop([=](const Note& n) { return n.source == channel; }, 0, position, out);
            if (channel == 0)
                out.addEvent(data, size, position);
        }
        else if (channel == 0)
            out.addEvent(data, size, position); // meant for all notes
        else
        {
            auto& k = keysByChannel[index(channel)];
            if (type == 0xe0 && size > 2)                      k.expression.bend = (data[1] & 0x7f) | ((data[2] & 0x7f) << 7);
            else if (type == 0xd0)                             k.expression.pressure = data[1] & 0x7f;
            else if (type == 0xa0 && size > 2)                 k.expression.pressure = data[2] & 0x7f;
            else if (type == 0xb0 && size > 2 && data[1] == 74) k.expression.slide = data[2] & 0x7f;
            else
            {
                // Pedals and other controllers reach all notes only on the first channel
                const juce::uint8 copy[3] = { static_cast<juce::uint8>(type), data[1], size > 2 ? data[2] : juce::uint8(0) };
                out.addEvent(copy, juce::jmin(size, 3), position);
                return;
            }
            if (k.held.any())
                for (const auto& n : notes)
                    if (n.source == channel && n.press == k.press)
                        express(n.channel, k.expression, position, out);
        }
    }

    void start(int source, int number, juce::uint8 velocity, int position, juce::MidiBuffer& out) noexcept
    {
        stop([=](const Note& n) { return n.source == source && n.number == number; }, 0, position, out);
        if (notes.size() >= maxNotes)
        {
            const auto oldest = notes[0];
            stop([&](const Note& n) { return n.source == oldest.source && n.number == oldest.number; }, 0, position, out);
        }
        const auto& k = keysByChannel[index(source)];
        const int channel = findChannel(number);
        notes.push_back({ source, number, channel, k.press });
        express(channel, source == 0 ? Expression {} : k.expression, position, out);
        const juce::uint8 on[3] = { static_cast<juce::uint8>(0x90 | channel), static_cast<juce::uint8>(number), velocity };
        out.addEvent(on, 3, position);
        usedAt[index(channel)] = ++clock;
    }

    template <typename Which>
    void stop(Which&& which, juce::uint8 velocity, int position, juce::MidiBuffer& out) noexcept
    {
        size_t kept = 0;
        for (size_t i = 0; i < notes.size(); ++i)
        {
            const auto n = notes[i];
            if (!which(n))
            {
                notes[kept++] = n;
                continue;
            }
            const juce::uint8 off[3] = { static_cast<juce::uint8>(0x80 | n.channel), static_cast<juce::uint8>(n.number), velocity };
            out.addEvent(off, 3, position);
            usedAt[index(n.channel)] = ++clock;
        }
        notes.resize(kept);
    }

    /** The channel that has been silent for longest. With more than fifteen notes, the one with the fewest */
    int findChannel(int number) const noexcept
    {
        std::array<int, numChannels> load {};
        for (const auto& n : notes)
            load[index(n.channel)] += n.number == number ? 1000 : 1; // the same note twice can't share a channel
        int best = firstMember;
        for (int c = firstMember + 1; c < numChannels; ++c)
            if (load[index(c)] < load[index(best)] || (load[index(c)] == load[index(best)] && usedAt[index(c)] < usedAt[index(best)]))
                best = c;
        return best;
    }

    void express(int channel, const Expression& e, int position, juce::MidiBuffer& out) noexcept
    {
        auto& s = sent[index(channel)];
        const auto c = static_cast<juce::uint8>(channel);
        if (s.bend != e.bend)
        {
            const juce::uint8 m[3] = { static_cast<juce::uint8>(0xe0 | c), static_cast<juce::uint8>(e.bend & 0x7f), static_cast<juce::uint8>(e.bend >> 7) };
            out.addEvent(m, 3, position);
        }
        if (s.pressure != e.pressure)
        {
            const juce::uint8 m[2] = { static_cast<juce::uint8>(0xd0 | c), static_cast<juce::uint8>(e.pressure) };
            out.addEvent(m, 2, position);
        }
        if (s.slide != e.slide)
        {
            const juce::uint8 m[3] = { static_cast<juce::uint8>(0xb0 | c), 74, static_cast<juce::uint8>(e.slide) };
            out.addEvent(m, 3, position);
        }
        s = e;
    }

    static constexpr size_t maxNotes = 256;
    FixedVector<Note, maxNotes> notes; // oldest first
    std::array<Key, numChannels> keysByChannel;
    std::array<Expression, numChannels> sent = [] { std::array<Expression, numChannels> a; a.fill({ -1, -1, -1 }); return a; }();
    std::array<juce::uint32, numChannels> usedAt {};
    juce::uint32 clock = 0;
};

} // namespace MidiFlux
