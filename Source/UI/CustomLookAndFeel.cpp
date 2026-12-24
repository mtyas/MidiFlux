#include "CustomLookAndFeel.h"

namespace MidiFlux
{

using C = CustomLookAndFeel::Colours;

CustomLookAndFeel::CustomLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, C::background);
    setColour(juce::ComboBox::backgroundColourId, C::control);
    setColour(juce::ComboBox::textColourId, C::text);
    setColour(juce::ComboBox::outlineColourId, C::controlEdge);
    setColour(juce::PopupMenu::backgroundColourId, C::card);
    setColour(juce::PopupMenu::textColourId, C::text);
    setColour(juce::PopupMenu::headerTextColourId, C::accent);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, C::controlEdge);
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour(juce::TextButton::buttonColourId, C::control);
    setColour(juce::TextButton::buttonOnColourId, C::accent);
    setColour(juce::TextButton::textColourOffId, C::text);
    setColour(juce::TextButton::textColourOnId, C::background);
    setColour(juce::Label::textColourId, C::text);
    setColour(juce::TextEditor::backgroundColourId, C::well);
    setColour(juce::TextEditor::textColourId, C::text);
    setColour(juce::TextEditor::outlineColourId, C::controlEdge);
    setColour(juce::TextEditor::focusedOutlineColourId, C::accent);
    setColour(juce::TextEditor::highlightColourId, C::accent.withAlpha(0.35f));
    setColour(juce::CaretComponent::caretColourId, C::accent);
    setColour(juce::AlertWindow::backgroundColourId, C::card);
    setColour(juce::AlertWindow::textColourId, C::text);
    setColour(juce::AlertWindow::outlineColourId, C::controlEdge);
    setColour(juce::ScrollBar::thumbColourId, C::controlEdge);
}

juce::Colour CustomLookAndFeel::categoryColour(const juce::String& category)
{
    if (category == "Generative") return juce::Colour(0xff9c8bb8);
    if (category == "Harmonic")   return juce::Colour(0xff7499bf);
    if (category == "Timing")     return juce::Colour(0xff7fa886);
    if (category == "Filter")     return juce::Colour(0xffb58279);
    return juce::Colour(0xff8f98a3);
}

void CustomLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto area = juce::Rectangle<float>((float) width, (float) height).reduced(0.5f);
    const float alpha = box.isEnabled() ? 1.0f : 0.4f;
    g.setColour((box.isMouseOver(true) ? C::control.brighter(0.12f) : C::control).withMultipliedAlpha(alpha));
    g.fillRoundedRectangle(area, 4.0f);
    g.setColour(C::controlEdge.withMultipliedAlpha(alpha));
    g.drawRoundedRectangle(area, 4.0f, 1.0f);
    juce::Path arrow;
    const float x = (float) width - 10.0f, y = (float) height * 0.5f;
    arrow.startNewSubPath(x - 3.5f, y - 1.5f);
    arrow.lineTo(x, y + 2.0f);
    arrow.lineTo(x + 3.5f, y - 1.5f);
    g.setColour(C::muted.withMultipliedAlpha(alpha));
    g.strokePath(arrow, juce::PathStrokeType(1.4f));
}

void CustomLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    label.setBounds(3, 0, box.getWidth() - 19, box.getHeight());
    label.setBorderSize(juce::BorderSize<int>(0, 4, 0, 0));
    label.setMinimumHorizontalScale(0.8f);
    label.setFont(getComboBoxFont(box));
}

juce::Font CustomLookAndFeel::getComboBoxFont(juce::ComboBox& box) { return plain(juce::jlimit(11.5f, 14.0f, (float) box.getHeight() * 0.6f)); }

void CustomLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour&, bool over, bool down)
{
    const auto area = button.getLocalBounds().toFloat().reduced(0.5f);
    const float alpha = button.isEnabled() ? 1.0f : 0.4f;
    const auto on = button.findColour(juce::TextButton::buttonOnColourId);
    auto fill = button.getToggleState() ? on : button.findColour(juce::TextButton::buttonColourId);
    if (over) fill = fill.brighter(0.12f);
    if (down) fill = fill.darker(0.15f);
    g.setColour(fill.withMultipliedAlpha(alpha));
    g.fillRoundedRectangle(area, 4.0f);
    g.setColour((button.getToggleState() ? on : C::controlEdge).withMultipliedAlpha(alpha));
    g.drawRoundedRectangle(area, 4.0f, 1.0f);
}

void CustomLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    g.setFont(getTextButtonFont(button, button.getHeight()));
    g.setColour(button.findColour(button.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                    .withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(4, 0), juce::Justification::centred, 1, 0.8f);
}

juce::Font CustomLookAndFeel::getTextButtonFont(juce::TextButton&, int buttonHeight) { return bold(juce::jlimit(10.0f, 12.5f, (float) buttonHeight * 0.5f)); }

void CustomLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(C::card);
    g.setColour(C::controlEdge);
    g.drawRect(0, 0, width, height);
}

void CustomLookAndFeel::drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height, bool vertical, int thumbStart, int thumbSize, bool over, bool down)
{
    const auto thumb = vertical ? juce::Rectangle<int>(x, thumbStart, width, thumbSize) : juce::Rectangle<int>(thumbStart, y, thumbSize, height);
    g.setColour(over || down ? C::muted : C::controlEdge);
    g.fillRoundedRectangle(thumb.toFloat().reduced(1.5f), 2.5f);
}

juce::TextLayout CustomLookAndFeel::layoutTooltip(const juce::String& text)
{
    juce::AttributedString s;
    s.setJustification(juce::Justification::centredLeft);
    s.append(text, plain(13.0f), C::text);
    juce::TextLayout layout;
    layout.createLayoutWithBalancedLineLengths(s, 320.0f);
    return layout;
}

juce::Rectangle<int> CustomLookAndFeel::getTooltipBounds(const juce::String& text, juce::Point<int> at, juce::Rectangle<int> parent)
{
    const auto layout = layoutTooltip(text);
    const int w = (int) std::ceil(layout.getWidth()) + 18, h = (int) std::ceil(layout.getHeight()) + 12;
    return juce::Rectangle<int>(at.x > parent.getCentreX() ? at.x - w - 12 : at.x + 20, at.y > parent.getCentreY() ? at.y - h - 6 : at.y + 14, w, h).constrainedWithin(parent);
}

void CustomLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height)
{
    g.fillAll(C::card);
    g.setColour(C::controlEdge);
    g.drawRect(0, 0, width, height);
    layoutTooltip(text).draw(g, juce::Rectangle<float>((float) width, (float) height).reduced(9.0f, 6.0f));
}

} // namespace MidiFlux
