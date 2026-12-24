#include "AudioRoutingDiagramComponent.h"

namespace
{
    constexpr float pinReach = 15.0f;
    juce::String slotId(int slot, const char* what) { return (slot < 4 ? "transSlot" : "sustSlot") + juce::String(slot % 4) + what; }
}

/** One slot, small: its effect, a picture to edit it on, and its levels. Drag it by an empty place to move it */
class AudioRoutingDiagramComponent::Card : public juce::Component, private omni::Moving
{
public:
    Card(AudioRoutingDiagramComponent& o, int slotIndex) : owner(o), slot(slotIndex), graph(o.state, o.engine, slotIndex, slotId(slotIndex, ""))
    {
        effectButton.setTooltip("Choose the effect in this slot");
        effectButton.onClick = [this] { if (owner.chooseEffect != nullptr) owner.chooseEffect(slot, effectButton); };
        addAndMakeVisible(effectButton);
        power.attach(o.state, slotId(slot, "_bypass"), TransientLookAndFeel::textMuted, "Switches slot " + juce::String(slot + 1) + " on or off. Off: it is silent", "isBypassToggle");
        addAndMakeVisible(power);
        graph.setTooltip("Drag the handles. All the knobs of the effect are on page 2");
        addChildComponent(graph);
        for (auto* knob : { &in, &out })
        {
            knob->attach(o.state, slotId(slot, knob == &in ? "_ingain" : "_outgain"));
            knob->setTextFunctions([](double v) { return v <= -23.5 ? juce::String("Off") : omni::text(v, omni::Unit::dB); },
                                   [](const juce::String& t) { return t.containsIgnoreCase("off") ? -24.0 : omni::fromText(t, omni::Unit::dB); });
            knob->setTooltip(knob == &in ? "Input level, before the effect" : "Output level, after the effect");
            addAndMakeVisible(knob);
        }
        tick();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(8);
        auto top = r.removeFromTop(24);
        top.removeFromLeft(28);
        power.setBounds(top.removeFromRight(40));
        top.removeFromRight(6);
        effectButton.setBounds(top);
        r.removeFromTop(6);
        inMeter = r.removeFromLeft(5);
        outMeter = r.removeFromRight(5);
        in.setBounds(r.removeFromLeft(62));
        out.setBounds(r.removeFromRight(62));
        graph.setBounds(r.reduced(2, 0));
    }

    void paint(juce::Graphics& g) override
    {
        const auto colour = EffectSlotComponent::getCategoryColour(type);
        const bool lit = on && (type != EffectType::Bypass || connected);
        const auto r = getLocalBounds().toFloat().reduced(0.75f);
        g.setColour(lit ? juce::Colour(0xff161b26) : juce::Colour(0xff10131a));
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(lit ? colour.withAlpha(0.8f) : TransientLookAndFeel::borderCol);
        g.drawRoundedRectangle(r, 8.0f, lit ? 1.5f : 1.0f);
        const auto number = juce::Rectangle<float>(9.0f, 9.0f, 22.0f, 22.0f);
        g.setColour(lit ? colour : TransientLookAndFeel::knobTrack);
        g.fillEllipse(number);
        g.setColour(lit ? TransientLookAndFeel::bgDark : TransientLookAndFeel::textBright);
        g.setFont(omni::bold(12.5f));
        g.drawText(juce::String(slot + 1), number, juce::Justification::centred);
        if (type == EffectType::Bypass)
        {
            g.setColour(TransientLookAndFeel::textMuted.withAlpha(connected ? 0.9f : 0.5f));
            g.setFont(omni::plain(12.0f));
            g.drawText(!connected ? "Free" : on ? "The sound passes unchanged" : "Off", graph.getBounds(), juce::Justification::centred);
        }
        omni::meter(g, inMeter.toFloat(), owner.engine.getDisplay().getSlotIn(slot), juce::Colour(0xff4ade80));
        omni::meter(g, outMeter.toFloat(), owner.engine.getDisplay().getSlotOut(slot), juce::Colour(0xff60a5fa));
    }

