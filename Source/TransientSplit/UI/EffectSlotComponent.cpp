#include "EffectSlotComponent.h"

juce::Colour EffectSlotComponent::getCategoryColour(EffectType type)
{
    const int t = static_cast<int>(type);
    if (type == EffectType::Bypass)
        return juce::Colour(0xff94a3b8); // Slate Gray

    // 1. Dynamics (1..4)
    if (t >= static_cast<int>(EffectType::CompressorVCA) && t <= static_cast<int>(EffectType::Gate))
        return juce::Colour(0xff49b994); // Emerald Jade

    // 2. EQ & Filter (5..9)
    if (t >= static_cast<int>(EffectType::EqualizerParametric) && t <= static_cast<int>(EffectType::FilterBandpass))
        return juce::Colour(0xff4ebed1); // Cyan

    // 3. Distortion & Saturation (10..16)
    if (t >= static_cast<int>(EffectType::DistortionHardClip) && t <= static_cast<int>(EffectType::TapeSat))
        return juce::Colour(0xffdf8f58); // Warm Amber / Orange

    // 4. Lo-Fi & Glitch (17..21)
    if (t >= static_cast<int>(EffectType::Bitcrush) && t <= static_cast<int>(EffectType::GlitchGranular))
        return juce::Colour(0xffdd657a); // Pink / Rose

    // 5. Pitch & Modulation (22..27)
    if (t >= static_cast<int>(EffectType::PitchShifter) && t <= static_cast<int>(EffectType::ModulationTremolo))
        return juce::Colour(0xff916fde); // Electric Violet

    // 6. Delay (28..30)
    if (t >= static_cast<int>(EffectType::DelayStereo) && t <= static_cast<int>(EffectType::DelayTapeEcho))
        return juce::Colour(0xffd9b851); // Gold / Yellow

    // 7. Reverb (31..35)
    if (t >= static_cast<int>(EffectType::ReverbRoom) && t <= static_cast<int>(EffectType::ReverbShimmer))
        return juce::Colour(0xff6492de); // Ocean Blue

    return juce::Colour(0xff94a3b8);
}

namespace
{
    juce::String slotPrefix(int slot) { return (slot < 4 ? "transSlot" : "sustSlot") + juce::String(slot % 4); }
}

EffectSlotComponent::EffectSlotComponent(omni::State& s, TransientSplitEngine& e, int slotIndex)
    : state(s), engine(e), slot(slotIndex), prefix(slotPrefix(slotIndex)), graph(s, e, slotIndex, prefix)
{
    for (int t = 0; t < 36; ++t)
    {
        for (int p = 0; p < 5; ++p)
            remembered[static_cast<size_t>(t)][static_cast<size_t>(p)] = EffectSlot::getParamInfoForType(static_cast<EffectType>(t), p).defaultVal;
        remembered[static_cast<size_t>(t)][5] = 1.0f;
    }

    effectButton.setTooltip("Choose the effect in this slot");
    effectButton.onClick = [this] { chooseEffect(); };
    addAndMakeVisible(effectButton);
    addButton.setTooltip("Choose an effect for this slot");
    addButton.onClick = [this] { chooseEffect(); };
    addChildComponent(addButton);
    addAndMakeVisible(power);
    addAndMakeVisible(source);
    addAndMakeVisible(destination);
    addChildComponent(graph);
    graph.setTooltip("Drag the handles. Wheel over a handle: its third setting. Double-click: reset");

    const auto n = juce::String(slot + 1);
    power.attach(state, prefix + "_bypass", TransientLookAndFeel::textMuted, "Switches slot " + n + " on or off. Off: it is silent", "isBypassToggle");
    source.attach(state, prefix + "_src", "Where slot " + n + " gets its sound from");
    destination.attach(state, prefix + "_dest", "Where slot " + n + " sends its sound to");

    for (int i = 0; i < 6; ++i)
    {
        auto* knob = knobs.add(new OmniKnob(i == 5 ? "Mix" : "", TransientLookAndFeel::textMuted, omni::Unit::percent));
        knob->attach(state, prefix + (i == 5 ? "_mix" : "_p" + juce::String(i + 1)), &engine, static_cast<ModDest>(17 + slot * 6 + i));
        addChildComponent(knob);
    }
    knobs[5]->setTooltip("How much of the effect you hear against the sound that goes in");
    for (const auto& [name, id, colour] : { std::tuple("In", "_ingain", 0xff68d590), std::tuple("Out", "_outgain", 0xff71a2df) })
    {
        auto* knob = knobs.add(new OmniKnob(name, juce::Colour(static_cast<juce::uint32>(colour)), omni::Unit::dB));
        knob->attach(state, prefix + id);
        knob->setTextFunctions([](double v) { return v <= -23.5 ? juce::String("Off") : omni::text(v, omni::Unit::dB); },
                               [](const juce::String& t) { return t.containsIgnoreCase("off") ? -24.0 : omni::fromText(t, omni::Unit::dB); });
        knob->setTooltip(juce::String(name) + (knob == knobs[6] ? "put level, before the effect" : "put level, after the effect"));
        addAndMakeVisible(knob);
    }

    type = static_cast<EffectType>(juce::roundToInt(value("_type")));
    lastOn = isOn();
    showEffect();
    showConnections();
}

