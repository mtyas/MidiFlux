#include "HeaderComponent.h"

namespace MidiFlux
{

void HeaderComponent::setUpButton(juce::Button& b, const juce::String& title, const juce::String& help)
{
    b.setTitle(title);
    b.setTooltip(help);
    b.setWantsKeyboardFocus(false);
    addAndMakeVisible(b);
}

HeaderComponent::HeaderComponent(MidiChainProcessor& c, UndoHistoryManager& h) : chain(c), history(h)
{
#if JUCE_MAC
    const juce::String command = "Cmd";
#else
    const juce::String command = "Ctrl";
#endif
    for (auto* b : { &undo, &redo, &previous, &next, &dice })
    {
        b->setWantsKeyboardFocus(false);
        addAndMakeVisible(b);
    }
    undo.setTooltip("Undo (" + command + "+Z)");
    redo.setTooltip("Redo (" + command + "+Shift+Z)");
    undo.onClick = [this] { onUndo(); };
    redo.onClick = [this] { onRedo(); };

    for (int k = 0; k < 12; ++k)
        key.addItem(ScaleTheory::getNoteName(k), k + 1);
    for (int i = 0; i < (int) ScaleTheory::getAllScales().size(); ++i)
        scale.addItem(ScaleTheory::getScaleDef(i).name, i + 1);
    key.setTitle("Key");
    scale.setTitle("Scale");
    key.setTooltip("The key that the modules work in. While the timeline is on, its keys are used instead");
    scale.setTooltip("The scale that the modules work in. While the timeline is on, its scales are used instead");
    key.onChange = [this] { chain.setGlobalRootKey(key.getSelectedId() - 1); onChanged(); };
    scale.onChange = [this] { chain.setGlobalScaleType(scale.getSelectedId() - 1); onChanged(); };
    key.onMenu = [this] { learnMenu(key, "Key", "global:rootKey"); };
    scale.onMenu = [this] { learnMenu(scale, "Scale", "global:scaleType"); };
    for (auto* b : { &key, &scale })
    {
        b->setWantsKeyboardFocus(false);
        addAndMakeVisible(b);
    }
    timeline.setClickingTogglesState(true);
    setUpButton(timeline, "Timeline", "Shows the timeline, which changes the key along your song");

    presets.setTitle("Preset");
    presets.setTooltip("Opens the preset browser, with categories, favourites and search");
    presets.setWantsKeyboardFocus(false);
    const auto known = [](int id) { return id > 0 && id <= (int) PresetManager::getPresets().size(); };
    presets.isOwn = [known](int id) { return known(id) && !PresetManager::getPresets()[(size_t) id - 1].isFactory; };
    presets.describe = [known](int id) { return known(id) ? PresetManager::getPresets()[(size_t) id - 1].description : juce::String(); };
    presets.rename = [this, known](int id, const juce::String& name)
    {
        const bool current = known(id) && PresetManager::getPresets()[(size_t) id - 1].name == chain.getPresetName();
        if (PresetManager::renamePreset(id - 1, name) && current)
            chain.setPresetName(name.trim());
        listPresets();
    };
    presets.remove = [this](int id) { PresetManager::deletePreset(id - 1); listPresets(); };
    addAndMakeVisible(presets);
    previous.onClick = [this] { stepPreset(-1); };
    next.onClick = [this] { stepPreset(1); };
    listPresets();
    setUpButton(file, "Preset file", "Save, load or remove presets");
    file.onClick = [this] { showPresetMenu(); };

    setUpButton(add, "Add module", "Adds a module at the end of the rack");
    add.onClick = [this] { onAddModule(add); };
    dice.onClick = [this] { chain.randomizeRack(true); chain.setPresetName("Random rack"); onChanged(); };
    lock.setClickingTogglesState(true);
    setUpButton(lock, "Lock", "Locks the random choices, so that each bar of the song sounds the same every time. Switch it off and on again for another variation");
    lock.onClick = [this] { chain.setRandomLocked(lock.getToggleState()); onChanged(); };
    mpe.setClickingTogglesState(true);
    setUpButton(mpe, "MPE", "For MPE controllers: every note goes out on a channel of its own, with the bend, pressure and slide of the key it came from");
    mpe.onClick = [this] { chain.setMpe(mpe.getToggleState()); };
    keyboard.setClickingTogglesState(true);
    setUpButton(keyboard, "Keys", "Shows the keyboard");
    bypass.setClickingTogglesState(true);
    bypass.setColour(juce::TextButton::buttonOnColourId, Col::red);
    setUpButton(bypass, "Bypass", "Passes all notes through unchanged");
    bypass.onClick = [this] { chain.setMasterBypassed(bypass.getToggleState()); };
    setUpButton(panic, "Panic", "Ends all notes that hang");
    panic.onClick = [this] { onPanic(); };
    tick();
}

void HeaderComponent::tick()
{
    undo.setEnabled(history.canUndo());
    redo.setEnabled(history.canRedo());
    if (!key.isPopupActive())
        key.setSelectedId(chain.getGlobalRootKey() + 1, juce::dontSendNotification);
    if (!scale.isPopupActive())
        scale.setSelectedId(chain.getGlobalScaleType() + 1, juce::dontSendNotification);
    const bool followed = chain.getScaleProgression().isEnabled();
    for (auto* b : { &key, &scale })
        if (const float a = followed ? 0.4f : 1.0f; a != b->getAlpha())
            b->setAlpha(a);
    lock.setToggleState(chain.isRandomLocked(), juce::dontSendNotification);
    mpe.setToggleState(chain.isMpe(), juce::dontSendNotification);
    bypass.setToggleState(chain.isMasterBypassed(), juce::dontSendNotification);
    if (chain.getPresetName() != shownPreset)
        showPresetName();
    const auto now = chain.getMidiLearnManager().isLearning() ? chain.getMidiLearnManager().getLearningParamID() : juce::String();
    if (now != learning)
    {
        learning = now;
        repaint();
    }
}

// Presets --------------------------------------------------------------------------------------------

void HeaderComponent::listPresets()
{
    presets.clear(juce::dontSendNotification);
    const auto& all = PresetManager::getPresets();
    juce::StringArray categories; // the plugin's own first
    for (const bool factory : { true, false })
        for (const auto& p : all)
            if (p.isFactory == factory)
                categories.addIfNotAlreadyThere(p.category);
    for (const auto& category : categories)
    {
        presets.addSectionHeading(category);
        for (int i = 0; i < (int) all.size(); ++i)
            if (all[(size_t) i].category == category)
                presets.addItem(all[(size_t) i].name, i + 1);
    }
    presets.onChange = [this] { if (presets.getSelectedId() > 0) choosePreset(presets.getSelectedId() - 1); };
    showPresetName();
}

int HeaderComponent::findPreset() const
{
    return PresetManager::find(chain.getPresetName());
}

void HeaderComponent::showPresetName()
{
    shownPreset = chain.getPresetName();
    if (const int i = findPreset(); i >= 0)
        presets.setSelectedId(i + 1, juce::dontSendNotification);
    else
    {
        presets.setSelectedId(0, juce::dontSendNotification);
        presets.setText(shownPreset.isNotEmpty() ? shownPreset : juce::String("Choose a preset"), juce::dontSendNotification);
    }
}

void HeaderComponent::choosePreset(int index)
{
    PresetManager::applyPreset(chain, index);
    onChanged();
}

void HeaderComponent::stepPreset(int by)
{
    presets.step(by);
}

void HeaderComponent::showPresetMenu()
{
    const juce::Component::SafePointer<HeaderComponent> safe(this);
    const int index = findPreset();
    const auto name = chain.getPresetName();
    const auto then = [safe](void (HeaderComponent::*f)()) { return [safe, f] { if (safe != nullptr) (safe.getComponent()->*f)(); }; };
    juce::PopupMenu menu;
    menu.addItem(juce::String::fromUTF8("Save as new preset\xe2\x80\xa6"), then(&HeaderComponent::askForName));
    menu.addItem(index >= 0 ? "Save over \"" + name + "\"" : juce::String("Save over this preset"), index >= 0, false, [safe, index]
    {
        if (safe != nullptr)
            PresetManager::saveCurrentPreset(index, safe->chain.getState());
    });
    menu.addItem(index >= 0 ? "Delete \"" + name + "\"" : juce::String("Delete this preset"), index >= 0, false, [safe, index]
    {
        if (safe == nullptr)
            return;
        PresetManager::deletePreset(index);
        safe->listPresets();
    });
    menu.addItem("Random preset", [safe] { if (safe != nullptr) safe->presets.loadRandom(); });
    menu.addSeparator();
    menu.addItem(juce::String::fromUTF8("Save to a file\xe2\x80\xa6"), then(&HeaderComponent::savePresetFile));
    menu.addItem(juce::String::fromUTF8("Load from a file\xe2\x80\xa6"), then(&HeaderComponent::loadPresetFile));
    menu.addSeparator();
    juce::PopupMenu sure;
    sure.addItem("Yes, and remove my own presets", [safe]
    {
        PresetManager::resetToFactoryDefaults();
        if (safe != nullptr)
            safe->listPresets();
    });
    menu.addSubMenu("Bring back the factory presets", sure);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(file));
}

