#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

/** What a key can do on its own on an MPE controller */
struct NoteExpression
{
    float bendSemitones = 0.0f;
    float pressure = 0.0f; // 0 to 1
    float slide = 0.0f;    // 0 to 1
};

/** Keeps the bend, pressure and slide of each MIDI channel.
    With MPE on, channel 1 is the master and channels 2-16 carry one note each. With MPE off all channels are one. */
class MpeInput
{
public:
    void reset() noexcept { channels.fill({}); }

    void configure(bool shouldUseMpe, float noteBendRange, float masterBendRange) noexcept
    {
        if (enabled != shouldUseMpe)
        {
            enabled = shouldUseMpe;
            reset();
        }
        noteRange = noteBendRange;
        masterRange = masterBendRange;
    }

    bool isEnabled() const noexcept { return enabled; }

    /** The channel a note belongs to: 0 for every note while MPE is off */
    int noteChannel(const juce::MidiMessage& m) const noexcept { return enabled ? m.getChannel() : 0; }

    /** True if the message was a bend, pressure or slide that belongs to single notes, and has been stored */
    bool handle(const juce::MidiMessage& m) noexcept
    {
        if (!enabled || m.getChannel() < 2)
            return false;
        auto& c = channels[static_cast<size_t>(m.getChannel())];
        if (m.isPitchWheel())
            c.bendSemitones = noteRange * static_cast<float>(m.getPitchWheelValue() - 8192) / (m.getPitchWheelValue() >= 8192 ? 8191.0f : 8192.0f);
        else if (m.isChannelPressure())
            c.pressure = static_cast<float>(m.getChannelPressureValue()) / 127.0f;
        else if (m.isController() && m.getControllerNumber() == 74)
            c.slide = static_cast<float>(m.getControllerValue()) / 127.0f;
        else
            return false;
        return true;
    }

    const NoteExpression& get(int channel) const noexcept { return channels[static_cast<size_t>(juce::jlimit(0, 16, channel))]; }
    float getMasterBendRange() const noexcept { return masterRange; }

private:
    std::array<NoteExpression, 17> channels {};
    bool enabled = false;
    float noteRange = 48.0f, masterRange = 2.0f;
};
