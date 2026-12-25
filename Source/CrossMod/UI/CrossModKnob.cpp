#include "CrossModKnob.h"
#include <cmath>

using namespace cm;

namespace
{
constexpr float from = juce::MathConstants<float>::pi * 1.25f, to = juce::MathConstants<float>::pi * 2.75f;
}

CrossModKnob::CrossModKnob()
{
    setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    value.setJustificationType(juce::Justification::centred);
    value.setEditable(true, true, false);
    value.setColour(juce::Label::textColourId, Col::text);
    value.setColour(juce::Label::textWhenEditingColourId, juce::Colours::white);
    value.setColour(juce::Label::backgroundWhenEditingColourId, Col::well);
    value.setColour(juce::Label::outlineWhenEditingColourId, Col::amber);
    value.setBorderSize(juce::BorderSize<int>(0));
    value.setMinimumHorizontalScale(0.75f);
    value.setMouseCursor(juce::MouseCursor::IBeamCursor);
    value.onTextChange = [this]
    {
        if (value.getText() != shownText) // nothing typed: leave the exact value as it is
        {
            const ScopedDragNotification change(*this);
            setValue(getValueFromText(value.getText()), juce::sendNotificationSync);
        }
        showValue();
    };
    addAndMakeVisible(value);
}

CrossModKnob::~CrossModKnob() { attachment.reset(); }

void CrossModKnob::init(juce::Component& parent, CrossModProcessor& p, const juce::ParameterID& id, const juce::String& name, const juce::String& helpText)
{
    processor = &p;
    help = helpText;
    setKnobName(name);
    attach(id);
    parent.addAndMakeVisible(*this);
}

void CrossModKnob::attach(const juce::ParameterID& id)
{
    attachment.reset();
    parameter = processor->getAPVTS().getParameter(id.getParamID());
    dest = ParameterFactory::getModDestinationFor(id.getParamID());
    attachment = std::make_unique<State::SliderAttachment>(processor->getAPVTS(), id.getParamID(), *this);
    setDoubleClickReturnValue(true, parameter->convertFrom0to1(parameter->getDefaultValue()));
    setTooltip(help.isNotEmpty() ? help : parameter->getName(60));
    showValue();
}

void CrossModKnob::setKnobName(const juce::String& n)
{
    if (n == getName())
        return;
    setName(n);
    setTitle(n);
    repaint();
}

void CrossModKnob::setInUse(bool used)
{
    if (const float a = used ? 1.0f : 0.38f; a != getAlpha())
        setAlpha(a);
}

void CrossModKnob::connect(int source)
{
    if (dest == ModDestination::None)
        return;
    message = Routes::connect(processor->getAPVTS(), source, dest) < 0 ? "All 16 in use" : Routes::sourceName(source);
    messageTicks = 45;
    showValue();
}

void CrossModKnob::reset()
{
    const ScopedDragNotification change(*this);
    setValue(getDoubleClickReturnValue(), juce::sendNotificationSync);
}

void CrossModKnob::showMenu()
{
    auto& state = processor->getAPVTS();
    auto& learn = processor->getMidiLearnManager();
    const juce::Component::SafePointer<CrossModKnob> safe(this);
    const auto id = parameter->getParameterID();

    juce::PopupMenu menu;
    menu.addSectionHeader(parameter->getName(60));
    menu.addItem(juce::String::fromUTF8("Type a value\xe2\x80\xa6"), [safe] { if (safe != nullptr) safe->value.showEditor(); });
    menu.addItem("Reset to " + getTextFromValue(getDoubleClickReturnValue()), [safe] { if (safe != nullptr) safe->reset(); });

    if (dest != ModDestination::None)
    {
        menu.addSeparator();
        for (const int row : Routes::to(state, dest))
        {
            juce::PopupMenu amounts;
            const float now = Routes::amount(state, row);
            for (const int percent : { 100, 75, 50, 25, 10, 0, -10, -25, -50, -75, -100 })
                amounts.addItem((percent > 0 ? "+" : "") + juce::String(percent) + "%", true, juce::roundToInt(now * 100.0f) == percent,
                                [safe, row, percent] { if (safe != nullptr) setOnce(safe->processor->getAPVTS(), Routes::amountId(row), (float) percent * 0.01f); });
            amounts.addSeparator();
            amounts.addItem("Remove", [safe, row] { if (safe != nullptr) Routes::clear(safe->processor->getAPVTS(), row); });
            menu.addSubMenu(Routes::sourceName(Routes::source(state, row)) + "  " + cm::percent(now), amounts);
        }
        juce::PopupMenu sources;
        for (int i = 1; i < (int) ModSource::Count; ++i)
            sources.addItem(Routes::sourceName(i), [safe, i] { if (safe != nullptr) safe->connect(i); });
        menu.addSubMenu("Modulate with", sources);
    }

    menu.addSeparator();
    int cc = -1, channel = 0;
    if (learn.isLearningParam(id))
        menu.addItem("Cancel MIDI learn", [safe] { if (safe != nullptr) safe->processor->getMidiLearnManager().cancelLearning(); });
    else
        menu.addItem("MIDI learn: move a controller", [safe, id] { if (safe != nullptr) safe->processor->getMidiLearnManager().startLearning(id); });
    if (learn.getMappingForParam(id, cc, channel))
        menu.addItem("Forget CC " + juce::String(cc) + (channel == 0 ? "" : ", channel " + juce::String(channel)),
                     [safe, id] { if (safe != nullptr) safe->processor->getMidiLearnManager().removeMappingForParam(id); });

    if (auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto* host = editor->getHostContext())
            if (const auto hostMenu = host->getContextMenuForParameter(parameter))
            {
                menu.addSeparator();
                menu.addSubMenu("DAW", hostMenu->getEquivalentPopupMenu());
            }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition());
}

