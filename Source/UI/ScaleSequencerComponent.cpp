#include "ScaleSequencerComponent.h"
#include <cmath>

namespace MidiFlux
{

juce::String ScaleSequencerComponent::barsText(float bars)
{
    if (std::abs(bars - 0.25f) < 0.01f) return "1/4 bar";
    if (std::abs(bars - 0.5f) < 0.01f)  return "1/2 bar";
    const auto number = std::abs(bars - std::round(bars)) < 0.01f ? juce::String(juce::roundToInt(bars)) : juce::String(bars, 2);
    return number + (number == "1" ? " bar" : " bars");
}

ScaleSequencerComponent::ScaleSequencerComponent(MidiChainProcessor& c) : chain(c)
{
    const auto setUp = [this](juce::TextButton& b, const juce::String& title, const juce::String& help)
    {
        b.setTitle(title);
        b.setTooltip(help);
        b.setWantsKeyboardFocus(false);
        addAndMakeVisible(b);
    };
    power.setClickingTogglesState(true);
    setUp(power, "Timeline on", "Lets the timeline choose the key and scale while your DAW plays. Right-click for MIDI learn");
    power.onMenu = [this] { learnMenu(); };
    power.onClick = [this] { chain.getScaleProgression().setEnabled(power.getToggleState()); onChanged(); };
    loop.setClickingTogglesState(true);
    setUp(loop, "Loop", "Starts again after the last block. Otherwise the last key stays");
    loop.onClick = [this] { chain.getScaleProgression().setLoop(loop.getToggleState()); onChanged(); };
    setUp(presets, "Timeline presets", "Ready-made and your own key changes");
    presets.onClick = [this] { showPresets(); };
    status.setFont(Look::plain(11.5f));
    status.setColour(juce::Label::textColourId, Col::muted);
    status.setBorderSize(juce::BorderSize<int>(0, 2, 0, 0));
    status.setMinimumHorizontalScale(0.8f);
    addAndMakeVisible(status);
    addAndMakeVisible(track);
    tick();
}

void ScaleSequencerComponent::tick()
{
    auto& p = chain.getScaleProgression();
    power.setToggleState(p.isEnabled(), juce::dontSendNotification);
    power.setButtonText(p.isEnabled() ? "On" : "Off");
    loop.setToggleState(p.isLoop(), juce::dontSendNotification);
    if (!isShowing())
        return;

    // The blocks can also be changed by undo, a preset or the project
    size_t now = 1;
    for (const auto& b : p.getAllBlocks())
        now = now * 31u + (size_t) (b.rootKey * 100 + b.scaleType) + (size_t) juce::roundToInt(b.bars * 4.0f) * 7919u;
    if (now != track.shown)
    {
        track.shown = now;
        track.layOut();
    }
    const auto state = chain.getLastPlaybackState();
    const bool playing = p.isEnabled() && state.isPlaying && chain.isDawPlaying();
    const int block = playing ? state.activeBlockIndex : -1;
    if (block != track.playing || (playing && std::abs(state.blockProgress - track.progress) > 0.002f))
    {
        track.playing = block;
        track.progress = state.blockProgress;
        track.repaint();
    }
    status.setText(playing ? "Bar " + juce::String((int) state.currentBar + 1) + " of " + barsText(p.getTotalBars()).upToFirstOccurrenceOf(" ", false, false)
                           : barsText(p.getTotalBars()) + (p.isEnabled() ? ", waits for your DAW" : " in all"), juce::dontSendNotification);
}

void ScaleSequencerComponent::resized()
{
    auto area = getLocalBounds().reduced(12, 6);
    auto left = area.removeFromLeft(166);
    status.setBounds(left.removeFromBottom(17));
    left.removeFromBottom(3);
    power.setBounds(left.removeFromLeft(42));
    left.removeFromLeft(5);
    loop.setBounds(left.removeFromLeft(46));
    left.removeFromLeft(5);
    presets.setBounds(left);
    area.removeFromLeft(12);
    track.setBounds(area);
}

void ScaleSequencerComponent::paint(juce::Graphics& g)
{
    g.setColour(Col::edge);
    g.fillRect(0, getHeight() - 1, getWidth(), 1);
}

// The blocks -----------------------------------------------------------------------------------------

void ScaleSequencerComponent::Track::layOut()
{
    auto area = getLocalBounds().toFloat();
    if (area.isEmpty())
        return;
    addArea = area.removeFromRight(30.0f);
    area.removeFromRight(6.0f);
    const auto blocks = owner.chain.getScaleProgression().getAllBlocks();
    const int count = (int) blocks.size();
    // As wide as they are long, but none too narrow to read
    const float least = juce::jmin(66.0f, area.getWidth() / (float) juce::jmax(1, count));
    if (taken.part != Part::Edge)
    {
        float width = area.getWidth(), bars = 0.0f;
        for (const auto& b : blocks) bars += b.bars;
        std::vector<bool> narrow((size_t) count, false);
        for (bool again = true; again;)
        {
            again = false;
            for (int i = 0; i < count; ++i)
                if (!narrow[(size_t) i] && blocks[(size_t) i].bars / juce::jmax(0.01f, bars) * width < least)
                {
                    narrow[(size_t) i] = again = true;
                    width -= least;
                    bars -= blocks[(size_t) i].bars;
                }
        }
        pixelsPerBar = bars > 0.01f ? width / bars : 1.0f;
    }
    areas.clear();
    float x = area.getX();
    for (const auto& b : blocks)
    {
        const float w = juce::jmax(least, b.bars * pixelsPerBar);
        areas.push_back({ x, area.getY(), w - 3.0f, area.getHeight() });
        x += w;
    }
    repaint();
}

juce::Rectangle<float> ScaleSequencerComponent::Track::partArea(int block, Part part) const
{
    auto a = areas[(size_t) block].reduced(8.0f, 4.0f);
    auto top = a.removeFromTop(a.getHeight() * 0.55f);
    if (part == Part::Key)   return top.removeFromLeft(26.0f);
    if (part == Part::Scale) return top.withTrimmedLeft(28.0f);
    if (part == Part::Bars)  return a.withWidth(juce::jmin(60.0f, a.getWidth()));
    if (part == Part::Close) return a.removeFromRight(14.0f);
    if (part == Part::Edge)  return areas[(size_t) block].withLeft(areas[(size_t) block].getRight() - 6.0f).expanded(2.0f, 0.0f);
    return areas[(size_t) block];
}

ScaleSequencerComponent::Track::Hit ScaleSequencerComponent::Track::find(juce::Point<float> p) const
{
    if (addArea.contains(p))
        return { -1, Part::Add };
    for (int i = 0; i < (int) areas.size(); ++i)
    {
        if (partArea(i, Part::Edge).contains(p))
            return { i, Part::Edge };
        if (areas[(size_t) i].contains(p))
        {
            for (const auto part : { Part::Close, Part::Key, Part::Scale, Part::Bars })
                if (partArea(i, part).contains(p) && (part != Part::Close || areas.size() > 1))
                    return { i, part };
            return { i, Part::Body };
        }
    }
    return {};
}

void ScaleSequencerComponent::Track::paint(juce::Graphics& g)
{
    auto& progression = owner.chain.getScaleProgression();
    const bool on = progression.isEnabled();
    for (int i = 0; i < juce::jmin((int) areas.size(), progression.getNumBlocks()); ++i)
    {
        const auto b = progression.getBlock(i);
        const auto area = areas[(size_t) i];
        const bool here = i == playing, over = hovered.block == i || (taken.block == i && taken.part != Part::None);
        g.setColour(Col::control.brighter(over ? 0.10f : 0.0f).withMultipliedAlpha(on ? 1.0f : 0.7f));
        g.fillRoundedRectangle(area, 4.0f);
        if (here)
        {
            g.saveState();
            g.reduceClipRegion(area.withWidth(area.getWidth() * progress).getSmallestIntegerContainer());
            g.setColour(Col::accent.withAlpha(0.28f));
            g.fillRoundedRectangle(area, 4.0f);
            g.restoreState();
            g.setColour(Col::text);
            g.fillRect(area.getX() + area.getWidth() * progress - 0.75f, area.getY(), 1.5f, area.getHeight());
        }
        g.setColour(here ? Col::accent : Col::controlEdge);
        g.drawRoundedRectangle(area.reduced(0.5f), 4.0f, 1.0f);

        const auto lit = [&](Part part) { return hovered == Hit { i, part }; };
        g.setColour(lit(Part::Key) ? juce::Colours::white : on ? Col::accent : Col::muted);
        g.setFont(Look::bold(15.0f));
        g.drawText(ScaleTheory::getNoteName(b.rootKey), partArea(i, Part::Key), juce::Justification::centredLeft, false);
        const auto name = juce::String(ScaleTheory::getScaleDef(b.scaleType).name);
        const auto place = partArea(i, Part::Scale);
        g.setColour(lit(Part::Scale) ? juce::Colours::white : on ? Col::text : Col::muted);
        g.setFont(Look::plain(12.0f));
        g.drawFittedText(place.getWidth() < 110.0f ? name.upToFirstOccurrenceOf(" (", false, false).replace("Pentatonic", "Penta") : name, place.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        g.setColour(lit(Part::Bars) ? juce::Colours::white : Col::muted);
        g.setFont(Look::plain(11.0f));
        g.drawText(barsText(b.bars), partArea(i, Part::Bars), juce::Justification::centredLeft, false);
        if (over && taken.part == Part::None && areas.size() > 1)
        {
            const auto c = partArea(i, Part::Close).getCentre();
            g.setColour(lit(Part::Close) ? Col::red : Col::muted);
            g.drawLine(c.x - 3.5f, c.y - 3.5f, c.x + 3.5f, c.y + 3.5f, 1.4f);
            g.drawLine(c.x - 3.5f, c.y + 3.5f, c.x + 3.5f, c.y - 3.5f, 1.4f);
        }
        if (lit(Part::Edge) || taken == Hit { i, Part::Edge })
        {
            g.setColour(Col::accent);
            g.fillRoundedRectangle(area.getRight() - 4.0f, area.getY() + 4.0f, 3.0f, area.getHeight() - 8.0f, 1.5f);
        }
    }
    if (dropAt >= 0 && !areas.empty())
    {
        const float x = dropAt < (int) areas.size() ? areas[(size_t) dropAt].getX() - 2.5f : areas.back().getRight() - 0.5f;
        g.setColour(Col::accent);
        g.fillRect(x, 0.0f, 3.0f, (float) getHeight());
    }
    // Drawn last: blocks can grow over it while an edge is dragged
    g.setColour(Col::control.brighter(hovered.part == Part::Add ? 0.12f : 0.0f));
    g.fillRoundedRectangle(addArea, 4.0f);
    g.setColour(Col::controlEdge);
    g.drawRoundedRectangle(addArea.reduced(0.5f), 4.0f, 1.0f);
    g.setColour(Col::text);
    g.drawLine(addArea.getCentreX() - 5.0f, addArea.getCentreY(), addArea.getCentreX() + 5.0f, addArea.getCentreY(), 1.5f);
    g.drawLine(addArea.getCentreX(), addArea.getCentreY() - 5.0f, addArea.getCentreX(), addArea.getCentreY() + 5.0f, 1.5f);
}

void ScaleSequencerComponent::Track::mouseMove(const juce::MouseEvent& e)
{
    const auto now = find(e.position);
    if (now == hovered)
        return;
    hovered = now;
    setMouseCursor(now.part == Part::Edge ? juce::MouseCursor::LeftRightResizeCursor : now.part == Part::None ? juce::MouseCursor::NormalCursor : now.part == Part::Body ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::PointingHandCursor);
    setTooltip(now.part == Part::Edge ? "Drag to make this block longer or shorter" : now.part == Part::Add ? "Adds a block at the end" : now.part == Part::Close ? "Removes this block"
             : now.part == Part::None ? "" : "Click the key, the scale or the length to change it. Drag the block to move it, right-click for more");
    repaint();
}

void ScaleSequencerComponent::Track::mouseExit(const juce::MouseEvent&)
{
    hovered = {};
    repaint();
}

void ScaleSequencerComponent::Track::changed()
{
    if (owner.onChanged)
        owner.onChanged();
    layOut();
}

void ScaleSequencerComponent::Track::mouseDown(const juce::MouseEvent& e)
{
    const auto hit = find(e.position);
    if (e.mods.isPopupMenu())
    {
        if (hit.block >= 0)
            showBlockMenu(hit.block);
        return;
    }
    taken = hit;
    edited = false;
    if (hit.block >= 0)
        startBars = owner.chain.getScaleProgression().getBlock(hit.block).bars;
}

void ScaleSequencerComponent::Track::mouseDrag(const juce::MouseEvent& e)
{
    auto& progression = owner.chain.getScaleProgression();
    if (taken.block < 0)
        return;
    if (taken.part == Part::Edge)
    {
        // Whole bars, and halves and quarters below one
        float bars = startBars + (float) e.getDistanceFromDragStartX() / juce::jmax(4.0f, pixelsPerBar);
        bars = bars < 0.375f ? 0.25f : bars < 0.75f ? 0.5f : juce::jlimit(1.0f, 16.0f, std::round(bars));
        auto b = progression.getBlock(taken.block);
        if (b.bars != bars)
        {
            b.bars = bars;
            progression.setBlock(taken.block, b);
            edited = true;
            layOut();
        }
        return;
    }
    if (e.getDistanceFromDragStart() < 6)
        return;
    int to = (int) areas.size();
    for (int i = (int) areas.size(); --i >= 0;)
        if (e.position.x < areas[(size_t) i].getCentreX())
            to = i;
    if (to != dropAt)
    {
        dropAt = to;
        repaint();
    }
}

void ScaleSequencerComponent::Track::mouseUp(const juce::MouseEvent& e)
{
    auto& progression = owner.chain.getScaleProgression();
    const auto was = std::exchange(taken, {});
    const int to = std::exchange(dropAt, -1);
    if (was.part == Part::Edge)
    {
        if (edited)
            changed();
        else
            layOut();
        return;
    }
    if (to >= 0 && was.block >= 0)
    {
        const int target = juce::jlimit(0, progression.getNumBlocks() - 1, to > was.block ? to - 1 : to);
        if (target != was.block)
        {
            progression.moveBlock(was.block, target);
            changed();
        }
        repaint();
        return;
    }
    if (e.mouseWasDraggedSinceMouseDown() || !(find(e.position) == was))
        return;
    if (was.part == Part::Add)
    {
        progression.addBlock(progression.getBlock(progression.getNumBlocks() - 1));
        changed();
    }
    else if (was.part == Part::Close)
    {
        progression.removeBlock(was.block);
        hovered = {};
        changed();
    }
    else if (was.block >= 0)
        choose(was.block, was.part);
}

void ScaleSequencerComponent::Track::choose(int block, Part part)
{
    const juce::Component::SafePointer<Track> safe(this);
    const auto now = owner.chain.getScaleProgression().getBlock(block);
    const auto put = [safe, block](auto&& edit)
    {
        return [safe, block, edit]
        {
            if (safe == nullptr)
                return;
            auto& progression = safe->owner.chain.getScaleProgression();
            auto b = progression.getBlock(block);
            edit(b);
            b.label = {};
            progression.setBlock(block, b);
            safe->changed();
        };
    };
    juce::PopupMenu menu;
    if (part == Part::Key)
        for (int k = 0; k < 12; ++k)
            menu.addItem(ScaleTheory::getNoteName(k), true, k == now.rootKey, put([k](ScaleSeqBlock& b) { b.rootKey = k; }));
    else if (part == Part::Bars)
        for (const float bars : { 0.25f, 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 16.0f })
            menu.addItem(barsText(bars), true, std::abs(bars - now.bars) < 0.01f, put([bars](ScaleSeqBlock& b) { b.bars = bars; }));
    else
        for (int s = 0; s < (int) ScaleTheory::getAllScales().size(); ++s)
            menu.addItem(ScaleTheory::getScaleDef(s).name, true, s == now.scaleType, put([s](ScaleSeqBlock& b) { b.scaleType = s; }));
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(partArea(block, part == Part::Body ? Part::Scale : part).toNearestInt())));
}

