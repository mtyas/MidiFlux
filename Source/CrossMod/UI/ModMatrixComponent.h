#pragma once

#include "CrossModKnob.h"

/** The sources of modulation, to drag onto knobs. Each shows its level */
class SourceStrip : public juce::Component
{
public:
    explicit SourceStrip(CrossModProcessor&);
    void resized() override;

private:
    struct Chip : public juce::Component, public juce::SettableTooltipClient, private cm::Moving
    {
        Chip(CrossModProcessor&, int source, const juce::String& text);
        void paint(juce::Graphics&) override;
        void mouseEnter(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void tick() override;

        CrossModProcessor& processor;
        const int source;
        const juce::String text;
        float level = 0.0f;
        bool used = false;
    };
    std::vector<std::unique_ptr<Chip>> chips;
};

/** The line from a source to the mouse while it is dragged */
class DragLine : public juce::Component
{
public:
    DragLine() { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics&) override;
};

/** The 16 connections, all at once */
class ModMatrixComponent : public juce::Component
{
public:
    explicit ModMatrixComponent(CrossModProcessor&);
    void resized() override;

private:
    /** An amount from -100% to 100%: drag it, or click it to type one. The dot is what comes through now */
    class AmountBar : public juce::Slider
    {
    public:
        AmountBar();
        void attach(cm::State&, int row);
        void setLive(float now, bool isUsed);
        void paint(juce::Graphics&) override;
        void resized() override;
        void mouseUp(const juce::MouseEvent&) override;
        void valueChanged() override;

    private:
        juce::Label value;
        std::unique_ptr<cm::State::SliderAttachment> attachment;
        float live = 0.0f;
        bool used = false;
    };

    /** The response, shown as its curve */
    class CurveBox : public cm::ChoiceBox
    {
    public:
        void paint(juce::Graphics&) override;
        void resized() override;
    };

    struct Row : public juce::Component, private cm::Moving
    {
        Row(CrossModProcessor&, int index);
        void resized() override;
        void paint(juce::Graphics&) override;
        void tick() override;

        CrossModProcessor& processor;
        const int index;
        cm::ChoiceBox source, dest;
        AmountBar amount;
        CurveBox curve;
        juce::TextButton clear { "x" };
        int state = -1;
    };
    std::vector<std::unique_ptr<Row>> rows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModMatrixComponent)
};
