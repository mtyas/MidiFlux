#include "RackComponent.h"

namespace MidiFlux
{

namespace
{
constexpr int gap = 12;
const juce::StringArray categories { "Generative", "Harmonic", "Timing", "Filter", "Utility" };
}

// ModulePalette --------------------------------------------------------------------------------------

ModulePalette::ModulePalette()
{
    setName("Modules");
    setTitle("Modules");
    for (const auto& category : categories)
    {
        entries.push_back({ category, {}, category, {} });
        for (const auto& item : MidiBlockFactory::getCatalog())
            if (item.category == category)
                entries.push_back({ item.displayName, item.typeId, category, {} });
    }
}

juce::Rectangle<int> ModulePalette::getAreaOf(const juce::String& typeId) const
{
    for (const auto& e : entries)
        if (e.typeId == typeId)
            return e.area;
    return {};
}

void ModulePalette::resized()
{
    auto area = getLocalBounds().reduced(12, 6);
    area.removeFromTop(18); // the heading
    // Columns from top to bottom, and each kind of module in one piece
    constexpr int least = 17;
    const int count = (int) entries.size();
    int rows = juce::jmax(2, area.getHeight() / least), columns = 1;
    // One column for each kind of module, if there is room
    const bool byKind = rows >= 7 && area.getWidth() / categories.size() >= 140;
    const auto lay = [&](bool apply, int rowHeight, int columnWidth)
    {
        int column = 0, row = 0;
        for (int i = 0; i < count; ++i)
        {
            auto& e = entries[(size_t) i];
            const auto size = [&] { return (int) std::count_if(entries.begin(), entries.end(), [&](const Entry& o) { return o.category == e.category; }); };
            if (row >= rows || (e.typeId.isEmpty() && row > 0 && (byKind || row + size() > rows)))
            {
                row = 0;
                ++column;
            }
            if (apply)
                e.area = { area.getX() + column * columnWidth, area.getY() + row * rowHeight, columnWidth - 8, rowHeight };
            ++row;
        }
        return column + 1;
    };
    columns = lay(false, 0, 0);
    // No taller than needed: fewer rows as long as the columns stay wide enough
    while (!byKind && rows > 7 && area.getWidth() / (columns + 1) >= 150)
    {
        const int before = rows--;
        if (const int now = lay(false, 0, 0); area.getWidth() / now < 150) { rows = before; break; }
        else columns = now;
    }
    lay(true, juce::jlimit(least, 28, area.getHeight() / rows), juce::jmin(byKind ? 260 : 210, area.getWidth() / columns));
}

void ModulePalette::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setColour(Col::edge);
    g.drawRoundedRectangle(area.reduced(0.5f), 6.0f, 1.0f);
    g.setColour(Col::muted);
    g.setFont(Look::plain(12.0f));
    g.drawFittedText(message, getLocalBounds().reduced(12, 6).removeFromTop(18), juce::Justification::centredLeft, 1, 0.8f);
    for (int i = 0; i < (int) entries.size(); ++i)
    {
        const auto& e = entries[(size_t) i];
        const auto tint = Look::categoryColour(e.category);
        if (e.typeId.isEmpty())
        {
            g.setColour(tint);
            g.setFont(Look::bold(11.0f));
            g.drawText(e.text, e.area, juce::Justification::centredLeft, false);
            continue;
        }
        if (i == hovered)
        {
            g.setColour(Col::control.brighter(0.1f));
            g.fillRoundedRectangle(e.area.toFloat().reduced(0.0f, 0.5f), 3.0f);
        }
        g.setColour(tint);
        g.fillEllipse(juce::Rectangle<float>(4.0f, 4.0f).withCentre({ (float) e.area.getX() + 6.0f, (float) e.area.getCentreY() }));
        g.setColour(i == hovered ? juce::Colours::white : Col::text);
        g.setFont(Look::plain(12.5f));
        g.drawFittedText(e.text, e.area.withTrimmedLeft(14), juce::Justification::centredLeft, 1, 0.85f);
    }
}

int ModulePalette::find(juce::Point<int> p) const
{
    for (int i = 0; i < (int) entries.size(); ++i)
        if (entries[(size_t) i].typeId.isNotEmpty() && entries[(size_t) i].area.contains(p))
            return i;
    return -1;
}

void ModulePalette::hover(int i)
{
    if (i == hovered)
        return;
    hovered = i;
    setMouseCursor(i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip(i >= 0 ? getModuleHelp(entries[(size_t) i].typeId) : juce::String());
    repaint();
}

void ModulePalette::mouseMove(const juce::MouseEvent& e) { hover(find(e.getPosition())); }

void ModulePalette::mouseDrag(const juce::MouseEvent& e)
{
    const int i = find(e.getMouseDownPosition());
    if (i < 0 || e.getDistanceFromDragStart() < 6)
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this); container != nullptr && !container->isDragAndDropActive())
        container->startDragging("midiflux_new:" + entries[(size_t) i].typeId, this, juce::ScaledImage(createComponentSnapshot(entries[(size_t) i].area, false, 2.0f), 2.0));
}