    void mouseDown(const juce::MouseEvent& e) override { toFront(false); start = getPosition(); juce::ignoreUnused(e); }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        const auto by = e.getEventRelativeTo(getParentComponent()).getOffsetFromDragStart();
        setTopLeftPosition(juce::jlimit(180, juce::jmax(180, owner.getWidth() - 165 - getWidth()), start.x + by.x),
                           juce::jlimit(30, juce::jmax(30, owner.getHeight() - getHeight()), start.y + by.y));
        owner.tidyButton.setVisible(true);
        owner.makeCables();
        owner.repaint();
    }

    bool connected = false;

private:
    void tick() override
    {
        const auto now = static_cast<EffectType>(owner.setting(slot, "_type"));
        const bool nowOn = owner.setting(slot, "_bypass") == 0;
        if (now != type || nowOn != on || !ready)
        {
            ready = true;
            type = now;
            on = nowOn;
            const auto colour = EffectSlotComponent::getCategoryColour(type);
            effectButton.setButtonText(type == EffectType::Bypass ? "No effect" : EffectSlot::getEffectName(type));
            graph.setVisible(type != EffectType::Bypass);
            graph.setEffect(type, on ? colour : TransientLookAndFeel::textMuted, {});
            power.getProperties().set("accentColor", colour.toString());
            repaint();
        }
        if (isShowing())
        {
            repaint(inMeter.expanded(1));
            repaint(outMeter.expanded(1));
        }
    }

    AudioRoutingDiagramComponent& owner;
    const int slot;
    juce::TextButton effectButton;
    omni::Switch power;
    OmniKnob in { "In", juce::Colour(0xff4ade80), omni::Unit::dB }, out { "Out", juce::Colour(0xff60a5fa), omni::Unit::dB };
    EffectGraph graph;
    EffectType type = EffectType::Bypass;
    bool on = true, ready = false;
    juce::Rectangle<int> inMeter, outMeter;
    juce::Point<int> start;
};

// ----------------------------------------------------------------------------------------------------

AudioRoutingDiagramComponent::AudioRoutingDiagramComponent(omni::State& s, TransientSplitEngine& e) : state(s), engine(e)
{
    for (int i = 0; i < 8; ++i)
        addAndMakeVisible(cards.add(new Card(*this, i)));
    tidyButton.setTooltip("Puts the slots back in their rows");
    tidyButton.onClick = [this] { tidyUp(); };
    addChildComponent(tidyButton);
}

AudioRoutingDiagramComponent::~AudioRoutingDiagramComponent() = default;

int AudioRoutingDiagramComponent::setting(int slot, const char* what) const { return juce::roundToInt(omni::get(state, slotId(slot, what))); }

void AudioRoutingDiagramComponent::change(int slot, const char* what, int value)
{
    if (setting(slot, what) != value)
        omni::setOnce(state.getParameter(slotId(slot, what)), value);
}

void AudioRoutingDiagramComponent::resized()
{
    auto area = getLocalBounds().toFloat().withTrimmedTop(34.0f);
    auto left = area.removeFromLeft(150.0f), right = area.removeFromRight(138.0f);
    for (auto& box : splitBoxes)
        box = left.removeFromTop(area.getHeight() / 16.0f).reduced(0.0f, 2.0f);
    for (auto& box : busBoxes)
        box = right.removeFromTop(area.getHeight() / 4.0f).reduced(0.0f, 9.0f);
    tidyButton.setBounds(getWidth() - 80, 0, 80, 24);
    tidyUp();
}

void AudioRoutingDiagramComponent::tidyUp()
{
    const auto area = getLocalBounds().withTrimmedTop(34).withTrimmedLeft(150 + 72).withTrimmedRight(138 + 60);
    const int width = (area.getWidth() - 74) / 2, height = area.getHeight() / 4;
    for (int i = 0; i < 8; ++i)
        cards[i]->setBounds(juce::Rectangle<int>(area.getX() + (i / 4) * (width + 74), area.getY() + (i % 4) * height, width, height).reduced(0, 9));
    tidyButton.setVisible(false);
    makeCables();
    repaint();
}

