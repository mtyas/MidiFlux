#include "BlockCardComponent.h"

namespace MidiFlux
{

void BlockCardComponent::Toggle::paintButton(juce::Graphics& g, bool over, bool)
{
    const auto area = getLocalBounds().toFloat();
    const bool on = getToggleState();
    if (kind == Kind::Power)
    {
        const auto c = area.getCentre();
        const float r = 5.5f;
        juce::Path p;
        p.addCentredArc(c.x, c.y, r, r, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
        p.startNewSubPath(c.x, c.y - r - 1.0f);
        p.lineTo(c.x, c.y - 0.5f);
        g.setColour(on ? Col::accent : over ? Col::text : Col::muted);
        g.strokePath(p, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }
    const auto box = area.reduced(0.5f, 5.5f);
    if (on)
    {
        g.setColour(Col::accent);
        g.fillRoundedRectangle(box, 3.0f);
    }
    g.setColour(on ? Col::accent : Col::controlEdge.withMultipliedAlpha(isEnabled() ? 1.0f : 0.5f));
    g.drawRoundedRectangle(box, 3.0f, 1.0f);
    g.setColour((on ? Col::background : over ? Col::text : Col::muted).withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f));
    g.setFont(Look::plain(10.5f));
    g.drawText(word, area, juce::Justification::centred, false);
}

BlockCardComponent::BlockCardComponent(MidiChainProcessor& chain, std::shared_ptr<MidiBlock> block, int index)
    : edit(chain, std::move(block), index), picture(edit)
{
    setName(edit.block->getDisplayName());
    setTitle(edit.block->getDisplayName());
    edit.onChanged = [this](const juce::String& name) { changed(name); };
    addAndMakeVisible(picture);

    power.setTooltip("Switches this module on or off. Right-click for MIDI learn");
    power.onClick = [this] { edit.block->setBypassed(!edit.block->isBypassed()); changed(); };
    power.onMenu = [this] { showSwitchMenu(power, "power"); };
    routing.onClick = [this]
    {
        edit.block->setRoutingMode(edit.block->getRoutingMode() == RoutingMode::Parallel ? RoutingMode::Series : RoutingMode::Parallel);
        changed();
    };
    routing.onMenu = [this] { showSwitchMenu(routing, "routing"); };
    solo.word = "Solo";
    solo.setTooltip("Leaves out all modules that are not on solo");
    solo.onClick = [this] { edit.block->setSoloed(!edit.block->isSoloed()); changed(); };
    solo.onMenu = [this] { showSwitchMenu(solo, "solo"); };
    dice.onClick = [this] { edit.block->randomize(); changed(); };
    more.onClick = [this] { showMenu(); };
    remove.onClick = [this] { if (onAction) onAction(edit.index, Action::Remove); };
    for (auto* b : std::initializer_list<juce::Component*> { &power, &routing, &solo, &dice, &more, &remove })
        addAndMakeVisible(b);

    for (int i = 0; i < edit.block->getNumParameters(); ++i)
    {
        if (edit.def(i).options.empty())
            addAndMakeVisible(*knobs.emplace_back(std::make_unique<BlockKnob>(edit, i)));
        else
            addAndMakeVisible(*choices.emplace_back(std::make_unique<BlockChoice>(edit, i)));
    }
    refresh();
}

BlockCardComponent::~BlockCardComponent() = default;

void BlockCardComponent::changed(const juce::String& name)
{
    if (onChanged)
        onChanged(name);
    refresh();
    repaint();
}

void BlockCardComponent::setBlockIndex(int i)
{
    if (i == edit.index)
        return;
    edit.index = i;
    refresh();
    repaint();
}

void BlockCardComponent::refresh()
{
    auto& b = *edit.block;
    if (b.isBypassed() != shownBypassed)
    {
        shownBypassed = b.isBypassed();
        for (auto& k : knobs) k->setEnabled(true);
        repaint();
    }
    power.setToggleState(!shownBypassed, juce::dontSendNotification);
    solo.setToggleState(b.isSoloed(), juce::dontSendNotification);
    const bool parallel = b.getRoutingMode() == RoutingMode::Parallel, first = edit.index == 0;
    if (const juce::String word = parallel ? "Parallel" : "Series"; word != routing.word || routing.isEnabled() == first)
    {
        routing.word = word;
        routing.setEnabled(!first);
        routing.setTooltip(first ? "The first module always gets the notes you play"
                         : parallel ? "Parallel: gets the notes you play, and adds its own to those of the modules before it. Click for Series"
                                    : "Series: gets the notes of the module before it. Click for Parallel, to get the notes you play instead");
        routing.repaint();
    }
    routing.setToggleState(parallel && !first, juce::dontSendNotification);

    // The lamp beside the name
    const float now = b.hasActivityAndDecay() ? 1.0f : juce::jmax(0.0f, glow - 0.12f);
    if (juce::roundToInt(now * 8.0f) != juce::roundToInt(glow * 8.0f))
        repaint(0, 0, getWidth(), headerHeight);
    glow = now;

    const auto id = edit.chain.getMidiLearnManager().isLearning() ? edit.chain.getMidiLearnManager().getLearningParamID() : juce::String();
    if (id != learning)
    {
        learning = id;
        repaint();
    }
    for (auto& k : knobs) k->refresh();
    for (auto& c : choices) c->refresh();
    picture.refresh();
}

void BlockCardComponent::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop(headerHeight);
    header.removeFromRight(4);
    remove.setBounds(header.removeFromRight(20));
    more.setBounds(header.removeFromRight(22));
    dice.setBounds(header.removeFromRight(22));
    header.removeFromRight(4);
    solo.setBounds(header.removeFromRight(30));
    header.removeFromRight(4);
    routing.setBounds(header.removeFromRight(46));
    header.removeFromLeft(6);
    power.setBounds(header.removeFromLeft(20));
    header.removeFromLeft(4);
    nameArea = header.withTrimmedRight(4);

    area.reduce(8, 0);
    area.removeFromBottom(6);

    // Knobs at the bottom, menus above them, and the picture gets all the rest
    const int numKnobs = (int) knobs.size(), numChoices = (int) choices.size();
    const auto rowsFor = [](int count, int perRow) { return count == 0 ? 0 : (count + perRow - 1) / perRow; };
    const int knobRows = rowsFor(numKnobs, juce::jmax(1, area.getWidth() / 60)), choiceRows = rowsFor(numChoices, juce::jmax(1, area.getWidth() / 124));
    const bool roomy = area.getHeight() > 330;
    const int knobHeight = roomy ? 72 : 60, choiceHeight = roomy ? 37 : 34;

    const auto place = [&](auto& items, int rows, int height)
    {
        const int count = (int) items.size(), perRow = rows == 0 ? 1 : (count + rows - 1) / rows;
        auto rest = area.removeFromBottom(rows * height);
        for (int row = 0, i = 0; row < rows; ++row)
        {
            const auto line = rest.removeFromTop(height);
            const int here = juce::jmin(perRow, count - i);
            for (int n = 0; n < here; ++n, ++i)
            {
                const int x = line.getX() + n * line.getWidth() / here, right = line.getX() + (n + 1) * line.getWidth() / here;
                items[(size_t) i]->setBounds(juce::Rectangle<int>::leftTopRightBottom(x, line.getY(), right, line.getBottom()).reduced(2, 1));
            }
        }
    };
    place(knobs, knobRows, knobHeight);
    if (numKnobs > 0 && numChoices > 0)
        area.removeFromBottom(3);
    place(choices, choiceRows, choiceHeight);
    area.removeFromBottom(4);
    picture.setBounds(area);
}

void BlockCardComponent::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setColour(Col::card);
    g.fillRoundedRectangle(area, 6.0f);
    g.setColour(Col::edge);
    g.drawRoundedRectangle(area.reduced(0.5f), 6.0f, 1.0f);

