#pragma once

#include "CrossModKnob.h"

/** The arpeggiator, the step modulator and the audio input, side by side */
class PatternComponent : public juce::Component, public juce::SettableTooltipClient, private cm::Moving
{
public:
    explicit PatternComponent(CrossModProcessor& p) : processor(p), apvts(p.getAPVTS())
    {
        arpOn.attach(apvts, CrossModIDs::arpOn, "Play the held keys one after the other, in time with the DAW");
        arpHold.attach(apvts, CrossModIDs::arpHold, "Keep playing after the keys are released. The sustain pedal does the same");
        arpMode.attach(apvts, CrossModIDs::arpMode, "The order of the notes");
        arpRate.attach(apvts, CrossModIDs::arpRate, "Length of a step");
        arpOctaves.init(*this, p, CrossModIDs::arpOctaves, "OCTAVES", "How many octaves it climbs");
        arpGate.init(*this, p, CrossModIDs::arpGate, "GATE", "How long each note is held");
        seqDest.attach(apvts, CrossModIDs::seqDest, "What the steps move. The matrix can move the same thing as well");
        seqRate.attach(apvts, CrossModIDs::seqRate, "Length of a step");
        seqAmount.init(*this, p, CrossModIDs::seqAmount, "AMOUNT", "How far the steps move it");
        seqLength.init(*this, p, CrossModIDs::seqLength, "STEPS", "How many steps are played");
        seqGlide.init(*this, p, CrossModIDs::seqGlide, "GLIDE", "Slide from step to step");
        inputGain.init(*this, p, CrossModIDs::inputGain, "SENSITIVITY", "How strongly the input is followed");
        inputAttack.init(*this, p, CrossModIDs::inputAttack, "ATTACK", "How fast it rises");
        inputRelease.init(*this, p, CrossModIDs::inputRelease, "RELEASE", "How fast it falls");
        for (auto* c : std::initializer_list<juce::Component*> { &arpOn, &arpHold, &arpMode, &arpRate, &seqDest, &seqRate })
            addAndMakeVisible(c);
        setTooltip("Draw the steps with the mouse. Right-click or double-click a step for zero");
    }

    ~PatternComponent() override { endGesture(); }

    void resized() override
    {
        arpOn.setBounds(118, 0, 50, 22);
        arpHold.setBounds(172, 0, 60, 22);
        arpMode.setBounds(0, 30, 118, 24);
        arpRate.setBounds(0, 62, 118, 24);
        arpOctaves.setBounds(126, 24, 62, 76);
        arpGate.setBounds(190, 24, 62, 76);
        seqDest.setBounds(middle, 30, 136, 24);
        seqRate.setBounds(middle, 62, 136, 24);
        int x = middle + 142;
        for (auto* k : { &seqAmount, &seqLength, &seqGlide })
        {
            k->setBounds(x, 24, 58, 76);
            x += 58;
        }
        x = right;
        for (auto* k : { &inputGain, &inputAttack, &inputRelease })
        {
            k->setBounds(x, 24, 68, 76);
            x += 68;
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.setFont(cm::Look::bold(11.0f));
        g.setColour(cm::Col::text);
        g.drawText("ARPEGGIATOR", 0, 0, 110, 22, juce::Justification::centredLeft);
        g.drawText("STEP MODULATOR", middle, 0, 130, 22, juce::Justification::centredLeft);
        g.drawText("AUDIO IN", right, 0, 60, 22, juce::Justification::centredLeft);
        g.setColour(cm::Col::edge);
        g.fillRect(middle - 14, 2, 1, getHeight() - 4);
        g.fillRect(right - 14, 2, 1, getHeight() - 4);

        const juce::Rectangle<float> meter((float) right + 62.0f, 8.0f, (float) getWidth() - (float) right - 64.0f, 6.0f);
        g.setColour(cm::Col::well);
        g.fillRoundedRectangle(meter, 3.0f);
        g.setColour(cm::Col::blue);
        g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * level), 3.0f);