juce::Point<float> AudioRoutingDiagramComponent::positionOf(Pin pin) const
{
    switch (pin.kind)
    {
        case Kind::split:   return { splitBoxes[static_cast<size_t>(pin.index)].getRight() + 8.0f, splitBoxes[static_cast<size_t>(pin.index)].getCentreY() };
        case Kind::bus:     return { busBoxes[static_cast<size_t>(pin.index)].getX() - 9.0f, busBoxes[static_cast<size_t>(pin.index)].getCentreY() };
        case Kind::slotIn:  return { static_cast<float>(cards[pin.index]->getX()) - 9.0f, static_cast<float>(cards[pin.index]->getBounds().getCentreY()) };
        case Kind::slotOut: return { static_cast<float>(cards[pin.index]->getRight()) + 9.0f, static_cast<float>(cards[pin.index]->getBounds().getCentreY()) };
        case Kind::none:    break;
    }
    return {};
}

juce::Colour AudioRoutingDiagramComponent::colourOf(Pin pin) const
{
    if (pin.kind == Kind::split)
        return omni::splitColour(pin.index + 1);
    if (pin.kind == Kind::bus)
        return juce::Colour(0xffe2e8f0);
    return pin.exists() ? EffectSlotComponent::getCategoryColour(static_cast<EffectType>(setting(pin.index, "_type"))) : juce::Colours::white;
}

juce::String AudioRoutingDiagramComponent::nameOf(Pin pin) const
{
    if (pin.kind == Kind::split)
        return omni::splitName(pin.index + 1);
    return pin.exists() ? (pin.kind == Kind::bus ? "Bus " : "Slot ") + juce::String(pin.index + 1) : juce::String();
}

float AudioRoutingDiagramComponent::levelOf(Pin pin) const
{
    return pin.kind == Kind::split ? engine.getDisplay().getSplitLevel(pin.index + 1) : pin.kind == Kind::slotOut ? engine.getDisplay().getSlotOut(pin.index) : 0.0f;
}

// Cables ---------------------------------------------------------------------------------------------

void AudioRoutingDiagramComponent::makeCables()
{
    cables.clear();
    const auto add = [this](Pin from, Pin to, bool bySource)
    {
        for (auto& c : cables)
            if (c.from == from && c.to == to)
            {
                (bySource ? c.bySource : c.byDestination) = true;
                c.heard = true;
                return;
            }
        Cable c;
        c.from = from;
        c.to = to;
        (bySource ? c.bySource : c.byDestination) = true;
        const int source = to.kind == Kind::slotIn ? setting(to.index, "_src") : 0;
        c.heard = source < 17 || from.kind != Kind::slotOut || source == 17 + from.index; // a slot that takes its sound from another hears only that one
        c.path = makePath(positionOf(from), positionOf(to), from.index);
        cables.push_back(std::move(c));
    };
    for (int s = 0; s < 8; ++s)
    {
        const int source = setting(s, "_src"), to = setting(s, "_dest");
        if (source >= 1 && source <= 16)
            add({ Kind::split, source - 1 }, { Kind::slotIn, s }, true);
        else if (source >= 17 && source - 17 != s)
            add({ Kind::slotOut, source - 17 }, { Kind::slotIn, s }, true);
        const Pin from { Kind::slotOut, s };
        if (to >= 1 && to <= 4)
            add(from, { Kind::bus, to - 1 }, false);
        else if (to == 5)
            for (int b = 0; b < 4; ++b)
                add(from, { Kind::bus, b }, false);
        else if (to == 6)
            add(from, s < 7 ? Pin { Kind::slotIn, s + 1 } : Pin { Kind::bus, 0 }, false);
        else if (to >= 7 && to - 7 != s)
            add(from, { Kind::slotIn, to - 7 }, false);
    }
    for (int s = 0; s < 8; ++s)
    {
        cards[s]->connected = false;
        for (const auto& c : cables)
            cards[s]->connected = cards[s]->connected || c.to == Pin { Kind::slotIn, s };
    }
    hoveredCable = -1;
}