    const auto tint = Look::categoryColour(edit.block->getCategory());
    const auto lamp = juce::Rectangle<float>(6.0f, 6.0f).withCentre({ (float) nameArea.getX() + 3.0f, (float) nameArea.getCentreY() });
    g.setColour(tint.interpolatedWith(juce::Colours::white, glow * 0.7f));
    g.fillEllipse(lamp.expanded(glow * 1.2f));
    g.setColour(shownBypassed ? Col::muted : Col::text);
    g.setFont(Look::bold(13.5f));
    g.drawFittedText(edit.block->getDisplayName(), nameArea.withTrimmedLeft(12), juce::Justification::centredLeft, 1, 0.75f);
}

void BlockCardComponent::paintOverChildren(juce::Graphics& g)
{
    if (shownBypassed)
    {
        // Everything but the header steps back while the module is off
        g.setColour(Col::card.withAlpha(0.62f));
        g.fillRect(getLocalBounds().withTrimmedTop(headerHeight).reduced(6, 0).withTrimmedBottom(4));
    }
    if (learning == learnId("power"))
        drawLearnFrame(g, power.getBounds().toFloat().expanded(16.0f, 0.0f));
    else if (learning == learnId("routing"))
        drawLearnFrame(g, routing.getBounds().toFloat());
}

