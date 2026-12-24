#pragma once

#include "BasicBlock.h"

namespace MidiFlux
{

/** Puts each note of a new chord in the octave closest to a note of the chord before, as a pianist would */
class VoiceLeadingBlock : public BasicBlock<4>
{
public:
    VoiceLeadingBlock() : BasicBlock(getDefinitions()) {}

    juce::String getTypeId() const override { return "voice_leading"; }
    juce::String getDisplayName() const override { return "Voice Leading"; }
    juce::String getCategory() const override { return "Harmonic"; }
    juce::Colour getAccentColor() const override { return juce::Colour(0xff818cf8); }

    void reset() override
    {
        BasicBlock::reset();
        previous.clear();
        current.clear();
        sinceChord = sinceNote = 0;
    }

    void processBlock(const juce::MidiBuffer& inputMidi, juce::MidiBuffer& outputMidi, const BlockContext& ctx) override
    {
        const int low = choice(0), high = juce::jmax(low + 12, choice(1)), bassBelow = choice(2);
        // Notes of a strummed or loosely played chord still belong together
        const int64_t together = static_cast<int64_t>(sampleRate * 0.06);
        const float forget = getParameterValue(3);
        for (const auto meta : inputMidi)
        {
            const auto msg = meta.getMessage();
            const int position = meta.samplePosition;
            if (msg.isNoteOff())
            {
                if (!stop(outputMidi, msg, position))
                    outputMidi.addEvent(msg, position);
            }
            else if (msg.isNoteOn() && msg.getNoteNumber() >= bassBelow)
            {
                if (sinceNote + position > static_cast<int64_t>(forget * sampleRate))
                {
                    previous.clear();
                    current.clear();
                }
                else if (sinceChord + position > together)
                {
                    previous = current;
                    current.clear();
                }
                if (current.empty())
                    sinceChord = -position;
                sinceNote = -position;

                const int note = place(msg.getNoteNumber(), low, high);
                current.push_back({ note, false });
                play(outputMidi, msg, msg.getChannel(), note, position);
            }
            else
            {
                if (msg.isNoteOn()) triggerActivity();
                outputMidi.addEvent(msg, position);
            }
        }
        sinceChord += ctx.numSamples;
        sinceNote += ctx.numSamples;
    }

    juce::String getStatusDescription() const override
    {
        return ScaleTheory::noteName(choice(0)) + " to " + ScaleTheory::noteName(juce::jmax(choice(0) + 12, choice(1)));
    }

private:
    struct Voice { int note = 0; bool taken = false; };

    static const Definitions& getDefinitions()
    {
        static const Definitions defs = {{
            { "rangeLow",  "Lowest", 0.0f, 108.0f, 48.0f, 1.0f, "note", {} },
            { "rangeHigh", "Highest", 12.0f, 127.0f, 84.0f, 1.0f, "note", {} },
            { "bassBelow", "Leave Below", 0.0f, 72.0f, 0.0f, 1.0f, "note", {} },
            { "forget",    "Start Over", 0.5f, 30.0f, 4.0f, 0.5f, "s", {} }
        }};
        return defs;
    }

    int place(int note, int low, int high) noexcept
    {
        int best = -1, bestDistance = 10000;
        int centre = 0;
        for (const auto& voice : previous)
            centre += voice.note;
        if (!previous.empty())
            centre /= static_cast<int>(previous.size());
        Voice* from = nullptr;
        for (int n = note % 12; n <= juce::jmin(127, high); n += 12)
        {
            if (n < low || std::any_of(current.begin(), current.end(), [n](const Voice& v) { return v.note == n; }))
                continue;
            if (previous.empty())
            {
                if (std::abs(n - note) < bestDistance) { best = n; bestDistance = std::abs(n - note); }
                continue;
            }
            // The shortest way from any voice, one that has already moved only if nothing else is near.
            // Staying near the middle of the chord keeps the hand together.
            for (auto& voice : previous)
            {
                const int distance = 2 * (std::abs(n - voice.note) + (voice.taken ? 7 : 0)) + std::abs(n - centre);
                if (distance < bestDistance) { best = n; bestDistance = distance; from = &voice; }
            }
        }
        if (from != nullptr)
            from->taken = true;
        return best >= 0 ? best : note;
    }

    FixedVector<Voice, 16> previous, current;
    int64_t sinceChord = 0, sinceNote = 0;
};

} // namespace MidiFlux
