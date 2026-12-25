#pragma once

#include "OmniGraph.h"

/** Two turns of an LFO as it really comes out, with the place where it is now. Drag the dot: across is the speed, up is the smoothing */
class LfoGraph : public OmniGraph
{
public:
    LfoGraph(omni::State& s, TransientSplitEngine& e, int i, OmniKnob* rateKnob) : OmniGraph(s), engine(e), index(i), knob(rateKnob), id("lfo" + juce::String(i + 1)) {}

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().reduced(10.0f, 10.0f); }
    juce::RangedAudioParameter* p(const char* what) const { return state.getParameter(ids(what)); }
    bool isSynced() const { return omni::get(state, ids("sync")) > 0.5f; }

    void draw(juce::Graphics& g) override
    {
        const auto colour = omni::sourceColour(1 + index);
        g.setColour(juce::Colour(0xff1b212d));
        g.drawHorizontalLine(juce::roundToInt(plot.getCentreY()), plot.getX(), plot.getRight());
        g.drawVerticalLine(juce::roundToInt(plot.getCentreX()), plot.getY(), plot.getBottom());

        const int shape = juce::roundToInt(omni::get(state, ids("wave")));
        const float smooth = omni::get(state, ids("smooth"));
        double hz = juce::jmax(0.01f, omni::get(state, ids("rate")));
        if (isSynced())
        {
            static constexpr double beats[] = { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };
            hz = engine.getDisplay().getBpm() / 60.0 / beats[juce::jlimit(0, 8, juce::roundToInt(omni::get(state, ids("subdiv"))))];
        }
        constexpr int points = 200; // of one turn
        const double slew = smooth > 0.001f ? std::exp(-1.0 / (0.001 * std::pow(2000.0, smooth) * hz * points)) : 0.0;
        std::array<float, points * 2> ys {};
        double y = 0.0;
        for (int i = 0; i < points * 6; ++i) // the first turns only settle the smoothing
        {
            const float phase = static_cast<float>(i % points) / points;
            y = slew * y + (1.0 - slew) * wave(shape, phase, i / points);
            if (i >= points * 4)
                ys[static_cast<size_t>(i - points * 4)] = static_cast<float>(y);
        }
        juce::Path path;
        for (size_t i = 0; i < ys.size(); ++i)
        {
            const juce::Point<float> at(plot.getX() + plot.getWidth() * static_cast<float>(i) / static_cast<float>(ys.size() - 1), yOf(ys[i]));
            if (i == 0)
                path.startNewSubPath(at);
            else
                path.lineTo(at);
        }
        g.setColour(colour);
        g.strokePath(path, juce::PathStrokeType(1.8f));

        auto& mod = engine.getModEngine();
        const float phase = (index == 0 ? mod.getLFO1() : index == 1 ? mod.getLFO2() : mod.getLFO3()).getPhase();
        const float x = plot.getX() + plot.getWidth() * phase * 0.5f;
        g.setColour(juce::Colours::white.withAlpha(0.35f));
        g.drawVerticalLine(juce::roundToInt(x), plot.getY(), plot.getBottom());
        g.setColour(juce::Colours::white);
        g.fillEllipse(juce::Rectangle<float>(7.0f, 7.0f).withCentre({ x, yOf(mod.getSourceValue(1 + index)) }));
    }

    void addHandles(std::vector<Handle>& out) override
    {
        auto* speed = p(isSynced() ? "subdiv" : "rate");
        auto* smooth = p("smooth");
        Handle h;
        h.name = "Speed / Smooth";
        h.colour = omni::sourceColour(1 + index);
        h.readout = (isSynced() ? speed->getCurrentValueAsText() : omni::text(omni::get(state, ids("rate")), omni::Unit::Hz)) + "  /  " + omni::text(smooth->getValue(), omni::Unit::percent);
        h.position = { plot.getX() + speed->getValue() * plot.getWidth(), plot.getBottom() - smooth->getValue() * plot.getHeight() };
        h.params = { speed, smooth };
        h.knob = knob;
        h.move = [this, speed, smooth](juce::Point<float> at)
        {
            speed->setValueNotifyingHost((at.x - plot.getX()) / plot.getWidth());
            smooth->setValueNotifyingHost((plot.getBottom() - at.y) / plot.getHeight());
        };
        out.push_back(std::move(h));
    }

