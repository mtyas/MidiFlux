#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../CrossModProcessor.h"

/** An envelope to drag into shape, with a dot for every voice that is playing */
class EnvelopeGraph : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    /** Which envelope: 0 = amp, 1 = filter, 2 = mod */
    EnvelopeGraph(CrossModProcessor& p, int envelopeToShow, juce::Colour c) : processor(p), envelope(envelopeToShow), colour(c)
    {
        const juce::ParameterID ids[3][4] = {
            { CrossModIDs::ampAttack, CrossModIDs::ampDecay, CrossModIDs::ampSustain, CrossModIDs::ampRelease },
            { CrossModIDs::filterAttack, CrossModIDs::filterDecay, CrossModIDs::filterSustain, CrossModIDs::filterRelease },
            { CrossModIDs::modAttack, CrossModIDs::modDecay, CrossModIDs::modSustain, CrossModIDs::modRelease } };
        for (size_t i = 0; i < 4; ++i)
        {
            params[i] = p.getAPVTS().getParameter(ids[envelope][i].getParamID());
            attachments[i] = std::make_unique<juce::ParameterAttachment>(*params[i], [this](float) { repaint(); }, &p.getUndoManager());
        }
        setTitle(juce::StringArray { "Amp", "Filter", "Mod" }[envelope] + " envelope");
        setTooltip("Drag the three points: attack, decay and sustain, release. Double-click one to reset it. The dots are the voices that are playing");
        startTimerHz(30);
    }

    ~EnvelopeGraph() override { endDrag(); }

    /** Where the points are: the end of the attack, of the decay, and of the release */
    juce::Point<float> getHandle(int i) const
    {
        const auto area = getArea();
        const float attack = area.getX() + width(0), decay = attack + width(1);
        if (i == 0) return { attack, area.getY() };
        if (i == 1) return { decay, yOf(sustain()) };
        return { decay + hold() + width(3), area.getBottom() };
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(juce::Colour(0xff0d1110));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 4.0f);
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 4.0f, 1.0f);

        const auto area = getArea();
        const float s = sustain();
        juce::Path line;
        line.startNewSubPath(area.getX(), area.getBottom());
        constexpr int steps = 24;
        for (int stage : { 0, 1, 3 })
        {
            const float start = startOf(stage);
            for (int i = stage == 3 ? 0 : 1; i <= steps; ++i)
            {
                const float u = (float) i / (float) steps;
                line.lineTo(start + u * width(stage), yOf(levelAt(stage, u, s)));
            }
        }
        auto fill = line;
        fill.lineTo(area.getX(), area.getBottom());
        fill.closeSubPath();
        g.setColour(colour.withAlpha(0.14f));
        g.fillPath(fill);
        g.setColour(colour.withAlpha(0.85f));
        g.strokePath(line, juce::PathStrokeType(1.6f));

        for (int i = 0; i < 3; ++i)
        {
            const float size = i == active ? 9.0f : 6.0f;
            g.setColour(i == active ? juce::Colours::white : colour);
            g.fillEllipse(juce::Rectangle<float>(size, size).withCentre(getHandle(i)));
        }

        for (int voice = 0; voice < CrossModEngine::NUM_VOICES; ++voice)
        {
            const auto now = processor.getEngine().getEnvelopeState(voice, envelope);
            if (now.state == Envelope::State::Idle)
                continue;
            const auto dot = juce::Rectangle<float>(5.0f, 5.0f).withCentre({ xOf(now), yOf(now.level) });
            g.setColour(juce::Colours::white.withAlpha(0.9f));
            g.fillEllipse(dot);
        }
    }

    void mouseMove(const juce::MouseEvent& e) override { setActive(nearest(e.position)); }
    void mouseExit(const juce::MouseEvent&) override { if (!dragging) setActive(-1); }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        setActive(nearest(e.position));
        offset = getHandle(active) - e.position;
        dragging = true;
        for (const int p : parametersOf(active))
            attachments[(size_t) p]->beginGesture();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!dragging)
            return;
        const auto area = getArea();
        const auto at = e.position + offset;
        const int stage = active == 2 ? 3 : active;
        const float along = (at.x - startOf(stage)) / (area.getWidth() * share(stage));
        set(stage, along);
        if (active == 1)
            set(2, (area.getBottom() - at.y) / area.getHeight());
    }

    void mouseUp(const juce::MouseEvent&) override { endDrag(); }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        endDrag();
        for (const int p : parametersOf(nearest(e.position)))
            attachments[(size_t) p]->setValueAsCompleteGesture(params[(size_t) p]->convertFrom0to1(params[(size_t) p]->getDefaultValue()));
    }

