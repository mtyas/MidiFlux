#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../DSP/TransientSplitEngine.h"
#include "../Parameters/ParameterIDs.h"
#include "TransientLookAndFeel.h"
#include <functional>

/** Small things that every part of the editor shares: numbers as text, parameters and modulation routes */
namespace omni
{
using State = juce::AudioProcessorValueTreeState;

// Numbers --------------------------------------------------------------------------------------------

enum class Unit { plain, ms, seconds, dB, Hz, percent, signedPercent, times, pan, semitones, cents, degrees, ratio, bits };

/** Never shows "-0.0" */
inline juce::String num(double value, int decimals)
{
    auto text = decimals <= 0 ? juce::String(juce::roundToInt(value)) : juce::String(value, decimals);
    if (text.startsWithChar('-') && !text.containsAnyOf("123456789"))
        text = text.substring(1);
    return text;
}

inline juce::String plus(double value, int decimals)
{
    const auto text = num(value, decimals);
    return text.containsAnyOf("123456789") && value > 0.0 ? "+" + text : text;
}

inline juce::String text(double v, Unit unit)
{
    switch (unit)
    {
        case Unit::ms:            return v >= 1000.0 ? num(v * 0.001, 2) + " s" : num(v, v < 1.0 ? 2 : v < 100.0 ? 1 : 0) + " ms";
        case Unit::seconds:       return num(v, 2) + " s";
        case Unit::dB:            return plus(v, 1) + " dB";
        case Unit::Hz:            return std::abs(v) >= 1000.0 ? num(v * 0.001, std::abs(v) >= 10000.0 ? 1 : 2) + " kHz"
                                                               : num(v, std::abs(v) < 20.0 ? 2 : 0) + " Hz";
        case Unit::percent:       return num(v * 100.0, 0) + "%";
        case Unit::signedPercent: return plus(v * 100.0, 0) + "%";
        case Unit::times:         return num(v, 2) + "x";
        case Unit::semitones:     return plus(v, 1) + " st";
        case Unit::cents:         return plus(v, 0) + " ct";
        case Unit::degrees:       return num(v, 0) + juce::String::fromUTF8("\xc2\xb0");
        case Unit::ratio:         return num(v, 1) + ":1";
        case Unit::bits:          return num(v, 1) + " bit";
        case Unit::pan:
        {
            const int amount = juce::roundToInt(v * 100.0);
            return amount == 0 ? juce::String("Centre") : (amount < 0 ? "L " : "R ") + juce::String(std::abs(amount));
        }
        case Unit::plain: break;
    }
    return num(v, 2);
}

/** Reads what people type: "2k", "1.5 kHz", "-6", "50 %", "L 30", "0.2 s" */
inline double fromText(const juce::String& typed, Unit unit)
{
    const auto t = typed.trim().toLowerCase();
    double v = t.retainCharacters("0123456789.-").getDoubleValue();
    switch (unit)
    {
        case Unit::Hz:            return t.contains("k") ? v * 1000.0 : v;
        case Unit::ms:            return t.endsWith("s") && !t.endsWith("ms") ? v * 1000.0 : v;
        case Unit::seconds:       return t.endsWith("ms") ? v * 0.001 : v;
        case Unit::percent:
        case Unit::signedPercent: return v * 0.01;
        case Unit::ratio:         return t.upToFirstOccurrenceOf(":", false, false).getDoubleValue();
        case Unit::pan:           return t.startsWith("c") ? 0.0 : t.startsWith("l") ? -std::abs(v) * 0.01 : v * 0.01;
        default:                  return v;
    }
}

inline float toDb(float level) { return level > 1.0e-5f ? 20.0f * std::log10(level) : -100.0f; }

// Parameters -----------------------------------------------------------------------------------------

inline float get(State& state, const juce::String& id)
{
    auto* value = state.getRawParameterValue(id);
    return value != nullptr ? value->load() : 0.0f;
}

inline juce::RangedAudioParameter* param(State& state, const juce::String& id) { return state.getParameter(id); }

inline void set(juce::RangedAudioParameter* p, double value)
{
    if (p != nullptr)
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(value)));
}