private:
    juce::String ids(const char* what) const
    {
        const juce::ParameterID all[3][5] = { { IDs::lfo1Wave, IDs::lfo1Rate, IDs::lfo1Sync, IDs::lfo1Subdiv, IDs::lfo1Smooth },
                                              { IDs::lfo2Wave, IDs::lfo2Rate, IDs::lfo2Sync, IDs::lfo2Subdiv, IDs::lfo2Smooth },
                                              { IDs::lfo3Wave, IDs::lfo3Rate, IDs::lfo3Sync, IDs::lfo3Subdiv, IDs::lfo3Smooth } };
        static const juce::StringArray names { "wave", "rate", "sync", "subdiv", "smooth" };
        return all[index][names.indexOf(what)].getParamID();
    }

    float yOf(float v) const { return plot.getCentreY() - v * plot.getHeight() * 0.44f; }

    static float wave(int shape, float phase, int turn)
    {
        static constexpr float steps[] = { 0.7f, -0.35f, 0.15f, -0.8f, 0.45f, -0.1f, 0.7f };
        const float a = steps[turn % 7], b = steps[(turn + 1) % 7];
        switch (shape)
        {
            case 0:  return std::sin(phase * juce::MathConstants<float>::twoPi);
            case 1:  return phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase;
            case 2:  return 2.0f * phase - 1.0f;
            case 3:  return phase < 0.5f ? 1.0f : -1.0f;
            case 4:  return b;
            default: return a + (b - a) * (0.5f - 0.5f * std::cos(phase * juce::MathConstants<float>::pi));
        }
    }

    TransientSplitEngine& engine;
    const int index;
    OmniKnob* knob;
    const juce::String id;
};

/** Left: how fast a follower rises and falls, with a dot for each. Right: what it has just done */
class FollowerGraph : public OmniGraph
{
public:
    FollowerGraph(omni::State& s, TransientSplitEngine& e, int i, const juce::ParameterID& attack, const juce::ParameterID& release, OmniKnob* attackK, OmniKnob* releaseK)
        : OmniGraph(s), engine(e), index(i), attackId(attack), releaseId(release), attackKnob(attackK), releaseKnob(releaseK) {}

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().reduced(10.0f, 10.0f); }

    bool wantsRepaint() override
    {
        newest = (newest + 1) % history.size();
        history[newest] = engine.getDisplay().isRunning() ? engine.getModEngine().getSourceValue(4 + index) : 0.0f;
        return true;
    }

    float split() const { return plot.getX() + plot.getWidth() * 0.44f; }
    float top() const { return plot.getX() + (split() - plot.getX()) * 0.42f * parameter(attackId)->getValue(); }
    float end() const { return top() + (split() - plot.getX()) * (0.04f + 0.52f * parameter(releaseId)->getValue()); }

    void draw(juce::Graphics& g) override
    {
        const auto colour = omni::sourceColour(4 + index);
        g.setColour(juce::Colour(0xff232b39));
        g.drawVerticalLine(juce::roundToInt(split() + 6.0f), plot.getY(), plot.getBottom());
        juce::Path shape;
        shape.startNewSubPath(plot.getBottomLeft());
        shape.quadraticTo(plot.getX() + (top() - plot.getX()) * 0.35f, plot.getY(), top(), plot.getY());
        shape.quadraticTo(top() + (end() - top()) * 0.3f, plot.getBottom(), end(), plot.getBottom());
        g.setColour(colour.withAlpha(0.18f));
        g.fillPath(shape);
        g.setColour(colour);
        g.strokePath(shape, juce::PathStrokeType(1.8f));

        const auto live = plot.withLeft(split() + 12.0f);
        juce::Path line;
        line.startNewSubPath(live.getBottomLeft());
        for (size_t i = 0; i < history.size(); ++i)
            line.lineTo(live.getX() + live.getWidth() * static_cast<float>(i) / static_cast<float>(history.size() - 1),
                        live.getBottom() - juce::jlimit(0.0f, 1.0f, history[(newest + 1 + i) % history.size()]) * live.getHeight());
        line.lineTo(live.getBottomRight());
        line.closeSubPath();
        g.setColour(colour.withAlpha(0.25f));
        g.fillPath(line);
        g.setColour(colour);
        g.strokePath(line, juce::PathStrokeType(1.3f));
    }

    void addHandles(std::vector<Handle>& out) override
    {
        Handle h;
        h.name = "Attack";
        h.colour = omni::sourceColour(4 + index);
        h.readout = omni::text(value(attackId), omni::Unit::ms);
        h.position = { top(), plot.getY() };
        h.params = { parameter(attackId) };
        h.knob = attackKnob;
        h.move = [this](juce::Point<float> p) { parameter(attackId)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, (p.x - plot.getX()) / ((split() - plot.getX()) * 0.42f))); };
        out.push_back(h);
        h.name = "Release";
        h.readout = omni::text(value(releaseId), omni::Unit::ms);
        h.position = { end(), plot.getBottom() };
        h.params = { parameter(releaseId) };
        h.knob = releaseKnob;
        h.move = [this](juce::Point<float> p) { parameter(releaseId)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, ((p.x - top()) / (split() - plot.getX()) - 0.04f) / 0.52f)); };
        out.push_back(h);
    }

