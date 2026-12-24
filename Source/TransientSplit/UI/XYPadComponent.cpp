#include "XYPadComponent.h"
#include "TransientLookAndFeel.h"
#include <array>
#include <cmath>

namespace
{
    // Each pad's parameters: pad 1, then pad 2
    const std::array<juce::ParameterID, 2> xIds { IDs::xy1_x, IDs::xy2_x };
    const std::array<juce::ParameterID, 2> yIds { IDs::xy1_y, IDs::xy2_y };
    const std::array<juce::ParameterID, 2> recordIds { IDs::xy1_rec, IDs::xy2_rec };
    const std::array<juce::ParameterID, 2> playIds { IDs::xy1_play, IDs::xy2_play };
}

XYPadComponent::XYPadComponent(juce::AudioProcessorValueTreeState& state, TransientSplitEngine& engine, int padIndex)
    : apvts(state), mod(engine.getModEngine()), padIdx(padIndex), speed("Speed", omni::sourceColour(13), omni::Unit::times)
{
    const juce::Colour accent = omni::sourceColour(13);

    // Header Title
    titleLabel.setText("Pad " + juce::String(padIdx), juce::dontSendNotification);
    titleLabel.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, accent);
    addAndMakeVisible(titleLabel);

    // Coordinates Readout Label
    coordsLabel.setText("X 0.00   Y 0.00", juce::dontSendNotification);
    coordsLabel.setFont(juce::FontOptions(11.0f));
    coordsLabel.setColour(juce::Label::textColourId, TransientLookAndFeel::textBright);
    coordsLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(coordsLabel);

    // REC Button
    recButton.setClickingTogglesState(true);
    recButton.getProperties().set("accentColor", juce::Colour(0xffff3b30).toString());
    recButton.setTooltip("Arms recording: the next movement you draw on the pad is recorded, then loops");
    recButton.onClick = [this]()
    {
        if (!recButton.getToggleState())
            setSwitch(recordIds[(size_t) (padIdx - 1)], false);
    };
    addAndMakeVisible(recButton);

    // LOOP Button
    loopButton.setClickingTogglesState(true);
    loopButton.getProperties().set("accentColor", juce::Colour(0xff00d4ff).toString());
    loopButton.setTooltip("Plays the recorded movement. It is saved with the project and runs with this window closed");
    addAndMakeVisible(loopButton);

    // CLEAR Button
    clearButton.getProperties().set("accentColor", juce::Colour(0xff8a94a6).toString());
    clearButton.setTooltip("Forgets the movement and goes back to the middle");
    clearButton.onClick = [this]()
    {
        recButton.setToggleState(false, juce::dontSendNotification);
        setSwitch(recordIds[(size_t) (padIdx - 1)], false);
        setSwitch(playIds[(size_t) (padIdx - 1)], false);
        apvts.state.setProperty(padIdx == 1 ? "xy1_motion" : "xy2_motion", juce::String(), nullptr);
        beginGesture(true);
        setXYValues(0.0f, 0.0f);
        beginGesture(false);
        repaint();
    };
    addAndMakeVisible(clearButton);

    speed.attach(apvts, (padIdx == 1 ? IDs::xy1_speed : IDs::xy2_speed).getParamID(), &engine, padIdx == 1 ? ModDest::XY1_Speed : ModDest::XY2_Speed);
    speed.setTooltip("How fast the recorded movement plays");
    addAndMakeVisible(speed);

    loopAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, playIds[(size_t) (padIdx - 1)].getParamID(), loopButton);

    startTimerHz(30);
}

XYPadComponent::~XYPadComponent()
{
    stopTimer();
    if (isDragging)
        mouseReleased();
}

void XYPadComponent::setSwitch(const juce::ParameterID& id, bool on)
{
    if (auto* p = apvts.getParameter(id.getParamID()); p != nullptr && (p->getValue() > 0.5f) != on)
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(on ? 1.0f : 0.0f);
        p->endChangeGesture();
    }
}

