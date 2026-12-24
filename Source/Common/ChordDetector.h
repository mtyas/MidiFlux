#pragma once

#include "ScaleTheory.h"

namespace MidiFlux
{

/** Names a chord from its notes, and finds a scale that goes with it */
struct DetectedChord
{
    uint16_t notes = 0;   // bit 0 = C, bit 1 = C#...
    int root = -1;        // 0 = C; -1 when there is no chord
    int quality = -1;     // index into getQualities()

    struct Quality { const char* name; uint16_t mask; };

    static const std::array<Quality, 17>& getQualities()
    {
        using T = ScaleTheory;
        static const std::array<Quality, 17> qualities = {{
            { "",      T::makeMask({ 0, 4, 7 }) },      { "m",    T::makeMask({ 0, 3, 7 }) },
            { "7",     T::makeMask({ 0, 4, 7, 10 }) },  { "maj7", T::makeMask({ 0, 4, 7, 11 }) },
            { "m7",    T::makeMask({ 0, 3, 7, 10 }) },  { "dim",  T::makeMask({ 0, 3, 6 }) },
            { "m7b5",  T::makeMask({ 0, 3, 6, 10 }) },  { "dim7", T::makeMask({ 0, 3, 6, 9 }) },
            { "sus4",  T::makeMask({ 0, 5, 7 }) },      { "sus2", T::makeMask({ 0, 2, 7 }) },
            { "aug",   T::makeMask({ 0, 4, 8 }) },      { "6",    T::makeMask({ 0, 4, 7, 9 }) },
            { "m6",    T::makeMask({ 0, 3, 7, 9 }) },   { "9",    T::makeMask({ 0, 2, 4, 7, 10 }) },
            { "maj9",  T::makeMask({ 0, 2, 4, 7, 11 }) }, { "m9", T::makeMask({ 0, 2, 3, 7, 10 }) },
            { "5",     T::makeMask({ 0, 7 }) }
        }};
        return qualities;
    }

    static uint16_t rotate(uint16_t mask, int root) noexcept
    {
        return static_cast<uint16_t>(((mask << root) | (mask >> (12 - root))) & 0xfff);
    }

    static int countNotes(uint16_t mask) noexcept
    {
        int n = 0;
        for (; mask != 0; mask &= static_cast<uint16_t>(mask - 1)) ++n;
        return n;
    }

    /** bass is the pitch class of the lowest note */
    static DetectedChord find(uint16_t notes, int bass) noexcept
    {
        DetectedChord result;
        result.notes = notes;
        if (notes == 0)
            return result;

        // Best is an exact match on the bass, then an exact match elsewhere, then the largest chord inside
        int best = 0;
        const auto& qualities = getQualities();
        for (int root = 0; root < 12; ++root)
            for (int q = 0; q < static_cast<int>(qualities.size()); ++q)
            {
                const uint16_t mask = rotate(qualities[static_cast<size_t>(q)].mask, root);
                if ((mask & notes) != mask)
                    continue;
                const int score = countNotes(mask) * 10 + (mask == notes ? 100 : 0) + (root == bass ? 5 : 0);
                if (score > best)
                {
                    best = score;
                    result.root = root;
                    result.quality = q;
                }
            }
        return result;
    }

    juce::String getName() const
    {
        return root < 0 ? juce::String() : juce::String(ScaleTheory::getNoteName(root)) + getQualities()[static_cast<size_t>(quality)].name;
    }

    /** The notes of a scale around the chord: the given one if the chord belongs to it, otherwise one on the chord's root */
    uint16_t getScale(int key, int scaleType) const noexcept
    {
        const auto maskOf = [](int root, int type) { return rotate(ScaleTheory::getScaleDef(type).mask, ((root % 12) + 12) % 12); };
        const uint16_t current = maskOf(key, scaleType);
        if (scaleType != Scale_Chromatic && (current & notes) == notes)
            return current;
        for (const int type : { (int) Scale_Major, (int) Scale_Mixolydian, (int) Scale_Dorian, (int) Scale_NaturalMinor, (int) Scale_HarmonicMinor,
                                (int) Scale_MelodicMinor, (int) Scale_Locrian, (int) Scale_Diminished, (int) Scale_WholeTone })
        {
            const uint16_t mask = maskOf(juce::jmax(0, root), type);
            if ((mask & notes) == notes)
                return mask;
        }
        return notes;
    }
};

} // namespace MidiFlux
