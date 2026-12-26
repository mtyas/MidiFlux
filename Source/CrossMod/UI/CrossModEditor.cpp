#include "CrossModEditor.h"
#include "WaveEditorComponent.h"

using namespace cm;

namespace
{
/** The cards of the window */
struct Layout
{
    static constexpr int margin = 12, gap = 8, header = 48;
    static constexpr int row1 = header + 4, height1 = 228, row2 = row1 + height1 + gap, height2 = 218,
                         row3 = row2 + height2 + gap, height3 = 142, row4 = row3 + height3 + gap, height4 = 124;
    static_assert(row4 + height4 + margin == CrossModContent::height);

    juce::Rectangle<int> osc1, cross, osc2, sub, filter, out, voices, lfo1, lfo2, amp, filterEnv, mod, below, effects;

    Layout()
    {
        int x = margin;
        const auto next = [&x](int y, int w, int h) { const juce::Rectangle<int> r(x, y, w, h); x += w + gap; return r; };
        osc1 = next(row1, 172, height1);
        cross = next(row1, 270, height1);
        osc2 = next(row1, 172, height1);
        sub = next(row1, 112, height1);
        filter = next(row1, 312, height1);
        out = next(row1, CrossModContent::width - margin - x, height1);
        x = margin;
        voices = next(row2, 222, height2);
        lfo1 = next(row2, 150, height2);
        lfo2 = next(row2, 150, height2);
        const int env = (CrossModContent::width - margin - x - 2 * gap) / 3;
        amp = next(row2, env, height2);
        filterEnv = next(row2, env, height2);
        mod = next(row2, CrossModContent::width - margin - x, height2);
        below = { margin, row3, CrossModContent::width - 2 * margin, height3 };
        effects = { margin, row4, CrossModContent::width - 2 * margin, height4 };
    }
};

/** A row of knobs that fills the area */
void placeRow(juce::Rectangle<int> area, std::initializer_list<CrossModKnob*> knobs)
{
    const float w = (float) area.getWidth() / (float) knobs.size();
    float x = (float) area.getX();
    for (auto* k : knobs)
    {
        k->setBounds(juce::Rectangle<int>::leftTopRightBottom(juce::roundToInt(x), area.getY(), juce::roundToInt(x + w), area.getBottom()));
        x += w;
    }
}
} // namespace

