#pragma once

#include "CrossModTools.h"

/** The knob used everywhere in CrossMod: its name above, its value below, and its modulation around it.

    Drag it (hold Shift for fine steps), turn the mouse wheel, double-click to reset, click the value to type one, right-click
    for modulation and MIDI learn. Drop a modulation source on it to connect the two. */
class CrossModKnob : public juce::Slider, private cm::Moving
{
public:
    CrossModKnob();
    ~CrossModKnob() override;

    void init(juce::Component& parent, CrossModProcessor&, const juce::ParameterID&, const juce::String& name, const juce::String& help = {});
    /** Shows another parameter from now on */
    void attach(const juce::ParameterID&);
    void setKnobName(const juce::String&);
    /** Faint, but still usable: it does nothing with the present settings */
    void setInUse(bool);
    void setLargest(float diameter) { largest = diameter; resized(); }

    ModDestination getDest() const noexcept { return dest; }
    void connect(int source);
    void reset();
    void showMenu();

    /** Turning it from somewhere else, such as a picture */
    void beginTurn();
    void turn(double step);
    void endTurn();

    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void valueChanged() override { showValue(); }

private:
    void tick() override;
    void showValue();

    CrossModProcessor* processor = nullptr;
    juce::RangedAudioParameter* parameter = nullptr;
    ModDestination dest = ModDestination::None;
    std::unique_ptr<cm::State::SliderAttachment> attachment;
    juce::Label value;
    juce::String shownText, message, help;
    int messageTicks = 0;

    juce::Rectangle<int> nameArea;
    juce::Rectangle<float> dial;
    float largest = 64.0f;

    std::unique_ptr<ScopedDragNotification> gesture;
    juce::Point<float> last;
    double position = 0.0;

    bool hasRoutes = false, learning = false;
    double low = 0.0, high = 0.0, live = 0.0;
    int lastMark = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossModKnob)
};
