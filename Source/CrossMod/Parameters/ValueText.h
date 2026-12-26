#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <functional>

/** How values are written, in the window and in the host, and how typed ones are read */
namespace ValueText
{
/** Reads "C#2", "Db2" or a plain note number. `middleCOctave` is the octave that middle C is written with. */
inline int noteFromText(const juce::String& text, int middleCOctave = 3) {
    const auto t = text.trim().toLowerCase();
    if (t.isEmpty()) return 60;
    if (t.contains("(")) return t.fromFirstOccurrenceOf("(", false, false).getIntValue();
    const int letter = juce::String("c d ef g a b").indexOfChar(t[0]);
    if (letter < 0 || t[0] == ' ') return juce::jlimit(0, 127, t.getIntValue());
    int note = letter;
    auto rest = t.substring(1);
    if (rest.startsWithChar('#')) { ++note; rest = rest.substring(1); }
    else if (rest.startsWithChar('b')) { --note; rest = rest.substring(1); }
    return juce::jlimit(0, 127, note + 12 * (rest.getIntValue() + 5 - middleCOctave));
}

/** The number in a text such as "1.20 kHz", "L35" or "-inf". `ms`: seconds are turned into milliseconds. */
inline double numberIn(const juce::String& text, bool ms) {
    const auto t = text.trim().toLowerCase();
    if (t.contains("inf") || t == "off") return -1.0e9;
    if (t.startsWith("c") && !t.containsAnyOf("0123456789")) return 0.0;
    double v = t.retainCharacters("0123456789.-+").upToFirstOccurrenceOf("..", false, false).getDoubleValue();
    if (t.contains("k")) v *= 1000.0;
    if (ms && t.contains("s") && !t.contains("ms")) v *= 1000.0;
    if (t.startsWith("l") || t.startsWith("dark")) v = -v;
    return v;
}

/** Reads back what `toText` writes, so that typing "50%", "1.2 kHz" or "L20" does what it says. */
inline std::function<float(const juce::String&)> readBack(std::function<juce::String(float, int)> toText, juce::NormalisableRange<float> range) {
    return [toText = std::move(toText), range](const juce::String& text) {
        const bool ms = toText(range.start, 32).contains("ms");
        const double wanted = numberIn(text, ms);
        const auto shown = [&](double at) { return numberIn(toText(range.convertFrom0to1(static_cast<float>(at)), 32), ms); };
        // Rounding makes the text a staircase: find where the step that says this begins and ends
        const auto edge = [&](bool upper) {
            double lo = 0.0, hi = 1.0;
            for (int i = 0; i < 26; ++i) {
                const double mid = 0.5 * (lo + hi), v = shown(mid);
                if (upper ? v <= wanted + 1.0e-6 : v < wanted - 1.0e-6) lo = mid; else hi = mid;
            }
            return 0.5 * (lo + hi);
        };
        if (wanted <= shown(0.0)) return range.start;
        if (wanted >= shown(1.0)) return range.end;
        return range.snapToLegalValue(range.convertFrom0to1(static_cast<float>(0.5 * (edge(false) + edge(true)))));
    };
}

enum class Unit { Pan, Time, Semitones, Percent, SignedPercent, Tracking, Level, Plain, Hertz, Times, Metres, Seconds, Milliseconds, Decibels, Cents, CentsPlain };

inline juce::String write(Unit unit, float v) {
    // Text rounded to `places`, never "-0.0"
    const auto number = [](float x, int places) {
        const auto text = places == 0 ? juce::String(juce::roundToInt(x)) : juce::String(x, places);
        return text.containsAnyOf("123456789") ? text : text.trimCharactersAtStart("-");
    };
    const auto sign = [&](float x, int places) { return (x > 0.0f && number(x, places).getFloatValue() != 0.0f ? "+" : "") + number(x, places); };
    switch (unit) {
        case Unit::Pan: {
            const int side = juce::roundToInt(v * 100.0f);
            return side == 0 ? juce::String("Centre") : (side < 0 ? "L" : "R") + juce::String(std::abs(side));
        }
        case Unit::Time:          return v < 0.9995f ? number(v * 1000.0f, v < 0.00995f ? 1 : 0) + " ms" : number(v, 2) + " s";
        case Unit::Semitones:     return sign(v, 0) + " st";
        case Unit::Percent:       return number(v * 100.0f, 0) + "%";
        case Unit::SignedPercent: return sign(v * 100.0f, 0) + "%";
        case Unit::Tracking:      return number(v * 200.0f, 0) + "%"; // the middle follows the keys exactly
        case Unit::Level:         return number(v, 1);
        case Unit::Plain:         return number(v, 2);
        case Unit::Hertz:         return v >= 999.5f ? number(v / 1000.0f, v >= 9995.0f ? 1 : 2) + " kHz" : number(v, v >= 99.95f ? 0 : (v >= 19.995f ? 1 : 2)) + " Hz";
        case Unit::Times:         return number(v, 2) + "x";
        case Unit::Metres:        return number(v, 2) + " m";
        case Unit::Seconds:       return number(v, v < 9.995f ? 2 : 1) + " s";
        case Unit::Milliseconds:  return number(v, 0) + " ms";
        case Unit::Decibels:      return sign(v, 1) + " dB";
        case Unit::Cents:         return sign(v, 0) + " ct";
        case Unit::CentsPlain:    return number(v, 0) + " ct";
    }
    return {};
}

inline juce::AudioParameterFloatAttributes attributes(Unit unit, const juce::NormalisableRange<float>& range) {
    std::function<juce::String(float, int)> text = [unit](float v, int) { return write(unit, v); };
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction(text).withValueFromStringFunction(readBack(text, range));
}
} // namespace ValueText