CrossModContent::CrossModContent(CrossModProcessor& p)
    : processor(p), state(p.getAPVTS()), abButton(p.getABCompare()), tuneButton(p.getEngine().getTuning()),
      osc1(p, 0), osc2(p, 1), subView(p, 2), scope(p, depth12, depth21), filterGraph(p, cutoff, resonance, envAmount),
      lfo1(p, 0), lfo2(p, 1), amp(p, 0), filter(p, 1), mod(p, 2), sources(p), matrix(p), pattern(p), effects(p)
{
    setUpHeader();
    setUpOscillator(osc1, 0);
    setUpOscillator(osc2, 1);

    crossMode.attach(state, CrossModIDs::crossModMode, "How the oscillators act on each other");
    depth12.init(*this, p, CrossModIDs::crossMod1to2, "OSC 1 > 2", "How much oscillator 1 bends oscillator 2");
    depth21.init(*this, p, CrossModIDs::crossMod2to1, "OSC 2 > 1", "How much oscillator 2 bends oscillator 1");

    subWave.attach(state, CrossModIDs::subOscWaveform, "Wave of the sub oscillator");
    subOctave.attach(state, CrossModIDs::subOscOctave, "How far from oscillator 1 it plays", { 4, 3, 2, 0, 1 });
    subLevel.init(*this, p, CrossModIDs::subOscLevel, "LEVEL", "Level of the sub oscillator. It stays out of the cross-modulation");

    filterModel.attach(state, CrossModIDs::filterModel, "Transistor, Diode, Cascade and Screamer whistle by themselves near the top of RESO. Comb: the cutoff is its pitch, the resonance how long it rings. Vowel: the cutoff moves from U to I", { 0, 1, 5, 6, 7, 8, 2, 3, 4 });
    filterType.attach(state, CrossModIDs::filterType, "What the filter lets through");
    cutoff.init(*this, p, CrossModIDs::filterCutoff, "CUTOFF");
    resonance.init(*this, p, CrossModIDs::filterResonance, "RESONANCE", "Emphasis at the cutoff");
    drive.init(*this, p, CrossModIDs::filterDrive, "DRIVE", "Saturation before the filter");
    track.init(*this, p, CrossModIDs::filterKeyTrack, "TRACK", "How much the cutoff follows the keys. At 100% it follows them exactly: a whistling filter plays in tune");
    envAmount.init(*this, p, CrossModIDs::filterEnvAmt, "ENV", "How far the filter envelope moves the cutoff: 100% is 5 octaves");

    volume.init(*this, p, CrossModIDs::masterVolume, "VOLUME");
    pan.init(*this, p, CrossModIDs::masterPan, "PAN");
    stereoWidth.init(*this, p, CrossModIDs::stereoWidth, "WIDTH", "How far apart the oscillators are: at 100%, oscillator 1 is left and oscillator 2 right");
    warmth.init(*this, p, CrossModIDs::vcaSaturation, "WARMTH", "Saturation after the filter");

    voiceMode.attach(state, CrossModIDs::voiceMode, "One note, a thick single note, chords, or chords whose notes modulate each other (Ring, Sympathetic, Root Driver, Chaos)");
    glide1.init(*this, p, CrossModIDs::osc1Glide, "GLIDE 1", "How long oscillator 1 slides from note to note");
    glide2.init(*this, p, CrossModIDs::osc2Glide, "GLIDE 2", "How long oscillator 2 slides from note to note");
    between.init(*this, p, CrossModIDs::voiceCrossMod, "NOTE X-MOD", "Ring, Sympathetic, Root Driver and Chaos: how much the notes of a chord bend each other. Mono Unison: the detuning of the 8 voices");
    unison.init(*this, p, CrossModIDs::unisonVoices, "UNISON", "Voices per note, in the chord modes");
    detune.init(*this, p, CrossModIDs::unisonDetune, "DETUNE", "How far apart the unison voices are tuned");
    spread.init(*this, p, CrossModIDs::unisonWidth, "SPREAD", "How far apart the unison voices are in stereo");

    setUpLfo(lfo1, 0);
    setUpLfo(lfo2, 1);

    const juce::ParameterID ids[3][4] = {
        { CrossModIDs::ampAttack, CrossModIDs::ampDecay, CrossModIDs::ampSustain, CrossModIDs::ampRelease },
        { CrossModIDs::filterAttack, CrossModIDs::filterDecay, CrossModIDs::filterSustain, CrossModIDs::filterRelease },
        { CrossModIDs::modAttack, CrossModIDs::modDecay, CrossModIDs::modSustain, CrossModIDs::modRelease } };
    const char* const names[] = { "ATTACK", "DECAY", "SUSTAIN", "RELEASE" };
    Env* const envelopes[] = { &amp, &filter, &mod };
    for (int e = 0; e < 3; ++e)
    {
        addAndMakeVisible(envelopes[e]->graph);
        for (int k = 0; k < 4; ++k)
            envelopes[e]->knobs[k].init(*this, p, ids[e][k], names[k]);
    }

    matrixTab.setTooltip("What modulates what");
    patternTab.setTooltip("Arpeggiator, step modulator and audio input");
    matrixTab.onClick = [this] { showPage(0); };
    patternTab.onClick = [this] { showPage(1); };
    for (auto* c : std::initializer_list<juce::Component*> { &crossMode, &subView, &subWave, &subOctave, &scope, &filterModel, &filterType, &filterGraph,
                                                            &voiceMode, &matrixTab, &patternTab, &sources, &matrix, &effects, &dragLine })
        addAndMakeVisible(c);
    addChildComponent(pattern);
    dragLine.toFront(false);
    showPage(0);
    setSize(width, height);
}

// Set-up ---------------------------------------------------------------------------------------------

