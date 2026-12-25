#include "TransientLookAndFeel.h"
#include <cmath>

const juce::Colour TransientLookAndFeel::bgDark           = juce::Colour(0xff0e1117);
const juce::Colour TransientLookAndFeel::bgCard           = juce::Colour(0xff161b24);
const juce::Colour TransientLookAndFeel::bgCardHeader     = juce::Colour(0xff1d2330);
const juce::Colour TransientLookAndFeel::accentTransient  = juce::Colour(0xff51c9e1); // Bright Cyan
const juce::Colour TransientLookAndFeel::accentSustain    = juce::Colour(0xffe1a751); // Warm Orange
const juce::Colour TransientLookAndFeel::accentSplit      = juce::Colour(0xffa76dde); // Electric Purple
const juce::Colour TransientLookAndFeel::textBright       = juce::Colour(0xfff0f4f8);
const juce::Colour TransientLookAndFeel::textMuted        = juce::Colour(0xff8a94a6);
const juce::Colour TransientLookAndFeel::knobTrack        = juce::Colour(0xff252c3a);
const juce::Colour TransientLookAndFeel::borderCol        = juce::Colour(0xff2c3444);

TransientLookAndFeel::TransientLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, bgDark);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxTextColourId, textBright);
    setColour(juce::ComboBox::backgroundColourId, bgCardHeader);
    setColour(juce::ComboBox::outlineColourId, borderCol);
    setColour(juce::ComboBox::textColourId, textBright);
    setColour(juce::PopupMenu::backgroundColourId, bgCard);
    setColour(juce::PopupMenu::textColourId, textBright);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accentTransient.withAlpha(0.3f));
    setColour(juce::PopupMenu::highlightedTextColourId, textBright);
    setColour(juce::PopupMenu::headerTextColourId, textMuted);
    setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xff202736));
    setColour(juce::TooltipWindow::textColourId, textBright);
    setColour(juce::TooltipWindow::outlineColourId, borderCol);
    setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a3242));
    setColour(juce::AlertWindow::backgroundColourId, bgCard);
    setColour(juce::AlertWindow::textColourId, textBright);
    setColour(juce::AlertWindow::outlineColourId, borderCol);
}

void TransientLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                            float sliderPosProportional, float rotaryStartAngle,
                                            float rotaryEndAngle, juce::Slider& slider)
{
    const float radius = static_cast<float>(std::min(width, height)) * 0.5f - 4.0f;
    const float centreX = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float centreY = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float rx = centreX - radius;
    const float ry = centreY - radius;
    const float rw = radius * 2.0f;
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    juce::Colour activeColor = accentTransient;
    if (slider.getProperties().contains("accentColor"))
    {
        activeColor = juce::Colour::fromString(slider.getProperties()["accentColor"].toString());
    }

    // 1. Background circle
    g.setColour(juce::Colour(0xff161922));
    g.fillEllipse(rx, ry, rw, rw);

    g.setColour(borderCol.withAlpha(0.7f));
    g.drawEllipse(rx, ry, rw, rw, 1.5f);

    // 2. Track background arc
    const float arcRadius = radius - 3.5f;
    juce::Path trackBg;
    trackBg.addCentredArc(centreX, centreY, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(knobTrack);
    g.strokePath(trackBg, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // 3. Active Value arc with neon glow
    if (sliderPosProportional > 0.001f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc(centreX, centreY, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(activeColor.withAlpha(0.35f));
        g.strokePath(valueArc, juce::PathStrokeType(6.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(activeColor);
        g.strokePath(valueArc, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 4. Inner metallic face
    const float innerRadius = radius - 8.0f;
    juce::ColourGradient grad(juce::Colour(0xff2a303d), centreX, centreY - innerRadius,
                              juce::Colour(0xff181c24), centreX, centreY + innerRadius, false);
    g.setGradientFill(grad);
    g.fillEllipse(centreX - innerRadius, centreY - innerRadius, innerRadius * 2.0f, innerRadius * 2.0f);

    // 5. Dial pointer needle
    juce::Path needle;
    const float needleLen = innerRadius * 0.75f;
    needle.startNewSubPath(centreX + std::sin(angle) * (innerRadius * 0.2f),
                           centreY - std::cos(angle) * (innerRadius * 0.2f));
    needle.lineTo(centreX + std::sin(angle) * needleLen,
                  centreY - std::cos(angle) * needleLen);

    g.setColour(activeColor);
    g.strokePath(needle, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void TransientLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                                        int buttonX, int buttonY, int buttonW, int buttonH,
                                        juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float>(0, 0, static_cast<float>(width), static_cast<float>(height)).reduced(1.0f);

    g.setColour(bgCardHeader);
    g.fillRoundedRectangle(bounds, 4.0f);

    g.setColour(box.isMouseOver(true) && box.isEnabled() ? textMuted : borderCol);
    g.drawRoundedRectangle(bounds, 4.0f, 1.0f);

    // Arrow indicator
    juce::Path p;
    const float arrowX = static_cast<float>(buttonX + buttonW * 0.5f);
    const float arrowY = static_cast<float>(buttonY + buttonH * 0.5f);
    p.addTriangle(arrowX - 4.0f, arrowY - 2.0f,
                  arrowX + 4.0f, arrowY - 2.0f,
                  arrowX, arrowY + 3.0f);

    g.setColour(textMuted);
    g.fillPath(p);
}

void TransientLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                                            bool shouldDrawButtonAsHighlighted, bool /*shouldDrawButtonAsDown*/)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    const juce::Colour offBack(shouldDrawButtonAsHighlighted ? 0xff232a38 : 0xff161922), offEdge(shouldDrawButtonAsHighlighted ? 0xff4a5670 : 0xff2a2f3e);
    const bool state = button.getToggleState();
    const bool isBypassToggle = button.getProperties().contains("isBypassToggle");
    const bool isSoloMute     = button.getProperties().contains("isSoloMute");
    const bool isSyncToggle   = button.getProperties().contains("isSyncToggle");

    juce::Colour activeCol = accentTransient;
    if (button.getProperties().contains("accentColor"))
        activeCol = juce::Colour::fromString(button.getProperties()["accentColor"].toString());

    if (isSoloMute)
    {
        g.setColour(state ? activeCol : offBack);
        g.fillRoundedRectangle(bounds, 4.0f);

        g.setColour(state ? activeCol.brighter(0.2f) : activeCol.withAlpha(0.4f));
        g.drawRoundedRectangle(bounds, 4.0f, state ? 1.5f : 1.0f);

        g.setColour(state ? (activeCol == juce::Colour(0xffe1ce51) ? juce::Colours::black : textBright) : activeCol.withAlpha(0.7f));
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawFittedText(button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, 1);
    }
    else if (isSyncToggle)
    {
        g.setColour(state ? activeCol.withAlpha(0.35f) : offBack);
        g.fillRoundedRectangle(bounds, 4.0f);

        g.setColour(state ? activeCol : offEdge);
        g.drawRoundedRectangle(bounds, 4.0f, state ? 1.5f : 1.0f);

        g.setColour(state ? textBright : textMuted);
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawFittedText(state ? "SYNC" : "FREE", button.getLocalBounds(), juce::Justification::centred, 1);
    }
    else if (isBypassToggle)
    {
        const bool isActive = !state;

        g.setColour(isActive ? activeCol.withAlpha(0.25f) : offBack);
        g.fillRoundedRectangle(bounds, 4.0f);

        g.setColour(isActive ? activeCol : offEdge);
        g.drawRoundedRectangle(bounds, 4.0f, isActive ? 1.5f : 1.0f);

        g.setColour(isActive ? textBright : textMuted);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawFittedText(isActive ? "ON" : "OFF", button.getLocalBounds(), juce::Justification::centred, 1);
    }
    else
    {
        const bool isActive = state;

        g.setColour(isActive ? activeCol.withAlpha(0.35f) : offBack);
        g.fillRoundedRectangle(bounds, 4.0f);

        g.setColour(isActive ? activeCol : offEdge);
        g.drawRoundedRectangle(bounds, 4.0f, isActive ? 1.5f : 1.0f);

        g.setColour(isActive ? textBright : textMuted);
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));

        const juce::String text = button.getButtonText().isNotEmpty() ? button.getButtonText() : (isActive ? "ON" : "OFF");
        g.drawFittedText(text, button.getLocalBounds(), juce::Justification::centred, 1);
    }
}

namespace
{
    /** Switched-on buttons and selected tabs are filled with their colour */
    bool isLit(const juce::Button& button)
    {
        return button.getToggleState() || static_cast<bool>(button.getProperties().getWithDefault("isActiveTab", false));
    }
}

void TransientLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                                const juce::Colour& backgroundColour,
                                                bool shouldDrawButtonAsHighlighted,
                                                bool shouldDrawButtonAsDown)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool isNav = button.getProperties().contains("isNavTab");
    const bool isActive = button.getProperties().contains("isActiveTab") && (bool)button.getProperties()["isActiveTab"];

    if (isNav)
    {
        g.setColour(isActive ? juce::Colour(0xff232b3a) : juce::Colour(shouldDrawButtonAsHighlighted ? 0xff1b2130 : 0xff12161f));
        g.fillRoundedRectangle(bounds.reduced(0.5f), 6.0f);
        g.setColour(isActive ? accentTransient : borderCol);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);
        if (isActive)
            g.fillRoundedRectangle(bounds.withTop(bounds.getBottom() - 3.0f).reduced(10.0f, 0.0f), 1.5f);
        return;
    }

    juce::Colour c = backgroundColour;
    if (isLit(button))
        c = button.getProperties().contains("accentColor")
            ? juce::Colour::fromString(button.getProperties()["accentColor"].toString()) : accentTransient;
    if (shouldDrawButtonAsDown)
        c = c.brighter(0.2f);
    else if (shouldDrawButtonAsHighlighted)
        c = c.brighter(0.1f);

    g.setColour(c);
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(borderCol);
    g.drawRoundedRectangle(bounds, 4.0f, 1.0f);
}

void TransientLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                                          bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    const bool isNav = button.getProperties().contains("isNavTab");
    const bool isActive = button.getProperties().contains("isActiveTab") && (bool)button.getProperties()["isActiveTab"];

    if (isNav)
    {
        g.setColour(isActive || shouldDrawButtonAsHighlighted ? textBright : textMuted);
        g.setFont(juce::FontOptions(13.5f, juce::Font::bold));
        g.drawFittedText(button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, 1);
        return;
    }

    juce::ignoreUnused(shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
    g.setColour(isLit(button) ? juce::Colour(0xff090b10) : textBright.withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.35f));
    g.setFont(getTextButtonFont(button, button.getHeight()));
    g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(3, 0), juce::Justification::centred, 1, 0.7f);
}

