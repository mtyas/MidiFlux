#pragma once

#include "CrossModKnob.h"

/** The filter's curve. Drag it sideways for the cutoff and up or down for the resonance; the arrow below is how far the
    filter envelope moves it. The blue curve is the filter as it is now, with all its modulation */
class FilterGraph : public juce::Component, public juce::SettableTooltipClient, private cm::Moving
{
public:
    FilterGraph(CrossModProcessor& p, CrossModKnob& c, CrossModKnob& r, CrossModKnob& e) : processor(p), cutoff(c), resonance(r), envelope(e)
    {
        setTitle("Filter curve");
        setTooltip("Drag sideways for the cutoff, up or down for the resonance (Shift: fine). Drag the arrow below for the filter envelope's amount. Blue: where the filter is now");
    }

    void paint(juce::Graphics& g) override
    {
        const auto all = getLocalBounds().toFloat();
        cm::Look::drawWell(g, all);
        const auto area = getArea();
        for (const int hz : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 })
        {
            g.setColour(cm::Col::edge.withAlpha(0.7f));
            g.fillRect(xOf((float) hz), all.getY() + 1.0f, 1.0f, area.getBottom() - all.getY() - 1.0f);
        }
        g.setColour(cm::Col::edge);
        g.fillRect(area.getX(), yOf(1.0f), area.getWidth(), 1.0f);

        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(all.reduced(1.5f).withBottom(area.getBottom()).toNearestInt());
        const auto curve = makeCurve(shown.cutoff, shown.resonance);
        auto fill = curve;
        fill.lineTo(area.getRight(), area.getBottom() + 4.0f);
        fill.lineTo(area.getX(), area.getBottom() + 4.0f);
        fill.closeSubPath();
        g.setColour(cm::Col::amber.withAlpha(0.13f));
        g.fillPath(fill);
        if (shown.liveCutoff > 0.0f)
        {
            g.setColour(cm::Col::blue.withAlpha(0.9f));
            g.strokePath(makeCurve(shown.liveCutoff, shown.liveResonance), juce::PathStrokeType(1.3f));
        }
        g.setColour(cm::Col::amber);
        g.strokePath(curve, juce::PathStrokeType(1.8f));
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        const float y = (float) getHeight() - 8.0f, from = xOf(shown.cutoff), to = xOf(targetOf(shown.amount));
        const bool hot = part == Part::arrow;
        g.setColour(cm::Col::muted);
        g.fillEllipse(juce::Rectangle<float>(4.0f, 4.0f).withCentre({ from, y }));
        g.setColour(hot ? cm::Col::text : cm::Col::muted);
        g.drawLine(from, y, to, y, 1.4f);
        juce::Path head;
        const float way = shown.amount < 0.0f ? -1.0f : 1.0f, size = hot ? 6.0f : 5.0f;
        head.addTriangle(to + way * size, y, to - way * 2.0f, y - size, to - way * 2.0f, y + size);
        g.fillPath(head);
        g.setColour(part == Part::curve ? cm::Col::text : cm::Col::amber);
        const float d = part == Part::curve ? 10.0f : 7.0f;
        g.fillEllipse(juce::Rectangle<float>(d, d).withCentre(getHandle()));
    }

    void mouseMove(const juce::MouseEvent& e) override { setPart(partAt(e.position)); }
    void mouseExit(const juce::MouseEvent&) override { if (!dragging) setPart(Part::none); }

    void mouseDown(const juce::MouseEvent& e) override
    {
        setPart(partAt(e.position));
        if (e.mods.isPopupMenu())
        {
            (part == Part::arrow ? envelope : cutoff).showMenu();
            return;
        }
        dragging = true;
        last = e.position;
        amount = (float) envelope.getValue();
        if (part == Part::arrow)
            envelope.beginTurn();
        else
        {
            cutoff.beginTurn();
            resonance.beginTurn();
            octave = std::log2((float) cutoff.getValue());
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!dragging)
            return;
        const float speed = e.mods.isShiftDown() ? 0.15f : 1.0f;
        const auto moved = (e.position - last) * speed;
        last = e.position;
        const float octaves = moved.x / getArea().getWidth() * std::log2(1000.0f);
        if (part == Part::arrow)
        {
            amount = juce::jlimit(-1.0f, 1.0f, amount + octaves / 5.0f);
            envelope.setValue(amount, juce::sendNotificationSync);
            return;
        }
        octave = juce::jlimit(std::log2(20.0f), std::log2(20000.0f), octave + octaves);
        cutoff.setValue(std::exp2(octave), juce::sendNotificationSync);
        resonance.turn(-moved.y / (double) (getHeight() * 1.2));
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        dragging = false;
        for (auto* k : { &cutoff, &resonance, &envelope })
            k->endTurn();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (partAt(e.position) == Part::arrow)
            envelope.reset();
        else
        {
            cutoff.reset();
            resonance.reset();
        }
    }