void HeaderComponent::askForName()
{
    const int index = findPreset();
    const auto& all = PresetManager::getPresets();
    const bool own = index >= 0 && !all[(size_t) index].isFactory;
    juce::StringArray categories { "My presets" };
    for (const auto& p : all)
        if (!p.isFactory)
            categories.addIfNotAlreadyThere(p.category);
    PresetBox::askToSave(*this, own ? all[(size_t) index].name : juce::String("My preset"), categories, own ? all[(size_t) index].category : categories[0],
                         [](const juce::String& name, const juce::String&) { return PresetManager::find(name) >= 0; },
                         [this](const juce::String& name, const juce::String& category)
                         {
                             chain.setPresetName(name);
                             PresetManager::addPreset(name, chain.getState(), category.isNotEmpty() ? category : juce::String("My presets"));
                             listPresets();
                         });
}

void HeaderComponent::savePresetFile()
{
    const auto name = juce::File::createLegalFileName(chain.getPresetName().isNotEmpty() ? chain.getPresetName() : juce::String("MidiFluxPreset"));
    chooser = std::make_unique<juce::FileChooser>("Save preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(name + ".midiflux"), "*.midiflux");
    const juce::Component::SafePointer<HeaderComponent> safe(this);
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe](const juce::FileChooser& fc)
    {
        const auto result = fc.getResult();
        if (safe == nullptr || result == juce::File())
            return;
        if (const auto xml = safe->chain.getState().createXml(); xml == nullptr || !xml->writeTo(result))
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Preset not saved", "This file could not be written:\n" + result.getFullPathName());
    });
}