void CrossModContent::setUpOscillator(Oscillator& o, int i)
{
    const bool first = i == 0;
    o.wave.attach(state, first ? CrossModIDs::osc1Waveform : CrossModIDs::osc2Waveform, "Wave of this oscillator. Click the picture to draw your own");
    o.coarse.init(*this, processor, first ? CrossModIDs::osc1Coarse : CrossModIDs::osc2Coarse, "PITCH", "Pitch in semitones. Between the two oscillators it sets the character of the cross-modulation");
    o.fine.init(*this, processor, first ? CrossModIDs::osc1Fine : CrossModIDs::osc2Fine, "FINE", "Pitch in cents");
    o.level.init(*this, processor, first ? CrossModIDs::osc1Level : CrossModIDs::osc2Level, "LEVEL", "How loud it is. The cross-modulation stays the same");
    o.position.init(*this, processor, first ? CrossModIDs::osc1WavePos : CrossModIDs::osc2WavePos, "WAVE", "Moves through the frames of a drawn wave or wavetable");
    o.view.onClick = [this, &o, i]
    {
        juce::CallOutBox::launchAsynchronously(std::make_unique<WaveEditorComponent>(processor, i), o.view.getBounds(), this);
    };
    addAndMakeVisible(o.wave);
    addAndMakeVisible(o.view);
}

void CrossModContent::setUpLfo(Lfo& l, int i)
{
    const bool first = i == 0;
    l.shape.attach(state, first ? CrossModIDs::lfo1Shape : CrossModIDs::lfo2Shape, "Shape of the LFO");
    l.sync.attach(state, first ? CrossModIDs::lfo1Sync : CrossModIDs::lfo2Sync, "Set the rate in notes, at the tempo of the DAW");
    l.restart.attach(state, first ? CrossModIDs::lfo1Retrig : CrossModIDs::lfo2Retrig, "Start again with every note");
    l.rate.init(*this, processor, first ? CrossModIDs::lfo1Rate : CrossModIDs::lfo2Rate, "RATE", "How fast it moves, up to 2 kHz");
    for (auto* c : std::initializer_list<juce::Component*> { &l.graph, &l.shape, &l.sync, &l.restart })
        addAndMakeVisible(c);
    attachRate(i);
}

void CrossModContent::attachRate(int i)
{
    auto& l = i == 0 ? lfo1 : lfo2;
    l.synced = isOn(state, i == 0 ? CrossModIDs::lfo1Sync : CrossModIDs::lfo2Sync);
    l.rate.attach(l.synced ? (i == 0 ? CrossModIDs::lfo1SyncRate : CrossModIDs::lfo2SyncRate) : (i == 0 ? CrossModIDs::lfo1Rate : CrossModIDs::lfo2Rate));
}

void CrossModContent::setUpHeader()
{
    updatePresetList();
    presetBox.isOwn = [this](int id) { return processor.getPresetManager().isOwn(id - 1); };
    presetBox.describe = [this](int id) { return processor.getPresetManager().getPreset(id - 1).note; };
    presetBox.rename = [this](int id, const juce::String& name) { processor.getPresetManager().renamePreset(id - 1, name); updatePresetList(); };
    presetBox.remove = [this](int id) { processor.getPresetManager().deletePreset(id - 1); updatePresetList(); };
    presetBox.onChange = [this]
    {
        if (const int id = presetBox.getSelectedId(); id > 0)
            processor.getPresetManager().loadPreset(id - 1);
    };
    previousButton.setTooltip("Previous preset, among those the browser shows");
    previousButton.onClick = [this] { presetBox.step(-1); };
    nextButton.setTooltip("Next preset, among those the browser shows");
    nextButton.onClick = [this] { presetBox.step(1); };
    saveButton.setTooltip("Save this sound as a preset");
    saveButton.onClick = [this]
    {
        auto& presets = processor.getPresetManager();
        const auto current = presets.getPreset(presets.getCurrentPresetIndex());
        const auto fileFor = [&presets](const juce::String& name, const juce::String& category)
        {
            auto folder = presets.getPresetsDirectory();
            if (category.isNotEmpty() && category != PresetManager::getOwnCategoryName())
                folder = folder.getChildFile(category);
            return folder.getChildFile(name + ".crossmod");
        };
        PresetBox::askToSave(*this, presets.getCurrentPresetName(), presets.getOwnCategories(), presets.isOwn(presets.getCurrentPresetIndex()) ? current.category : juce::String(),
                             [fileFor](const juce::String& name, const juce::String& category) { return fileFor(name, category).existsAsFile(); },
                             [this](const juce::String& name, const juce::String& category)
                             {
                                 if (!processor.getPresetManager().saveCurrentPreset(name, category))
                                     juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Could not save the preset", "Check that the presets folder can be written to.");
                                 updatePresetList();
                             });
    };
    moreButton.setTooltip("Load a preset file, or open the presets folder");
    moreButton.onClick = [this] { showPresetMenu(); };
    undoButton.setTooltip("Undo the last change (Cmd/Ctrl + Z)");
    undoButton.onClick = [this] { processor.undoLastChange(); };
    redoButton.setTooltip("Redo (Shift + Cmd/Ctrl + Z)");
    redoButton.onClick = [this] { processor.getUndoManager().redo(); };
    midiButton.setTooltip("MIDI learn and MPE");
    midiButton.onClick = [this] { showMidiMenu(); };
    tuneButton.onTuningChanged = [this] { processor.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true)); };
    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &previousButton, &nextButton, &saveButton, &moreButton, &undoButton, &redoButton, &abButton, &midiButton, &tuneButton })
        addAndMakeVisible(c);
}