void EffectSlotComponent::chooseEffect(juce::Component* button)
{
    using T = EffectType;
    struct Group { const char* name; int first, last; };
    static constexpr Group groups[] = { { "Dynamics", 1, 4 }, { "EQ and filter", 5, 9 }, { "Distortion", 10, 16 }, { "Lo-fi and glitch", 17, 21 },
                                        { "Pitch and modulation", 22, 27 }, { "Delay", 28, 30 }, { "Reverb", 31, 35 } };
    juce::PopupMenu menu;
    for (const auto& group : groups)
    {
        juce::PopupMenu effects;
        const auto colour = getCategoryColour(static_cast<T>(group.first));
        for (int t = group.first; t <= group.last; ++t)
            effects.addColouredItem(t + 1, EffectSlot::getEffectName(static_cast<T>(t)), colour.brighter(0.25f), true, static_cast<int>(type) == t);
        juce::PopupMenu::Item item(group.name);
        item.colour = colour.brighter(0.25f);
        item.subMenu = std::make_unique<juce::PopupMenu>(effects);
        menu.addItem(std::move(item));
    }
    menu.addSeparator();
    menu.addItem(1, "No effect (the sound passes unchanged)", true, type == T::Bypass);
    const juce::Component::SafePointer<EffectSlotComponent> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(button != nullptr ? button : addButton.isVisible() ? &addButton : &effectButton), [safe](int chosen)
    {
        if (safe != nullptr && chosen > 0)
            safe->setEffect(static_cast<EffectType>(chosen - 1));
    });
}

/** Only what the user chooses here brings the effect's own settings along. A preset, an undo or the DAW sets its own */
void EffectSlotComponent::setEffect(EffectType newType)
{
    if (newType == type)
        return;
    static constexpr const char* ids[] = { "_p1", "_p2", "_p3", "_p4", "_p5", "_mix" };
    auto& old = remembered[static_cast<size_t>(type)];
    for (size_t i = 0; i < 6; ++i)
        old[i] = value(ids[i]);
    omni::setOnce(parameter("_type"), static_cast<int>(newType));
    if (newType != EffectType::Bypass)
        for (size_t i = 0; i < 6; ++i)
            omni::setOnce(parameter(ids[i]), remembered[static_cast<size_t>(newType)][i]);
    if (!isOn())
        omni::setOnce(parameter("_bypass"), 0.0);
}

void EffectSlotComponent::showEffect()
{
    const bool empty = type == EffectType::Bypass;
    const auto colour = isOn() ? getCategoryColour(type) : TransientLookAndFeel::textMuted;
    effectButton.setButtonText(empty ? "No effect" : EffectSlot::getEffectName(type));
    addButton.setVisible(empty);
    graph.setVisible(!empty);
    power.getProperties().set("accentColor", getCategoryColour(type).toString());
    power.repaint();
    std::array<OmniKnob*, 5> effectKnobs {};
    for (int i = 0; i < 6; ++i)
    {
        auto* knob = knobs[i];
        knob->setVisible(!empty);
        knob->setColour(colour);
        if (i == 5)
            break;
        effectKnobs[static_cast<size_t>(i)] = knob;
        const auto info = EffectSlot::getParamInfoForType(type, i);
        const bool sync = i == 4 && omni::hasTempoSync(type);
        knob->setKnobName(sync ? "Sync" : info.name);
        knob->setTooltip(sync ? "Follows the tempo of your DAW in this note length, instead of the first knob. Fully left: free" : info.name);
        knob->setDoubleClickReturnValue(true, info.defaultVal);
        knob->setCentred(omni::effectValue(type, i, 0.0).value < 0.0 && std::abs(omni::effectValue(type, i, 0.0).value + omni::effectValue(type, i, 1.0).value) < 0.001);
        const auto shown = type;
        knob->setTextFunctions([this, shown, i](double v) { return omni::effectText(shown, i, v, i == 0 ? value("_p5") : 0.0); },
                               [shown, i](const juce::String& t) { return omni::effectFromText(shown, i, t); });
    }
    graph.setEffect(type, colour, effectKnobs);
    resized();
    repaint();
}

