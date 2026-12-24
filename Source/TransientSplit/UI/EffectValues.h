#pragma once

#include "OmniTools.h"
#include "../DSP/EffectChain.h"

/** The effects' controls all run from 0 to 1. This tells what that means for each effect: decibels, hertz, milliseconds. The
    numbers follow setParameters of the effects in Source/DSP/Effects */
namespace omni
{
struct EffectValue
{
    double value = 0.0;
    Unit unit = Unit::percent;
    juce::String word;   // instead of a number
};

inline juce::String syncName(double v)
{
    static const char* const names[] = { "Free", "1/32", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4", "1/2T", "1/4D", "1/2", "1 bar", "2 bars", "4 bars" };
    return v <= 0.04 ? "Free" : names[juce::jlimit(1, 14, static_cast<int>(v * 14.0 + 0.5))];
}

/** sync: the effect's Tempo Sync control, which replaces the first one when it is on */
inline EffectValue effectValue(EffectType type, int index, double v, double sync = 0.0)
{
    using T = EffectType;
    const auto log = [v](double low, double ratio) { return low * std::pow(ratio, v); };
    const auto gain = [](double linear) { return 20.0 * std::log10(linear); };
    const auto db = [](double x) { return EffectValue { x, Unit::dB, {} }; };
    const auto hz = [](double x) { return EffectValue { x, Unit::Hz, {} }; };
    const auto ms = [](double x) { return EffectValue { x, Unit::ms, {} }; };
    const auto part = [](double x) { return EffectValue { x, Unit::percent, {} }; };
    const auto both = [](double x) { return EffectValue { x, Unit::signedPercent, {} }; };
    const auto times = [](double x) { return EffectValue { x, Unit::times, {} }; };
    const auto words = [](const char* w) { return EffectValue { 0.0, Unit::plain, w }; };

    const bool synced = type == T::GlitchStutter || type == T::GlitchTapeStop || type == T::GlitchReverse || type == T::GlitchGranular
        || (type >= T::ModulationChorus && type <= T::DelayTapeEcho);
    if (synced && index == 4)
        return { v, Unit::plain, syncName(v) };
    if (synced && index == 0 && sync > 0.04)
        return { v, Unit::plain, syncName(sync) };

    switch (type)
    {
        case T::CompressorVCA:
            switch (index) { case 0: return db(-40.0 + 40.0 * v); case 1: return { 1.0 + 19.0 * v, Unit::ratio, {} }; case 2: return ms(0.2 + 59.8 * v); case 3: return ms(20.0 + 580.0 * v); default: return db(12.0 * v); }
        case T::CompressorOpto:
            return index == 1 ? db(30.0 * v) : part(v);
        case T::CompressorFET:
            switch (index) { case 0: return db(30.0 * v); case 1: return { 4.0 + 16.0 * v, Unit::ratio, v > 0.9 ? "All in" : "" }; case 2: return ms(0.02 + (1.0 - v) * 0.78); case 3: return ms(50.0 + (1.0 - v) * 1050.0); default: return db(gain(0.5 + 1.5 * v)); }
        case T::Gate:
            switch (index) { case 0: return db(-60.0 + 60.0 * v); case 1: return ms(0.1 + 39.9 * v); case 2: return ms(10.0 + 590.0 * v); case 3: return db(-80.0 + 74.0 * v); default: return db(12.0 * v); }
        case T::EqualizerParametric:
            switch (index) { case 1: return hz(log(200.0, 30.0)); case 3: return { 0.3 + 5.7 * v, Unit::plain, {} }; default: return db(-18.0 + 36.0 * v); }
        case T::EqualizerGraphic: return db(-15.0 + 30.0 * v);
        case T::EqualizerTilt:
            switch (index) { case 0: return db(-15.0 + 30.0 * v); case 1: return hz(log(300.0, 10.0)); case 4: return db(-10.0 + 20.0 * v); default: return db(12.0 * v); }
        case T::FilterDualHPLP:
            switch (index) { case 0: return hz(log(40.0, 500.0)); case 2: return hz(log(15.0, 266.6)); case 4: return times(1.0 + 3.5 * v); default: return part(v); }
        case T::FilterBandpass:
            switch (index) { case 0: return hz(log(40.0, 350.0)); case 3: return times(1.0 + 3.5 * v); case 4: return both(-0.3 + 0.6 * v); default: return part(v); }
        case T::DistortionHardClip:
            switch (index) { case 0: return db(gain(1.0 + 39.0 * v)); case 1: return hz(log(800.0, 22.5)); case 2: return both(-0.5 + v); case 3: return db(gain(1.0 + 3.0 * v)); default: return db(gain(0.2 + 1.3 * v)); }
        case T::DistortionTube:
            switch (index) { case 0: return db(gain(1.0 + 24.0 * v)); case 3: return hz(log(800.0, 22.5)); case 4: return db(gain(0.2 + 1.3 * v)); default: return part(v); }
        case T::DistortionWavefolder:
            switch (index) { case 0: return db(gain(1.0 + 19.0 * v)); case 1: return { 1.0 + 5.0 * v, Unit::plain, {} }; case 3: return hz(log(600.0, 30.0)); default: return part(v); }
        case T::FuzzGermanium:
            switch (index) { case 0: return db(gain(2.0 + 78.0 * v)); case 2: return hz(log(600.0, 23.33)); case 3: return times(0.5 + 1.5 * v); case 4: return db(gain(0.2 + 1.3 * v)); default: return part(v); }
        case T::FuzzOctave:
            switch (index) { case 0: return db(gain(2.0 + 58.0 * v)); case 2: return hz(log(800.0, 20.0)); case 4: return db(gain(0.2 + 1.3 * v)); default: return part(v); }
        case T::Overdrive:
            switch (index) { case 0: return db(36.0 * v); case 1: return hz(1500.0 + 8500.0 * v); case 4: return db(gain(0.5 + v)); default: return part(v); }
        case T::Bitcrush:
            switch (index) { case 0: return { 2.0 + 14.0 * v, Unit::bits, {} }; case 1: return hz(800.0 + 47200.0 * v); case 2: return db(gain(1.0 + 4.0 * v)); case 3: return hz(log(500.0, 40.0)); default: return part(v); }
        case T::GlitchStutter:
        {
            static const char* const slices[] = { "1/32", "1/16", "1/8", "1/4", "1/2" };
            switch (index) { case 0: return words(slices[juce::jlimit(0, 4, static_cast<int>(v * 4.99))]); case 1: return part(0.1 + 0.9 * v); case 2: return words(juce::String(1 + static_cast<int>(15.0 * v)).toRawUTF8()); default: return part(std::min(v, 0.9)); }
        }
        case T::GlitchTapeStop:
            switch (index) { case 0: return { 0.5 * std::pow(8.0, v), Unit::plain, num(0.5 * std::pow(8.0, v), 2) + " bars" }; case 1: return { 0.1 + 1.9 * v, Unit::seconds, {} }; case 2: return part(v); default: return hz(400.0 + (1.0 - v) * 14000.0); }
        case T::GlitchReverse:
        {
            static const char* const slices[] = { "1/16", "1/8", "1/4", "1/2", "1 bar" };
            switch (index) { case 0: return words(slices[juce::jlimit(0, 4, static_cast<int>(v * 4.99))]); case 1: return part(0.05 + 0.25 * v); case 3: return part(std::min(v, 0.7)); default: return part(v); }
        }
        case T::GlitchGranular: return index == 0 ? ms(10.0 + 140.0 * v) : part(v);
        case T::PitchShifter:
            switch (index) { case 0: return { -24.0 + 48.0 * v, Unit::semitones, {} }; case 1: return { -100.0 + 200.0 * v, Unit::cents, {} }; case 2: return ms(15.0 + 105.0 * v); case 3: return part(std::min(v, 0.75)); default: return { (v - 0.5) * 100.0, Unit::cents, {} }; }
        case T::FrequencyShifter:
        {
            static const char* const modes[] = { "Up", "Down", "L up R down" };
            switch (index) { case 0: return hz(-2000.0 + 4000.0 * v); case 1: return hz(-50.0 + 100.0 * v); case 2: return words(modes[juce::jlimit(0, 2, static_cast<int>(v * 2.99))]); case 3: return part(std::min(v, 0.75)); default: return hz(log(600.0, 26.66)); }
        }
        case T::ModulationChorus:
            switch (index) { case 0: return hz(0.1 + 7.9 * v); case 2: return { 180.0 * v, Unit::degrees, {} }; case 3: return ms(5.0 + 25.0 * v); default: return part(v); }
        case T::ModulationFlanger:
            switch (index) { case 0: return hz(0.05 + 4.95 * v); case 2: return ms(0.2 + 5.8 * v); case 3: return both(-0.9 + 1.8 * v); default: return part(v); }
        case T::ModulationPhaser:
            switch (index) { case 0: return hz(0.05 + 7.95 * v); case 2: return hz(log(200.0, 20.0)); case 3: return part(std::min(v, 0.88)); default: return part(v); }
        case T::ModulationTremolo:
            switch (index) { case 0: return hz(log(0.2, 100.0)); case 3: return { 180.0 * v, Unit::degrees, {} }; default: return part(v); }
        case T::DelayStereo:
        case T::DelayPingPong:
            switch (index) { case 0: return ms(10.0 + 1190.0 * v); case 1: return part(std::min(v, 0.95)); case 2: return type == T::DelayStereo ? both((v - 0.5) * 0.5) : part(v); default: return hz(log(800.0, 22.5)); }
        case T::DelayTapeEcho:
            switch (index) { case 0: return ms(20.0 + 980.0 * v); case 1: return part(0.95 * v); default: return part(v); }
        case T::ReverbRoom:   return part(index == 4 ? 1.5 * v : v);
        case T::ReverbHall:
            switch (index) { case 2: return hz(log(350.0, 40.0)); case 3: return ms(350.0 * v); case 4: return part(1.5 * v); default: return part(v); }
        case T::ReverbPlate:
            switch (index) { case 2: return hz(log(2500.0, 7.2)); case 3: return hz(60.0 + 440.0 * v); case 4: return part(1.5 * v); default: return part(v); }
        case T::ReverbSpring:
            switch (index) { case 3: return hz(log(600.0, 20.0)); case 4: return part(1.5 * v); default: return part(v); }
        case T::ReverbShimmer:
            switch (index) { case 1: return { -24.0 + 48.0 * v, Unit::semitones, {} }; case 3: return hz(log(500.0, 32.0)); default: return part(v); }
        case T::Bypass:
        case T::TapeSat: break;
    }
    return part(v);
}

/** Beats of a Tempo Sync setting, or 0 when it is off */
inline double syncBeats(double v)
{
    static constexpr double beats[] = { 0.0, 0.125, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0, 0.75, 1.0, 4.0 / 3.0, 1.5, 2.0, 4.0, 8.0, 16.0 };
    return v <= 0.04 ? 0.0 : beats[juce::jlimit(1, 14, static_cast<int>(v * 14.0 + 0.5))];
}

inline bool hasTempoSync(EffectType type) { return EffectSlot::getParamInfoForType(type, 4).name == "Tempo Sync"; }

inline juce::String effectText(EffectType type, int index, double v, double sync = 0.0)
{
    const auto shown = effectValue(type, index, v, sync);
    return shown.word.isNotEmpty() ? shown.word : text(shown.value, shown.unit);
}

/** The setting, 0 to 1, that gives this value. All the ranges run one way, so halving finds it */
inline double effectSetting(EffectType type, int index, double target)
{
    double low = 0.0, high = 1.0;
    const bool rising = effectValue(type, index, 1.0).value > effectValue(type, index, 0.0).value;
    for (int i = 0; i < 40; ++i)
    {
        const double middle = 0.5 * (low + high);
        ((effectValue(type, index, middle).value < target) == rising ? low : high) = middle;
    }
    return 0.5 * (low + high);
}

/** Typed text back to a setting. Words are looked up */
inline double effectFromText(EffectType type, int index, const juce::String& typed)
{
    const auto wanted = typed.trim();
    if (effectValue(type, index, 0.5).word.isNotEmpty())
    {
        for (int i = 0; i <= 200; ++i)
            if (effectText(type, index, i / 200.0).equalsIgnoreCase(wanted))
                return i / 200.0;
        for (int i = 0; i <= 200; ++i)
            if (effectText(type, index, i / 200.0).startsWithIgnoreCase(wanted))
                return i / 200.0;
        return 0.0;
    }
    return effectSetting(type, index, fromText(wanted, effectValue(type, index, 0.5).unit));
}
} // namespace omni
