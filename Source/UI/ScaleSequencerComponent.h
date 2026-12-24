#pragma once

#include "UiTools.h"

namespace MidiFlux
{

/** Changes key and scale along the song. Each block is as wide as it is long: drag its right edge for the length,
    drag the block to move it, click its key or scale to choose another */
class ScaleSequencerComponent : public juce::Component, private Moving
{
public:
    explicit ScaleSequencerComponent(MidiChainProcessor& chain);

    void paint(juce::Graphics&) override;
    void resized() override;
    std::function<void()> onChanged;

private:
    /** The blocks */
    class Track : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Track(ScaleSequencerComponent& o) : owner(o) { setName("Key timeline"); setTitle("Key timeline"); }
        void paint(juce::Graphics&) override;
        void resized() override { layOut(); }
        void mouseMove(const juce::MouseEvent&) override;
        void mouseExit(const juce::MouseEvent&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseDrag(const juce::MouseEvent&) override;
        void mouseUp(const juce::MouseEvent&) override;
        void mouseDoubleClick(const juce::MouseEvent&) override {}
        void layOut();

        int playing = -1;
        float progress = 0.0f;
        size_t shown = 0;

    private:
        enum class Part { None, Body, Key, Scale, Bars, Edge, Close, Add };
        struct Hit { int block = -1; Part part = Part::None; bool operator==(const Hit& o) const { return block == o.block && part == o.part; } };
        Hit find(juce::Point<float>) const;
        juce::Rectangle<float> partArea(int block, Part) const;
        void choose(int block, Part);
        void showBlockMenu(int block);
        void changed();

        ScaleSequencerComponent& owner;
        std::vector<juce::Rectangle<float>> areas;
        juce::Rectangle<float> addArea;
        Hit hovered, taken;
        float pixelsPerBar = 20.0f, startBars = 1.0f;
        int dropAt = -1;
        bool edited = false;
    };

    void tick() override;
    void showPresets();
    void askForName();
    void chooseFile(bool save);
    void learnMenu();
    static juce::String barsText(float bars);

    MidiChainProcessor& chain;
    struct Switch : juce::TextButton
    {
        using juce::TextButton::TextButton;
        std::function<void()> onMenu;
        void mouseDown(const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) onMenu(); else juce::TextButton::mouseDown(e); }
    } power { "Off" };
    juce::TextButton loop { "Loop" }, presets { "Presets" };
    juce::Label status;
    Track track { *this };
    std::unique_ptr<juce::FileChooser> chooser;
};

} // namespace MidiFlux
