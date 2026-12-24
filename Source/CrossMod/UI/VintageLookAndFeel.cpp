#include "VintageLookAndFeel.h"

using C = VintageLookAndFeel::Colours;

VintageLookAndFeel::VintageLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, C::background);
    setColour(juce::ComboBox::backgroundColourId, C::control);
    setColour(juce::ComboBox::textColourId, C::text);
    setColour(juce::ComboBox::outlineColourId, C::controlEdge);
    setColour(juce::PopupMenu::backgroundColourId, C::card);
    setColour(juce::PopupMenu::textColourId, C::text);
    setColour(juce::PopupMenu::headerTextColourId, C::amber);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, C::controlEdge);
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour(juce::TextButton::buttonColourId, C::control);
    setColour(juce::TextButton::textColourOffId, C::text);
    setColour(juce::TextButton::textColourOnId, C::background);
    setColour(juce::ToggleButton::textColourId, C::text);
    setColour(juce::Label::textColourId, C::text);
    setColour(juce::TextEditor::backgroundColourId, C::well);
    setColour(juce::TextEditor::textColourId, C::text);
    setColour(juce::TextEditor::outlineColourId, C::controlEdge);
    setColour(juce::TextEditor::focusedOutlineColourId, C::amber);
    setColour(juce::TextEditor::highlightColourId, C::amber.withAlpha(0.35f));
    setColour(juce::CaretComponent::caretColourId, C::amber);
}

void VintageLookAndFeel::drawWell(juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour(C::well);
    g.fillRoundedRectangle(area, 4.0f);
    g.setColour(C::edge);
    g.drawRoundedRectangle(area.reduced(0.5f), 4.0f, 1.0f);
}

void VintageLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto area = juce::Rectangle<float>((float) width, (float) height).reduced(0.5f);
    const float alpha = box.isEnabled() ? 1.0f : 0.4f;
    g.setColour((box.isMouseOver(true) ? C::control.brighter(0.12f) : C::control).withMultipliedAlpha(alpha));
    g.fillRoundedRectangle(area, 4.0f);
    g.setColour(C::controlEdge.withMultipliedAlpha(alpha));
    g.drawRoundedRectangle(area, 4.0f, 1.0f);
    juce::Path arrow;
    const float x = (float) width - 11.0f, y = (float) height * 0.5f;
    arrow.startNewSubPath(x - 3.5f, y - 1.5f);
    arrow.lineTo(x, y + 2.0f);
    arrow.lineTo(x + 3.5f, y - 1.5f);
    g.setColour(C::muted.withMultipliedAlpha(alpha));
    g.strokePath(arrow, juce::PathStrokeType(1.4f));
}

void VintageLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    label.setBounds(3, 0, box.getWidth() - 20, box.getHeight());
    label.setBorderSize(juce::BorderSize<int>(0, 4, 0, 0));
    label.setMinimumHorizontalScale(0.8f);
    label.setFont(getComboBoxFont(box));
}

juce::Font VintageLookAndFeel::getComboBoxFont(juce::ComboBox& box) { return plain(juce::jlimit(11.5f, 14.0f, (float) box.getHeight() * 0.58f)); }

void VintageLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour&, bool over, bool down)
{
    const auto area = button.getLocalBounds().toFloat().reduced(0.5f);
    const float alpha = button.isEnabled() ? 1.0f : 0.4f;
    auto fill = button.getToggleState() ? C::amber : C::control;
    if (over) fill = fill.brighter(0.12f);
    if (down) fill = fill.darker(0.15f);
    g.setColour(fill.withMultipliedAlpha(alpha));
    g.fillRoundedRectangle(area, 4.0f);
    g.setColour((button.getToggleState() ? C::amber : C::controlEdge).withMultipliedAlpha(alpha));
    g.drawRoundedRectangle(area, 4.0f, 1.0f);
}

juce::Font VintageLookAndFeel::getTextButtonFont(juce::TextButton&, int buttonHeight) { return bold(juce::jlimit(10.0f, 12.5f, (float) buttonHeight * 0.5f)); }

void VintageLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button, bool over, bool)
{
    const auto area = button.getLocalBounds().toFloat();
    const float alpha = button.isEnabled() ? 1.0f : 0.4f;
    const auto lamp = juce::Rectangle<float>(20.0f, 11.0f).withCentre({ 11.0f, area.getCentreY() });
    const bool on = button.getToggleState();
    g.setColour((on ? C::amber : C::controlEdge).withMultipliedAlpha(alpha));
    g.fillRoundedRectangle(lamp, 5.5f);
    g.setColour((on ? C::background : over ? C::text : C::muted).withMultipliedAlpha(alpha));
    g.fillEllipse(juce::Rectangle<float>(7.0f, 7.0f).withCentre({ on ? lamp.getRight() - 5.5f : lamp.getX() + 5.5f, lamp.getCentreY() }));
    g.setColour((on || over ? C::text : C::muted).withMultipliedAlpha(alpha));
    g.setFont(bold(10.5f));
    g.drawFittedText(button.getButtonText(), button.getLocalBounds().withTrimmedLeft(26), juce::Justification::centredLeft, 1, 0.8f);
}

void VintageLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(C::card);
    g.setColour(C::controlEdge);
    g.drawRect(0, 0, width, height);
}

void VintageLookAndFeel::drawCallOutBoxBackground(juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&)
{
    g.setColour(C::card);
    g.fillPath(path);
    g.setColour(C::controlEdge);
    g.strokePath(path, juce::PathStrokeType(1.0f));
}

juce::TextLayout VintageLookAndFeel::layoutTooltip(const juce::String& text)
{
    juce::AttributedString s;
    s.setJustification(juce::Justification::centredLeft);
    s.append(text, plain(13.0f), C::text);
    juce::TextLayout layout;
    layout.createLayoutWithBalancedLineLengths(s, 320.0f);
    return layout;
}

juce::Rectangle<int> VintageLookAndFeel::getTooltipBounds(const juce::String& text, juce::Point<int> at, juce::Rectangle<int> parent)
{
    const auto layout = layoutTooltip(text);
    const int w = (int) std::ceil(layout.getWidth()) + 18, h = (int) std::ceil(layout.getHeight()) + 12;
    return juce::Rectangle<int>(at.x > parent.getCentreX() ? at.x - w - 12 : at.x + 20, at.y > parent.getCentreY() ? at.y - h - 6 : at.y + 14, w, h).constrainedWithin(parent);
}

void VintageLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height)
{
    g.fillAll(C::card);
    g.setColour(C::controlEdge);
    g.drawRect(0, 0, width, height);
    layoutTooltip(text).draw(g, juce::Rectangle<float>((float) width, (float) height).reduced(9.0f, 6.0f));
}