void ModulePalette::mouseUp(const juce::MouseEvent& e)
{
    if (const int i = find(e.getPosition()); i >= 0 && !e.mouseWasDraggedSinceMouseDown() && !e.mods.isPopupMenu() && onChoose)
        onChoose(entries[(size_t) i].typeId);
}

// RackComponent --------------------------------------------------------------------------------------

RackComponent::RackComponent(MidiChainProcessor& c) : chain(c)
{
    viewport.setViewedComponent(&content, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(9);
    addAndMakeVisible(viewport);
    content.addAndMakeVisible(palette);
    palette.onChoose = [this](const juce::String& type) { add(type, chain.getNumBlocks()); };
    chain.onChainModified = [this] { triggerAsyncUpdate(); };
    updateCards();
}

RackComponent::~RackComponent()
{
    chain.onChainModified = nullptr; // the processor outlives this window
    cancelPendingUpdate();
}

void RackComponent::tick()
{
    if (isShowing())
        for (auto& card : cards)
            card->refresh();
}

void RackComponent::updateCards()
{
    std::vector<std::unique_ptr<BlockCardComponent>> next;
    for (int i = 0; auto block = chain.shareBlock(i); ++i)
    {
        const auto old = std::find_if(cards.begin(), cards.end(), [&](const auto& c) { return c != nullptr && c->getBlock() == block; });
        if (old != cards.end())
        {
            next.push_back(std::move(*old));
            next.back()->setBlockIndex(i);
            continue;
        }
        auto card = std::make_unique<BlockCardComponent>(chain, block, i);
        card->onAction = [this](int index, BlockCardComponent::Action a) { act(index, a); };
        card->onChanged = [this](const juce::String& name) { changed(name); };
        content.addAndMakeVisible(*card);
        next.push_back(std::move(card));
    }
    cards = std::move(next);
    place();
}

void RackComponent::resized()
{
    viewport.setBounds(getLocalBounds());
    place();
}

void RackComponent::place()
{
    const int count = (int) cards.size(), height = getHeight();
    if (getWidth() < 100 || height < 100)
        return;
    const int left = gap, top = 8;

    // Up to four modules stand in one row and the list of modules takes what is left; more go into rows of three or four
    int columns = count <= 2 ? 2 : count <= 4 ? count : count <= 6 ? 3 : 4;
    columns = juce::jmax(columns, juce::jmin(count, getWidth() / 420)); // very wide windows
    const int rows = juce::jmax(1, (count + columns - 1) / columns);
    const bool below = count > 0 && rows == 1 && count == columns;
    const int free = height - 2 * top;
    constexpr int leastCard = 286;
    const int paletteHeight = below ? juce::jlimit(150, 172, free * 3 / 10) : 0;
    int cardHeight = juce::jmax(leastCard, below ? free - paletteHeight - gap : (free - (rows - 1) * gap) / rows);
    const int total = top * 2 + rows * cardHeight + (rows - 1) * gap + (below ? paletteHeight + gap : 0);
    const int right = getWidth() - gap - (total > height ? 6 : 0);
    content.setSize(getWidth() - (total > height ? viewport.getScrollBarThickness() : 0), juce::jmax(total, height));

    const auto cell = [&](int i)
    {
        const int column = i % columns, row = i / columns, space = right - left + gap;
        const int x = left + column * space / columns, end = left + (column + 1) * space / columns - gap;
        return juce::Rectangle<int>::leftTopRightBottom(x, top + row * (cardHeight + gap), end, top + row * (cardHeight + gap) + cardHeight);
    };
    for (int i = 0; i < count; ++i)
        cards[(size_t) i]->setBounds(cell(i));

    const int unused = rows * columns - count;
    palette.setVisible(below || unused > 0 || count == 0);
    palette.message = count == 0 ? "The rack is empty: notes pass through unchanged. Click a module to add it, or drag it where you want it" : "Click a module to add it, or drag it where you want it";
    if (below)
        palette.setBounds(left, top + cardHeight + gap, right - left, paletteHeight);
    else if (count == 0)
        palette.setBounds(left, top, right - left, free);
    else if (unused > 0)
        palette.setBounds(cell(count).withRight(cell(rows * columns - 1).getRight()));
    palette.repaint();
    content.repaint();
}

void RackComponent::Content::paint(juce::Graphics& g)
{
    // The way of the notes from card to card
    for (size_t i = 1; i < rack.cards.size(); ++i)
    {
        const auto from = rack.cards[i - 1]->getBounds(), to = rack.cards[i]->getBounds();
        if (from.getY() != to.getY())
            continue;
        const bool parallel = rack.cards[i]->getBlock()->getRoutingMode() == RoutingMode::Parallel;
        const float x = (float) (from.getRight() + to.getX()) * 0.5f, y = (float) from.getY() + BlockCardComponent::headerHeight * 0.5f;
        g.setColour(Col::muted);
        if (parallel)
        {
            g.drawLine(x - 3.5f, y - 2.0f, x + 3.5f, y - 2.0f, 1.3f);
            g.drawLine(x - 3.5f, y + 2.0f, x + 3.5f, y + 2.0f, 1.3f);
            continue;
        }
        juce::Path p;
        p.startNewSubPath(x - 2.0f, y - 4.0f);
        p.lineTo(x + 2.0f, y);
        p.lineTo(x - 2.0f, y + 4.0f);
        g.strokePath(p, juce::PathStrokeType(1.5f));
    }
}

void RackComponent::Content::paintOverChildren(juce::Graphics& g)
{
    if (rack.dropIndex < 0 || rack.cards.empty())
        return;
    const bool last = rack.dropIndex >= (int) rack.cards.size();
    const auto card = rack.cards[(size_t) (last ? (int) rack.cards.size() - 1 : rack.dropIndex)]->getBounds();
    g.setColour(Col::accent);
    g.fillRoundedRectangle(juce::Rectangle<float>(4.0f, (float) card.getHeight()).withCentre({ (float) (last ? card.getRight() + gap / 2 : card.getX() - gap / 2), (float) card.getCentreY() }), 2.0f);
}

int RackComponent::findDropIndex(juce::Point<int> p) const
{
    p = content.getLocalPoint(this, p);
    for (int i = 0; i < (int) cards.size(); ++i)
    {
        const auto b = cards[(size_t) i]->getBounds().expanded(gap / 2);
        if (p.y < b.getBottom() && p.y >= b.getY() && p.x < b.getRight())
            return p.x < b.getCentreX() ? i : i + 1;
    }
    return (int) cards.size();
}

bool RackComponent::isInterestedInDragSource(const SourceDetails& d) { return d.description.toString().startsWith("midiflux_"); }

void RackComponent::itemDragMove(const SourceDetails& d)
{
    // Scroll on when a card is held at the edge
    viewport.autoScroll(d.localPosition.x, d.localPosition.y, 40, 8);
    if (const int now = findDropIndex(d.localPosition); now != dropIndex)
    {
        dropIndex = now;
        content.repaint();
    }
}

void RackComponent::itemDragExit(const SourceDetails&)
{
    dropIndex = -1;
    content.repaint();
}

void RackComponent::itemDropped(const SourceDetails& d)
{
    int to = std::exchange(dropIndex, -1);
    content.repaint();
    if (to < 0)
        to = findDropIndex(d.localPosition);
    const auto what = d.description.toString();
    if (what.startsWith("midiflux_new:"))
    {
        add(what.fromFirstOccurrenceOf(":", false, false), to);
        return;
    }
    const int from = what.getTrailingIntValue(), count = chain.getNumBlocks();
    if (to > from)
        --to; // the others move up
    to = juce::jlimit(0, juce::jmax(0, count - 1), to);
    if (from >= 0 && from < count && from != to)
    {
        chain.moveBlock(from, to);
        changed();
    }
}

void RackComponent::add(const juce::String& typeId, int index)
{
    chain.insertBlock(index, typeId);
    changed();
    updateCards();
    if (juce::isPositiveAndBelow(index, (int) cards.size()))
    {
        // Show the new one if the rack scrolls
        const auto b = cards[(size_t) index]->getBounds();
        if (b.getBottom() > viewport.getViewArea().getBottom() || b.getY() < viewport.getViewPositionY())
            viewport.setViewPosition(0, b.getY() - 8);
    }
}

void RackComponent::act(int index, BlockCardComponent::Action a)
{
    using Action = BlockCardComponent::Action;
    if (a == Action::MoveLeft && index > 0)
        chain.moveBlock(index, index - 1);
    else if (a == Action::MoveRight && index < chain.getNumBlocks() - 1)
        chain.moveBlock(index, index + 1);
    else if (a == Action::Duplicate)
        chain.duplicateBlock(index);
    else if (a == Action::Remove)
        chain.removeBlock(index); // the card goes a moment later, once its button has finished
    changed();
}

void RackComponent::showAddMenu(juce::Component& target)
{
    const juce::Component::SafePointer<RackComponent> safe(this);
    juce::PopupMenu menu;
    for (const auto& category : categories)
    {
        menu.addSectionHeader(category);
        for (const auto& item : MidiBlockFactory::getCatalog())
            if (item.category == category)
                menu.addItem(item.displayName, [safe, type = item.typeId] { if (safe != nullptr) safe->add(type, safe->chain.getNumBlocks()); });
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target).withMinimumNumColumns(2));
}

} // namespace MidiFlux