void CrossModContent::updatePresetList()
{
    auto& presets = processor.getPresetManager();
    presets.rescanPresets();
    presetBox.clear(juce::dontSendNotification);
    juce::String category;
    for (int i = 0; i < presets.getNumPresets(); ++i)
    {
        const auto preset = presets.getPreset(i);
        if (std::exchange(category, preset.category) != preset.category)
            presetBox.addSectionHeading(preset.category);
        presetBox.addItem(preset.name, i + 1);
    }
    shownPresetIndex = -2;
}

void CrossModContent::showPresetMenu()
{
    juce::PopupMenu menu;
    const juce::Component::SafePointer<CrossModContent> safe(this);
    menu.addItem(juce::String::fromUTF8("Load a preset file\xe2\x80\xa6"), [safe]
    {
        if (safe == nullptr)
            return;
        safe->chooser = std::make_unique<juce::FileChooser>("Load preset", safe->processor.getPresetManager().getPresetsDirectory(), "*.crossmod;*.xml");
        safe->chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe](const juce::FileChooser& fc)
        {
            if (safe == nullptr || !fc.getResult().existsAsFile())
                return;
            safe->processor.getPresetManager().loadPresetFromFile(fc.getResult(), true);
            safe->updatePresetList();
        });
    });
    menu.addItem("Open the presets folder", [safe] { if (safe != nullptr) safe->processor.getPresetManager().openPresetsFolderInExplorer(); });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(moreButton));
}

void CrossModContent::showMidiMenu()
{
    auto& learn = processor.getMidiLearnManager();
    const juce::Component::SafePointer<CrossModContent> safe(this);
    const auto mappings = learn.getAllMappings();
    juce::PopupMenu menu;
    menu.addSectionHeader("MIDI learn");
    if (mappings.empty())
        menu.addItem("Right-click a knob to give it a controller", false, false, nullptr);
    for (const auto& m : mappings)
    {
        const auto* p = state.getParameter(m.paramID);
        juce::PopupMenu forget;
        forget.addItem("Forget", [safe, id = m.paramID] { if (safe != nullptr) safe->processor.getMidiLearnManager().removeMappingForParam(id); });
        menu.addSubMenu("CC " + juce::String(m.cc) + (m.channel == 0 ? "" : ", channel " + juce::String(m.channel)) + ":  " + (p != nullptr ? p->getName(40) : m.paramID), forget);
    }
    menu.addSeparator();
    menu.addItem("Use these for new projects", [safe] { if (safe != nullptr) safe->processor.getMidiLearnManager().saveDefaultMapToFile(); });
    menu.addItem("Load those of new projects", [safe] { if (safe != nullptr) safe->processor.getMidiLearnManager().loadDefaultMapFromFile(); });
    menu.addItem("Forget all", !mappings.empty(), false, [safe] { if (safe != nullptr) safe->processor.getMidiLearnManager().clearAllMappings(); });

    const bool mpe = isOn(state, CrossModIDs::mpeOn);
    menu.addSectionHeader("MPE");
    menu.addItem("MPE controller", true, mpe, [safe, mpe] { if (safe != nullptr) setOnce(safe->state, CrossModIDs::mpeOn, mpe ? 0.0f : 1.0f); });
    juce::PopupMenu ranges;
    const int current = (int) get(state, CrossModIDs::mpeBendRange);
    for (const int range : { 2, 12, 24, 48, 96 })
        ranges.addItem(juce::String(range) + " semitones", true, range == current, [safe, range] { if (safe != nullptr) setOnce(safe->state, CrossModIDs::mpeBendRange, (float) range); });
    menu.addSubMenu("Bend range per note", ranges);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(midiButton));
}