/** A soft curve; around the cards that would hide it. lane keeps cables that go the same way apart */
juce::Path AudioRoutingDiagramComponent::makePath(juce::Point<float> a, juce::Point<float> b, int lane) const
{
    juce::Path p;
    p.startNewSubPath(a);
    const auto bend = [&p](juce::Point<float> from, juce::Point<float> to)
    {
        const float reach = juce::jmax(24.0f, std::abs(to.x - from.x) * 0.5f);
        p.cubicTo(from.x + reach, from.y, to.x - reach, to.y, to.x, to.y);
    };
    const float apart = static_cast<float>(lane % 8) * 2.0f - 7.0f;
    if (b.x < a.x + 10.0f) // back to the left: round the end of the card and along the gap between the rows
    {
        const float half = static_cast<float>(cards.getFirst()->getHeight()) * 0.5f + 9.0f;
        const float y = a.y + (b.y >= a.y ? half : -half) + apart, out = 20.0f;
        p.cubicTo(a.x + out, a.y, a.x + out, y, a.x - 6.0f, y);
        p.lineTo(b.x + 6.0f, y);
        p.cubicTo(b.x - out, y, b.x - out, b.y, b.x, b.y);
        return p;
    }
    juce::Rectangle<float> hidden;
    for (auto* card : cards)
    {
        const auto r = card->getBounds().toFloat();
        if (r.intersects(juce::Line<float>(a.translated(2.0f, 0.0f), b.translated(-2.0f, 0.0f))) && b.x > a.x)
            hidden = hidden.isEmpty() ? r : hidden.getUnion(r);
    }
    if (hidden.isEmpty())
    {
        bend(a, b);
        return p;
    }
    const float above = hidden.getY() - 9.0f + apart, below = hidden.getBottom() + 9.0f + apart, middle = (a.y + b.y) * 0.5f;
    const float y = below > static_cast<float>(getHeight()) - 2.0f || std::abs(above - middle) < std::abs(below - middle) ? above : below;
    const juce::Point<float> start(juce::jmax(a.x + 30.0f, hidden.getX() + 10.0f), y), end(juce::jmin(b.x - 30.0f, hidden.getRight() - 10.0f), y);
    bend(a, start);
    if (end.x > start.x)
        p.lineTo(end);
    bend(end.x > start.x ? end : start, b);
    return p;
}

int AudioRoutingDiagramComponent::cableAt(juce::Point<float> at) const
{
    int found = -1;
    float nearest = 8.0f;
    for (size_t i = 0; i < cables.size(); ++i)
    {
        juce::Point<float> on;
        cables[i].path.getNearestPoint(at, on);
        if (const float d = on.getDistanceFrom(at); d < nearest)
        {
            nearest = d;
            found = static_cast<int>(i);
        }
    }
    return found;
}

AudioRoutingDiagramComponent::Pin AudioRoutingDiagramComponent::pinAt(juce::Point<float> at, bool wholeBoxes) const
{
    Pin found;
    float nearest = pinReach;
    const auto look = [&](Pin pin)
    {
        if (const float d = positionOf(pin).getDistanceFrom(at); d < nearest)
        {
            nearest = d;
            found = pin;
        }
    };
    for (int i = 0; i < 16; ++i)
        look({ Kind::split, i });
    for (int i = 0; i < 4; ++i)
        look({ Kind::bus, i });
    for (int i = 0; i < 8; ++i)
    {
        look({ Kind::slotIn, i });
        look({ Kind::slotOut, i });
    }
    if (found.exists())
        return found;
    for (int i = 0; i < 16; ++i)
        if (splitBoxes[static_cast<size_t>(i)].contains(at))
            return { Kind::split, i };
    if (wholeBoxes) // easier to hit: the whole box counts as the pin that fits
    {
        for (int i = 0; i < 4; ++i)
            if (busBoxes[static_cast<size_t>(i)].contains(at))
                return { Kind::bus, i };
        for (int i = 0; i < 8; ++i)
            if (cards[i]->getBounds().toFloat().contains(at))
                return { dragFrom.isOut() ? Kind::slotIn : Kind::slotOut, i };
    }
    return {};
}