inline void setOnce(juce::RangedAudioParameter* p, double value)
{
    if (p == nullptr)
        return;
    p->beginChangeGesture();
    set(p, value);
    p->endChangeGesture();
}

// Modulation -----------------------------------------------------------------------------------------

inline juce::Colour sourceColour(int source)
{
    if (source >= 1 && source <= 3)   return juce::Colour(0xff51c9e1); // LFOs
    if (source >= 4 && source <= 6)   return juce::Colour(0xffe1b25c); // followers
    if (source >= 7 && source <= 8)   return juce::Colour(0xffa77ae1); // Turing machines
    if (source >= 9 && source <= 12)  return juce::Colour(0xff68d590); // macros
    if (source >= 13 && source <= 16) return juce::Colour(0xffdd77ac); // pads
    return juce::Colour(0xff7bbfe0);                                   // levels of the splits
}

inline juce::String sourceName(int source)
{
    static const char* const names[] = { "None", "LFO 1", "LFO 2", "LFO 3", "Follower 1", "Follower 2", "Follower 3", "Turing 1", "Turing 2",
                                         "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Pad 1 X", "Pad 1 Y", "Pad 2 X", "Pad 2 Y",
                                         "Attack level", "Body level", "Filter 1 level", "Filter 2 level", "Filter 3 level" };
    return names[juce::jlimit(0, 21, source)];
}

/** The parts a slot can take its sound from, in the order of its menu: 1 is the whole input */
inline juce::Colour splitColour(int split)
{
    static constexpr juce::uint32 colours[] = { 0xffe2e8f0, 0xff51c9e1, 0xffe1a751, 0xff51c9e1, 0xffe1a751, 0xffa77ae1, 0xff71a2df, 0xff7c85de,
                                                0xff5fd1a7, 0xffae7de0, 0xffdfbb5d, 0xff71a2df, 0xffa77ae1, 0xff94a3b8, 0xff5fd1a7, 0xffdd77ac };
    return juce::Colour(colours[juce::jlimit(1, 16, split) - 1]);
}

inline juce::String splitName(int split)
{
    static const char* const names[] = { "Whole input", "Attack", "Body", "Filter 1", "Filter 2", "Filter 3", "Left", "Right", "Mid", "Side",
                                         "Dyn High", "Dyn Low", "Harmonic", "Noise", "In-Phase", "Spatial" };
    return names[juce::jlimit(1, 16, split) - 1];
}

inline bool isBipolar(int source) { return (source >= 1 && source <= 3) || source == 7 || source == 8 || (source >= 13 && source <= 16); }

/** Where a control really ends up with this much modulation. The splitter and the filters get theirs in two steps, one in
    the processor and one in the engine; this follows both */