void CrossModContent::showPage(int page)
{
    matrix.setVisible(page == 0);
    pattern.setVisible(page == 1);
    matrixTab.setToggleState(page == 0, juce::dontSendNotification);
    patternTab.setToggleState(page == 1, juce::dontSendNotification);
}

// Layout ---------------------------------------------------------------------------------------------

void CrossModContent::resized()
{
    const Layout at;
    dragLine.setBounds(getLocalBounds());

    // Header
    int x = 246;
    const auto place = [&x](juce::Component& c, int w, int gapAfter) { c.setBounds(x, 12, w, 26); x += w + gapAfter; };
    place(previousButton, 26, 3);
    place(presetBox, 214, 3);
    place(nextButton, 26, 8);
    place(saveButton, 50, 3);
    place(moreButton, 30, 18);
    place(undoButton, 54, 3);
    place(redoButton, 54, 3);
    place(abButton, 44, 18);
    place(midiButton, 48, 3);
    place(tuneButton, 48, 0);
    voicesArea = { x + 18, 12, 150, 26 };
    meterArea = { voicesArea.getRight() + 14, 14, width - Layout::margin - voicesArea.getRight() - 14, 22 };

    const auto inTitle = [](juce::Rectangle<int> c, juce::Component& box, int w) { box.setBounds(c.getRight() - 8 - w, c.getY() + 4, w, 21); };
    constexpr int title = 30, pictures = 44, knobs = 73;

    for (auto* o : { &osc1, &osc2 })
    {
        const auto c = o == &osc1 ? at.osc1 : at.osc2;
        inTitle(c, o->wave, 90);
        auto r = c.reduced(8, 0).withTrimmedTop(title);
        o->view.setBounds(r.removeFromTop(pictures));
        r.removeFromTop(3);
        placeRow(r.removeFromTop(knobs), { &o->coarse, &o->fine });
        placeRow(r.removeFromTop(knobs), { &o->level, &o->position });
    }
    {
        auto r = at.cross.reduced(8, 0).withTrimmedTop(title);
        inTitle(at.cross, crossMode, 136);
        scope.setBounds(r.removeFromTop(118));
        placeRow(r.withTrimmedTop(3).withTrimmedBottom(4), { &depth12, &depth21 });
    }
    {
        auto r = at.sub.reduced(8, 0).withTrimmedTop(title);
        subView.setBounds(r.removeFromTop(pictures));
        r.removeFromTop(6);
        subWave.setBounds(r.removeFromTop(22));
        r.removeFromTop(5);
        subOctave.setBounds(r.removeFromTop(22));
        r.removeFromTop(4);
        subLevel.setBounds(r.withTrimmedBottom(6));
    }
    {
        auto r = at.filter.reduced(8, 0).withTrimmedTop(title);
        inTitle(at.filter, filterType, 122);
        filterModel.setBounds(filterType.getX() - 90, filterType.getY(), 84, 21);
        filterGraph.setBounds(r.removeFromTop(118));
        placeRow(r.withTrimmedTop(3).withTrimmedBottom(4), { &cutoff, &resonance, &drive, &track, &envAmount });
    }
    {
        auto r = at.out.reduced(6, 0).withTrimmedTop(title - 2).withTrimmedBottom(6);
        placeRow(r.removeFromTop(r.getHeight() / 2), { &volume, &pan });
        placeRow(r, { &stereoWidth, &warmth });
    }
    {
        auto r = at.voices.reduced(8, 0).withTrimmedTop(title).withTrimmedBottom(6);
        inTitle(at.voices, voiceMode, 138);
        placeRow(r.removeFromTop(r.getHeight() / 2), { &glide1, &glide2, &between });
        placeRow(r, { &unison, &detune, &spread });
    }
    for (auto* l : { &lfo1, &lfo2 })
    {
        const auto c = l == &lfo1 ? at.lfo1 : at.lfo2;
        inTitle(c, l->shape, 84);
        auto r = c.reduced(8, 0).withTrimmedTop(title).withTrimmedBottom(6);
        l->graph.setBounds(r.removeFromTop(88));
        r.removeFromTop(6);
        l->rate.setBounds(r.removeFromLeft(56));
        r.removeFromLeft(4);
        const auto side = r.withSizeKeepingCentre(r.getWidth(), 50);
        l->sync.setBounds(side.withHeight(22));
        l->restart.setBounds(side.withTop(side.getBottom() - 22));
    }
    const std::pair<Env*, juce::Rectangle<int>> envelopes[] = { { &amp, at.amp }, { &filter, at.filterEnv }, { &mod, at.mod } };
    for (const auto& [e, c] : envelopes)
    {
        auto r = c.reduced(8, 0).withTrimmedTop(title).withTrimmedBottom(6);
        e->graph.setBounds(r.removeFromTop(100));
        r.removeFromTop(4);
        placeRow(r, { &e->knobs[0], &e->knobs[1], &e->knobs[2], &e->knobs[3] });
    }
    {
        auto r = at.below.reduced(10, 0);
        auto top = r.removeFromTop(32).withTrimmedTop(6).withTrimmedBottom(2);
        matrixTab.setBounds(top.removeFromLeft(76));
        top.removeFromLeft(3);
        patternTab.setBounds(top.removeFromLeft(100));
        sources.setBounds(top.removeFromRight(890).expanded(4, 0).withTrimmedLeft(4));
        r.removeFromTop(4);
        r.removeFromBottom(4);
        matrix.setBounds(r);
        pattern.setBounds(r);
    }
    effects.setBounds(at.effects);
}