void XYPadComponent::beginGesture(bool begin)
{
    for (const auto& id : { xIds[(size_t) (padIdx - 1)], yIds[(size_t) (padIdx - 1)] })
        if (auto* p = apvts.getParameter(id.getParamID()))
            begin ? p->beginChangeGesture() : p->endChangeGesture();
}

void XYPadComponent::setXYValues(float x, float y)
{
    showXYValues(std::clamp(x, -1.0f, 1.0f), std::clamp(y, -1.0f, 1.0f));

    if (auto* pX = apvts.getParameter(xIds[(size_t) (padIdx - 1)].getParamID()))
        pX->setValueNotifyingHost(pX->convertTo0to1(currentX));
    if (auto* pY = apvts.getParameter(yIds[(size_t) (padIdx - 1)].getParamID()))
        pY->setValueNotifyingHost(pY->convertTo0to1(currentY));
}

void XYPadComponent::showXYValues(float x, float y)
{
    currentX = x;
    currentY = y;
    coordsLabel.setText("X " + omni::num(currentX, 2) + "   Y " + omni::num(currentY, 2),
                        juce::dontSendNotification);
}

void XYPadComponent::updatePointFromMouse(const juce::MouseEvent& e)
{
    if (padBounds.isEmpty()) return;

    const float px = static_cast<float>(e.x - padBounds.getX()) / static_cast<float>(padBounds.getWidth());
    const float py = static_cast<float>(e.y - padBounds.getY()) / static_cast<float>(padBounds.getHeight());

    const float mappedX = std::clamp(px * 2.0f - 1.0f, -1.0f, 1.0f);
    const float mappedY = std::clamp((1.0f - py) * 2.0f - 1.0f, -1.0f, 1.0f);

    setXYValues(mappedX, mappedY);
}

void XYPadComponent::mouseDown(const juce::MouseEvent& e)
{
    if (padBounds.contains(e.getPosition()))
    {
        isDragging = true;
        mod.setXYHeld(padIdx - 1, true);
        beginGesture(true);
        updatePointFromMouse(e);
        if (recButton.getToggleState())
            setSwitch(recordIds[(size_t) (padIdx - 1)], true);
        repaint();
    }
}

void XYPadComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (isDragging)
    {
        updatePointFromMouse(e);
        repaint();
    }
}

void XYPadComponent::mouseUp(const juce::MouseEvent& /*e*/)
{
    if (isDragging)
        mouseReleased();
}

void XYPadComponent::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (!padBounds.contains(e.getPosition()))
        return;
    beginGesture(true);
    setXYValues(0.0f, 0.0f);
    beginGesture(false);
    repaint();
}