void CrossModKnob::resized()
{
    juce::Slider::resized();
    auto area = getLocalBounds();
    nameArea = area.removeFromTop(13);
    // The ring is open at the bottom, so the value can move up into it a little
    constexpr int overlap = 7;
    const auto valueArea = area.removeFromBottom(15 - overlap).expanded(0, overlap / 2 + 1).translated(0, -overlap / 2);
    const float diameter = std::min({ (float) area.getWidth() - 6.0f, (float) area.getHeight(), largest });
    dial = juce::Rectangle<float>(diameter, diameter).withCentre(area.toFloat().getCentre());
    // Keep the texts close to a dial that is smaller than its space
    const int gap = juce::jmax(0, juce::roundToInt(((float) area.getHeight() - diameter) * 0.5f) - 1);
    nameArea = nameArea.translated(0, gap);
    value.setBounds(valueArea.translated(0, -gap));
    value.setFont(Look::plain(12.5f));
}

void CrossModKnob::paint(juce::Graphics& g)
{
    const bool over = isMouseOverOrDragging(true);
    g.setColour(over ? Col::text : Col::muted);
    g.setFont(Look::bold(10.5f));
    g.drawFittedText(getName(), nameArea, juce::Justification::centred, 1, 0.75f);

    const auto centre = dial.getCentre();
    const float radius = dial.getWidth() * 0.5f;
    const float ring = radius - 2.0f, arc = radius - 6.5f, face = arc - 4.0f;
    const auto angleOf = [](double proportion) { return from + (float) proportion * (to - from); };
    const auto stroke = [&](float r, float a, float b, float width, juce::Colour c)
    {
        juce::Path p;
        p.addCentredArc(centre.x, centre.y, r, r, 0.0f, std::min(a, b), std::max(a, b), true);
        g.setColour(c);
        g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    const auto at = [&](float r, float angle) { return juce::Point<float>(centre.x + std::sin(angle) * r, centre.y - std::cos(angle) * r); };

    const float angle = angleOf(valueToProportionOfLength(getValue()));
    const float zero = angleOf(getMinimum() < 0.0 && getMaximum() > 0.0 ? valueToProportionOfLength(0.0) : 0.0);
    stroke(arc, from, to, 3.0f, Col::edge.brighter(0.08f));
    if (std::abs(angle - zero) > 0.02f)
        stroke(arc, zero, angle, 3.0f, Col::amber);

    const auto body = juce::Rectangle<float>(face * 2.0f, face * 2.0f).withCentre(centre);
    g.setGradientFill(juce::ColourGradient(juce::Colour(over ? 0xff43464b : 0xff393c41), centre.x, body.getY(), juce::Colour(0xff1d1f22), centre.x, body.getBottom(), false));
    g.fillEllipse(body);
    g.setColour(juce::Colour(0xff0d0e10));
    g.drawEllipse(body, 1.0f);
    g.setColour(Col::text);
    g.drawLine({ at(face * 0.4f, angle), at(face * 0.88f, angle) }, 2.4f);

    // Modulation: how far it can go, and where it is now
    if (hasRoutes)
    {
        stroke(ring, angleOf(low), angleOf(high), 2.0f, Col::blue.withAlpha(0.45f));
        g.setColour(Col::blue.brighter(0.6f));
        g.fillEllipse(juce::Rectangle<float>(5.5f, 5.5f).withCentre(at(ring, angleOf(live))));
    }

    if (const auto* root = Root::of(*this); root != nullptr && dest != ModDestination::None)
    {
        const bool target = root->dragTarget == this;
        bool marked = false;
        if (root->dragSource == 0 && root->hoverSource != 0 && hasRoutes)
            for (const int row : Routes::to(processor->getAPVTS(), dest))
                marked = marked || Routes::source(processor->getAPVTS(), row) == root->hoverSource;
        if (root->dragSource != 0 || marked)
        {
            g.setColour(Col::blue.withAlpha(target ? 0.25f : 0.06f));
            g.fillEllipse(dial.expanded(1.0f));
            g.setColour(Col::blue.withAlpha(target || marked ? 1.0f : 0.45f));
            g.drawEllipse(dial.expanded(1.0f), target ? 2.5f : 1.2f);
        }
    }

    if (learning)
    {
        const auto badge = juce::Rectangle<float>(46.0f, 16.0f).withCentre(centre);
        g.setColour(Col::amber);
        g.drawEllipse(dial.reduced(1.0f), 2.0f);
        g.fillRoundedRectangle(badge, 3.0f);
        g.setColour(Col::background);
        g.setFont(Look::bold(10.0f));
        g.drawText("LEARN", badge, juce::Justification::centred);
    }
}

void CrossModKnob::beginTurn()
{
    position = valueToProportionOfLength(getValue());
    gesture = std::make_unique<ScopedDragNotification>(*this);
}

void CrossModKnob::turn(double step)
{
    if (gesture == nullptr)
        return;
    position = juce::jlimit(0.0, 1.0, position + step);
    setValue(proportionOfLengthToValue(position), juce::sendNotificationSync);
}

void CrossModKnob::endTurn() { gesture.reset(); }

void CrossModKnob::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }
    last = e.position;
    beginTurn();
}