// Drawing --------------------------------------------------------------------------------------------

void CrossModContent::paint(juce::Graphics& g)
{
    g.fillAll(Col::background);
    const Layout at;
    g.setFont(Look::bold(23.0f));
    g.setColour(Col::text);
    g.drawText("CROSS", 14, 9, 90, 30, juce::Justification::centredLeft);
    const int split = 14 + juce::roundToInt(juce::GlyphArrangement::getStringWidth(Look::bold(23.0f), "CROSS"));
    g.setColour(Col::amber);
    g.drawText("MOD", split, 9, 70, 30, juce::Justification::centredLeft);
    g.setFont(Look::plain(11.0f));
    g.setColour(Col::muted);
    g.drawText("by mtyas", split + juce::roundToInt(juce::GlyphArrangement::getStringWidth(Look::bold(23.0f), "MOD")) + 8, 17, 60, 18, juce::Justification::centredLeft);

    card(g, at.osc1, "OSC 1");
    card(g, at.cross, "CROSS-MOD");
    card(g, at.osc2, "OSC 2");
    card(g, at.sub, "SUB");
    card(g, at.filter, "FILTER");
    card(g, at.out, "OUTPUT");
    card(g, at.voices, "VOICES");
    card(g, at.lfo1, "LFO 1");
    card(g, at.lfo2, "LFO 2");
    card(g, at.amp, "AMP ENVELOPE");
    card(g, at.filterEnv, "FILTER ENVELOPE");
    card(g, at.mod, "MOD ENVELOPE");
    card(g, at.below, {});
    g.setColour(Col::muted);
    g.setFont(Look::plain(11.0f));
    g.drawFittedText("Drag onto a knob:", patternTab.getRight() + 6, patternTab.getY(), sources.getX() - patternTab.getRight() - 12, patternTab.getHeight(), juce::Justification::centredRight, 1);
    paintMeters(g);
}

void CrossModContent::paintMeters(juce::Graphics& g)
{
    // Voices
    g.setFont(Look::bold(10.0f));
    g.setColour(Col::muted);
    g.drawText("VOICES", voicesArea.withWidth(44), juce::Justification::centredLeft);
    for (int v = 0; v < CrossModEngine::NUM_VOICES; ++v)
    {
        g.setColour((voices & (1u << v)) != 0 ? Col::amber : Col::control);
        g.fillEllipse((float) voicesArea.getX() + 48.0f + (float) (v % 8) * 12.0f, (float) voicesArea.getCentreY() + (v < 8 ? -9.0f : 2.0f), 7.0f, 7.0f);
    }
    // Level
    for (int i = 0; i < 2; ++i)
    {
        const auto bar = juce::Rectangle<float>((float) meterArea.getX(), (float) meterArea.getY() + (float) i * 12.0f, (float) meterArea.getWidth(), 9.0f);
        g.setColour(Col::well);
        g.fillRoundedRectangle(bar, 2.0f);
        const float amount = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(levels[i], -60.0f) + 60.0f) / 63.0f);
        g.setColour(levels[i] >= 1.0f ? Col::red : Col::amber);
        g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * amount), 2.0f);
    }
    g.setColour(Col::muted.withAlpha(0.5f));
    g.fillRect((float) meterArea.getX() + (float) meterArea.getWidth() * 60.0f / 63.0f, (float) meterArea.getY(), 1.0f, 21.0f);
}