bool AudioRoutingDiagramComponent::canConnect(Pin a, Pin b) const
{
    if (!a.exists() || !b.exists() || a.isOut() == b.isOut())
        return false;
    const Pin from = a.isOut() ? a : b, to = a.isOut() ? b : a;
    if (from.kind == Kind::split)
        return to.kind == Kind::slotIn; // buses take the sound of slots only
    return to.kind == Kind::bus || !engine.wouldCreateCycle(from.index, to.index);
}

void AudioRoutingDiagramComponent::connect(Pin a, Pin b)
{
    const Pin from = a.isOut() ? a : b, to = a.isOut() ? b : a;
    if (from.kind == Kind::split)
        change(to.index, "_src", 1 + from.index);
    else if (to.kind == Kind::bus)
        change(from.index, "_dest", 1 + to.index);
    else
    {
        // The slot adds up what others send to it, unless it takes its sound from one of them by itself
        const int source = setting(to.index, "_src");
        change(from.index, "_dest", 7 + to.index);
        if (source >= 17 && source != 17 + from.index)
            change(to.index, "_src", setting(source - 17, "_dest") == 7 + to.index ? 0 : 17 + from.index);
    }
}

void AudioRoutingDiagramComponent::disconnect(const Cable& cable)
{
    if (cable.bySource)
        change(cable.to.index, "_src", 0);
    if (cable.byDestination)
        change(cable.from.index, "_dest", 0);
}

// Mouse ----------------------------------------------------------------------------------------------

void AudioRoutingDiagramComponent::mouseMove(const juce::MouseEvent& e)
{
    const auto pin = pinAt(e.position, false);
    const int cable = pin.exists() ? -1 : cableAt(e.position);
    if (pin == hoveredPin && cable == hoveredCable)
        return;
    hoveredPin = pin;
    hoveredCable = cable;
    setMouseCursor(pin.exists() ? juce::MouseCursor::DraggingHandCursor : cable >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void AudioRoutingDiagramComponent::mouseExit(const juce::MouseEvent&)
{
    hoveredPin = {};
    hoveredCable = -1;
    repaint();
}

void AudioRoutingDiagramComponent::mouseDown(const juce::MouseEvent& e)
{
    const auto pin = pinAt(e.position, false);
    if (e.mods.isPopupMenu())
    {
        if (const int cable = pin.exists() ? -1 : cableAt(e.position); cable >= 0)
            disconnect(Cable(cables[static_cast<size_t>(cable)]));
        else if (pin.exists())
            for (const auto& c : std::vector<Cable>(cables))
                if (c.from == pin || c.to == pin)
                    disconnect(c);
        makeCables();
        repaint();
        return;
    }
    dragFrom = pin;
    dragPoint = e.position;
    moving = false;
    if (pin.exists() && !pin.isOut()) // a cable that ends here comes along
        for (const auto& c : cables)
            if (c.to == pin)
            {
                moved = c;
                moving = true;
                dragFrom = c.from;
            }
}

void AudioRoutingDiagramComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragFrom.exists())
        return;
    dragPoint = e.position;
    const auto pin = pinAt(e.position, true);
    dropOn = canConnect(dragFrom, pin) || (moving && pin == moved.to) ? pin : Pin {};
    repaint();
}

void AudioRoutingDiagramComponent::mouseUp(const juce::MouseEvent& e)
{
    if (dragFrom.exists() && e.mouseWasDraggedSinceMouseDown())
    {
        if (moving && !(dropOn == moved.to))
            disconnect(moved);
        if (dropOn.exists() && !(moving && dropOn == moved.to))
            connect(dragFrom, dropOn);
    }
    dragFrom = dropOn = {};
    moving = false;
    makeCables();
    repaint();
}

void AudioRoutingDiagramComponent::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (const int cable = pinAt(e.position, false).exists() ? -1 : cableAt(e.position); cable >= 0)
    {
        disconnect(Cable(cables[static_cast<size_t>(cable)]));
        makeCables();
        repaint();
    }
}