juce::Font TransientLookAndFeel::getComboBoxFont(juce::ComboBox& box)
{
    return juce::Font(juce::FontOptions(juce::jmin(13.0f, static_cast<float>(box.getHeight()) * 0.6f)));
}

juce::Font TransientLookAndFeel::getTextButtonFont(juce::TextButton&, int buttonHeight)
{
    return juce::Font(juce::FontOptions(juce::jmin(12.5f, static_cast<float>(buttonHeight) * 0.55f), juce::Font::bold));
}

juce::Font TransientLookAndFeel::getPopupMenuFont()
{
    return juce::Font(juce::FontOptions(14.0f));
}

static juce::TextLayout layOutTooltip(const juce::String& text)
{
    juce::AttributedString words;
    words.setJustification(juce::Justification::centredLeft);
    words.append(text, juce::FontOptions(13.0f), TransientLookAndFeel::textBright);
    juce::TextLayout layout;
    layout.createLayoutWithBalancedLineLengths(words, 360.0f);
    return layout;
}

juce::Rectangle<int> TransientLookAndFeel::getTooltipBounds(const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parentArea)
{
    const auto layout = layOutTooltip(text);
    const int w = static_cast<int>(layout.getWidth() + 20.0f), h = static_cast<int>(layout.getHeight() + 12.0f);
    return juce::Rectangle<int>(pos.x > parentArea.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                                pos.y > parentArea.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h).constrainedWithin(parentArea);
}

void TransientLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto bounds = juce::Rectangle<int>(width, height).toFloat();
    g.fillAll(juce::Colour(0xff202736)); // square: a tooltip cannot be see-through
    g.setColour(juce::Colour(0xff4a5670));
    g.drawRect(bounds, 1.0f);
    layOutTooltip(text).draw(g, bounds.reduced(10.0f, 6.0f));
}