void CrossModContent::tick()
{
    auto& engine = processor.getEngine();
    auto& presets = processor.getPresetManager();
    if (const auto name = presets.getCurrentPresetName(); name != shownPreset || presets.getCurrentPresetIndex() != shownPresetIndex)
    {
        shownPreset = name;
        shownPresetIndex = presets.getCurrentPresetIndex();
        if (const int id = shownPresetIndex + 1; id > 0)
            presetBox.setSelectedId(id, juce::dontSendNotification);
        else
        {
            presetBox.setSelectedId(0, juce::dontSendNotification);
            presetBox.setText(name, juce::dontSendNotification);
        }
    }
    undoButton.setEnabled(processor.getUndoManager().canUndo());
    redoButton.setEnabled(processor.getUndoManager().canRedo());

    if (const auto now = engine.getActiveVoiceMask(); now != voices)
    {
        voices = now;
        repaint(voicesArea);
    }
    bool moved = false;
    for (int i = 0; i < 2; ++i)
    {
        const float peak = engine.takePeak(i), before = levels[i];
        levels[i] = peak > before ? peak : before < 0.0005f ? 0.0f : before * 0.86f;
        moved = moved || levels[i] != before;
    }
    if (moved)
        repaint(meterArea);

    for (int i = 0; i < 2; ++i)
        if ((i == 0 ? lfo1 : lfo2).synced != isOn(state, i == 0 ? CrossModIDs::lfo1Sync : CrossModIDs::lfo2Sync))
            attachRate(i);

    for (auto* o : { &osc1, &osc2 })
    {
        const bool drawn = isOn(state, o == &osc1 ? CrossModIDs::osc1Drawn : CrossModIDs::osc2Drawn);
        o->position.setInUse(drawn);
        o->wave.setAlpha(drawn ? 0.45f : 1.0f);
    }
    const auto model = (FilterModel) (int) get(state, CrossModIDs::filterModel);
    filterType.setEnabled(model != FilterModel::Notch && model != FilterModel::Vowel);
    const auto mode = (VoiceMode) (int) get(state, CrossModIDs::voiceMode);
    const bool chords = mode >= VoiceMode::PolyMultiMono;
    for (auto* k : { &unison, &detune, &spread })
        k->setInUse(chords && (k == &unison || get(state, CrossModIDs::unisonVoices) > 1.5f));
    between.setInUse(mode == VoiceMode::MonoUnison || mode >= VoiceMode::CyclicRing);
    between.setKnobName(mode == VoiceMode::MonoUnison ? "THICKNESS" : "NOTE X-MOD");
}

// The window -----------------------------------------------------------------------------------------

CrossModEditor::CrossModEditor(CrossModProcessor& p) : AudioProcessorEditor(&p), processor(p), content(p)
{
    setLookAndFeel(&look);
    addAndMakeVisible(content);
    content.sendLookAndFeelChange();
    setWantsKeyboardFocus(true);

    constexpr int w = CrossModContent::width, h = CrossModContent::height;
    const int saved = p.editorWidth.load(); // before the limits below change the size
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double) w / h);
    setResizeLimits(w * 6 / 10, h * 6 / 10, w * 2, h * 2);
    const int start = saved > 0 ? juce::jlimit(w * 6 / 10, w * 2, saved) : w;
    setSize(start, juce::roundToInt(start * (double) h / w));
}

CrossModEditor::~CrossModEditor() { setLookAndFeel(nullptr); }

void CrossModEditor::resized()
{
    content.setTransform(juce::AffineTransform::scale(juce::jmin((float) getWidth() / CrossModContent::width, (float) getHeight() / CrossModContent::height)));
    processor.editorWidth = getWidth();
}

bool CrossModEditor::keyPressed(const juce::KeyPress& key)
{
    if (!key.getModifiers().isCommandDown() || key.getKeyCode() != 'Z')
        return false;
    key.getModifiers().isShiftDown() ? processor.getUndoManager().redo() : processor.undoLastChange();
    return true;
}