void BlockCardComponent::showSwitchMenu(Toggle& target, const juce::String& control)
{
    juce::PopupMenu menu;
    menu.addSectionHeader(target.getTitle());
    if (control != "solo")
        addLearnItems(menu, edit.chain, learnId(control), *this);
    menu.addSeparator();
    const auto* automation = edit.chain.getAutomation();
    const auto name = automation == nullptr ? juce::String()
                    : automation->getParameterName(edit.block->getAutomationSlot(), control == "power" ? ChainAutomation::OnSwitch : control == "solo" ? ChainAutomation::SoloSwitch : ChainAutomation::ParallelSwitch);
    menu.addItem(name.isNotEmpty() ? "In your DAW: " + name : "Not in your DAW's list: only 12 modules fit", false, false, [] {});
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target));
}

void BlockCardComponent::showMenu()
{
    const juce::Component::SafePointer<BlockCardComponent> safe(this);
    const auto act = [safe](Action a) { return [safe, a] { if (safe != nullptr && safe->onAction) safe->onAction(safe->edit.index, a); }; };
    juce::PopupMenu menu;
    menu.addSectionHeader(edit.block->getDisplayName());
    menu.addItem("Move left", edit.index > 0, false, act(Action::MoveLeft));
    menu.addItem("Move right", edit.index < edit.chain.getNumBlocks() - 1, false, act(Action::MoveRight));
    menu.addItem("Duplicate", act(Action::Duplicate));
    menu.addSeparator();
    menu.addItem("Reset all settings", [safe]
    {
        if (safe == nullptr)
            return;
        auto& b = *safe->edit.block;
        for (int i = 0; i < b.getNumParameters(); ++i)
            b.setParameterValue(i, b.getParameterDef(i).defaultValue);
        safe->changed();
    });
    menu.addSeparator();
    menu.addItem("Remove", act(Action::Remove));
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(more));
}

void BlockCardComponent::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && e.y < headerHeight)
        showMenu();
}

void BlockCardComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.getMouseDownY() >= headerHeight || e.getDistanceFromDragStart() < 6)
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this); container != nullptr && !container->isDragAndDropActive())
        container->startDragging("midiflux_card:" + juce::String(edit.index), this, juce::ScaledImage(createComponentSnapshot(getLocalBounds().withHeight(headerHeight), true, 2.0f), 2.0));
}

} // namespace MidiFlux