void EffectSlotComponent::showConnections()
{
    std::array<int, 16> now {};
    for (int s = 0; s < 8; ++s)
    {
        now[static_cast<size_t>(s)] = juce::roundToInt(omni::get(state, slotPrefix(s) + "_src"));
        now[static_cast<size_t>(s) + 8] = juce::roundToInt(omni::get(state, slotPrefix(s) + "_dest"));
    }
    if (now == lastConnections && getWidth() > 0)
        return;
    lastConnections = now;
    hasInput = now[static_cast<size_t>(slot)] != 0;
    hasOutput = now[static_cast<size_t>(slot) + 8] != 0;
    for (int s = 0; s < 8; ++s)
    {
        const int to = now[static_cast<size_t>(s) + 8];
        hasInput = hasInput || to == 7 + slot || (to == 6 && s + 1 == slot);
        hasOutput = hasOutput || now[static_cast<size_t>(s)] == 17 + slot;
        // A slot cannot feed itself, not even by way of others
        source.setItemEnabled(18 + s, s != slot && !engine.wouldCreateCycle(s, slot));
        destination.setItemEnabled(8 + s, s != slot && !engine.wouldCreateCycle(slot, s));
    }
    repaint();
}

void EffectSlotComponent::tick()
{
    if (!isShowing())
        return;
    const auto now = static_cast<EffectType>(juce::roundToInt(value("_type")));
    if (now != type || isOn() != lastOn)
    {
        type = now;
        lastOn = isOn();
        showEffect();
    }
    showConnections();
    if (omni::hasTempoSync(type))
        knobs[0]->refreshText(); // shows the note length while Sync is on
    repaint(inMeter.expanded(1));
    repaint(outMeter.expanded(1));
}

void EffectSlotComponent::paint(juce::Graphics& g)
{
    const bool empty = type == EffectType::Bypass;
    const auto colour = getCategoryColour(type);
    const auto r = getLocalBounds().toFloat().reduced(0.75f);
    const bool lit = lastOn && !(empty && !hasInput);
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

    // An effect that is on but not connected makes no sound: say so
    const bool warn = lastOn && !empty;
    const auto connection = [&](const omni::ChoiceBox& box, const char* name, bool connected)
    {
        const bool alarm = warn && !connected;
        g.setColour(alarm ? juce::Colour(0xffe1b25c) : TransientLookAndFeel::textMuted);
        g.setFont(omni::bold(10.0f));
        g.drawText(alarm ? juce::String(name) + "  not connected" : juce::String(name), box.getBounds().translated(3, -13).withHeight(13), juce::Justification::centredLeft);
        if (alarm)
            g.drawRoundedRectangle(box.getBounds().toFloat().expanded(0.5f), 5.0f, 1.5f);
    };
    connection(source, "IN FROM", hasInput);
    connection(destination, "OUT TO", hasOutput);

    omni::meter(g, inMeter.toFloat(), engine.getDisplay().getSlotIn(slot), juce::Colour(0xff68d590));
    omni::meter(g, outMeter.toFloat(), engine.getDisplay().getSlotOut(slot), juce::Colour(0xff71a2df));
}

void EffectSlotComponent::resized()
{
    auto area = getLocalBounds().reduced(8);
    auto top = area.removeFromTop(24);
    top.removeFromLeft(28);
    power.setBounds(top.removeFromRight(40));
    top.removeFromRight(6);
    effectButton.setBounds(top);
    area.removeFromTop(16);
    auto route = area.removeFromTop(22);
    source.setBounds(route.removeFromLeft(route.getWidth() / 2 - 3));
    route.removeFromLeft(6);
    destination.setBounds(route);
    area.removeFromTop(7);

    const int knobHeight = juce::jmin(82, (area.getHeight() - 80) / 2);
    auto rows = area.removeFromBottom(knobHeight * 2 + 4);
    area.removeFromBottom(5);
    inMeter = area.removeFromLeft(5);
    area.removeFromLeft(4);
    outMeter = area.removeFromRight(5);
    area.removeFromRight(4);
    if (type == EffectType::Bypass)
    {
        rows = rows.removeFromBottom(knobHeight);
        addButton.setBounds(area.withBottom(rows.getY()).withSizeKeepingCentre(150, 34));
        const int width = rows.getWidth() / 4;
        knobs[6]->setBounds(rows.removeFromLeft(width));
        knobs[7]->setBounds(rows.removeFromRight(width));
        return;
    }
    graph.setBounds(area);
    const int width = rows.getWidth() / 4;
    auto row = rows.removeFromTop(knobHeight);
    for (int i = 0; i < 8; ++i)
    {
        if (i == 4)
        {
            rows.removeFromTop(4);
            row = rows;
        }
        knobs[i]->setBounds(row.removeFromLeft(width));
    }
}
