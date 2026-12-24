#include "TransformBlock.h"

namespace MidiFlux
{

TransformBlock::TransformBlock()
{
    reset();
}

void TransformBlock::reset()
{
    noteMap.clear();
    endings.clear();
    lastLength = 0;
}

void TransformBlock::allNotesOff(juce::MidiBuffer& outBuffer)
{
    const auto end = [&](int outKey) { outBuffer.addEvent(juce::MidiMessage::noteOff((outKey >> 8) & 0xff, outKey & 0x7f), 0); };
    for (auto const& [inKey, sounding] : noteMap)
        end(sounding.outKey);
    for (const auto& ending : endings)
        end(ending.outKey);
    noteMap.clear();
    endings.clear();
    MidiBlock::allNotesOff(outBuffer);
}

int TransformBlock::getNumParameters() const
{
    return 6;
}

const ParameterDefinition& TransformBlock::getParameterDef(int index) const
{
    static const std::array<ParameterDefinition, 6> defs = {{
        { "invertPitch", "Invert Pitch", 0.0f, 1.0f, 1.0f, 1.0f, "", { "Off", "On" } },
        { "pivotNote",   "Pivot Note",  24.0f, 96.0f, 60.0f, 1.0f, "note", {} }, // Default 60 = C4
        { "snapScale",   "Scale Snap",  0.0f, 1.0f, 1.0f, 1.0f, "", { "Off", "On" } },
        { "invertVel",   "Invert Vel",  0.0f, 1.0f, 0.0f, 1.0f, "", { "Off", "On" } },
        { "octaveWrap",  "Octave Wrap", 0.0f, 3.0f, 0.0f, 1.0f, "", { "Off", "1 Octave", "2 Octaves", "3 Octaves" } },
        { "gateScale",   "Gate Scale",  0.25f, 2.0f, 1.0f, 0.05f, "%", {} }
    }};
    return defs[juce::jlimit(0, 5, index)];
}

float TransformBlock::getParameterValue(int index) const
{
    switch (index)
    {
        case 0: return pitchInvert;
        case 1: return pivotNote;
        case 2: return snapToScale;
        case 3: return invertVelocity;
        case 4: return octaveWrap;
        case 5: return gateScale;
        default: return 0.0f;
    }
}

void TransformBlock::setParameterValue(int index, float value)
{
    switch (index)
    {
        case 0: pitchInvert = juce::jlimit(0.0f, 1.0f, value); break;
        case 1: pivotNote = juce::jlimit(24.0f, 96.0f, value); break;
        case 2: snapToScale = juce::jlimit(0.0f, 1.0f, value); break;
        case 3: invertVelocity = juce::jlimit(0.0f, 1.0f, value); break;
        case 4: octaveWrap = juce::jlimit(0.0f, 3.0f, value); break;
        case 5: gateScale = juce::jlimit(0.25f, 2.0f, value); break;
    }
}

void TransformBlock::processBlock(const juce::MidiBuffer& inputMidi,
                                  juce::MidiBuffer& outputMidi,
                                  const BlockContext& ctx)
{
    if (isBypassed())
    {
        outputMidi.addEvents(inputMidi, 0, -1, 0);
        return;
    }

    int pNote = static_cast<int>(std::round(pivotNote));
    int wrapMode = static_cast<int>(std::round(octaveWrap));
    int wrapSpan = (wrapMode == 1) ? 12 : (wrapMode == 2 ? 24 : (wrapMode == 3 ? 36 : 127));

    const auto forgetEnding = [this](auto&& matches)
    {
        size_t kept = 0;
        for (const auto ending : endings)
            if (!matches(ending))
                endings[kept++] = ending;
        endings.resize(kept);
    };

    for (const auto metadata : inputMidi)
    {
        auto msg = metadata.getMessage();
        int samplePos = metadata.samplePosition;
        int ch = msg.getChannel();
        int note = msg.getNoteNumber();
        int key = (ch << 8) | (note & 0x7f);

        if (msg.isNoteOn())
        {
            int finalNote = note;

            // Pitch Inversion around pivot
            if (pitchInvert > 0.5f)
            {
                finalNote = 2 * pNote - note;
            }

            // Octave wrap inside range
            if (wrapMode > 0)
            {
                while (finalNote < pNote - wrapSpan) finalNote += 12;
                while (finalNote > pNote + wrapSpan) finalNote -= 12;
            }

            // Scale snap
            if (snapToScale > 0.5f)
            {
                finalNote = ScaleTheory::quantizeToScale(finalNote, ctx.rootKey, ctx.scaleType);
            }
            finalNote = juce::jlimit(0, 127, finalNote);

            // Velocity inversion
            uint8_t finalVel = msg.getVelocity();
            if (invertVelocity > 0.5f)
            {
                finalVel = static_cast<uint8_t>(juce::jlimit(1, 127, 128 - (int)finalVel));
            }

            int outKey = (ch << 8) | (finalNote & 0x7f);
            const auto now = sampleClock + samplePos;
            if (auto* held = noteMap.find(key); held != noteMap.end())
                forgetEnding([key](const Ending& e) { return e.inKey == key; });

            // The same note may still be sounding, longer than its key was held: end it and strike it again
            bool sounds = false;
            forgetEnding([&](const Ending& e) { const bool same = e.inKey < 0 && e.outKey == outKey; sounds = sounds || same; return same; });
            if (sounds)
                outputMidi.addEvent(juce::MidiMessage::noteOff(ch, finalNote), samplePos);

            noteMap[key] = { outKey, now, false };
            if (gateScale < 0.99f && lastLength > 0)
                endings.push_back({ now + juce::jmax<juce::int64>(1, static_cast<juce::int64>(static_cast<double>(lastLength) * gateScale)), outKey, key });

            outputMidi.addEvent(juce::MidiMessage::noteOn(ch, finalNote, finalVel), samplePos);
            triggerActivity();
        }
        else if (msg.isNoteOff())
        {
            auto it = noteMap.find(key);
            if (it != noteMap.end())
            {
                const auto sounding = it->second;
                noteMap.erase(it);
                const auto now = sampleClock + samplePos;
                // It may have been cut short, now or in an earlier buffer
                bool cut = sounding.ended;
                forgetEnding([&](const Ending& e)
                {
                    if (e.inKey != key) return false;
                    if (e.time <= now && !cut)
                    {
                        outputMidi.addEvent(juce::MidiMessage::noteOff(ch, e.outKey & 0x7f), juce::jmax(0, static_cast<int>(e.time - sampleClock)));
                        cut = true;
                    }
                    return true;
                });
                lastLength = juce::jmax<juce::int64>(1, now - sounding.start);
                if (!cut && gateScale > 1.01f)
                    endings.push_back({ now + static_cast<juce::int64>(static_cast<double>(lastLength) * (gateScale - 1.0f)), sounding.outKey, -1 });
                else if (!cut)
                    outputMidi.addEvent(juce::MidiMessage::noteOff(ch, sounding.outKey & 0x7f, msg.getVelocity()), samplePos);
            }
            else
            {
                outputMidi.addEvent(msg, samplePos);
            }
        }
        else
        {
            outputMidi.addEvent(msg, samplePos);
        }
    }

    // What ends in this buffer
    const auto next = sampleClock + ctx.numSamples;
    forgetEnding([&](const Ending& e)
    {
        if (e.time >= next)
            return false;
        outputMidi.addEvent(juce::MidiMessage::noteOff((e.outKey >> 8) & 0xff, e.outKey & 0x7f), juce::jmax(0, static_cast<int>(e.time - sampleClock)));
        if (auto* held = e.inKey >= 0 ? noteMap.find(e.inKey) : noteMap.end(); held != noteMap.end())
            held->second.ended = true;
        return true;
    });
    sampleClock = next;
}

juce::String TransformBlock::getStatusDescription() const
{
    juce::String s = "";
    if (pitchInvert > 0.5f)
        s += "Invert around " + ScaleTheory::noteName(static_cast<int>(pivotNote));
    else
        s += "No Pitch Invert";

    if (invertVelocity > 0.5f)
        s += " | Invert Vel";
    return s;
}

} // namespace MidiFlux
