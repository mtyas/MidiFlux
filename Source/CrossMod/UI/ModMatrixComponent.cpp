#include "ModMatrixComponent.h"

using namespace cm;

// Sources --------------------------------------------------------------------------------------------

SourceStrip::SourceStrip(CrossModProcessor& p)
{
    const char* names[] = { "LFO 1", "LFO 2", "AMP ENV", "FILT ENV", "MOD ENV", "RANDOM", "VELOCITY", "WHEEL", "BEND", "TOUCH", "KEY", "SLIDE", "AUDIO IN" };
    const char* help[] = { "LFO 1", "LFO 2", "The amp envelope", "The filter envelope", "The mod envelope", "A new random value for every note", "How hard the key was hit",
                           "The modulation wheel", "The pitch wheel", "Aftertouch, or MPE pressure", "How far the key is from middle C", "MPE slide (CC 74)",
                           "The loudness of the sidechain input" };
    for (int s = 1; s < (int) ModSource::Count; ++s)
    {
        chips.push_back(std::make_unique<Chip>(p, s, names[s - 1]));
        chips.back()->setTooltip(juce::String(help[s - 1]) + ". Drag it onto a knob to modulate that knob");
        addAndMakeVisible(*chips.back());
    }
}

void SourceStrip::resized()
{
    const float w = (float) getWidth() / (float) chips.size();
    for (size_t i = 0; i < chips.size(); ++i)
        chips[i]->setBounds(juce::Rectangle<float>((float) i * w, 0.0f, w - 4.0f, (float) getHeight()).toNearestInt());
}

SourceStrip::Chip::Chip(CrossModProcessor& p, int s, const juce::String& t) : processor(p), source(s), text(t)
{
    setTitle(t);
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
}

void SourceStrip::Chip::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(isMouseOver() ? Col::control.brighter(0.12f) : Col::control);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(used ? Col::blue.withAlpha(0.7f) : Col::controlEdge);
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
    g.setColour(used || isMouseOver() ? Col::text : Col::muted);
    g.setFont(Look::bold(10.0f));
    g.drawFittedText(text, getLocalBounds().withTrimmedBottom(3), juce::Justification::centred, 1, 0.8f);
    const auto bar = r.reduced(5.0f, 0.0f).removeFromBottom(4.5f).withHeight(2.0f);
    g.setColour(Col::well);
    g.fillRect(bar);
    g.setColour(Col::blue);
    if (Routes::isBipolar(source))
    {
        const float x = bar.getCentreX() + juce::jlimit(-1.0f, 1.0f, level) * bar.getWidth() * 0.5f;
        g.fillRect(juce::Rectangle<float>::leftTopRightBottom(std::min(x, bar.getCentreX()), bar.getY(), std::max(x, bar.getCentreX()), bar.getBottom()));
    }
    else
        g.fillRect(bar.withWidth(bar.getWidth() * juce::jlimit(0.0f, 1.0f, level)));
}

void SourceStrip::Chip::tick()
{
    if (!isShowing())
        return;
    auto& s = processor.getAPVTS();
    bool nowUsed = false;
    for (int i = 0; i < Routes::steps; ++i)
        nowUsed = nowUsed || (Routes::source(s, i) == source && Routes::dest(s, i) != 0);
    const float now = processor.getEngine().getShownSource((ModSource) source);
    if (nowUsed == used && std::abs(now - level) < 0.01f)
        return;
    used = nowUsed;
    level = now;
    repaint();
}

void SourceStrip::Chip::mouseEnter(const juce::MouseEvent&)
{
    if (auto* root = Root::of(*this)) root->hoverSource = source;
    repaint();
}

void SourceStrip::Chip::mouseExit(const juce::MouseEvent&)
{
    if (auto* root = Root::of(*this)) root->hoverSource = 0;
    repaint();
}

void SourceStrip::Chip::mouseDown(const juce::MouseEvent&) {}

void SourceStrip::Chip::mouseDrag(const juce::MouseEvent& e)
{
    auto* root = Root::of(*this);
    if (root == nullptr || e.getDistanceFromDragStart() < 4)
        return;
    root->dragSource = source;
    root->dragFrom = root->getLocalPoint(this, getLocalBounds().getCentre()).toFloat();
    root->dragTo = root->getLocalPoint(this, e.position);
    root->dragTarget = nullptr;
    for (auto* c = root->getComponentAt(root->dragTo); c != nullptr && c != root; c = c->getParentComponent())
        if (auto* knob = dynamic_cast<CrossModKnob*>(c); knob != nullptr && knob->getDest() != ModDestination::None)
            root->dragTarget = knob;
    root->repaint();
}

