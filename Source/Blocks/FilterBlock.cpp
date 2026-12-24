#include "FilterBlock.h"

namespace MidiFlux
{

FilterBlock::FilterBlock()
{
}

void FilterBlock::prepare(double, int)
{
}

void FilterBlock::reset()
{
    passedNotes.clear();
}

void FilterBlock::allNotesOff(juce::MidiBuffer& outBuffer)
{
    for (const auto& [key, passed] : passedNotes)
        outBuffer.addEvent(juce::MidiMessage::noteOff(key >> 8, key & 0x7f), 0);
    passedNotes.clear();
    MidiBlock::allNotesOff(outBuffer);
}

int FilterBlock::getNumParameters() const
{
    return 7;
}

const ParameterDefinition& FilterBlock::getParameterDef(int index) const
{
    static const std::array<ParameterDefinition, 7> defs = {{
        { "channel",  "Channel",  0.0f, 16.0f, 0.0f, 1.0f, "", { "All", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16" } },
        { "lowNote",  "Low Note", 0.0f, 127.0f, 0.0f, 1.0f, "note", {} },
        { "highNote", "High Note",0.0f, 127.0f, 127.0f, 1.0f, "note", {} },
        { "minVel",   "Min Vel",  1.0f, 127.0f, 1.0f, 1.0f, "", {} },
        { "maxVel",   "Max Vel",  1.0f, 127.0f, 127.0f, 1.0f, "", {} },
        { "passCC",   "Pass CC",  0.0f, 1.0f, 1.0f, 1.0f, "", { "Off", "On" } },
        { "passPB",   "Pass PB",  0.0f, 1.0f, 1.0f, 1.0f, "", { "Off", "On" } }
    }};
    return defs[juce::jlimit(0, 6, index)];
}

float FilterBlock::getParameterValue(int index) const
{
    switch (index)
    {
        case 0: return channelFilter;
        case 1: return lowNote;
        case 2: return highNote;
        case 3: return minVel;
        case 4: return maxVel;
        case 5: return passCC;
        case 6: return passPB;
        default: return 0.0f;
    }
}

void FilterBlock::setParameterValue(int index, float value)
{
    switch (index)
    {
        case 0: channelFilter = juce::jlimit(0.0f, 16.0f, value); break;
        case 1: lowNote = juce::jlimit(0.0f, 127.0f, value); if (lowNote > highNote) highNote = lowNote; break;
        case 2: highNote = juce::jlimit(0.0f, 127.0f, value); if (highNote < lowNote) lowNote = highNote; break;
        case 3: minVel = juce::jlimit(1.0f, 127.0f, value); if (minVel > maxVel) maxVel = minVel; break;
        case 4: maxVel = juce::jlimit(1.0f, 127.0f, value); if (maxVel < minVel) minVel = maxVel; break;
        case 5: passCC = juce::jlimit(0.0f, 1.0f, value); break;
        case 6: passPB = juce::jlimit(0.0f, 1.0f, value); break;
    }
}

void FilterBlock::processBlock(const juce::MidiBuffer& inputMidi,
                               juce::MidiBuffer& outputMidi,
                               const BlockContext&)
{
    if (isBypassed())
    {
        outputMidi.addEvents(inputMidi, 0, -1, 0);
        return;
    }

    int chFilter = static_cast<int>(std::round(channelFilter));
    int lNote = static_cast<int>(std::round(lowNote));
    int hNote = static_cast<int>(std::round(highNote));
    int mnVel = static_cast<int>(std::round(minVel));
    int mxVel = static_cast<int>(std::round(maxVel));

    for (const auto metadata : inputMidi)
    {
        auto msg = metadata.getMessage();
        int samplePos = metadata.samplePosition;
        int ch = msg.getChannel();

        if (msg.isNoteOff())
        {
            auto* passed = passedNotes.find((ch << 8) | msg.getNoteNumber());
            if (passed != passedNotes.end())
            {
                passedNotes.erase(passed);
                outputMidi.addEvent(msg, samplePos);
            }
            continue;
        }

        if (chFilter > 0 && ch != chFilter)
            continue;

        if (msg.isNoteOn())
        {
            int note = msg.getNoteNumber();
            int vel = msg.getVelocity();

            if (note < lNote || note > hNote)
                continue;

            if (vel < mnVel || vel > mxVel)
                continue;

            passedNotes[(ch << 8) | note] = true;
            outputMidi.addEvent(msg, samplePos);
            triggerActivity();
        }
        else if (msg.isController())
        {
            if (passCC > 0.5f)
                outputMidi.addEvent(msg, samplePos);
        }
        else if (msg.isPitchWheel())
        {
            if (passPB > 0.5f)
                outputMidi.addEvent(msg, samplePos);
        }
        else
        {
            outputMidi.addEvent(msg, samplePos);
        }
    }
}

juce::String FilterBlock::getStatusDescription() const
{
    return ScaleTheory::noteName(static_cast<int>(lowNote)) + " to " + ScaleTheory::noteName(static_cast<int>(highNote)) + " | Vel: " + juce::String(static_cast<int>(minVel)) + "-" + juce::String(static_cast<int>(maxVel));
}

} // namespace MidiFlux
