#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** The look of CrossMod: dark panels, ivory text, amber for settings and blue for everything that moves them */
class VintageLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VintageLookAndFeel();

    struct Colours
    {
        static inline const juce::Colour background { 0xff141517 }, card { 0xff1e2023 }, edge { 0xff2c2f33 }, well { 0xff111214 },
                                         control { 0xff292c30 }, controlEdge { 0xff3b3f45 }, text { 0xffe9e4d8 }, muted { 0xff9d988c },
                                         amber { 0xffd6a248 }, blue { 0xff76b4c9 }, red { 0xffc4604c };
    };

    static juce::Font bold(float height) { return juce::Font(juce::FontOptions(height, juce::Font::bold)); }
    static juce::Font plain(float height) { return juce::Font(juce::FontOptions(height)); }

    /** A dark window for a picture */
    static void drawWell(juce::Graphics& g, juce::Rectangle<float> area);

    void drawComboBox(juce::Graphics&, int width, int height, bool isButtonDown, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;
    juce::Font getPopupMenuFont() override { return plain(14.0f); }
    void drawCallOutBoxBackground(juce::CallOutBox&, juce::Graphics&, const juce::Path&, juce::Image&) override;
    juce::Rectangle<int> getTooltipBounds(const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip(juce::Graphics&, const juce::String&, int width, int height) override;

private:
    static juce::TextLayout layoutTooltip(const juce::String&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VintageLookAndFeel)
};