void SourceStrip::Chip::mouseUp(const juce::MouseEvent&)
{
    auto* root = Root::of(*this);
    if (root == nullptr || root->dragSource == 0)
        return;
    if (auto* knob = dynamic_cast<CrossModKnob*>(root->dragTarget))
        knob->connect(source);
    root->dragSource = 0;
    root->dragTarget = nullptr;
    root->repaint();
}

void DragLine::paint(juce::Graphics& g)
{
    const auto* root = Root::of(*this);
    if (root == nullptr || root->dragSource == 0)
        return;
    juce::Path p;
    p.startNewSubPath(root->dragFrom);
    const float drop = std::abs(root->dragTo.y - root->dragFrom.y) * 0.3f;
    p.cubicTo(root->dragFrom.translated(0.0f, -drop), root->dragTo.translated(0.0f, drop), root->dragTo);
    g.setColour(Col::blue);
    g.strokePath(p, juce::PathStrokeType(2.0f));
    g.fillEllipse(juce::Rectangle<float>(9.0f, 9.0f).withCentre(root->dragTo));
}

// Amount ---------------------------------------------------------------------------------------------

ModMatrixComponent::AmountBar::AmountBar()
{
    setSliderStyle(juce::Slider::LinearHorizontal);
    setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    setSliderSnapsToMousePosition(false);
    setTooltip("How much, and which way. Drag it, double-click for 0%, click to type");
    value.setJustificationType(juce::Justification::centred);
    value.setInterceptsMouseClicks(false, false);
    value.setFont(Look::plain(11.5f));
    value.setColour(juce::Label::textWhenEditingColourId, juce::Colours::white);
    value.setColour(juce::Label::backgroundWhenEditingColourId, Col::well);
    value.setBorderSize(juce::BorderSize<int>(0));
    value.onTextChange = [this]
    {
        const ScopedDragNotification change(*this);
        setValue(getValueFromText(value.getText()), juce::sendNotificationSync);
        valueChanged();
    };
    value.onEditorHide = [this] { value.setInterceptsMouseClicks(false, false); };
    addAndMakeVisible(value);
}

void ModMatrixComponent::AmountBar::attach(State& s, int row)
{
    attachment = std::make_unique<State::SliderAttachment>(s, CrossModIDs::modSlotAmount(row).getParamID(), *this);
    setDoubleClickReturnValue(true, 0.0);
    setTitle("Amount " + juce::String(row + 1));
    valueChanged();
}

void ModMatrixComponent::AmountBar::setLive(float now, bool isUsed)
{
    if (std::abs(now - live) < 0.004f && used == isUsed)
        return;
    live = now;
    used = isUsed;
    repaint();
}

void ModMatrixComponent::AmountBar::valueChanged() { value.setText(getTextFromValue(getValue()), juce::dontSendNotification); }
void ModMatrixComponent::AmountBar::resized() { juce::Slider::resized(); value.setBounds(getLocalBounds().reduced(2)); }

void ModMatrixComponent::AmountBar::mouseUp(const juce::MouseEvent& e)
{
    juce::Slider::mouseUp(e);
    if (e.mouseWasClicked() && e.getNumberOfClicks() == 1 && !e.mods.isPopupMenu())
    {
        value.setInterceptsMouseClicks(true, true);
        value.showEditor();
    }
}

void ModMatrixComponent::AmountBar::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(Col::well);
    g.fillRoundedRectangle(r, 3.0f);
    const float middle = r.getCentreX(), end = middle + (float) getValue() * r.getWidth() * 0.5f;
    g.setColour(Col::amber.withAlpha(used ? 0.45f : 0.2f));
    g.fillRect(juce::Rectangle<float>::leftTopRightBottom(std::min(middle, end), r.getY() + 1.0f, std::max(middle, end), r.getBottom() - 1.0f));
    g.setColour(isMouseOver(true) ? Col::muted : Col::controlEdge);
    g.drawRoundedRectangle(r, 3.0f, 1.0f);
    if (used)
    {
        g.setColour(Col::blue.brighter(0.4f));
        g.fillRect(middle + juce::jlimit(-1.0f, 1.0f, live) * (r.getWidth() * 0.5f - 2.0f) - 1.0f, r.getBottom() - 4.0f, 3.0f, 4.0f);
    }
}

// Curve ----------------------------------------------------------------------------------------------

void ModMatrixComponent::CurveBox::resized()
{
    juce::ComboBox::resized();
    for (auto* child : getChildren())
        child->setVisible(false);
}

