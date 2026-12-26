#include "TransientSplitEditor.h"
#include "../TransientSplitProcessor.h"

namespace
{
    /** The eight slots, in two rows of four */
    class RackPage : public juce::Component
    {
    public:
        RackPage(omni::State& s, TransientSplitEngine& e)
        {
            for (int i = 0; i < 8; ++i)
                addAndMakeVisible(slots.add(new EffectSlotComponent(s, e, i)));
        }

        void resized() override
        {
            const int w = (getWidth() - 24) / 4, h = (getHeight() - 8) / 2;
            for (int i = 0; i < 8; ++i)
                slots[i]->setBounds((i % 4) * (w + 8), (i / 4) * (h + 8), w, h);
        }

        juce::OwnedArray<EffectSlotComponent> slots;
    };
}

// ----------------------------------------------------------------------------------------------------

void InOutMeter::tick()
{
    const bool running = engine.getDisplay().isRunning();
    const std::array<float, 2> now { running ? engine.getInputMeterLevel() : 0.0f, running ? engine.getOutputMeterLevel() : 0.0f };
    for (size_t i = 0; i < 2; ++i)
    {
        levels[i] = std::max(now[i], levels[i] * 0.85f);
        peaks[i] = std::max(peaks[i], now[i]);
    }
    if (isShowing())
        repaint();
}

void InOutMeter::paint(juce::Graphics& g)
{
    auto area = getLocalBounds();
    const int row = area.getHeight() / 2;
    for (size_t i = 0; i < 2; ++i)
    {
        auto r = area.removeFromTop(row);
        g.setColour(TransientLookAndFeel::textMuted);
        g.setFont(omni::bold(10.5f));
        g.drawText(i == 0 ? "IN" : "OUT", r.removeFromLeft(26), juce::Justification::centredLeft);
        g.setColour(peaks[i] >= 1.0f ? juce::Colour(0xffe16b6b) : TransientLookAndFeel::textBright);
        g.setFont(omni::plain(11.0f));
        g.drawText(peaks[i] > 0.001f ? omni::num(omni::toDb(peaks[i]), 1) : juce::String("-inf"), r.removeFromRight(34), juce::Justification::centredRight);
        omni::meter(g, r.reduced(2, 0).withSizeKeepingCentre(r.getWidth() - 6, 9).toFloat(), levels[i], i == 0 ? juce::Colour(0xff68d590) : juce::Colour(0xff71a2df));
    }
}

// ----------------------------------------------------------------------------------------------------