void XYPadComponent::mouseMove(const juce::MouseEvent& e)
{
    setMouseCursor(padBounds.contains(e.getPosition()) ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
}

void XYPadComponent::mouseReleased()
{
    isDragging = false;
    beginGesture(false);
    mod.setXYHeld(padIdx - 1, false);

    if (recButton.getToggleState())
    {
        recButton.setToggleState(false, juce::dontSendNotification);
        setSwitch(recordIds[(size_t) (padIdx - 1)], false);
        setSwitch(playIds[(size_t) (padIdx - 1)], true);
    }
}

void XYPadComponent::timerCallback()
{
    auto newTrail = mod.getXYMotion(padIdx - 1).getPoints();
    const bool trailChanged = newTrail.size() != trail.size()
        || !std::equal(trail.begin(), trail.end(), newTrail.begin(),
                       [](const XYMotionPoint& a, const XYMotionPoint& b) { return a.x == b.x && a.y == b.y; });
    if (trailChanged)
        trail = std::move(newTrail);

    if (!isDragging)
    {
        // While the loop runs, the audio engine knows where the pad is; otherwise the parameters do
        const bool looping = loopButton.getToggleState() && trail.size() > 1;
        const auto param = [this](const juce::ParameterID& id) { return apvts.getRawParameterValue(id.getParamID())->load(); };
        const auto i = (size_t) (padIdx - 1);
        const float x = looping ? (padIdx == 1 ? mod.getXYPad1X() : mod.getXYPad2X()) : param(xIds[i]);
        const float y = looping ? (padIdx == 1 ? mod.getXYPad1Y() : mod.getXYPad2Y()) : param(yIds[i]);
        if (std::abs(x - currentX) > 0.002f || std::abs(y - currentY) > 0.002f)
        {
            showXYValues(x, y);
            repaint();
        }
    }
    if (trailChanged)
        repaint();
}

void XYPadComponent::paint(juce::Graphics& g)
{
    const juce::Colour accent = omni::sourceColour(13);

    omni::card(g, getLocalBounds());

    if (padBounds.isEmpty()) return;

    auto pBounds = padBounds.toFloat();

    g.setColour(juce::Colour(0xff0a0c10));
    g.fillRoundedRectangle(pBounds, 4.0f);

    g.setColour(juce::Colour(0xff1a1e28));
    g.drawRoundedRectangle(pBounds, 4.0f, 1.0f);

    // Crosshairs
    const float midX = pBounds.getCentreX();
    const float midY = pBounds.getCentreY();
    const float dashes[2] = { 4.0f, 4.0f };
    g.setColour(juce::Colour(0xff2a3040));
    g.drawDashedLine(juce::Line<float>(pBounds.getX(), midY, pBounds.getRight(), midY), dashes, 2, 1.0f);
    g.drawDashedLine(juce::Line<float>(midX, pBounds.getY(), midX, pBounds.getBottom()), dashes, 2, 1.0f);

    // Draw Motion Trail
    if (trail.size() > 1)
    {
        juce::Path line;
        auto getCoord = [this, pBounds](const XYMotionPoint& pt) -> juce::Point<float>
        {
            const float normX = (pt.x + 1.0f) * 0.5f;
            const float normY = (1.0f - pt.y) * 0.5f;
            return { pBounds.getX() + normX * pBounds.getWidth(),
                     pBounds.getY() + normY * pBounds.getHeight() };
        };

        line.startNewSubPath(getCoord(trail[0]));
        for (size_t i = 1; i < trail.size(); ++i)
            line.lineTo(getCoord(trail[i]));

        if (loopButton.getToggleState())
            line.closeSubPath();

        g.setColour(accent.withAlpha(0.35f));
        g.strokePath(line, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Draw Puck
    const float normX = (currentX + 1.0f) * 0.5f;
    const float normY = (1.0f - currentY) * 0.5f;
    const float puckX = pBounds.getX() + normX * pBounds.getWidth();
    const float puckY = pBounds.getY() + normY * pBounds.getHeight();

    // Puck Outer Glow
    g.setColour(accent.withAlpha(0.4f));
    g.fillEllipse(puckX - 12.0f, puckY - 12.0f, 24.0f, 24.0f);

    // Puck Body
    g.setColour(accent);
    g.fillEllipse(puckX - 6.0f, puckY - 6.0f, 12.0f, 12.0f);

    g.setColour(juce::Colours::white);
    g.fillEllipse(puckX - 2.5f, puckY - 2.5f, 5.0f, 5.0f);
}

void XYPadComponent::resized()
{
    auto area = getLocalBounds().reduced(12, 8);
    auto header = area.removeFromTop(22);
    titleLabel.setBounds(header.removeFromLeft(60));
    coordsLabel.setBounds(header);
    area.removeFromTop(4);

    auto controls = area.removeFromRight(62);
    area.removeFromRight(8);
    padBounds = area;
    for (auto* b : { &recButton, &loopButton, &clearButton })
    {
        b->setBounds(controls.removeFromTop(26));
        controls.removeFromTop(6);
    }
    speed.setBounds(controls.removeFromBottom(juce::jmin(92, controls.getHeight())));
}