void ModMatrixComponent::CurveBox::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(isMouseOver(true) ? Col::control.brighter(0.12f) : Col::control);
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(Col::controlEdge);
    g.drawRoundedRectangle(r, 3.0f, 1.0f);
    ModMatrixSlot slot;
    slot.curve = (ModCurve) juce::jmax(0, getSelectedItemIndex());
    const auto area = r.reduced(4.5f, 4.0f);
    juce::Path p;
    for (int i = 0; i <= 24; ++i)
    {
        const float x = (float) i / 24.0f;
        // "8 Steps" would be too fine to see
        const float y = slot.curve == ModCurve::Steps ? std::floor(x * 3.99f) / 3.0f : slot.shape(x);
        const juce::Point<float> point(area.getX() + x * area.getWidth(), area.getBottom() - y * area.getHeight());
        if (i == 0) p.startNewSubPath(point); else p.lineTo(point);
    }
    g.setColour(Col::text);
    g.strokePath(p, juce::PathStrokeType(1.3f));
}

// Rows -----------------------------------------------------------------------------------------------

ModMatrixComponent::Row::Row(CrossModProcessor& p, int i) : processor(p), index(i)
{
    auto& s = p.getAPVTS();
    source.attach(s, CrossModIDs::modSlotSource(i), "What modulates");
    dest.attach(s, CrossModIDs::modSlotDest(i), "What is modulated");
    amount.attach(s, i);
    curve.attach(s, CrossModIDs::modSlotCurve(i), "The response: straight, slow start, fast start, S or 8 steps");
    clear.setTooltip("Remove this connection");
    clear.onClick = [this] { Routes::clear(processor.getAPVTS(), index); };
    for (auto* c : std::initializer_list<juce::Component*> { &source, &dest, &amount, &curve, &clear })
        addAndMakeVisible(c);
}

void ModMatrixComponent::Row::resized()
{
    auto r = getLocalBounds();
    r.removeFromLeft(16);
    source.setBounds(r.removeFromLeft(80));
    r.removeFromLeft(12);
    clear.setBounds(r.removeFromRight(17));
    r.removeFromRight(2);
    curve.setBounds(r.removeFromRight(23));
    r.removeFromRight(2);
    amount.setBounds(r.removeFromRight(48));
    r.removeFromRight(2);
    dest.setBounds(r);
}

void ModMatrixComponent::Row::paint(juce::Graphics& g)
{
    g.setColour(state == 1 ? Col::blue : Col::muted.withAlpha(0.6f));
    g.setFont(Look::plain(10.5f));
    g.drawText(juce::String(index + 1), 0, 0, 13, getHeight(), juce::Justification::centredRight);
    const float x = (float) source.getRight() + 2.0f, y = (float) getHeight() * 0.5f;
    g.drawLine(x, y, x + 7.0f, y, 1.2f);
    g.drawLine(x + 4.0f, y - 3.0f, x + 7.5f, y, 1.2f);
    g.drawLine(x + 4.0f, y + 3.0f, x + 7.5f, y, 1.2f);
}

void ModMatrixComponent::Row::tick()
{
    if (!isShowing())
        return;
    auto& s = processor.getAPVTS();
    const bool used = Routes::isUsed(s, index);
    if (state != (used ? 1 : 0))
    {
        state = used ? 1 : 0;
        const bool empty = Routes::source(s, index) == 0 && Routes::dest(s, index) == 0;
        for (auto* c : std::initializer_list<juce::Component*> { &amount, &curve })
            c->setAlpha(used ? 1.0f : 0.4f);
        for (auto* c : std::initializer_list<juce::Component*> { &source, &dest })
            c->setAlpha(empty ? 0.6f : 1.0f);
        clear.setVisible(!empty);
        repaint();
    }
    else
        clear.setVisible(Routes::source(s, index) != 0 || Routes::dest(s, index) != 0);
    ModMatrixSlot slot;
    slot.curve = (ModCurve) (int) get(s, CrossModIDs::modSlotCurve(index));
    amount.setLive(used ? slot.shape(processor.getEngine().getShownSource((ModSource) Routes::source(s, index))) * Routes::amount(s, index) : 0.0f, used);
}

ModMatrixComponent::ModMatrixComponent(CrossModProcessor& p)
{
    for (int i = 0; i < Routes::steps; ++i)
    {
        rows.push_back(std::make_unique<Row>(p, i));
        addAndMakeVisible(*rows.back());
    }
}

void ModMatrixComponent::resized()
{
    constexpr int columns = 4, gap = 8;
    const int perColumn = Routes::steps / columns, w = (getWidth() - gap * (columns - 1)) / columns, h = getHeight() / perColumn;
    for (int i = 0; i < Routes::steps; ++i)
        rows[(size_t) i]->setBounds((i / perColumn) * (w + gap), (i % perColumn) * h, w, h - 4);
}
