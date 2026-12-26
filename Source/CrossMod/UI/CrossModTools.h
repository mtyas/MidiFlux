#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../CrossModProcessor.h"
#include "../Parameters/ValueText.h"
#include "VintageLookAndFeel.h"

/** Small things that every part of the window shares */
namespace cm
{
using State = juce::AudioProcessorValueTreeState;
using Look = VintageLookAndFeel;
using Col = VintageLookAndFeel::Colours;

inline float get(State& s, const juce::ParameterID& id) { return s.getRawParameterValue(id.getParamID())->load(); }
inline bool isOn(State& s, const juce::ParameterID& id) { return get(s, id) > 0.5f; }

inline void setOnce(juce::RangedAudioParameter* p, float value)
{
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(value));
    p->endChangeGesture();
}
inline void setOnce(State& s, const juce::ParameterID& id, float value) { setOnce(s.getParameter(id.getParamID()), value); }

inline juce::String percent(float v) { return ValueText::write(ValueText::Unit::SignedPercent, v); }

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

// Modulation -----------------------------------------------------------------------------------------

/** The 16 connections of the matrix. Number 16 is the one of the step modulator */
struct Routes
{
    static constexpr int steps = CrossModIDs::NUM_MOD_SLOTS;

    static int source(State& s, int row) { return row == steps ? (int) ModSource::Count : (int) get(s, CrossModIDs::modSlotSource(row)); }
    static int dest(State& s, int row)   { return (int) get(s, row == steps ? CrossModIDs::seqDest : CrossModIDs::modSlotDest(row)); }
    static juce::ParameterID amountId(int row) { return row == steps ? CrossModIDs::seqAmount : CrossModIDs::modSlotAmount(row); }
    static float amount(State& s, int row) { return get(s, amountId(row)); }
    static bool isUsed(State& s, int row) { return source(s, row) != 0 && dest(s, row) != 0; }
    static juce::String sourceName(int source)
    {
        static const auto names = ParameterFactory::getModSourceChoices();
        return source == (int) ModSource::Count ? juce::String("Steps") : names[source];
    }
    static bool isBipolar(int source)
    {
        return source == (int) ModSource::LFO1 || source == (int) ModSource::LFO2 || source == (int) ModSource::RandomSH
            || source == (int) ModSource::PitchBend || source == (int) ModSource::KeyTrack || source == (int) ModSource::Count;
    }

    static std::vector<int> to(State& s, ModDestination d)
    {
        std::vector<int> rows;
        for (int i = 0; d != ModDestination::None && i <= steps; ++i)
            if (dest(s, i) == (int) d && source(s, i) != 0)
                rows.push_back(i);
        return rows;
    }

    /** The row that now connects the two, or -1 if all are taken */
    static int connect(State& s, int from, ModDestination d)
    {
        for (const int row : to(s, d))
            if (source(s, row) == from)
                return row;
        for (int i = 0; i < steps; ++i)
            if (!isUsed(s, i))
            {
                setOnce(s, CrossModIDs::modSlotAmount(i), 0.25f);
                setOnce(s, CrossModIDs::modSlotCurve(i), 0.0f);
                setOnce(s, CrossModIDs::modSlotDest(i), (float) d);
                setOnce(s, CrossModIDs::modSlotSource(i), (float) from);
                return i;
            }
        return -1;
    }

    static void clear(State& s, int row)
    {
        if (row == steps)
        {
            setOnce(s, CrossModIDs::seqDest, 0.0f);
            return;
        }
        setOnce(s, CrossModIDs::modSlotSource(row), 0.0f);
        setOnce(s, CrossModIDs::modSlotDest(row), 0.0f);
        setOnce(s, CrossModIDs::modSlotAmount(row), 0.0f);
    }

    /** What an amount of modulation, -1..1, adds to a destination, in the engine's units */
    static float offset(ModDestination d, float modulation)
    {
        ModDestinationOffsets o;
        ModMatrix::add(d, modulation, o);
        return getOffset(o, d);
    }

    /** Where a control ends up with that offset */
    static float moved(ModDestination d, float base, float offset)
    {
        if (d == ModDestination::FilterCutoff) return base * std::exp2(offset);
        if (d == ModDestination::LFO1Rate || d == ModDestination::LFO2Rate) return base * std::exp2(offset * 2.0f);
        return base + offset;
    }
};

// Drawing and controls -------------------------------------------------------------------------------

inline void card(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, float alpha = 1.0f)
{
    const auto r = area.toFloat().reduced(0.5f);
    g.setColour(Col::card);
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(Col::edge);
    g.drawRoundedRectangle(r, 6.0f, 1.0f);
    g.setColour(Col::text.withMultipliedAlpha(alpha));
    g.setFont(Look::bold(12.0f));
    g.drawText(title, area.reduced(10, 0).removeFromTop(28), juce::Justification::centredLeft);
}

/** A menu that shows and sets one choice */
class ChoiceBox : public juce::ComboBox, private juce::ComboBox::Listener
{
public:
    ChoiceBox() { addListener(this); }
    ~ChoiceBox() override { attachment.reset(); }
    /** `order`: the choices as the menu lists them, if not in the parameter's own order */
    void attach(State& s, const juce::ParameterID& id, const juce::String& help, const std::vector<int>& order = {})
    {
        attachment.reset();
        auto* parameter = s.getParameter(id.getParamID());
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(parameter); choice != nullptr && getNumItems() == 0)
            for (int i = 0; i < choice->choices.size(); ++i)
            {
                const int which = order.empty() ? i : order[(size_t) i];
                addItem(shorten(choice->choices[which]), which + 1);
            }
        setTooltip(help);
        setTitle(parameter->getName(40));
        attachment = std::make_unique<juce::ParameterAttachment>(*parameter, [this](float v) { setSelectedId(juce::roundToInt(v) + 1, juce::sendNotificationSync); }, s.undoManager);
        attachment->sendInitialUpdate();
    }

private:
    /** Destinations as they are called in the window; the names for the DAW are longer */
    static juce::String shorten(const juce::String& name)
    {
        if (name == "VCA Level") return "Volume";
        if (name == "VCA Pan") return "Pan";
        return name.replace(" FX ", " ").replace("VCF ", "Filter ").replace("Sub Osc ", "Sub ").replace("CrossMod 1->2", "X-Mod 1 > 2")
                   .replace("CrossMod 2->1", "X-Mod 2 > 1").replace("Voice Cross-Mod", "Note X-Mod");
    }

    void comboBoxChanged(juce::ComboBox*) override
    {
        if (attachment != nullptr && getSelectedId() > 0)
            attachment->setValueAsCompleteGesture((float) (getSelectedId() - 1));
    }

    std::unique_ptr<juce::ParameterAttachment> attachment;
};

class Switch : public juce::ToggleButton
{
public:
    explicit Switch(const juce::String& t) : juce::ToggleButton(t) {}
    ~Switch() override { attachment.reset(); }
    void attach(State& s, const juce::ParameterID& id, const juce::String& help)
    {
        setTooltip(help);
        attachment = std::make_unique<State::ButtonAttachment>(s, id.getParamID(), *this);
    }

private:
    std::unique_ptr<State::ButtonAttachment> attachment;
};

/** The part of the window that is laid out in fixed coordinates and scaled. It knows the source that is being dragged around */
class Root : public juce::Component
{
public:
    int dragSource = 0, hoverSource = 0;
    juce::Point<float> dragFrom, dragTo;
    juce::Component* dragTarget = nullptr;
    static Root* of(const juce::Component& c) { return c.findParentComponentOfClass<Root>(); }
};
} // namespace cm
