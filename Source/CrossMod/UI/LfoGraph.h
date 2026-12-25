#pragma once

#include "CrossModKnob.h"
#include <deque>

/** One LFO: its shape with a dot where it is now. Drag up or down for the rate */
class LfoGraph : public juce::Component, public juce::SettableTooltipClient, private cm::Moving
{
public:
    LfoGraph(CrossModProcessor& p, int lfoToShow, CrossModKnob& rateKnob) : processor(p), lfo(lfoToShow), rate(rateKnob)
    {
        setTitle("LFO " + juce::String(lfo + 1));
        setTooltip("Drag up or down for the rate (Shift: fine)");
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    }

    void paint(juce::Graphics& g) override
    {
        cm::Look::drawWell(g, getLocalBounds().toFloat());
        const auto area = getLocalBounds().toFloat().reduced(6.0f, 8.0f);
        g.setColour(cm::Col::edge);
        g.fillRect(area.getX(), area.getCentreY(), area.getWidth(), 1.0f);
        const auto yOf = [&](float v) { return area.getCentreY() - juce::jlimit(-1.0f, 1.0f, v) * area.getHeight() * 0.5f; };
        juce::Path line;
        juce::Point<float> dot;
        if (shape == LFOShape::SampleAndHold)
        {
            // Nobody knows what comes next: show what came out
            const float step = area.getWidth() / (float) (historySize - 1);
            for (size_t i = 0; i < history.size(); ++i)
            {
                dot = { area.getRight() - step * (float) (history.size() - 1 - i), yOf(history[i]) };
                if (i == 0) line.startNewSubPath(dot); else line.lineTo(dot);
            }
        }
        else
        {
            for (float x = 0.0f; x <= area.getWidth(); x += 1.0f)
            {
                const juce::Point<float> point(area.getX() + x, yOf(valueAt(x / area.getWidth())));
                if (x == 0.0f) line.startNewSubPath(point); else line.lineTo(point);
            }
            dot = { area.getX() + phase * area.getWidth(), yOf(valueAt(phase)) };
        }
        g.setColour(cm::Col::amber);
        g.strokePath(line, juce::PathStrokeType(1.6f));
        g.setColour(cm::Col::blue.brighter(0.6f));
        if (tooFast)
            g.fillRect(area.getRight() - 1.0f, yOf(1.0f), 2.0f, area.getHeight());
        else
            g.fillEllipse(juce::Rectangle<float>(6.0f, 6.0f).withCentre(dot));
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            rate.showMenu();
            return;
        }
        last = e.position.y;
        rate.beginTurn();
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        rate.turn((last - e.position.y) / (e.mods.isShiftDown() ? 1800.0 : 220.0));
        last = e.position.y;
    }
    void mouseUp(const juce::MouseEvent&) override { rate.endTurn(); }
    void mouseDoubleClick(const juce::MouseEvent&) override { rate.reset(); }

private:
    static constexpr size_t historySize = 90; // three seconds

    float valueAt(float p) const
    {
        switch (shape)
        {
            case LFOShape::Triangle: return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
            case LFOShape::SawUp:    return 2.0f * p - 1.0f;
            case LFOShape::SawDown:  return 1.0f - 2.0f * p;
            case LFOShape::Square:   return p < 0.5f ? 1.0f : -1.0f;
            default:                 return std::sin(p * juce::MathConstants<float>::twoPi);
        }
    }

    void tick() override
    {
        if (!isShowing())
            return;
        auto& state = processor.getAPVTS();
        const auto& engine = processor.getEngine();
        const auto nowShape = (LFOShape) (int) cm::get(state, lfo == 0 ? CrossModIDs::lfo1Shape : CrossModIDs::lfo2Shape);
        const bool nowFast = !cm::isOn(state, lfo == 0 ? CrossModIDs::lfo1Sync : CrossModIDs::lfo2Sync)
                             && cm::get(state, lfo == 0 ? CrossModIDs::lfo1Rate : CrossModIDs::lfo2Rate) > 14.0f;
        const float nowPhase = engine.getLfoPhase(lfo);
        const bool moved = nowPhase != phase;
        if (nowShape == LFOShape::SampleAndHold && moved)
        {
            history.push_back(lfo == 0 ? engine.getLfo1Output() : engine.getLfo2Output());
            while (history.size() > historySize)
                history.pop_front();
        }
        if (nowShape != shape || nowFast != tooFast || (moved && (!nowFast || nowShape == LFOShape::SampleAndHold)))
            repaint();
        shape = nowShape;
        tooFast = nowFast;
        phase = nowPhase;
    }

    CrossModProcessor& processor;
    const int lfo;
    CrossModKnob& rate;
    LFOShape shape = LFOShape::Sine;
    float phase = 0.0f, last = 0.0f;
    bool tooFast = false;
    std::deque<float> history;
};
