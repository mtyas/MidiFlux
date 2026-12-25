#pragma once

#include "SplitGraphs.h"

/** One part of a split: how loud it is now, and a button to hear only this part */
class SplitOutput : public juce::Component, private omni::Moving
{
public:
    /** split: as in the slots' source menu. The Listen menu counts one less */
    SplitOutput(omni::State& s, TransientSplitEngine& e, int splitIndex, const juce::String& n, juce::Colour c)
        : state(s), engine(e), split(splitIndex), name(n), colour(c)
    {
        listen.getProperties().set("accentColor", colour.toString());
        listen.setTooltip("Hear only " + n + ", before the effects. Click again to go back");
        listen.onClick = [this] { omni::setOnce(omni::param(state, IDs::listen.getParamID()), isListening() ? 0 : split - 1); };
        addAndMakeVisible(listen);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        listen.setBounds(area.removeFromRight(58).withSizeKeepingCentre(58, juce::jmin(22, area.getHeight())));
        area.removeFromRight(8);
        nameArea = area.removeFromLeft(74);
        meterArea = area.withSizeKeepingCentre(area.getWidth(), 9);
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(colour);
        g.setFont(omni::bold(11.5f));
        g.drawFittedText(name, nameArea, juce::Justification::centredLeft, 1, 0.8f);
        omni::meter(g, meterArea.toFloat(), engine.getDisplay().getSplitLevel(split), colour);
    }

private:
    bool isListening() const { return juce::roundToInt(omni::get(state, IDs::listen.getParamID())) == split - 1; }

    void tick() override
    {
        if (!isShowing())
            return;
        listen.setToggleState(isListening(), juce::dontSendNotification);
        repaint(meterArea.expanded(2));
    }

    omni::State& state;
    TransientSplitEngine& engine;
    const int split;
    const juce::String name;
    const juce::Colour colour;
    juce::TextButton listen { "LISTEN" };
    juce::Rectangle<int> nameArea, meterArea;
};

/** The layout all the split pages share: what it does, the pictures, then the knobs on the left and the results on the right */
class SplitPage : public juce::Component
{
public:
    SplitPage(omni::State& s, TransientSplitEngine& e, const juce::String& pageTitle, const juce::String& explanation)
        : state(s), engine(e), title(pageTitle), hint(explanation) {}

    void paint(juce::Graphics& g) override
    {
        auto top = getLocalBounds().removeFromTop(topHeight).withTrimmedLeft(4);
        const auto font = omni::bold(14.0f);
        g.setColour(TransientLookAndFeel::textBright);
        g.setFont(font);
        const int width = juce::roundToInt(juce::GlyphArrangement::getStringWidth(font, title)) + 14;
        g.drawText(title, top.removeFromLeft(width), juce::Justification::centredLeft);
        g.setColour(TransientLookAndFeel::textMuted);
        g.setFont(omni::plain(12.0f));
        g.drawText(hint, top, juce::Justification::centredLeft);
        for (const auto& c : cards)
            omni::card(g, c);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto top = area.removeFromTop(topHeight);
        for (auto* c : extras)
        {
            c->setBounds(top.removeFromRight(c->getWidth() > 0 ? c->getWidth() : 120).reduced(0, 2));
            top.removeFromRight(8);
        }
        area.removeFromTop(4);
        cards.clear();
        auto bottom = area.removeFromBottom(bottomHeight);
        area.removeFromBottom(8);
        if (side != nullptr)
        {
            side->setBounds(area.removeFromRight(juce::roundToInt(static_cast<float>(area.getWidth()) * sideShare)));
            area.removeFromRight(8);
        }
        if (graph != nullptr)
            graph->setBounds(area);
        layOutBottom(bottom);
    }

protected:
    virtual void layOutBottom(juce::Rectangle<int> area)
    {
        auto right = area.removeFromRight(juce::roundToInt(static_cast<float>(area.getWidth()) * 0.36f));
        area.removeFromRight(8);
        cards = { area, right };
        placeKnobs(area.reduced(12, 14), knobs);
        right.reduce(16, 14);
        const int row = juce::jmin(40, right.getHeight() / juce::jmax(1, outputs.size()));
        auto rows = right.withSizeKeepingCentre(right.getWidth(), row * outputs.size());
        for (auto* o : outputs)
            o->setBounds(rows.removeFromTop(row));
    }

    template <typename Knobs>
    static void placeKnobs(juce::Rectangle<int> area, const Knobs& list, int widest = 140)
    {
        const int count = static_cast<int>(list.size());
        if (count == 0)
            return;
        const int width = juce::jmin(widest, area.getWidth() / count);
        area = area.withSizeKeepingCentre(width * count, juce::jmin(130, area.getHeight()));
        for (auto* k : list)
            k->setBounds(area.removeFromLeft(width).reduced(2, 0));
    }

    OmniKnob* addKnob(const juce::String& name, juce::Colour colour, omni::Unit unit, const juce::ParameterID& id, const juce::String& help, ModDest dest = ModDest::None)
    {
        auto* knob = knobs.add(new OmniKnob(name, colour, unit));
        knob->attach(state, id.getParamID(), &engine, dest);
        knob->setTooltip(help);
        addAndMakeVisible(knob);
        return knob;
    }

    SplitOutput* addOutput(int split, const juce::String& name, juce::Colour colour)
    {
        auto* o = outputs.add(new SplitOutput(state, engine, split, name, colour));
        addAndMakeVisible(o);
        return o;
    }

    void setGraphs(std::unique_ptr<OmniGraph> mainGraph, std::unique_ptr<OmniGraph> sideGraph, float share = 0.34f)
    {
        graph = std::move(mainGraph);
        side = std::move(sideGraph);
        sideShare = share;
        addAndMakeVisible(*graph);
        if (side != nullptr)
            addAndMakeVisible(*side);
    }

    static constexpr int topHeight = 26;
    omni::State& state;
    TransientSplitEngine& engine;
    juce::String title, hint;
    juce::OwnedArray<OmniKnob> knobs;
    juce::OwnedArray<SplitOutput> outputs;
    std::unique_ptr<OmniGraph> graph, side;
    float sideShare = 0.34f;
    int bottomHeight = 200;
    std::vector<juce::Component*> extras; // right of the title
    std::vector<juce::Rectangle<int>> cards;
};