inline double modulated(ModDest dest, double base, double offset)
{
    const auto clamp = [](double v, double low, double high) { return std::clamp(v, low, high); };
    const int d = static_cast<int>(dest);
    if (d >= static_cast<int>(ModDest::Filt1Freq) && d <= static_cast<int>(ModDest::Filt3Drive))
        switch ((d - static_cast<int>(ModDest::Filt1Freq)) % 4)
        {
            case 0:  return clamp(clamp(base * std::pow(2.0, offset * 2.0), 20.0, 20000.0) * std::pow(2.0, offset * 3.0), 20.0, 20000.0);
            case 1:  return clamp(clamp(base + offset * 5.0, 0.1, 18.0) + offset * 5.0, 0.1, 10.0);
            case 2:  return clamp(clamp(base + offset * 12.0, -24.0, 24.0) + offset * 18.0, -18.0, 18.0);
            default: return clamp(clamp(base + offset * 2.0, 1.0, 10.0) + offset * 2.0, 1.0, 4.0);
        }
    switch (dest)
    {
        case ModDest::SplitAttack:      return clamp(clamp(base + offset * 50.0, 1.0, 100.0) + offset * 50.0, 1.0, 100.0);
        case ModDest::SplitRelease:     return clamp(clamp(base + offset * 200.0, 10.0, 500.0) + offset * 200.0, 10.0, 500.0);
        case ModDest::SplitSensitivity: return clamp(clamp(base + offset, 0.0, 1.0) + offset, 0.0, 1.0);
        case ModDest::SplitThreshold:   return clamp(clamp(base + offset * 30.0, -60.0, 0.0) + offset * 20.0, -60.0, 0.0);
        case ModDest::LFO1_Rate:
        case ModDest::LFO2_Rate:
        case ModDest::LFO3_Rate:        return clamp(base + offset, 0.01, 50.0);
        case ModDest::XY1_Speed:
        case ModDest::XY2_Speed:        return clamp(base * std::pow(2.0, offset * 2.0), 0.1, 8.0);
        case ModDest::Master_Balance:   return clamp(base + offset, -1.0, 1.0);
        case ModDest::Master_Gain:      return clamp(base + offset * 12.0, -24.0, 24.0);
        default:                        return clamp(base + offset, 0.0, 1.0); // effects, chances, dry/wet
    }
}

/** The rows of the modulation matrix, by what they are for */
struct Routes
{
    static int source(State& s, int row) { return juce::roundToInt(get(s, IDs::getModSlotSource(row).getParamID())); }
    static int dest(State& s, int row)   { return juce::roundToInt(get(s, IDs::getModSlotDest(row).getParamID())); }
    static float depth(State& s, int row) { return get(s, IDs::getModSlotDepth(row).getParamID()); }
    static bool isUsed(State& s, int row) { return source(s, row) != 0 && dest(s, row) != 0; }

    static std::vector<int> to(State& s, ModDest d)
    {
        std::vector<int> rows;
        for (int i = 0; d != ModDest::None && i < ModMatrix::NumRoutingSlots; ++i)
            if (source(s, i) != 0 && dest(s, i) == static_cast<int>(d))
                rows.push_back(i);
        return rows;
    }

    static int count(State& s, int from)
    {
        int n = 0;
        for (int i = 0; i < ModMatrix::NumRoutingSlots; ++i)
            n += source(s, i) == from && dest(s, i) != 0 ? 1 : 0;
        return n;
    }

    static int firstFree(State& s)
    {
        for (int i = 0; i < ModMatrix::NumRoutingSlots; ++i)
            if (source(s, i) == 0 && dest(s, i) == 0)
                return i;
        for (int i = 0; i < ModMatrix::NumRoutingSlots; ++i)
            if (!isUsed(s, i))
                return i;
        return -1;
    }

    static void setDepth(State& s, int row, float value) { setOnce(param(s, IDs::getModSlotDepth(row).getParamID()), value); }

    /** The row that now connects the two, or -1 if all rows are taken */
    static int connect(State& s, int from, ModDest d, float amount = 0.25f)
    {
        for (const int row : to(s, d))
            if (source(s, row) == from)
                return row;
        const int row = firstFree(s);
        if (row < 0)
            return -1;
        setDepth(s, row, amount);
        setOnce(param(s, IDs::getModSlotDest(row).getParamID()), static_cast<int>(d));
        setOnce(param(s, IDs::getModSlotSource(row).getParamID()), from);
        return row;
    }

    static void clear(State& s, int row)
    {
        setOnce(param(s, IDs::getModSlotSource(row).getParamID()), 0);
        setOnce(param(s, IDs::getModSlotDest(row).getParamID()), 0);
        setDepth(s, row, 0.0f);
    }
};

// One clock for everything that moves -----------------------------------------------------------------

class Ticker : private juce::Timer
{
public:
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void tick() = 0;
    };

    void add(Listener* l)    { listeners.add(l); startTimerHz(30); }
    void remove(Listener* l) { listeners.remove(l); if (listeners.isEmpty()) stopTimer(); }

private:
    void timerCallback() override { listeners.call([](Listener& l) { l.tick(); }); }
    juce::ListenerList<Listener> listeners;
};

