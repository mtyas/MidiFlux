#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include "ModRandom.h"

/** Turns held keys into a pattern of notes. Sample-accurate: ask for the distance to the next event,
    render that far, then collect the notes that end and start there. */
class Arpeggiator
{
public:
    static constexpr int maxNotes = 32;
    struct Note { int number = 0; float velocity = 0.0f; int channel = 0; };
    struct Notes
    {
        std::array<Note, (size_t) maxNotes> items;
        int count = 0;
        const Note* begin() const noexcept { return items.data(); }
        const Note* end() const noexcept { return items.data() + count; }
    };
    enum Mode { Up = 0, Down, UpDown, AsPlayed, Random, Chord };

    void configure(Mode newMode, int newOctaves, float newGate) noexcept
    {
        mode = newMode;
        octaves = std::clamp(newOctaves, 1, 4);
        gate = std::clamp(newGate, 0.05f, 1.0f);
    }

    void setHold(bool shouldHold) noexcept
    {
        if (std::exchange(hold, shouldHold) && !hold)
            dropReleased();
    }

    void setPedal(bool down) noexcept
    {
        if (std::exchange(pedal, down) && !pedal)
            dropReleased();
    }

    /** Call at the start of each block. While the host plays, steps sit on its grid. */
    void setClock(double samplesPerStep, bool hostPlaying, double stepsSinceStart) noexcept
    {
        stepLength = std::max(16.0, samplesPerStep);
        onGrid = hostPlaying;
        if (hostPlaying)
        {
            const double nearest = std::round(stepsSinceStart);
            const double ahead = std::abs(stepsSinceStart - nearest) * stepLength < 1.0 ? 0.0 : std::ceil(stepsSinceStart) - stepsSinceStart;
            untilStep = ahead * stepLength;
            // A step that was just played must not be played again because of rounding
            if (untilStep < 1.0 && sinceStep < 0.5 * stepLength)
                untilStep += stepLength;
        }
        else
        {
            untilStep = std::min(untilStep, stepLength);
        }
    }

    void noteOn(int number, float velocity, int channel) noexcept
    {
        if (keysDown() == 0 && (hold || pedal))
            count = 0; // a new chord replaces the held one
        remove(number, channel);
        if (count == maxNotes)
            return;
        if (count == 0)
        {
            position = 0;
            goingUp = true;
            // Nothing was playing: do not make the first key wait, unless the next step on the host's grid is close
            if (sinceStep >= stepLength && (!onGrid || untilStep > 0.4 * stepLength))
                startNow = true;
        }
        held[(size_t) count++] = { { number, velocity, channel }, true };
    }

    void noteOff(int number, int channel) noexcept
    {
        for (int i = 0; i < count; ++i)
            if (held[(size_t) i].note.number == number && held[(size_t) i].note.channel == channel)
                held[(size_t) i].down = false;
        if (!hold && !pedal)
            dropReleased();
    }

    /** Forgets all keys. Sounding notes still end through advance() and takeEnding() */
    void clear() noexcept { count = 0; startNow = false; }

    int samplesUntilEvent() const noexcept
    {
        double next = 1.0e9;
        if (playing.count > 0) next = untilEnd;
        if (count > 0) next = std::min(next, startNow ? 0.0 : untilStep);
        return (int) std::ceil(std::clamp(next, 0.0, 1.0e9));
    }

    void advance(int samples) noexcept
    {
        untilEnd -= samples;
        untilStep -= samples;
        sinceStep = std::min(sinceStep + samples, 1.0e12);
        if (count == 0)
            while (untilStep <= 0.0)
                untilStep += stepLength;
    }

    /** The notes that have to stop now */
    Notes takeEnding() noexcept
    {
        Notes ending;
        if (playing.count > 0 && (untilEnd <= 0.0 || (count > 0 && isStepDue())))
            std::swap(ending, playing);
        return ending;
    }

    /** The notes that start now */
    Notes takeStarting() noexcept
    {
        Notes starting;
        if (count == 0 || !isStepDue())
            return starting;
        startNow = false;
        while (untilStep <= 0.0)
            untilStep += stepLength;
        sinceStep = 0.0;
        untilEnd = std::max(1.0, stepLength * gate);

        if (mode == Chord)
        {
            for (int i = 0; i < count; ++i)
                starting.items[(size_t) i] = held[(size_t) i].note;
            starting.count = count;
            for (auto& note : starting.items)
                note.number = std::min(127, note.number + 12 * (position % octaves));
            position = (position + 1) % octaves;
        }
        else
        {
            const int length = count * octaves;
            position = std::clamp(position, 0, length - 1);
            int step = position;
            if (mode == Down)
                step = length - 1 - position;
            else if (mode == Random)
                step = std::min(length - 1, (int) ((random.nextBipolar() * 0.5f + 0.5f) * (float) length));
            starting.items[0] = noteAt(step);
            starting.count = 1;
            if (mode == UpDown && length > 1)
            {
                if (position == length - 1) goingUp = false;
                if (position == 0) goingUp = true;
                position += goingUp ? 1 : -1;
            }
            else
            {
                position = (position + 1) % length;
            }
        }
        playing = starting;
        return starting;
    }

private:
    struct Held { Note note; bool down = false; };

    bool isStepDue() const noexcept { return startNow || untilStep <= 0.0; }

    int keysDown() const noexcept
    {
        int n = 0;
        for (int i = 0; i < count; ++i) n += held[(size_t) i].down ? 1 : 0;
        return n;
    }

    template <typename Predicate>
    void removeIf(Predicate&& shouldGo) noexcept
    {
        const auto last = std::remove_if(held.begin(), held.begin() + count, shouldGo);
        count = (int) (last - held.begin());
    }
    void dropReleased() noexcept { removeIf([](const Held& h) { return !h.down; }); }
    void remove(int number, int channel) noexcept
    {
        removeIf([=](const Held& h) { return h.note.number == number && h.note.channel == channel; });
    }

    Note noteAt(int step) const noexcept
    {
        int index = step % count;
        if (mode != AsPlayed)
        {
            // The index-th lowest key
            for (int i = 0; i < count; ++i)
            {
                int lower = 0;
                for (int k = 0; k < count; ++k)
                    if (held[(size_t) k].note.number < held[(size_t) i].note.number || (held[(size_t) k].note.number == held[(size_t) i].note.number && k < i))
                        ++lower;
                if (lower == index) { index = i; break; }
            }
        }
        auto note = held[(size_t) index].note;
        note.number = std::min(127, note.number + 12 * (step / count));
        return note;
    }

    Mode mode = Up;
    int octaves = 1;
    float gate = 0.5f;
    bool hold = false, pedal = false, startNow = false, onGrid = false, goingUp = true;
    std::array<Held, (size_t) maxNotes> held;
    int count = 0, position = 0;
    Notes playing;
    double stepLength = 6000.0, untilStep = 0.0, untilEnd = 0.0, sinceStep = 1.0e12;
    ModRandom random;
};