private:
    enum class Part { none, curve, arrow };
    struct Shown
    {
        float cutoff = 1000.0f, resonance = 0.0f, amount = 0.0f, liveCutoff = 0.0f, liveResonance = 0.0f;
        int model = 0, type = 0;
        bool operator==(const Shown& o) const
        {
            return cutoff == o.cutoff && resonance == o.resonance && amount == o.amount && liveCutoff == o.liveCutoff && liveResonance == o.liveResonance && model == o.model && type == o.type;
        }
    };

    juce::Rectangle<float> getArea() const { return getLocalBounds().toFloat().reduced(6.0f, 5.0f).withTrimmedBottom(11.0f); }
    float xOf(float hz) const { return getArea().getX() + getArea().getWidth() * juce::jlimit(0.0f, 1.0f, std::log2(hz / 20.0f) / std::log2(1000.0f)); }
    float yOf(float gain) const
    {
        constexpr float top = 24.0f, bottom = -42.0f;
        const float db = 20.0f * std::log10(juce::jmax(1.0e-4f, gain));
        return getArea().getY() + getArea().getHeight() * (top - db) / (top - bottom);
    }
    float targetOf(float a) const { return shown.cutoff * std::exp2(a * 5.0f); }
    float gainAt(float hz, float c, float r) const
    {
        return VintageFilter::getResponse((FilterModel) shown.model, (FilterType) shown.type, c, r, processor.getEngine().getSampleRate(), hz);
    }
    juce::Point<float> getHandle() const
    {
        const auto area = getArea();
        return { xOf(shown.cutoff), juce::jlimit(area.getY() + 2.0f, area.getBottom() - 4.0f, yOf(gainAt(shown.cutoff, shown.cutoff, shown.resonance))) };
    }

    juce::Path makeCurve(float c, float r) const
    {
        const auto area = getArea();
        juce::Path p;
        const float step = shown.model == (int) FilterModel::Comb ? 0.5f : 1.5f;
        for (float x = 0.0f; x <= area.getWidth(); x += step)
        {
            const float y = juce::jlimit(-10.0f, (float) getHeight() + 10.0f, yOf(gainAt(20.0f * std::exp2(x / area.getWidth() * std::log2(1000.0f)), c, r)));
            if (x == 0.0f) p.startNewSubPath(area.getX(), y); else p.lineTo(area.getX() + x, y);
        }
        return p;
    }

    Part partAt(juce::Point<float> p) const { return p.y > (float) getHeight() - 15.0f ? Part::arrow : Part::curve; }
    void setPart(Part now)
    {
        if (std::exchange(part, now) != now)
            repaint();
    }

    void tick() override
    {
        if (!isShowing())
            return;
        auto& state = processor.getAPVTS();
        auto& engine = processor.getEngine();
        Shown now;
        now.cutoff = cm::get(state, CrossModIDs::filterCutoff);
        now.resonance = cm::get(state, CrossModIDs::filterResonance);
        now.amount = cm::get(state, CrossModIDs::filterEnvAmt);
        now.model = (int) cm::get(state, CrossModIDs::filterModel);
        now.type = (int) cm::get(state, CrossModIDs::filterType);
        const float live = engine.getShownCutoff();
        now.liveResonance = juce::jlimit(0.0f, 1.0f, now.resonance + engine.getShownOffset(ModDestination::FilterResonance));
        if (live > 0.0f && (std::abs(std::log2(live / now.cutoff)) > 0.03f || std::abs(now.liveResonance - now.resonance) > 0.01f))
            now.liveCutoff = live;
        else
            now.liveResonance = 0.0f;
        if (now == shown)
            return;
        shown = now;
        repaint();
    }

    CrossModProcessor& processor;
    CrossModKnob &cutoff, &resonance, &envelope;
    Shown shown;
    Part part = Part::none;
    bool dragging = false;
    juce::Point<float> last;
    float octave = 10.0f, amount = 0.0f;
};