void ScaleSequencerComponent::Track::showBlockMenu(int block)
{
    const juce::Component::SafePointer<Track> safe(this);
    const auto act = [safe](auto&& action) { return [safe, action] { if (safe != nullptr) { action(safe->owner.chain.getScaleProgression()); safe->changed(); } }; };
    const int count = (int) areas.size();
    juce::PopupMenu menu;
    menu.addItem("Duplicate", act([block](ScaleProgression& p) { p.duplicateBlock(block); }));
    menu.addItem("Move left", block > 0, false, act([block](ScaleProgression& p) { p.moveBlock(block, block - 1); }));
    menu.addItem("Move right", block < count - 1, false, act([block](ScaleProgression& p) { p.moveBlock(block, block + 1); }));
    menu.addSeparator();
    menu.addItem("Remove", count > 1, false, act([block](ScaleProgression& p) { p.removeBlock(block); }));
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition());
}

// Presets --------------------------------------------------------------------------------------------

void ScaleSequencerComponent::learnMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader("Timeline");
    addLearnItems(menu, chain, "global:scaleSeqEnable", *this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(power));
}

void ScaleSequencerComponent::showPresets()
{
    const juce::Component::SafePointer<ScaleSequencerComponent> safe(this);
    const auto load = [safe](auto&& action)
    {
        return [safe, action]
        {
            if (safe == nullptr)
                return;
            // Whether the timeline is on and loops stays as it is
            auto& p = safe->chain.getScaleProgression();
            const bool on = p.isEnabled(), loops = p.isLoop();
            action(p);
            p.setEnabled(on);
            p.setLoop(loops);
            safe->track.layOut();
            safe->onChanged();
        };
    };
    juce::PopupMenu menu;
    menu.addSectionHeader("Ready-made");
    const char* names[] { "Pop: C, G, Am, F", "Jazz: 2-5-1-6", "Cinematic: Am, F, C, G", "Blues in E, 12 bars", "Modes: D, G, C, E", "Neo soul: F, Em, Dm, C" };
    for (int i = 0; i < 6; ++i)
        menu.addItem(names[i], load([i](ScaleProgression& p) { p.loadPresetProgression(i); }));
    const auto& own = ScaleProgression::getUserProgressions();
    if (!own.empty())
    {
        menu.addSectionHeader("My own");
        juce::PopupMenu remove;
        for (int i = 0; i < (int) own.size(); ++i)
        {
            menu.addItem(own[(size_t) i].name, load([blocks = own[(size_t) i].blocks](ScaleProgression& p) { p.setAllBlocks(blocks); }));
            remove.addItem(own[(size_t) i].name, [i] { ScaleProgression::deleteUserProgression(i); });
        }
        menu.addSubMenu("Delete", remove);
    }
    menu.addSeparator();
    const auto then = [safe](auto&& f) { return [safe, f] { if (safe != nullptr) f(*safe); }; };
    menu.addItem(juce::String::fromUTF8("Save\xe2\x80\xa6"), then([](ScaleSequencerComponent& s) { s.askForName(); }));
    menu.addItem(juce::String::fromUTF8("Save to a file\xe2\x80\xa6"), then([](ScaleSequencerComponent& s) { s.chooseFile(true); }));
    menu.addItem(juce::String::fromUTF8("Load from a file\xe2\x80\xa6"), then([](ScaleSequencerComponent& s) { s.chooseFile(false); }));
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(presets));
}

