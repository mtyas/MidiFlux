#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace MidiFlux
{

/** The look of MidiFlux: graphite panels, teal for settings and for notes that go out, sand for notes that come in */
class CustomLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CustomLookAndFeel();

    struct Colours
    {
        static inline const juce::Colour background { 0xff131517 }, card { 0xff1c1f23 }, edge { 0xff2a2e33 }, well { 0xff101214 },
                                         control { 0xff272b30 }, controlEdge { 0xff3a4047 }, text { 0xffe4e7ea }, muted { 0xff969da5 },
                                         accent { 0xff62b5b0 }, input { 0xffd0ad6c }, red { 0xffc46a5c };
    };

    static juce::Font bold(float height) { return juce::Font(juce::FontOptions(height, juce::Font::bold)); }
    static juce::Font plain(float height) { return juce::Font(juce::FontOptions(height)); }

    /** A quiet tint that tells the kind of a module */
    static juce::Colour categoryColour(const juce::String& category);

    void drawComboBox(juce::Graphics&, int width, int height, bool isButtonDown, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;
    juce::Font getPopupMenuFont() override { return plain(14.0f); }
    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool vertical, int thumbStart, int thumbSize, bool over, bool down) override;
    juce::Rectangle<int> getTooltipBounds(const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip(juce::Graphics&, const juce::String&, int width, int height) override;

private:
    static juce::TextLayout layoutTooltip(const juce::String&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CustomLookAndFeel)
};

} // namespace MidiFlux
