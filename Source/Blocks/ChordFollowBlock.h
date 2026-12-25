#pragma once

#include "BasicBlock.h"
#include "../Common/ChordDetector.h"
#include <bitset>

namespace MidiFlux
{

/** Listens to the chords in one part of the keyboard, or on one channel, and moves all other notes onto them */
class ChordFollowBlock : public BasicBlock<6>
{
public:
    ChordFollowBlock() : BasicBlock(getDefinitions()) {}

    juce::String getTypeId() const override { return "chord_follow"; }
    juce::String getDisplayName() const override { return "Chord Follower"; }
    juce::String getCategory() const override { return "Harmonic"; }
    juce::Colour getAccentColor() const override { return juce::Colour(0xffc084fc); }

    void reset() override
    {
        BasicBlock::reset();
        chordKeys.clear();
        chord = {};
        shownChord.store(-1, std::memory_order_relaxed);
    }

    void processBlock(const juce::MidiBuffer& inputMidi, juce::MidiBuffer& outputMidi, const BlockContext& ctx) override
    {
        const bool byChannel = choice(0) == 1, playChord = choice(4) == 1, keepLast = choice(5) == 1;
        for (const auto meta : inputMidi)
        {
            const auto msg = meta.getMessage();
            const int position = meta.samplePosition;
            if (!msg.isNoteOnOrOff())
            {
                outputMidi.addEvent(msg, position);
                continue;
            }
            const int key = keyOf(msg);

            if (msg.isNoteOff())
            {
                if (auto* entry = chordKeys.find(key); entry != chordKeys.end())
                {
                    const bool wasPlayed = entry->second;
                    chordKeys.erase(entry);
                    if (wasPlayed)
                        stop(outputMidi, msg, position);
                    if (chordKeys.begin() != chordKeys.end() || !keepLast)
                        updateChord();
                }
                else if (!stop(outputMidi, msg, position))
                {
                    outputMidi.addEvent(msg, position);
                }
                continue;
            }

            const bool belongsToChord = byChannel ? msg.getChannel() == choice(2) : msg.getNoteNumber() < choice(1);
            if (belongsToChord)
            {
                chordKeys[key] = playChord;
                updateChord();
                if (playChord)
                    play(outputMidi, msg, msg.getChannel(), msg.getNoteNumber(), position);
                triggerActivity();
            }
            else
            {
                const uint16_t allowed = chord.notes == 0 ? 0xfff : choice(3) == 0 ? chord.notes : chord.getScale(ctx.rootKey, ctx.scaleType);
                play(outputMidi, msg, msg.getChannel(), snap(msg.getNoteNumber(), allowed), position);
            }
        }
    }

    juce::String getStatusDescription() const override
    {
        const int shown = shownChord.load(std::memory_order_relaxed);
        if (shown < 0)
            return "No chord";
        DetectedChord c;
        c.root = shown >> 8;
        c.quality = shown & 0xff;
        return c.getName();
    }

private:
    static const Definitions& getDefinitions()
    {
        static const Definitions defs = {{
            { "chordSource",  "Chords From", 0.0f, 1.0f, 0.0f, 1.0f, "", { "Below Split", "Channel" } },
            { "splitNote",    "Split Note", 0.0f, 127.0f, 60.0f, 1.0f, "note", {} },
            { "chordChannel", "Channel", 1.0f, 16.0f, 16.0f, 1.0f, "", {} },
            { "snapTo",       "Move Notes To", 0.0f, 1.0f, 0.0f, 1.0f, "", { "Chord Notes", "Chord Scale" } },
            { "playChord",    "Play Chord", 0.0f, 1.0f, 1.0f, 1.0f, "", { "Off", "On" } },
            { "keepLast",     "Keep Last", 0.0f, 1.0f, 1.0f, 1.0f, "", { "Off", "On" } }
        }};
        return defs;
    }

    static int snap(int note, uint16_t allowed) noexcept
    {
        for (int distance = 0; distance < 12; ++distance)
            for (const int n : { note - distance, note + distance })
                if (n >= 0 && n <= 127 && (allowed & (1 << (n % 12))) != 0)
                    return n;
        return note;
    }

    void updateChord() noexcept
    {
        uint16_t notes = 0;
        int lowest = 128;
        for (const auto& entry : chordKeys)
        {
            const int note = entry.first & 0x7f;
            notes = static_cast<uint16_t>(notes | (1 << (note % 12)));
            lowest = juce::jmin(lowest, note);
        }
        chord = DetectedChord::find(notes, lowest % 12);
        shownChord.store(chord.root < 0 ? -1 : (chord.root << 8) | chord.quality, std::memory_order_relaxed);
    }

    HeldNoteMap<bool> chordKeys; // true if the key itself is also played
    DetectedChord chord;
    std::atomic<int> shownChord { -1 };
};

} // namespace MidiFlux