OmniContent::OmniContent(TransientSplitProcessor& p)
    : processor(p), abButton(p.getABCompare()), meter(p.getEngine()), strip(p.getAPVTS(), p.getEngine())
{
    auto& state = p.getAPVTS();
    auto& engine = p.getEngine();

    undoButton.setTooltip("Undo (Ctrl or Cmd + Z)");
    redoButton.setTooltip("Redo (Ctrl or Cmd + Shift + Z)");
    undoButton.onClick = [this] { processor.undoLastChange(); };
    redoButton.onClick = [this] { processor.getUndoManager().redo(); };
    previousButton.setTooltip("Previous preset");
    nextButton.setTooltip("Next preset");
    saveButton.setTooltip("Save these settings as a preset of your own");
    importButton.setTooltip("Load a preset from a file");
    deleteButton.setTooltip("Delete this preset. Only for presets of your own");
    previousButton.onClick = [this] { stepPreset(-1); };
    nextButton.onClick = [this] { stepPreset(1); };
    saveButton.onClick = [this] { savePreset(); };
    importButton.onClick = [this] { importPreset(); };
    deleteButton.onClick = [this] { deletePreset(); };
    presets.setTextWhenNothingSelected("Choose a preset");
    presets.isOwn = [this](int id) { return id > 0 && id <= processor.getPresetManager().getNumPresets() && !processor.getPresetManager().isPresetFactory(id - 1); };
    presets.rename = [this](int id, const juce::String& name) { processor.getPresetManager().renamePreset(id - 1, name); updatePresetList(); };
    presets.remove = [this](int id) { processor.getPresetManager().deletePreset(id - 1); updatePresetList(); };
    presets.onChange = [this]
    {
        if (const int i = presets.getSelectedId() - 1; i >= 0)
            processor.getPresetManager().loadPreset(i);
        shownPreset = processor.getPresetManager().getCurrentPresetName();
    };
    for (auto* c : std::initializer_list<juce::Component*> { &undoButton, &redoButton, &abButton, &previousButton, &nextButton, &saveButton, &importButton, &deleteButton, &presets })
        addAndMakeVisible(c);
    updatePresetList();

    listen.attach(state, IDs::listen.getParamID(), "Listen: plays one split on its own, before the effects");
    const int listening = listen.getSelectedId(); // a changed text would lose it
    listen.changeItemText(1, "Everything");
    listen.setSelectedId(listening, juce::dontSendNotification);
    match.attach(state, IDs::loudnessMatch.getParamID(), juce::Colour(0xff5fd1a7), "Loudness match: keeps the result as loud as the input, for a fair comparison");
    difference.attach(state, IDs::difference.getParamID(), juce::Colour(0xffda68a0), "Plays only what OmniSplit adds or takes away. Silence means nothing changed");
    limiter.attach(state, IDs::masterLimiter.getParamID(), juce::Colour(0xffe1a551), "Keeps the output below 0 dB");
    quality.attach(state, IDs::hqDistortion.getParamID(), juce::Colour(0xff63b8de), "High quality: runs the distortion effects at four times the sample rate, for cleaner highs. Uses more CPU");
    outputs.addItemList({ "Stereo mix", "Attack and Body apart", "Auto (as in the DAW)" }, 1);
    outputs.attach(state, IDs::outputRoutingMode.getParamID(), "Outputs. Stereo mix: every bus on the main output. Attack and Body apart: on outputs 1 and 2, without effects. Auto: uses the outputs your DAW has switched on");

    balance.attach(state, IDs::masterBalance.getParamID(), &engine, ModDest::Master_Balance);
    balance.setTextFunctions([](double v)
    {
        const int amount = juce::roundToInt(std::abs(v) * 100.0);
        return amount == 0 ? juce::String("Even") : (v < 0.0 ? "Attack " : "Body ") + juce::String(amount);
    }, [](const juce::String& t)
    {
        const double v = std::abs(t.retainCharacters("0123456789.").getDoubleValue()) * 0.01;
        return t.trim().startsWithIgnoreCase("a") || t.trim().startsWithChar('-') ? -v : v;
    });
    balance.setTooltip("Turns the Attack or the Body down");
    dryWet.attach(state, IDs::masterDryWet.getParamID(), &engine, ModDest::Master_DryWet);
    dryWet.setTooltip("How much you hear of the result, against the sound that comes in");
    gain.attach(state, IDs::masterGain.getParamID(), &engine, ModDest::Master_Gain);
    gain.setTooltip("Level at the end");
    for (auto* c : std::initializer_list<juce::Component*> { &listen, &outputs, &match, &difference, &limiter, &quality, &meter, &balance, &dryWet, &gain })
        addAndMakeVisible(c);

    auto split = std::make_unique<PreProcessorsCombinedComponent>(state, engine);
    splits = split.get();
    pages[splitPage] = std::move(split);
    auto rack = std::make_unique<RackPage>(state, engine);
    auto routing = std::make_unique<AudioRoutingDiagramComponent>(state, engine);
    routing->chooseEffect = [r = rack.get()](int slot, juce::Component& button) { r->slots[slot]->chooseEffect(&button); };
    pages[rackPage] = std::move(rack);
    pages[routingPage] = std::move(routing);
    pages[modulatorsPage] = std::make_unique<ModulatorsPanelComponent>(state, engine);
    pages[matrixPage] = std::make_unique<ModMatrixComponent>(state, engine);
    static const char* const names[] = { "1   Split", "2   Effects", "3   Routing", "4   Modulators", "5   Mod matrix" };
    static const char* const help[] = { "Take the sound apart", "Eight effects for the parts", "See and patch how the sound flows", "LFOs, followers, macros and pads", "All connections in one list" };
    for (int i = 0; i < numPages; ++i)
    {
        auto& tab = tabs[static_cast<size_t>(i)];
        tab.setButtonText(names[i]);
        tab.setTooltip(help[i]);
        tab.getProperties().set("isNavTab", true);
        tab.onClick = [this, i] { show(i); };
        addAndMakeVisible(tab);
        addChildComponent(*pages[static_cast<size_t>(i)]);
    }
    addAndMakeVisible(strip);
    addAndMakeVisible(cable);
    showSource = [this](int source) { show(source <= 16 ? modulatorsPage : splitPage); if (source > 16) splits->show(source <= 18 ? 0 : 1); };

    setSize(width, height);
    show(splitPage);
}

void OmniContent::show(int page)
{
    for (int i = 0; i < numPages; ++i)
    {
        pages[static_cast<size_t>(i)]->setVisible(i == page);
        tabs[static_cast<size_t>(i)].getProperties().set("isActiveTab", i == page);
        tabs[static_cast<size_t>(i)].repaint();
    }
}

