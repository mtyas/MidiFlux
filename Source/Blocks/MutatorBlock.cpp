#include "MutatorBlock.h"

namespace MidiFlux
{

MutatorBlock::MutatorBlock()
{
    reset();
}

void MutatorBlock::prepare(double sampleRate, int)
{
    currentSampleRate = sampleRate;
    reset();
}

void MutatorBlock::reset()
{
    pitchMap.clear();
    waiting.clear();
}

void MutatorBlock::allNotesOff(juce::MidiBuffer& outBuffer)
{
    const auto end = [&](int outKey) { outBuffer.addEvent(juce::MidiMessage::noteOff((outKey >> 8) & 0xff, outKey & 0x7f), 0); };
    for (auto const& [inKey, changed] : pitchMap)
        end(changed.outKey);
    for (const auto& later : waiting)
        if (later.velocity == 0)
            end(later.outKey);
    pitchMap.clear();
    waiting.clear();
    MidiBlock::allNotesOff(outBuffer);
}

int MutatorBlock::getNumParameters() const
{
    return 6;
}

const ParameterDefinition& MutatorBlock::getParameterDef(int index) const
{
    static const std::array<ParameterDefinition, 6> defs = {{
        { "pitchMutate", "Mutate Pitch", 0.0f, 1.0f, 0.35f, 0.01f, "%", {} },
        { "pitchRange",  "Pitch Range",  1.0f, 12.0f, 5.0f, 1.0f, "st", {} },
        { "octaveJump",  "Octave Jump",  0.0f, 1.0f, 0.20f, 0.01f, "%", {} },
        { "rhythmSlip",  "Rhythm Slip",  0.0f, 1.0f, 0.20f, 0.01f, "%", {} },
        { "rhythmSlipMs","Slip Amount",  0.0f, 100.0f, 30.0f, 1.0f, "ms", {} },
        { "scaleSnap",   "Snap to Scale", 0.0f, 1.0f, 1.0f, 1.0f, "", { "Off", "On" } }
    }};
    return defs[juce::jlimit(0, 5, index)];
}

float MutatorBlock::getParameterValue(int index) const
{
    switch (index)
    {
        case 0: return pitchMutateChance;
        case 1: return pitchRange;
        case 2: return octaveJumpChance;
        case 3: return rhythmSlipChance;
        case 4: return rhythmSlipMs;
        case 5: return scaleSnap;
        default: return 0.0f;
    }
}

void MutatorBlock::setParameterValue(int index, float value)
{
    switch (index)
    {
        case 0: pitchMutateChance = juce::jlimit(0.0f, 1.0f, value); break;
        case 1: pitchRange = juce::jlimit(1.0f, 12.0f, value); break;
        case 2: octaveJumpChance = juce::jlimit(0.0f, 1.0f, value); break;
        case 3: rhythmSlipChance = juce::jlimit(0.0f, 1.0f, value); break;
        case 4: rhythmSlipMs = juce::jlimit(0.0f, 100.0f, value); break;
        case 5: scaleSnap = juce::jlimit(0.0f, 1.0f, value); break;
    }
}

void MutatorBlock::processBlock(const juce::MidiBuffer& inputMidi,
                                juce::MidiBuffer& outputMidi,
                                const BlockContext& ctx)
{
    if (isBypassed())
    {
        outputMidi.addEvents(inputMidi, 0, -1, 0);
        return;
    }

    size_t kept = 0;
    for (const auto later : waiting)
    {
        if (later.time >= sampleClock + ctx.numSamples)
        {
            waiting[kept++] = later;
            continue;
        }
        const int channel = (later.outKey >> 8) & 0xff, note = later.outKey & 0x7f;
        outputMidi.addEvent(later.velocity > 0 ? juce::MidiMessage::noteOn(channel, note, later.velocity) : juce::MidiMessage::noteOff(channel, note),
                            juce::jmax(0, static_cast<int>(later.time - sampleClock)));
        if (later.velocity > 0)
            triggerActivity();
    }
    waiting.resize(kept);

    for (const auto metadata : inputMidi)
    {
        auto msg = metadata.getMessage();
        int samplePos = metadata.samplePosition;
        int ch = msg.getChannel();
        int note = msg.getNoteNumber();
        int key = (ch << 8) | (note & 0x7f);

        if (msg.isNoteOn())
        {
            int mutatedNote = note;

            // Pitch mutation
            if (rng.nextBool(pitchMutateChance))
            {
                int maxOffset = static_cast<int>(std::round(pitchRange));
                int offset = rng.nextInt(-maxOffset, maxOffset);
                mutatedNote += offset;

                // Scale snap
                if (scaleSnap > 0.5f)
                {
                    mutatedNote = ScaleTheory::quantizeToScale(mutatedNote, ctx.rootKey, ctx.scaleType);
                }
            }

            // Octave jump
            if (rng.nextBool(octaveJumpChance))
            {
                int oct = rng.nextBool(0.5f) ? 12 : -12;
                mutatedNote += oct;
            }

            mutatedNote = juce::jlimit(0, 127, mutatedNote);

            // Record mapping so noteOff matches
            int outKey = (ch << 8) | (mutatedNote & 0x7f);

            // Rhythm slip
            int slipSamples = 0;
            if (rng.nextBool(rhythmSlipChance) && rhythmSlipMs > 0.0f)
                slipSamples = static_cast<int>((rhythmSlipMs * 0.001f * currentSampleRate) * rng.nextFloat(0.1f, 1.0f));

            pitchMap[key] = { outKey, sampleClock + samplePos + slipSamples };
            if (samplePos + slipSamples < ctx.numSamples)
            {
                outputMidi.addEvent(juce::MidiMessage::noteOn(ch, mutatedNote, msg.getVelocity()), samplePos + slipSamples);
                triggerActivity();
            }
            else
            {
                waiting.push_back({ sampleClock + samplePos + slipSamples, outKey, msg.getVelocity() });
            }
        }
        else if (msg.isNoteOff())
        {
            auto it = pitchMap.find(key);
            if (it != pitchMap.end())
            {
                const auto changed = it->second;
                pitchMap.erase(it);
                // Not before the note has started
                const auto time = juce::jmax(sampleClock + samplePos, changed.start + 1);
                if (time < sampleClock + ctx.numSamples)
                    outputMidi.addEvent(juce::MidiMessage::noteOff(ch, changed.outKey & 0x7f, msg.getVelocity()), static_cast<int>(time - sampleClock));
                else
                    waiting.push_back({ time, changed.outKey, 0 });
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

    sampleClock += ctx.numSamples;
}

juce::String MutatorBlock::getStatusDescription() const
{
    return "Chance: " + juce::String(static_cast<int>(pitchMutateChance * 100.0f)) + "% | Range: +/-" + juce::String(static_cast<int>(pitchRange)) + "st";
}

} // namespace MidiFlux
