#include "BlockControls.h"
#include <cmath>

namespace MidiFlux
{

// BlockEdit ------------------------------------------------------------------------------------------

void BlockEdit::setGesture(int param, bool active)
{
    if (auto* automation = chain.getAutomation())
        automation->setGestureActive(block->getAutomationSlot(), ChainAutomation::FirstModuleControl + param, active);
}

void BlockEdit::begin(int param)
{
    if (param < 0 || (open & (1u << param)) != 0)
        return;
    open |= 1u << param;
    setGesture(param, true);
}

void BlockEdit::set(int param, float value)
{
    if (param < 0 || !isAlive())
        return;
    const auto& d = def(param);
    if (d.step > 0.0f)
        value = d.minValue + std::round((value - d.minValue) / d.step) * d.step;
    value = juce::jlimit(d.minValue, d.maxValue, value);
    if (std::abs(value - get(param)) < 1.0e-6f)
        return;
    block->setParameterValue(param, value);
    changed = true;
}

void BlockEdit::end()
{
    for (int i = 0; i < 32; ++i)
        if ((open & (1u << i)) != 0)
            setGesture(i, false);
    open = 0;
    if (std::exchange(changed, false) && onChanged)
        onChanged({});
}

void BlockEdit::setOnce(int param, float value)
{
    begin(param);
    set(param, value);
    setGesture(param, false);
    open &= ~(1u << param);
    if (std::exchange(changed, false) && onChanged)
        onChanged(id(param));
}

void BlockEdit::showMenu(int param, juce::Component& target, std::function<void()> type)
{
    const juce::Component::SafePointer<juce::Component> safe(&target);
    const auto& d = def(param);
    const auto usual = d.options.empty() ? d.toText(d.defaultValue) : d.options[(size_t) juce::jlimit(0, (int) d.options.size() - 1, juce::roundToInt(d.defaultValue))];

    juce::PopupMenu menu;
    menu.addSectionHeader(d.name);
    if (type)
        menu.addItem(juce::String::fromUTF8("Type a value\xe2\x80\xa6"), [safe, type] { if (safe != nullptr) type(); });
    menu.addItem("Reset to " + usual, [safe, this, param] { if (safe != nullptr) setOnce(param, def(param).defaultValue); });
    menu.addSeparator();
    addLearnItems(menu, chain, id(param), target);
    menu.addSeparator();
    // Which name to look for in the host's automation list
    const auto* automation = chain.getAutomation();
    const auto hostName = automation != nullptr ? automation->getParameterName(block->getAutomationSlot(), ChainAutomation::FirstModuleControl + param) : juce::String();
    menu.addItem(hostName.isNotEmpty() ? "In your DAW: " + hostName : "Not in your DAW's list: only 12 modules fit", false, false, [] {});
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target).withMousePosition());
}

// BlockKnob ------------------------------------------------------------------------------------------

namespace
{
constexpr float from = juce::MathConstants<float>::pi * 1.25f, to = juce::MathConstants<float>::pi * 2.75f;
}

BlockKnob::BlockKnob(BlockEdit& e, int parameter) : edit(e), param(parameter)
{
    const auto& d = edit.def(param);
    setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    setName(d.name);
    setTitle(d.name);
    setTooltip(getControlHelp(edit.block->getTypeId(), param));
    textFromValueFunction = [&d](double v) { return d.toText((float) v); };
    valueFromTextFunction = [&d](const juce::String& t) { return (double) d.fromText(t); };
    setRange(d.minValue, d.maxValue, d.step);
    setDoubleClickReturnValue(true, d.defaultValue);
    setValue(edit.get(param), juce::dontSendNotification);
    setWantsKeyboardFocus(false);
    onValueChange = [this]
    {
        if (turning) edit.set(param, (float) getValue());
        else edit.setOnce(param, (float) getValue());
        showValue();
    };

    value.setJustificationType(juce::Justification::centred);
    value.setEditable(true, true, false);
    value.setColour(juce::Label::textColourId, Col::text);
    value.setColour(juce::Label::textWhenEditingColourId, juce::Colours::white);
    value.setColour(juce::Label::backgroundWhenEditingColourId, Col::well);
    value.setColour(juce::Label::outlineWhenEditingColourId, Col::accent);
    value.setBorderSize(juce::BorderSize<int>(0));
    value.setMinimumHorizontalScale(0.75f);
    value.setMouseCursor(juce::MouseCursor::IBeamCursor);
    value.onTextChange = [this]
    {
        if (value.getText() != shownText) // nothing typed: leave the exact value as it is
            setValue(getValueFromText(value.getText()), juce::sendNotificationSync);
        showValue();
    };
    addAndMakeVisible(value);
    showValue();
}