void OmniContent::tick()
{
    processor.getEngine().getDisplay().editorTick();
    if (dragSource != 0)
        cable.repaint();
    auto& undo = processor.getUndoManager();
    undoButton.setEnabled(undo.canUndo());
    redoButton.setEnabled(undo.canRedo());
    if (shownPreset != processor.getPresetManager().getCurrentPresetName())
        updatePresetList();
}

void OmniContent::updatePresetList()
{
    auto& manager = processor.getPresetManager();
    manager.refreshPresetList();
    shownPreset = manager.getCurrentPresetName();
    presets.clear(juce::dontSendNotification);
    int current = 0;
    juce::StringArray categories; // the plugin's own first, then the user's
    for (int i = 0; i < manager.getNumPresets(); ++i)
        categories.addIfNotAlreadyThere(manager.getPresetCategory(i));
    for (const auto& category : categories)
    {
        presets.addSectionHeading(category == "User" ? "My presets" : category);
        for (int i = 0; i < manager.getNumPresets(); ++i)
        {
            if (manager.getPresetCategory(i) != category)
                continue;
            presets.addItem(manager.getPresetName(i), i + 1);
            if (manager.getPresetName(i) == shownPreset)
                current = i + 1;
        }
    }
    presets.setSelectedId(current, juce::dontSendNotification);
    if (current == 0 && shownPreset.isNotEmpty())
        presets.setText(shownPreset, juce::dontSendNotification);
    deleteButton.setEnabled(current > 0 && !manager.isPresetFactory(current - 1));
}

void OmniContent::stepPreset(int by)
{
    presets.step(by);
}

void OmniContent::savePreset()
{
    auto& manager = processor.getPresetManager();
    const int now = presets.getSelectedId() - 1;
    const bool own = now >= 0 && now < manager.getNumPresets() && !manager.isPresetFactory(now);
    juce::StringArray categories { "My presets" };
    for (int i = 0; i < manager.getNumPresets(); ++i)
        categories.addIfNotAlreadyThere(manager.getPresetCategory(i));
    categories.removeString("User");
    PresetBox::askToSave(*this, own ? shownPreset : juce::String("My preset"), categories, own && manager.getPresetCategory(now) != "User" ? manager.getPresetCategory(now) : categories[0],
                         [&manager](const juce::String& name, const juce::String&) { return manager.presetExists(name); },
                         [this, &manager](const juce::String& name, const juce::String& category)
                         {
                             manager.saveCurrentPresetAs(name, category.isEmpty() || category == "My presets" ? juce::String("User") : category);
                             updatePresetList();
                         });
}

void OmniContent::importPreset()
{
    fileChooser = std::make_unique<juce::FileChooser>("Import a preset", processor.getPresetManager().getPresetsDirectory(), "*.xml");
    fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& chooser)
    {
        const auto file = chooser.getResult();
        if (file.existsAsFile() && !processor.getPresetManager().loadPresetFromFile(file))
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Import a preset", "\"" + file.getFileName() + "\" is not an OmniSplit preset.");
        updatePresetList();
    });
}

void OmniContent::deletePreset()
{
    const int now = presets.getSelectedId() - 1;
    if (now < 0 || processor.getPresetManager().isPresetFactory(now))
        return;
    const auto name = processor.getPresetManager().getPresetName(now);
    const juce::Component::SafePointer<OmniContent> safe(this);
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Delete preset", "Move \"" + name + "\" to the bin?", "Delete", "Cancel", this,
        juce::ModalCallbackFunction::create([safe, now, name](int result)
        {
            if (safe == nullptr || result != 1 || safe->processor.getPresetManager().getPresetName(now) != name)
                return;
            safe->processor.getPresetManager().deletePreset(now);
            safe->updatePresetList();
        }));
}

void OmniContent::paint(juce::Graphics& g)
{
    g.fillAll(TransientLookAndFeel::bgDark);
    g.setColour(TransientLookAndFeel::bgCardHeader);
    g.fillRect(0, 0, getWidth(), 74);
    g.setColour(TransientLookAndFeel::borderCol);
    g.drawHorizontalLine(74, 0.0f, static_cast<float>(getWidth()));

    g.setColour(TransientLookAndFeel::accentTransient);
    g.setFont(omni::bold(23.0f));
    g.drawText("OMNISPLIT", 14, 14, 140, 26, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xffe1aa58));
    g.setFont(omni::bold(11.0f));
    g.drawText("Created by mtyas", 15, 41, 140, 16, juce::Justification::centredLeft);
    g.setColour(TransientLookAndFeel::textMuted);
    g.setFont(omni::bold(10.5f));
    g.drawText("LISTEN", listen.getX() - 48, listen.getY(), 46, listen.getHeight(), juce::Justification::centredLeft);
    if (match.getToggleState())
        g.drawText(omni::text(processor.getEngine().getMatchGainDb(), omni::Unit::dB), difference.getRight() + 6, difference.getY(), 60, difference.getHeight(), juce::Justification::centredLeft);
}