void CrossModKnob::mouseDrag(const juce::MouseEvent& e)
{
    const auto moved = e.position - last;
    last = e.position;
    turn((moved.x - moved.y) / (e.mods.isShiftDown() ? 1800.0 : 220.0));
}

void CrossModKnob::mouseUp(const juce::MouseEvent&) { endTurn(); }

void CrossModKnob::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (!e.mods.isPopupMenu())
        reset();
}

void CrossModKnob::showValue()
{
    if (value.isBeingEdited())
        return;
    const auto t = messageTicks > 0 ? message : getTextFromValue(getValue());
    value.setColour(juce::Label::textColourId, messageTicks > 0 ? Col::blue : Col::text);
    shownText = t;
    value.setText(t, juce::dontSendNotification);
}

void CrossModKnob::tick()
{
    if (messageTicks > 0 && --messageTicks == 0)
        showValue();
    if (!isShowing() || processor == nullptr)
        return;
    const auto* root = Root::of(*this);
    const int mark = root == nullptr || dest == ModDestination::None ? 0 : root->dragSource * 1000 + root->hoverSource * 10 + (root->dragTarget == this ? 1 : 0);
    const bool nowLearning = processor->getMidiLearnManager().isLearningParam(parameter->getParameterID());
    auto& state = processor->getAPVTS();
    float least = 0.0f, most = 0.0f;
    bool any = false;
    if (dest != ModDestination::None)
        for (int row = 0; row <= Routes::steps; ++row)
        {
            const int source = Routes::dest(state, row) == (int) dest ? Routes::source(state, row) : 0;
            if (source == 0)
                continue;
            any = true;
            const float a = Routes::amount(state, row), b = Routes::isBipolar(source) ? -a : 0.0f;
            least += std::min(a, b);
            most += std::max(a, b);
        }
    double nowLow = 0.0, nowHigh = 0.0, now = 0.0;
    if (any)
    {
        const auto place = [&](float offset)
        {
            return valueToProportionOfLength(juce::jlimit(getMinimum(), getMaximum(), (double) Routes::moved(dest, (float) getValue(), offset)));
        };
        nowLow = place(Routes::offset(dest, least));
        nowHigh = place(Routes::offset(dest, most));
        now = place(processor->getEngine().getShownOffset(dest));
    }
    if (any != hasRoutes || mark != lastMark || nowLearning != learning || std::abs(now - live) > 0.002 || std::abs(nowLow - low) > 0.0005 || std::abs(nowHigh - high) > 0.0005)
    {
        hasRoutes = any;
        lastMark = mark;
        learning = nowLearning;
        low = nowLow;
        high = nowHigh;
        live = now;
        repaint();
    }
}
