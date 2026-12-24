#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../CrossModProcessor.h"
#include "CrossModKnob.h"

/** The arpeggiator, the step modulator and the audio input, in a pop-out */
class PatternComponent : public juce::Component, private juce::Timer
{
public:
    explicit PatternComponent(CrossModProcessor& p) : processor(p), apvts(p.getAPVTS())
    {
        setLookAndFeel(&look);
        auto& mlm = p.getMidiLearnManager();
        attach(arpOn, CrossModIDs::arpOn);
        attach(arpHold, CrossModIDs::arpHold);
        attach(arpMode, CrossModIDs::arpMode, ParameterFactory::getArpModeChoices());
        attach(arpRate, CrossModIDs::arpRate, ParameterFactory::getSyncRateChoices());
        attach(seqDest, CrossModIDs::seqDest, ParameterFactory::getModDestinationChoices());
        attach(seqRate, CrossModIDs::seqRate, ParameterFactory::getSyncRateChoices());
        arpOctaves.init(*this, apvts, mlm, CrossModIDs::arpOctaves, "OCTAVES", VintageLookAndFeel::Amber);
        arpGate.init(*this, apvts, mlm, CrossModIDs::arpGate, "GATE", VintageLookAndFeel::Amber);
        seqAmount.init(*this, apvts, mlm, CrossModIDs::seqAmount, "AMOUNT", VintageLookAndFeel::Cyan);
        seqLength.init(*this, apvts, mlm, CrossModIDs::seqLength, "STEPS", VintageLookAndFeel::Cyan);
        seqGlide.init(*this, apvts, mlm, CrossModIDs::seqGlide, "GLIDE", VintageLookAndFeel::Cyan);
        inputGain.init(*this, apvts, mlm, CrossModIDs::inputGain, "SENS", VintageLookAndFeel::Amber);
        inputAttack.init(*this, apvts, mlm, CrossModIDs::inputAttack, "ATTACK", VintageLookAndFeel::Amber);
        inputRelease.init(*this, apvts, mlm, CrossModIDs::inputRelease, "RELEASE", VintageLookAndFeel::Amber);
        arpHold.setTooltip("Keep playing after the keys are released. The sustain pedal does the same.");
        seqDest.setTooltip("What the steps move. The matrix can move the same thing as well.");
        setSize(470, 432);
        startTimerHz(20);
    }

    ~PatternComponent() override { setLookAndFeel(nullptr); }

    void resized() override
    {
        arpOn.setBounds(12, 32, 60, 22);
        arpHold.setBounds(12, 60, 60, 22);
        arpMode.setBounds(84, 32, 120, 24);
        arpRate.setBounds(84, 62, 120, 24);
        arpOctaves.setBounds(230, 18, 70, 78);
        arpGate.setBounds(310, 18, 70, 78);
        seqDest.setBounds(12, 136, 150, 24);
        seqRate.setBounds(12, 166, 150, 24);
        seqAmount.setBounds(180, 122, 70, 78);
        seqLength.setBounds(260, 122, 70, 78);
        seqGlide.setBounds(340, 122, 70, 78);
        inputGain.setBounds(180, 346, 70, 78);
        inputAttack.setBounds(260, 346, 70, 78);
        inputRelease.setBounds(340, 346, 70, 78);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff1b1d22));
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.setColour(juce::Colour(0xfff39c12));
        g.drawText("ARPEGGIATOR", 12, 8, 200, 16, juce::Justification::left);
        g.setColour(juce::Colour(0xff29b6f6));
        g.drawText("STEP MODULATOR", 12, 112, 200, 16, juce::Justification::left);

        g.setColour(juce::Colour(0xfff39c12));
        g.drawText("AUDIO IN (MATRIX SOURCE)", 12, 336, 200, 16, juce::Justification::left);
        g.setColour(juce::Colour(0xff8c94a0));
        g.setFont(juce::FontOptions(10.5f));
        g.drawFittedText("Send a track to CrossMod's sidechain. Its loudness becomes a source.", 12, 354, 150, 40, juce::Justification::topLeft, 3);
        const juce::Rectangle<float> meter(12.0f, 404.0f, 150.0f, 8.0f);
        g.setColour(juce::Colour(0xff101216));
        g.fillRoundedRectangle(meter, 3.0f);
        g.setColour(juce::Colour(0xfff39c12));
        g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * processor.getInputLevel()), 3.0f);

        const auto area = getSteps();
        g.setColour(juce::Colour(0xff101216));
        g.fillRoundedRectangle(area, 4.0f);
        const int length = juce::roundToInt(get(CrossModIDs::seqLength));
        const float w = area.getWidth() / 16.0f;
        for (int i = 0; i < 16; ++i)
        {
            const float value = get(CrossModIDs::seqStep(i));
            const float x = area.getX() + w * (float) i;
            const float top = area.getCentreY() - juce::jmax(0.0f, value) * area.getHeight() * 0.5f;
            const float height = juce::jmax(2.0f, std::abs(value) * area.getHeight() * 0.5f);
            g.setColour(juce::Colour(0xff29b6f6).withAlpha(i < length ? 0.9f : 0.2f));
            g.fillRect(x + 2.0f, top, w - 4.0f, height);
            if (i % 4 == 0 && i > 0)
            {
                g.setColour(juce::Colour(0xff3a404a));
                g.fillRect(x - 0.5f, area.getY(), 1.0f, area.getHeight());
            }
        }
    }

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
        const int step = juce::jlimit(0, 15, (int) ((e.position.x - area.getX()) / area.getWidth() * 16.0f));
        auto* parameter = apvts.getParameter(CrossModIDs::seqStep(step).getParamID());
        if (step != gesture)
        {
            endGesture();
            gesture = step;
            parameter->beginChangeGesture();
        }
        float value = juce::jlimit(-1.0f, 1.0f, (area.getCentreY() - e.position.y) / (area.getHeight() * 0.5f));
        if (e.mods.isRightButtonDown() || std::abs(value) < 0.04f)
            value = 0.0f;
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override { endGesture(); drawing = false; }

private:
    juce::Rectangle<float> getSteps() const { return { 12.0f, 208.0f, 446.0f, 110.0f }; }
    float get(const juce::ParameterID& id) const { return apvts.getRawParameterValue(id.getParamID())->load(); }
    void timerCallback() override { repaint(); }
    void endGesture()
    {
        if (gesture >= 0)
            apvts.getParameter(CrossModIDs::seqStep(gesture).getParamID())->endChangeGesture();
        gesture = -1;
    }

    void attach(juce::ComboBox& box, const juce::ParameterID& id, const juce::StringArray& items)
    {
        box.addItemList(items, 1);
        addAndMakeVisible(box);
        boxes.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, id.getParamID(), box));
    }
    void attach(juce::Button& button, const juce::ParameterID& id)
    {
        addAndMakeVisible(button);
        buttons.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, id.getParamID(), button));
    }

    CrossModProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;
    VintageLookAndFeel look;
    juce::ToggleButton arpOn { "ON" }, arpHold { "HOLD" };
    juce::ComboBox arpMode, arpRate, seqDest, seqRate;
    CrossModKnob arpOctaves, arpGate, seqAmount, seqLength, seqGlide, inputGain, inputAttack, inputRelease;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> boxes;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttons;
    int gesture = -1;
    bool drawing = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PatternComponent)
};