juce::String AudioRoutingDiagramComponent::getTooltip()
{
    if (hoveredCable >= 0 && hoveredCable < static_cast<int>(cables.size()))
    {
        const auto& c = cables[static_cast<size_t>(hoveredCable)];
        return nameOf(c.from) + " to " + nameOf(c.to) + (c.heard ? "" : ". Not heard: " + nameOf(c.to) + " takes its sound from another slot only") + ". Double-click to remove";
    }
    if (!hoveredPin.exists())
        return {};
    if (hoveredPin.kind == Kind::bus)
        return "Output " + juce::String(hoveredPin.index + 1) + " in your DAW. If the DAW has only the main output on, all buses play there";
    return nameOf(hoveredPin) + (hoveredPin.isOut() ? ": pull a cable from here to a slot" + juce::String(hoveredPin.kind == Kind::slotOut ? " or an output" : "")
                                                    : ": pull a cable to here, or pick one up to move or remove it");
}

// Drawing --------------------------------------------------------------------------------------------

void AudioRoutingDiagramComponent::tick()
{
    phase = std::fmod(phase + 0.022f, 1.0f);
    if (!isShowing())
        return;
    if (!dragFrom.exists())
    {
        const int hovered = hoveredCable;
        makeCables();
        hoveredCable = hovered < static_cast<int>(cables.size()) ? hovered : -1;
    }
    repaint();
}

void AudioRoutingDiagramComponent::paint(juce::Graphics& g)
{
    auto top = getLocalBounds().removeFromTop(26).withTrimmedLeft(4);
    g.setColour(TransientLookAndFeel::textBright);
    g.setFont(omni::bold(14.0f));
    g.drawText("Routing", top.removeFromLeft(74), juce::Justification::centredLeft);
    g.setColour(TransientLookAndFeel::textMuted);
    g.setFont(omni::plain(12.0f));
    g.drawText("Pull cables from left to right. Pick up the end of a cable to move it, or drop it anywhere empty to remove it. Moving dots mean sound", top, juce::Justification::centredLeft);

    for (size_t i = 0; i < cables.size(); ++i)
    {
        const auto& c = cables[i];
        if (moving && dragFrom.exists() && c.from == moved.from && c.to == moved.to)
            continue;
        const bool focus = static_cast<int>(i) == hoveredCable || c.from == hoveredPin || c.to == hoveredPin;
        const auto colour = c.heard ? colourOf(c.from) : TransientLookAndFeel::textMuted;
        const float level = c.heard ? levelOf(c.from) : 0.0f;
        const float strength = juce::jlimit(0.0f, 1.0f, (omni::toDb(level) + 60.0f) / 54.0f);
        g.setColour(colour.withAlpha((focus ? 0.30f : 0.10f) + 0.12f * strength));
        g.strokePath(c.path, juce::PathStrokeType(focus ? 9.0f : 6.0f));
        g.setColour(colour.withAlpha(focus ? 1.0f : c.heard ? 0.6f + 0.3f * strength : 0.35f));
        g.strokePath(c.path, juce::PathStrokeType(focus ? 3.0f : 2.2f));
        if (strength > 0.02f)
        {
            const float length = c.path.getLength(), gap = 46.0f;
            g.setColour(juce::Colours::white.withAlpha(0.35f + 0.6f * strength));
            for (float at = phase * gap; at < length; at += gap)
                g.fillEllipse(juce::Rectangle<float>(3.6f, 3.6f).withCentre(c.path.getPointAlongPath(at)));
        }
    }

    const auto used = [this](Pin pin) { return std::any_of(cables.begin(), cables.end(), [pin](const Cable& c) { return c.from == pin || c.to == pin; }); };
    for (int i = 0; i < 16; ++i)
    {
        const Pin pin { Kind::split, i };
        const auto r = splitBoxes[static_cast<size_t>(i)];
        const bool lit = used(pin) || hoveredPin == pin;
        g.setColour(lit ? juce::Colour(0xff161b26) : juce::Colour(0xff10131a));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(lit ? colourOf(pin).withAlpha(0.8f) : TransientLookAndFeel::borderCol);
        g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
        auto inside = r.reduced(10.0f, 5.0f);
        omni::meter(g, inside.removeFromBottom(4.0f), levelOf(pin), colourOf(pin));
        g.setColour(lit ? colourOf(pin) : TransientLookAndFeel::textMuted);
        g.setFont(omni::bold(12.5f));
        g.drawText(nameOf(pin), inside, juce::Justification::centredLeft);
    }
    static const char* const outputs[] = { "Main, 1+2", "Aux, 3+4", "Aux, 5+6", "Aux, 7+8" };
    for (int i = 0; i < 4; ++i)
    {
        const Pin pin { Kind::bus, i };
        const auto r = busBoxes[static_cast<size_t>(i)];
        const bool lit = used(pin);
        g.setColour(lit ? juce::Colour(0xff161b26) : juce::Colour(0xff10131a));
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(lit ? colourOf(pin).withAlpha(0.7f) : TransientLookAndFeel::borderCol);
        g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, lit ? 1.5f : 1.0f);
        auto inside = r.reduced(14.0f, 10.0f);
        g.setColour(lit ? TransientLookAndFeel::textBright : TransientLookAndFeel::textMuted);
        g.setFont(omni::bold(15.0f));
        g.drawText("Bus " + juce::String(i + 1), inside.removeFromTop(22.0f), juce::Justification::centredLeft);
        g.setFont(omni::plain(12.0f));
        g.setColour(TransientLookAndFeel::textMuted);
        g.drawText(outputs[i], inside.removeFromTop(18.0f), juce::Justification::centredLeft);
        juce::StringArray from;
        for (const auto& c : cables)
            if (c.to == pin)
                from.add(juce::String(c.from.index + 1));
        if (!from.isEmpty())
            g.drawFittedText((from.size() > 1 ? "Slots " : "Slot ") + from.joinIntoString(", "), inside.removeFromBottom(30.0f).toNearestInt(), juce::Justification::bottomLeft, 2);
    }
}

