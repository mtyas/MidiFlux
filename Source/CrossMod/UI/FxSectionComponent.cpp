#include "FxSectionComponent.h"

using namespace cm;

FxSectionComponent::FxSectionComponent(CrossModProcessor& p) : processor(p)
{
    auto& s = p.getAPVTS();
    order.attach(s, CrossModIDs::fxRoutingOrder, "The order of the effects. They are shown in this order");
    addAndMakeVisible(order);

    modulation.type.attach(s, CrossModIDs::modFxType, "Kind of modulation effect");
    modulation.knobs[0].init(modulation, p, CrossModIDs::modFxRate, "RATE", "How fast it moves");
    modulation.knobs[1].init(modulation, p, CrossModIDs::modFxDepth, "DEPTH", "How far it moves");
    modulation.knobs[2].init(modulation, p, CrossModIDs::modFxFeedback, "FEEDBACK", "How much goes round again. The ensemble has none");
    modulation.knobs[3].init(modulation, p, CrossModIDs::modFxMix, "AMOUNT", "How much of the effect is heard. 0% switches it off");

    delay.type.attach(s, CrossModIDs::delayFxType, "Kind of delay");
    delay.sync.attach(s, CrossModIDs::delayFxSync, "Set the time in notes, at the tempo of the DAW");
    delay.addAndMakeVisible(delay.sync);
    delay.knobs[0].init(delay, p, CrossModIDs::delayFxTime, "TIME", "Time between the repeats, 1.8 seconds at most");
    delay.knobs[1].init(delay, p, CrossModIDs::delayFxFeedback, "FEEDBACK", "How many repeats");
    delay.knobs[2].init(delay, p, CrossModIDs::delayFxTone, "TONE", "How bright the repeats are");
    delay.knobs[3].init(delay, p, CrossModIDs::delayFxMix, "AMOUNT", "How much of the delay is heard. 0% switches it off");

    reverb.type.attach(s, CrossModIDs::reverbFxType, "Kind of reverb");
    reverb.knobs[0].init(reverb, p, CrossModIDs::reverbFxDecay, "DECAY", "How long it rings");
    reverb.knobs[1].init(reverb, p, CrossModIDs::reverbFxDamping, "DAMPING", "How fast the high notes of the reverb fade");
    reverb.knobs[2].init(reverb, p, CrossModIDs::reverbFxTone, "TONE", "How bright the reverb is");
    reverb.knobs[3].init(reverb, p, CrossModIDs::reverbFxMix, "AMOUNT", "How much of the reverb is heard. 0% switches it off");

    for (auto* e : { &modulation, &delay, &reverb })
    {
        e->addAndMakeVisible(e->type);
        addAndMakeVisible(e);
    }
    attachDelayTime();
}

void FxSectionComponent::attachDelayTime()
{
    synced = isOn(processor.getAPVTS(), CrossModIDs::delayFxSync);
    delay.knobs[0].attach(synced ? CrossModIDs::delayFxSyncRate : CrossModIDs::delayFxTime);
}

void FxSectionComponent::Effect::paint(juce::Graphics& g)
{
    card(g, getLocalBounds(), title, on ? 1.0f : 0.5f);
}

void FxSectionComponent::Effect::resized()
{
    auto r = getLocalBounds().reduced(8, 0);
    auto top = r.removeFromTop(28);
    type.setBounds(top.removeFromRight(118).withSizeKeepingCentre(118, 20));
    top.removeFromRight(10);
    sync.setBounds(top.removeFromRight(60));
    r.removeFromBottom(4);
    const int w = r.getWidth() / 4;
    for (auto& knob : knobs)
    {
        knob.setLargest(60.0f);
        knob.setBounds(r.removeFromLeft(w));
    }
}

void FxSectionComponent::paint(juce::Graphics& g)
{
    g.setColour(Col::text);
    g.setFont(Look::bold(12.0f));
    g.drawText("EFFECTS", 10, 0, 100, 28, juce::Justification::centredLeft);
    g.setColour(Col::muted);
    g.setFont(Look::plain(11.0f));
    g.drawFittedText("The sound runs from left to right in this order:", 10, 28, 112, 44, juce::Justification::topLeft, 3);
    g.setColour(Col::muted);
    for (auto* e : { &modulation, &delay, &reverb })
    {
        const float x = (float) e->getX() - 10.0f, y = (float) getHeight() * 0.5f;
        juce::Path p;
        p.addTriangle(x, y - 5.0f, x + 6.0f, y, x, y + 5.0f);
        g.fillPath(p);
    }
}

void FxSectionComponent::resized()
{
    auto r = getLocalBounds();
    order.setBounds(10, 76, 116, 24);
    r.removeFromLeft(140);
    Effect* const orders[4][3] = { { &modulation, &delay, &reverb }, { &delay, &modulation, &reverb }, { &modulation, &reverb, &delay }, { &reverb, &delay, &modulation } };
    constexpr int gap = 14;
    const int w = (r.getWidth() - 2 * gap) / 3;
    for (auto* e : orders[juce::jlimit(0, 3, shownOrder)])
    {
        e->setBounds(r.removeFromLeft(w));
        r.removeFromLeft(gap);
    }
}

void FxSectionComponent::tick()
{
    auto& s = processor.getAPVTS();
    if (const int now = (int) get(s, CrossModIDs::fxRoutingOrder); now != shownOrder)
    {
        shownOrder = now;
        resized();
        repaint();
    }
    if (synced != isOn(s, CrossModIDs::delayFxSync))
        attachDelayTime();
    const auto show = [&](Effect& e, const juce::ParameterID& amount, ModDestination d)
    {
        const bool on = get(s, amount) > 0.001f || !Routes::to(s, d).empty();
        if (std::exchange(e.on, on) != on)
            e.repaint();
        for (int i = 0; i < 3; ++i)
            e.knobs[i].setInUse(on && !(&e == &modulation && i == 2 && get(s, CrossModIDs::modFxType) > 2.5f));
    };
    show(modulation, CrossModIDs::modFxMix, ModDestination::ModFxMix);
    show(delay, CrossModIDs::delayFxMix, ModDestination::DelayFxMix);
    show(reverb, CrossModIDs::reverbFxMix, ModDestination::ReverbFxMix);
}