void OmniContent::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop(74).reduced(12, 0);
    header.removeFromLeft(146);
    const auto rows = [&header](int w)
    {
        auto r = header.removeFromLeft(w).withSizeKeepingCentre(w, 54);
        return std::pair { r.removeFromTop(25), r.removeFromBottom(25) };
    };
    auto [first, second] = rows(382);
    previousButton.setBounds(first.removeFromLeft(26));
    first.removeFromLeft(4);
    nextButton.setBounds(first.removeFromRight(26));
    first.removeFromRight(4);
    presets.setBounds(first);
    for (auto& [button, w] : std::initializer_list<std::pair<juce::Component*, int>> { { &undoButton, 56 }, { &redoButton, 56 }, { &abButton, 52 } })
    {
        button->setBounds(second.removeFromLeft(w));
        second.removeFromLeft(4);
    }
    for (auto& [button, w] : std::initializer_list<std::pair<juce::Component*, int>> { { &deleteButton, 60 }, { &importButton, 62 }, { &saveButton, 54 } })
    {
        button->setBounds(second.removeFromRight(w));
        second.removeFromRight(4);
    }
    header.removeFromLeft(18);
    auto [listenRow, compareRow] = rows(226);
    listen.setBounds(listenRow.withTrimmedLeft(48));
    match.setBounds(compareRow.removeFromLeft(66));
    compareRow.removeFromLeft(4);
    difference.setBounds(compareRow.removeFromLeft(96));
    header.removeFromLeft(14);

    auto right = header.removeFromRight(160).withSizeKeepingCentre(160, 54);
    outputs.setBounds(right.removeFromTop(25));
    auto switches = right.removeFromBottom(25);
    quality.setBounds(switches.removeFromRight(44));
    switches.removeFromRight(4);
    limiter.setBounds(switches);
    header.removeFromRight(10);
    for (auto* knob : { &gain, &dryWet, &balance })
        knob->setBounds(header.removeFromRight(76).reduced(0, 2));
    header.removeFromRight(8);
    meter.setBounds(header.withSizeKeepingCentre(header.getWidth(), 46));

    area.removeFromTop(6);
    auto bar = area.removeFromTop(32).reduced(10, 0);
    const int tabWidth = bar.getWidth() / numPages;
    for (auto& tab : tabs)
        tab.setBounds(bar.removeFromLeft(tabWidth).reduced(2, 0));
    area.removeFromTop(8);
    strip.setBounds(area.removeFromBottom(56).reduced(12, 0).withTrimmedBottom(8));
    area.removeFromBottom(8);
    for (auto& page : pages)
        page->setBounds(area.reduced(12, 0));
    cable.setBounds(getLocalBounds());
}

// ----------------------------------------------------------------------------------------------------

TransientSplitEditor::TransientSplitEditor(TransientSplitProcessor& p) : AudioProcessorEditor(&p), processor(p), content(p)
{
    setLookAndFeel(&lnf);
    setWantsKeyboardFocus(true);
    addAndMakeVisible(content);
    p.getEngine().getDisplay().addViewer(1);

    const int saved = p.editorWidth.load(); // before the limits below change the size
    const double shape = static_cast<double>(OmniContent::width) / OmniContent::height;
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio(shape);
    setResizeLimits(OmniContent::width * 6 / 10, OmniContent::height * 6 / 10, OmniContent::width * 2, OmniContent::height * 2);
    const int w = saved > 0 ? juce::jlimit(OmniContent::width * 6 / 10, OmniContent::width * 2, saved) : OmniContent::width;
    setSize(w, juce::roundToInt(w / shape));
}

TransientSplitEditor::~TransientSplitEditor()
{
    processor.getEngine().getDisplay().addViewer(-1);
    setLookAndFeel(nullptr);
}

void TransientSplitEditor::resized()
{
    const float scale = juce::jmin(static_cast<float>(getWidth()) / OmniContent::width, static_cast<float>(getHeight()) / OmniContent::height);
    content.setTransform(juce::AffineTransform::scale(scale));
    processor.editorWidth = getWidth();
}

bool TransientSplitEditor::keyPressed(const juce::KeyPress& key)
{
    if (!key.getModifiers().isCommandDown() && !key.getModifiers().isCtrlDown())
        return false;
    auto& undo = processor.getUndoManager();
    if (key.getKeyCode() == 'Z')
        return key.getModifiers().isShiftDown() ? (undo.redo(), true) : (processor.undoLastChange(), true);
    if (key.getKeyCode() == 'Y')
        return (undo.redo(), true);
    return false;
}