void AudioRoutingDiagramComponent::paintOverChildren(juce::Graphics& g)
{
    if (dragFrom.exists())
    {
        const auto end = dropOn.exists() ? positionOf(dropOn) : dragPoint;
        const auto path = dragFrom.isOut() ? makePath(positionOf(dragFrom), end, 1) : makePath(end, positionOf(dragFrom), 1);
        g.setColour(colourOf(dragFrom).withAlpha(0.25f));
        g.strokePath(path, juce::PathStrokeType(8.0f));
        g.setColour(colourOf(dragFrom));
        g.strokePath(path, juce::PathStrokeType(2.8f));
    }
    const auto draw = [&](Pin pin)
    {
        const auto at = positionOf(pin);
        const bool target = dragFrom.exists() && (canConnect(dragFrom, pin) || (moving && pin == moved.to));
        const bool dim = dragFrom.exists() && !target && !(pin == dragFrom);
        const bool focus = pin == hoveredPin || pin == dropOn;
        const auto colour = target ? juce::Colour(0xff4ade80) : colourOf(pin);
        if (target || focus)
        {
            g.setColour(colour.withAlpha(focus ? 0.45f : 0.22f));
            g.fillEllipse(juce::Rectangle<float>(focus ? 24.0f : 20.0f, focus ? 24.0f : 20.0f).withCentre(at));
        }
        g.setColour(juce::Colour(0xff0a0c11));
        g.fillEllipse(juce::Rectangle<float>(13.0f, 13.0f).withCentre(at));
        g.setColour(colour.withAlpha(dim ? 0.3f : 1.0f));
        g.drawEllipse(juce::Rectangle<float>(11.0f, 11.0f).withCentre(at), 2.0f);
        if (std::any_of(cables.begin(), cables.end(), [pin](const Cable& c) { return c.from == pin || c.to == pin; }))
            g.fillEllipse(juce::Rectangle<float>(5.0f, 5.0f).withCentre(at));
    };
    for (int i = 0; i < 16; ++i)
        draw({ Kind::split, i });
    for (int i = 0; i < 4; ++i)
        draw({ Kind::bus, i });
    for (int i = 0; i < 8; ++i)
    {
        draw({ Kind::slotIn, i });
        draw({ Kind::slotOut, i });
    }
}