void HeaderComponent::loadPresetFile()
{
    chooser = std::make_unique<juce::FileChooser>("Load preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.midiflux");
    const juce::Component::SafePointer<HeaderComponent> safe(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe](const juce::FileChooser& fc)
    {
        const auto result = fc.getResult();
        if (safe == nullptr || !result.existsAsFile())
            return;
        const auto xml = juce::parseXML(result);
        const auto state = xml != nullptr ? juce::ValueTree::fromXml(*xml) : juce::ValueTree();
        if (!state.hasType(safe->chain.getState().getType()))
        {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Preset not loaded", result.getFileName() + " is not a MidiFlux preset.");
            return;
        }
        safe->chain.setState(state);
        safe->chain.setPresetName(result.getFileNameWithoutExtension());
        safe->onChanged();
    });
}

void HeaderComponent::learnMenu(juce::Component& target, const juce::String& title, const juce::String& id)
{
    juce::PopupMenu menu;
    menu.addSectionHeader(title);
    addLearnItems(menu, chain, id, *this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target));
}

// Layout ---------------------------------------------------------------------------------------------

void HeaderComponent::resized()
{
    auto area = getLocalBounds().reduced(12, 8);
    dividers.clear();
    const auto left = [&](juce::Component& c, int width, int space = 5) { c.setBounds(area.removeFromLeft(width)); area.removeFromLeft(space); };
    const auto right = [&](juce::Component& c, int width, int space = 5) { c.setBounds(area.removeFromRight(width)); area.removeFromRight(space); };
    const auto divide = [&](bool fromLeft) { auto d = fromLeft ? area.removeFromLeft(13) : area.removeFromRight(13); dividers.add(d.getCentreX() - (fromLeft ? 3 : -3)); };

    area.removeFromLeft(112);
    left(undo, 28);
    left(redo, 28);
    divide(true);
    left(key, 54);
    left(scale, 172);
    left(timeline, 68);
    divide(true);

    right(panic, 50);
    right(bypass, 56);
    divide(false);
    right(keyboard, 44);
    right(mpe, 42);
    right(lock, 44);
    divide(false);
    right(dice, 30);
    right(add, 76);
    divide(false);
    // The names of presets need no more than this
    if (const int spare = area.getWidth() - 440; spare > 0)
        area.reduce(spare / 2, 0);
    right(file, 42);
    right(next, 24);
    previous.setBounds(area.removeFromLeft(24));
    area.removeFromLeft(5);
    presets.setBounds(area);
}

void HeaderComponent::paint(juce::Graphics& g)
{
    g.setColour(Col::edge);
    g.fillRect(0, getHeight() - 1, getWidth(), 1);
    for (const int x : dividers)
        g.fillRect(x, 12, 1, getHeight() - 24);

    // Three notes that pass a line and come out changed
    const juce::Rectangle<float> mark(12.0f, (float) getHeight() * 0.5f - 8.0f, 16.0f, 16.0f);
    g.setColour(Col::input);
    g.fillRoundedRectangle(mark.getX(), mark.getY() + 6.5f, 5.0f, 3.0f, 1.0f);
    g.setColour(Col::accent);
    for (int i = 0; i < 3; ++i)
        g.fillRoundedRectangle(mark.getX() + 7.0f + (float) i * 1.5f, mark.getY() + 1.5f + (float) (2 - i) * 5.0f, 6.0f, 3.0f, 1.0f);
    g.setColour(Col::text);
    g.setFont(Look::bold(17.0f));
    g.drawText("MidiFlux", 34, 0, 84, getHeight(), juce::Justification::centredLeft, false);
    if (learning.startsWith("global:"))
        drawLearnFrame(g, (learning == "global:rootKey" ? key.getBounds() : learning == "global:scaleType" ? scale.getBounds() : timeline.getBounds()).toFloat().expanded(4.0f));
}

} // namespace MidiFlux
