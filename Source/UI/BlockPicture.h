#pragma once

#include "BlockControls.h"
#include <array>
#include <vector>

namespace MidiFlux
{

/** Shows what a module does with the notes, as it happens. Its round grips can be dragged to change the settings they stand for */
class BlockPicture : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BlockPicture(BlockEdit& e);

    /** Called 30 times a second. Paints only if something has changed */
    void refresh();

    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    /** One setting along one direction: where its lowest and highest values are */
    struct Axis
    {
        int param = -1;
        float atMin = 0.0f, atMax = 0.0f;
    };
    struct Grip
    {
        juce::Point<float> at;
        Axis x, y;
        juce::Rectangle<float> area {};  // where it can be taken; around the point if empty
        bool ring = false;               // dragged around the centre of its area instead; x holds the setting
        int key = -1;                    // a key to click on: sets the setting of x to this value
    };
    const std::vector<Grip>& getGrips() const { return grips; }

private:
    using Area = juce::Rectangle<float>;

    // The modules
    void drawProbability(juce::Graphics&, Area);
    void drawMutator(juce::Graphics&, Area);
    void drawArpeggiator(juce::Graphics&, Area);
    void drawRatchet(juce::Graphics&, Area);
    void drawEuclidean(juce::Graphics&, Area);
    void drawChords(juce::Graphics&, Area);
    void drawScaleQuantize(juce::Graphics&, Area);
    void drawHarmonizer(juce::Graphics&, Area);
    void drawTranspose(juce::Graphics&, Area);
    void drawChordFollow(juce::Graphics&, Area);
    void drawVoiceLeading(juce::Graphics&, Area);
    void drawTimeQuantize(juce::Graphics&, Area);
    void drawHumanizer(juce::Graphics&, Area);
    void drawDelay(juce::Graphics&, Area);
    void drawFilter(juce::Graphics&, Area);
    void drawMapper(juce::Graphics&, Area);
    void drawTransform(juce::Graphics&, Area);
    void drawLfo(juce::Graphics&, Area);
    void drawChannelSpread(juce::Graphics&, Area);

    // What they are made of
    struct Keys
    {
        Area area;
        int low = 0, high = 127;
        float width() const { return area.getWidth() / (float) (high - low + 1); }
        float x(float note) const { return area.getX() + (note - (float) low + 0.5f) * width(); }
        /** Where the lowest and highest possible values of a note setting would be */
        Axis axis(int param, const ParameterDefinition& d) const { return { param, x(d.minValue), x(d.maxValue) }; }
    };
    enum class Mark { None, In, Out, Scale };
    Keys drawKeys(juce::Graphics&, Area, int low, int high, const std::function<Mark(int)>& mark);
    void drawArc(juce::Graphics&, const Keys&, int fromNote, int toNote, juce::Colour, bool dashed = false);
    void drawRising(juce::Graphics&, const Keys&, Area above);
    /** Takes one bar from the right for a setting and draws it */
    void meter(juce::Graphics&, Area& area, int param, const juce::String& name);
    void line(juce::Graphics&, juce::Point<float> a, juce::Point<float> b, juce::Colour, float width = 1.0f);
    void block(juce::Graphics&, Area, juce::Colour);
    void text(juce::Graphics&, const juce::String&, Area, juce::Colour, juce::Justification, float size = 10.5f);
    void grip(juce::Point<float> at, Axis x, Axis y);

    float get(int param) const { return edit.get(param); }
    int choice(int param) const { return edit.choice(param); }

    int findGrip(juce::Point<float>) const;
    void setHovered(int);
    juce::String describe(const Grip&) const;
    size_t signature() const;

    using Draw = void (BlockPicture::*)(juce::Graphics&, Area);
    static Draw findDraw(const juce::String& typeId);

    BlockEdit& edit;
    const Draw draw;

    // What was played
    struct Event { int note, velocity, channel; bool out; float age; };
    std::vector<Event> events;
    std::array<float, 128> inGlow {}, outGlow {};
    uint32_t seenIn = 0, seenOut = 0;
    int lastIn = 60, lastInVelocity = 100, lastOutVelocity = 100;
    std::array<float, 90> history {};
    size_t lastSignature = 0;
    bool wasLively = false;

    std::vector<Grip> grips;
    int hovered = -1, taken = -1;
    Grip held;
    juce::Point<float> last;
    float valueX = 0.0f, valueY = 0.0f, wheel = 0.0f;
};

} // namespace MidiFlux