/** Anything that moves with the clock */
class Moving : private Ticker::Listener
{
public:
    Moving() { ticker->add(this); }
    ~Moving() override { ticker->remove(this); }
    Moving(const Moving&) = delete;
    Moving& operator=(const Moving&) = delete;

protected:
    void tick() override = 0;

private:
    juce::SharedResourcePointer<Ticker> ticker;
};

// Drawing --------------------------------------------------------------------------------------------

inline juce::Font bold(float height)  { return juce::Font(juce::FontOptions(height, juce::Font::bold)); }
inline juce::Font plain(float height) { return juce::Font(juce::FontOptions(height)); }

inline void card(juce::Graphics& g, juce::Rectangle<int> area, juce::Colour edge = TransientLookAndFeel::borderCol)
{
    const auto r = area.toFloat().reduced(0.5f);
    g.setColour(TransientLookAndFeel::bgCard);
    g.fillRoundedRectangle(r, 7.0f);
    g.setColour(edge);
    g.drawRoundedRectangle(r, 7.0f, 1.0f);
}

inline void heading(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, juce::Colour colour = TransientLookAndFeel::textBright)
{
    g.setColour(colour);
    g.setFont(bold(12.0f));
    g.drawText(title, area, juce::Justification::centredLeft);
}

/** Level meter from -60 to 0 dB, across or upwards */
inline void meter(juce::Graphics& g, juce::Rectangle<float> r, float level, juce::Colour colour)
{
    g.setColour(juce::Colour(0xff080a0e));
    g.fillRoundedRectangle(r, 2.0f);
    const float amount = juce::jlimit(0.0f, 1.0f, (toDb(level) + 60.0f) / 60.0f);
    if (amount <= 0.0f)
        return;
    const bool across = r.getWidth() > r.getHeight();
    const auto lit = across ? r.withWidth(r.getWidth() * amount) : r.withTop(r.getBottom() - r.getHeight() * amount);
    g.setColour(level >= 1.0f ? juce::Colour(0xffe16b6b) : colour);
    g.fillRoundedRectangle(lit, 2.0f);
}

/** A menu that shows and sets one choice of the plugin */
class ChoiceBox : public juce::ComboBox
{
public:
    ~ChoiceBox() override { attachment.reset(); }

    void attach(State& s, const juce::String& id, const juce::String& help = {})
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(id)); choice != nullptr && getNumItems() == 0)
            addItemList(choice->choices, 1);
        setTooltip(help);
        setTitle(help);
        attachment = std::make_unique<State::ComboBoxAttachment>(s, id, *this);
    }

private:
    std::unique_ptr<State::ComboBoxAttachment> attachment;
};

/** A button that shows and sets one switch of the plugin. style: how TransientLookAndFeel draws it */
class Switch : public juce::ToggleButton
{
public:
    explicit Switch(const juce::String& t = {}) : juce::ToggleButton(t) {}
    ~Switch() override { attachment.reset(); }

    void attach(State& s, const juce::String& id, juce::Colour colour, const juce::String& help, const char* style = nullptr)
    {
        getProperties().set("accentColor", colour.toString());
        if (style != nullptr)
            getProperties().set(style, true);
        setTooltip(help);
        attachment = std::make_unique<State::ButtonAttachment>(s, id, *this);
    }

private:
    std::unique_ptr<State::ButtonAttachment> attachment;
};

/** The part of the editor that is laid out in fixed coordinates and scaled to the window. It knows about a modulation source
    that is being dragged around */
class Root : public juce::Component
{
public:
    int dragSource = 0;               // the source on the mouse, 0 for none
    int hoverSource = 0;              // the source under the mouse
    juce::Point<float> dragFrom, dragTo;
    juce::Component* dragTarget = nullptr;
    std::function<void(int source)> showSource; // opens the page with this modulator

    static Root* of(const juce::Component& c) { return c.findParentComponentOfClass<Root>(); }
};
} // namespace omni