void ScaleSequencerComponent::askForName()
{
    auto* window = new juce::AlertWindow("Save key changes", "Name:", juce::MessageBoxIconType::NoIcon, this);
    window->setLookAndFeel(&getLookAndFeel());
    window->addTextEditor("name", "My key changes " + juce::String(ScaleProgression::getUserProgressions().size() + 1));
    window->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    const juce::Component::SafePointer<ScaleSequencerComponent> safe(this);
    window->enterModalState(true, juce::ModalCallbackFunction::create([safe, window](int result)
    {
        const std::unique_ptr<juce::AlertWindow> gone(window);
        const auto name = window->getTextEditorContents("name").trim();
        window->setLookAndFeel(nullptr);
        if (result == 1 && name.isNotEmpty() && safe != nullptr)
            ScaleProgression::addUserProgression(name, safe->chain.getScaleProgression().getAllBlocks());
    }));
}

void ScaleSequencerComponent::chooseFile(bool save)
{
    const auto folder = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser>(save ? "Save key changes" : "Load key changes", save ? folder.getChildFile("KeyChanges.midifluxprog") : folder, "*.midifluxprog");
    const auto flags = juce::FileBrowserComponent::canSelectFiles | (save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode);
    const juce::Component::SafePointer<ScaleSequencerComponent> safe(this);
    chooser->launchAsync(flags, [safe, save](const juce::FileChooser& fc)
    {
        const auto result = fc.getResult();
        if (safe == nullptr || result == juce::File())
            return;
        auto& progression = safe->chain.getScaleProgression();
        if (save ? !progression.saveToFile(result) : !progression.loadFromFile(result))
        {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, save ? "Not saved" : "Not loaded",
                                                   result.getFileName() + (save ? " could not be written." : " does not hold MidiFlux key changes."));
            return;
        }
        if (!save)
        {
            safe->track.layOut();
            safe->onChanged();
        }
    });
}

} // namespace MidiFlux