private:
    TransientSplitEngine& engine;
    const int index;
    const juce::ParameterID attackId, releaseId;
    OmniKnob *attackKnob, *releaseKnob;
    std::array<float, 90> history {};
    size_t newest = 0;
};

/** The loop of bits in a Turing machine, and the voltage it makes. Drag the line for the length of the loop */
class TuringGraph : public OmniGraph
{
public:
    TuringGraph(omni::State& s, TransientSplitEngine& e, int i, const juce::ParameterID& length) : OmniGraph(s), engine(e), index(i), lengthId(length) {}

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().reduced(10.0f, 9.0f); }
    int length() const { return 4 << juce::jlimit(0, 3, juce::roundToInt(value(lengthId))); }

    bool wantsRepaint() override
    {
        newest = (newest + 1) % history.size();
        history[newest] = engine.getModEngine().getSourceValue(7 + index);
        return true;
    }

    void draw(juce::Graphics& g) override
    {
        const auto colour = omni::sourceColour(7 + index);
        auto& mod = engine.getModEngine();
        const auto bits = index == 0 ? mod.getTuring1Reg() : mod.getTuring2Reg();
        auto cells = plot.withHeight(22.0f);
        const float width = cells.getWidth() / 32.0f;
        for (int i = 0; i < 32; ++i)
        {
            const auto cell = cells.removeFromLeft(width).reduced(0.8f, 0.0f);
            const bool used = i < length();
            g.setColour(!used ? juce::Colour(0xff141821) : ((bits >> i) & 1u) != 0 ? colour : juce::Colour(0xff2a3242));
            g.fillRoundedRectangle(cell, 1.5f);
        }
        const auto trace = plot.withTrimmedTop(30.0f);
        g.setColour(juce::Colour(0xff1b212d));
        g.drawHorizontalLine(juce::roundToInt(trace.getCentreY()), trace.getX(), trace.getRight());
        juce::Path line;
        for (size_t i = 0; i < history.size(); ++i)
        {
            const juce::Point<float> at(trace.getX() + trace.getWidth() * static_cast<float>(i) / static_cast<float>(history.size() - 1),
                                        trace.getCentreY() - history[(newest + 1 + i) % history.size()] * trace.getHeight() * 0.46f);
            if (i == 0)
                line.startNewSubPath(at);
            else
                line.lineTo(at);
        }
        g.setColour(colour);
        g.strokePath(line, juce::PathStrokeType(1.5f));
    }

    void addHandles(std::vector<Handle>& out) override
    {
        Handle h;
        h.name = "Length";
        h.colour = juce::Colour(0xfff4f6fa);
        h.shape = Handle::uprightLine;
        h.readout = juce::String(length()) + " steps";
        h.position = { plot.getX() + plot.getWidth() * static_cast<float>(length()) / 32.0f, plot.getY() };
        h.params = { parameter(lengthId) };
        h.move = [this](juce::Point<float> p)
        {
            const float steps = juce::jmax(1.0f, (p.x - plot.getX()) / plot.getWidth() * 32.0f);
            omni::set(parameter(lengthId), juce::jlimit(0, 3, juce::roundToInt(std::log2(steps / 4.0f))));
        };
        out.push_back(std::move(h));
    }

private:
    TransientSplitEngine& engine;
    const int index;
    const juce::ParameterID lengthId;
    std::array<float, 90> history {};
    size_t newest = 0;
};