private:
    static float share(int stage) { return stage == 3 ? 0.32f : 0.28f; }
    static std::vector<int> parametersOf(int handle) { return handle == 0 ? std::vector<int> { 0 } : handle == 1 ? std::vector<int> { 1, 2 } : std::vector<int> { 3 }; }

    juce::Rectangle<float> getArea() const { return getLocalBounds().toFloat().reduced(7.0f, 8.0f); }
    float sustain() const { return params[2]->convertFrom0to1(params[2]->getValue()); }
    float width(int stage) const { return getArea().getWidth() * share(stage) * params[(size_t) stage]->getValue(); }
    float hold() const { return getArea().getWidth() * 0.12f; }
    float yOf(float level) const { return getArea().getBottom() - juce::jlimit(0.0f, 1.0f, level) * getArea().getHeight(); }

    float startOf(int stage) const
    {
        float x = getArea().getX();
        if (stage > 0) x += width(0);
        if (stage > 1) x += width(1) + hold();
        return x;
    }

    // The curves of Envelope: u goes from 0 to 1 along a stage
    static constexpr float attackEnd = 2.3979f, tail = 5.0f; // time constants
    static float levelAt(int stage, float u, float s)
    {
        if (stage == 0) return 1.1f * (1.0f - std::exp(-attackEnd * u));
        if (stage == 1) return u >= 1.0f ? s : s + (1.0f - s) * std::exp(-tail * u);
        return u >= 1.0f ? 0.0f : s * std::exp(-tail * u);
    }

    /** Where a voice is on the line, going by its level */
    float xOf(const CrossModEngine::EnvelopeState& now) const
    {
        const float s = sustain();
        const auto along = [](float part, float constants) { return juce::jlimit(0.0f, 1.0f, -std::log(juce::jlimit(1.0e-6f, 1.0f, part)) / constants); };
        switch (now.state)
        {
            case Envelope::State::Attack:  return startOf(0) + width(0) * along(1.0f - now.level / 1.1f, attackEnd);
            case Envelope::State::Decay:   return startOf(1) + width(1) * along((now.level - s) / juce::jmax(1.0e-4f, 1.0f - s), tail);
            case Envelope::State::Sustain: return startOf(3) - hold() * 0.5f;
            default:                       return startOf(3) + width(3) * along(now.level / juce::jmax(1.0e-4f, s), tail);
        }
    }

    int nearest(juce::Point<float> p) const
    {
        int best = 0;
        for (int i = 1; i < 3; ++i)
            if (getHandle(i).getDistanceFrom(p) < getHandle(best).getDistanceFrom(p)) best = i;
        return best;
    }

    void set(int parameter, float normalised)
    {
        auto* p = params[(size_t) parameter];
        attachments[(size_t) parameter]->setValueAsPartOfGesture(p->convertFrom0to1(juce::jlimit(0.0f, 1.0f, normalised)));
    }

    void setActive(int handle)
    {
        if (std::exchange(active, handle) != handle)
            repaint();
    }

    void endDrag()
    {
        if (!std::exchange(dragging, false))
            return;
        for (const int p : parametersOf(active))
            attachments[(size_t) p]->endGesture();
    }

    void timerCallback() override
    {
        const bool playing = processor.getEngine().getActiveVoiceMask() != 0;
        if (playing || wasPlaying)
            repaint();
        wasPlaying = playing;
    }

    CrossModProcessor& processor;
    const int envelope;
    const juce::Colour colour;
    std::array<juce::RangedAudioParameter*, 4> params {};
    std::array<std::unique_ptr<juce::ParameterAttachment>, 4> attachments;
    juce::Point<float> offset;
    int active = -1;
    bool dragging = false, wasPlaying = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EnvelopeGraph)
};