        const auto area = getSteps();
        cm::Look::drawWell(g, area);
        const int length = juce::roundToInt(cm::get(apvts, CrossModIDs::seqLength));
        const float w = area.getWidth() / 16.0f;
        g.setColour(cm::Col::controlEdge);
        g.fillRect(area.getX(), area.getCentreY(), area.getWidth(), 1.0f);
        for (int i = 0; i < 16; ++i)
        {
            const float value = shown[(size_t) i], x = area.getX() + w * (float) i, half = area.getHeight() * 0.5f - 2.0f;
            const float top = area.getCentreY() - juce::jmax(0.0f, value) * half;
            g.setColour((cm::get(apvts, CrossModIDs::seqDest) > 0.5f ? cm::Col::amber : cm::Col::muted).withAlpha(i < length ? 0.85f : 0.2f));
            g.fillRect(x + 1.5f, value == 0.0f ? area.getCentreY() - 1.0f : top, w - 3.0f, juce::jmax(2.0f, std::abs(value) * half));
            if (i % 4 == 0 && i > 0)
            {
                g.setColour(cm::Col::edge);
                g.fillRect(x - 0.5f, area.getY() + 1.0f, 1.0f, area.getHeight() - 2.0f);
            }
        }
        // What comes out now
        g.setColour(cm::Col::blue.brighter(0.4f));
        g.fillRect(area.getRight() - 4.0f, area.getCentreY() - step * (area.getHeight() * 0.5f - 3.0f) - 1.5f, 4.0f, 3.0f);
        if (hovered >= 0)
        {
            g.setColour(cm::Col::text);
            g.setFont(cm::Look::plain(11.0f));
            g.drawText(juce::String(hovered + 1) + ":  " + cm::percent(shown[(size_t) hovered]), (int) area.getRight() - 90, 0, 90, 22, juce::Justification::centredRight);
        }
    }

    void mouseMove(const juce::MouseEvent& e) override { setHovered(getSteps().contains(e.position) ? stepAt(e.position.x) : -1); }
    void mouseExit(const juce::MouseEvent&) override { setHovered(-1); }

    void mouseDown(const juce::MouseEvent& e) override
    {
        drawing = getSteps().contains(e.position);
        gesture = -1;
        mouseDrag(e);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!drawing) return;
        const auto area = getSteps();
        const int at = stepAt(e.position.x);
        auto* parameter = apvts.getParameter(CrossModIDs::seqStep(at).getParamID());
        if (at != gesture)
        {
            endGesture();
            gesture = at;
            parameter->beginChangeGesture();
        }
        float value = juce::jlimit(-1.0f, 1.0f, (area.getCentreY() - e.position.y) / (area.getHeight() * 0.5f - 2.0f));
        if (e.mods.isRightButtonDown() || e.getNumberOfClicks() > 1 || std::abs(value) < 0.05f)
            value = 0.0f;
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
        setHovered(at);
    }

    void mouseUp(const juce::MouseEvent&) override { endGesture(); drawing = false; }

private:
    static constexpr int middle = 280, right = 988;
    juce::Rectangle<float> getSteps() const { return { (float) middle + 324.0f, 24.0f, (float) right - 28.0f - (float) middle - 324.0f, (float) getHeight() - 28.0f }; }
    int stepAt(float x) const { return juce::jlimit(0, 15, (int) ((x - getSteps().getX()) / getSteps().getWidth() * 16.0f)); }

    void setHovered(int now)
    {
        if (std::exchange(hovered, now) != now)
            repaint();
    }

    void endGesture()
    {
        if (gesture >= 0)
            apvts.getParameter(CrossModIDs::seqStep(gesture).getParamID())->endChangeGesture();
        gesture = -1;
    }

    void tick() override
    {
        if (!isShowing())
            return;
        const bool arp = cm::isOn(apvts, CrossModIDs::arpOn), steps = cm::get(apvts, CrossModIDs::seqDest) > 0.5f;
        for (auto* k : { &arpOctaves, &arpGate })
            k->setInUse(arp);
        for (auto* c : { &arpMode, &arpRate })
            c->setAlpha(arp ? 1.0f : 0.5f);
        for (auto* k : { &seqAmount, &seqLength, &seqGlide })
            k->setInUse(steps);
        std::array<float, 16> now;
        for (int i = 0; i < 16; ++i)
            now[(size_t) i] = cm::get(apvts, CrossModIDs::seqStep(i));
        const float nowStep = processor.getEngine().getShownStep(), nowLevel = processor.getInputLevel();
        const int state = juce::roundToInt(cm::get(apvts, CrossModIDs::seqLength)) + (steps ? 100 : 0);
        if (now == shown && state == lastState && std::abs(nowStep - step) < 0.01f && std::abs(nowLevel - level) < 0.005f)
            return;
        shown = now;
        lastState = state;
        step = nowStep;
        level = nowLevel;
        repaint();
    }

    CrossModProcessor& processor;
    cm::State& apvts;
    cm::Switch arpOn { "ON" }, arpHold { "HOLD" };
    cm::ChoiceBox arpMode, arpRate, seqDest, seqRate;
    CrossModKnob arpOctaves, arpGate, seqAmount, seqLength, seqGlide, inputGain, inputAttack, inputRelease;
    std::array<float, 16> shown {};
    float step = 0.0f, level = 0.0f;
    int gesture = -1, hovered = -1, lastState = 0;
    bool drawing = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PatternComponent)
};
