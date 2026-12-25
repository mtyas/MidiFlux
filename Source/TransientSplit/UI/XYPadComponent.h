#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterIDs.h"
#include "../DSP/Modulation/ModEngine.h"
#include "OmniKnob.h"
#include <vector>

class XYPadComponent : public juce::Component,
                       private juce::Timer
{
public:
    XYPadComponent(juce::AudioProcessorValueTreeState& apvts, TransientSplitEngine& engine, int padIndex);
    ~XYPadComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;

private:
    void timerCallback() override;
    void updatePointFromMouse(const juce::MouseEvent& e);
    void setXYValues(float x, float y);
    void showXYValues(float x, float y);
    void mouseReleased();
    void setSwitch(const juce::ParameterID& id, bool on);
    void beginGesture(bool begin);

    juce::AudioProcessorValueTreeState& apvts;
    ModEngine& mod;
    int padIdx = 1;

    juce::Label titleLabel;
    juce::Label coordsLabel;
    juce::TextButton recButton { "REC" };
    juce::TextButton loopButton { "LOOP" };
    juce::TextButton clearButton { "CLEAR" };
    OmniKnob speed;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> loopAttachment;

    juce::Rectangle<int> padBounds;

    float currentX = 0.0f; // -1.0 to 1.0
    float currentY = 0.0f; // -1.0 to 1.0

    bool isDragging = false;

    std::vector<XYMotionPoint> trail; // the recorded movement, as last drawn

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XYPadComponent)
};