void BlockKnob::showValue()
{
    if (value.isBeingEdited())
        return;
    const auto t = getTextFromValue(getValue());
    if (t == shownText && value.getText() == t)
        return;
    shownText = t;
    value.setText(t, juce::dontSendNotification);
}

void BlockKnob::refresh()
{
    if (!turning && std::abs(getValue() - edit.get(param)) > 0.0005)
    {
        setValue(edit.get(param), juce::dontSendNotification);
        showValue();
    }
    if (const float a = isControlInUse(*edit.block, param) ? 1.0f : 0.38f; a != getAlpha())
        setAlpha(a);
    if (const bool now = edit.chain.getMidiLearnManager().isLearningParam(edit.id(param)); now != learning)
    {
        learning = now;
        repaint();
    }
}

void BlockKnob::resized()
{
    juce::Slider::resized();
    auto area = getLocalBounds();
    nameArea = area.removeFromTop(13);
    // The ring is open at the bottom, so the value can move up into it a little
    constexpr int overlap = 5;
    const auto valueArea = area.removeFromBottom(14 - overlap).expanded(0, overlap / 2 + 1).translated(0, -overlap / 2);
    const float diameter = std::min({ (float) area.getWidth() - 6.0f, (float) area.getHeight(), 48.0f });
    dial = juce::Rectangle<float>(diameter, diameter).withCentre(area.toFloat().getCentre());
    value.setBounds(valueArea);
    value.setFont(Look::plain(12.0f));
}

void BlockKnob::paint(juce::Graphics& g)
{
    const bool over = isMouseOverOrDragging(true);
    g.setColour(over ? Col::text : Col::muted);
    g.setFont(Look::plain(11.0f));
    g.drawFittedText(getName(), nameArea, juce::Justification::centred, 1, 0.75f);

    const auto centre = dial.getCentre();
    const float arc = dial.getWidth() * 0.5f - 2.0f, face = arc - 4.0f;
    const auto angleOf = [](double proportion) { return from + (float) proportion * (to - from); };
    const auto stroke = [&](float a, float b, juce::Colour c)
    {
        juce::Path p;
        p.addCentredArc(centre.x, centre.y, arc, arc, 0.0f, std::min(a, b), std::max(a, b), true);
        g.setColour(c);
        g.strokePath(p, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    const auto at = [&](float r, float angle) { return juce::Point<float>(centre.x + std::sin(angle) * r, centre.y - std::cos(angle) * r); };

    const float angle = angleOf(valueToProportionOfLength(getValue()));
    const float zero = angleOf(getMinimum() < 0.0 && getMaximum() > 0.0 ? valueToProportionOfLength(0.0) : 0.0);
    stroke(from, to, Col::controlEdge);
    if (std::abs(angle - zero) > 0.02f)
        stroke(zero, angle, Col::accent);

    const auto body = juce::Rectangle<float>(face * 2.0f, face * 2.0f).withCentre(centre);
    g.setColour(Col::control.brighter(over ? 0.18f : 0.06f));
    g.fillEllipse(body);
    g.setColour(Col::text);
    g.drawLine({ at(face * 0.35f, angle), at(face * 0.85f, angle) }, 2.0f);
    if (learning)
        drawLearnFrame(g, getLocalBounds().toFloat());
}

void BlockKnob::showMenu()
{
    const juce::Component::SafePointer<BlockKnob> safe(this);
    edit.showMenu(param, *this, [safe] { if (safe != nullptr) safe->value.showEditor(); });
}

void BlockKnob::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }
    last = e.position;
    position = valueToProportionOfLength(getValue());
    turning = true;
    edit.begin(param);
}

void BlockKnob::mouseDrag(const juce::MouseEvent& e)
{
    if (!turning)
        return;
    const auto moved = e.position - last;
    last = e.position;
    position = juce::jlimit(0.0, 1.0, position + (moved.x - moved.y) / (e.mods.isShiftDown() ? 1400.0 : 170.0));
    setValue(proportionOfLengthToValue(position), juce::sendNotificationSync);
}

void BlockKnob::mouseUp(const juce::MouseEvent&)
{
    if (std::exchange(turning, false))
        edit.end();
    repaint();
}

void BlockKnob::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (!e.mods.isPopupMenu())
        setValue(getDoubleClickReturnValue(), juce::sendNotificationSync);
}

void BlockKnob::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (turning || e.mods.isAnyMouseButtonDown())
        return;
    // At least one step of the setting for each notch
    const auto& d = edit.def(param);
    wheel += (std::abs(w.deltaX) > std::abs(w.deltaY) ? -w.deltaX : w.deltaY) * (w.isReversed ? -1.0 : 1.0) * (e.mods.isShiftDown() ? 0.2 : 1.0);
    const double perStep = juce::jmin(0.1, 2.0 * d.step / juce::jmax(0.001f, d.maxValue - d.minValue));
    const double steps = std::trunc(wheel / perStep);
    if (steps == 0.0)
        return;
    wheel -= steps * perStep;
    setValue(getValue() + steps * d.step, juce::sendNotificationSync);
}

// BlockChoice ----------------------------------------------------------------------------------------

BlockChoice::BlockChoice(BlockEdit& e, int parameter)
    : edit(e), param(parameter), isSwitch(e.def(parameter).options.size() == 2 && e.def(parameter).options[0] == "Off")
{
    const auto& d = edit.def(param);
    setName(d.name);
    setTooltip(getControlHelp(edit.block->getTypeId(), param));
    if (isSwitch)
    {
        setTitle(d.name);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    else
    {
        for (int i = 0; i < (int) d.options.size(); ++i)
            box.addItem(d.options[(size_t) i], i + 1);
        box.setTitle(d.name);
        box.setTooltip(getTooltip());
        box.setWantsKeyboardFocus(false);
        box.onChange = [this] { if (box.getSelectedId() > 0) edit.setOnce(param, (float) (box.getSelectedId() - 1)); };
        box.onMenu = [this] { edit.showMenu(param, *this); };
        addAndMakeVisible(box);
    }
    refresh();
}

void BlockChoice::refresh()
{
    const int now = edit.choice(param);
    if (now != shown)
    {
        shown = now;
        if (!isSwitch)
            box.setSelectedId(now + 1, juce::dontSendNotification);
        repaint();
    }
    else if (!isSwitch && box.getSelectedId() != now + 1 && !box.isPopupActive())
        box.setSelectedId(now + 1, juce::dontSendNotification);
    if (const float a = isControlInUse(*edit.block, param) ? 1.0f : 0.38f; a != getAlpha())
        setAlpha(a);
    if (const bool isLearning = edit.chain.getMidiLearnManager().isLearningParam(edit.id(param)); isLearning != learning)
    {
        learning = isLearning;
        repaint();
    }
}

void BlockChoice::resized() { box.setBounds(getLocalBounds().withTrimmedTop(13)); }

void BlockChoice::paint(juce::Graphics& g)
{
    const bool over = isMouseOver(true);
    g.setFont(Look::plain(11.0f));
    if (isSwitch)
    {
        const bool on = shown == 1;
        const auto row = getLocalBounds().withTrimmedTop(13).toFloat();
        const auto lamp = juce::Rectangle<float>(22.0f, 12.0f).withCentre({ row.getX() + 12.0f, row.getCentreY() });
        g.setColour(on ? Col::accent : Col::controlEdge);
        g.fillRoundedRectangle(lamp, 6.0f);
        g.setColour(on ? Col::background : over ? Col::text : Col::muted);
        g.fillEllipse(juce::Rectangle<float>(8.0f, 8.0f).withCentre({ on ? lamp.getRight() - 6.0f : lamp.getX() + 6.0f, lamp.getCentreY() }));
        g.setColour(on || over ? Col::text : Col::muted);
        g.setFont(Look::plain(12.0f));
        g.drawFittedText(getName(), row.withTrimmedLeft(28.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
    else
    {
        g.setColour(over ? Col::text : Col::muted);
        g.drawFittedText(getName(), getLocalBounds().removeFromTop(13).withTrimmedLeft(2), juce::Justification::centredLeft, 1, 0.8f);
    }
}

void BlockChoice::paintOverChildren(juce::Graphics& g)
{
    if (learning)
        drawLearnFrame(g, getLocalBounds().toFloat());
}

void BlockChoice::flip()
{
    edit.setOnce(param, edit.choice(param) == 1 ? 0.0f : 1.0f);
    refresh();
}

void BlockChoice::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        edit.showMenu(param, *this);
}

void BlockChoice::mouseUp(const juce::MouseEvent& e)
{
    if (isSwitch && !e.mods.isPopupMenu() && getLocalBounds().contains(e.getPosition()))
        flip();
}

std::unique_ptr<juce::AccessibilityHandler> BlockChoice::createAccessibilityHandler()
{
    if (!isSwitch)
        return juce::Component::createAccessibilityHandler();
    struct Handler : juce::AccessibilityHandler
    {
        explicit Handler(BlockChoice& c)
            : juce::AccessibilityHandler(c, juce::AccessibilityRole::toggleButton,
                                         juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, [&c] { c.flip(); })
                                                                     .addAction(juce::AccessibilityActionType::toggle, [&c] { c.flip(); })), choice(c) {}
        juce::AccessibleState getCurrentState() const override
        {
            const auto state = juce::AccessibilityHandler::getCurrentState().withCheckable();
            return choice.shown == 1 ? state.withChecked() : state;
        }
        juce::String getHelp() const override { return choice.getTooltip(); }
        BlockChoice& choice;
    };
    return std::make_unique<Handler>(*this);
}

} // namespace MidiFlux