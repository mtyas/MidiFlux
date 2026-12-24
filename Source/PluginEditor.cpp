#include "PluginEditor.h"

namespace MidiFlux
{

MidiFluxContent::MidiFluxContent(MidiFluxAudioProcessor& p)
    : processor(p), header(p.getChain(), history), timeline(p.getChain()), rack(p.getChain()),
      dragTile("MidiFlux", [&p](int bars) { return p.getOutputCapture().getLastBars(bars); }), keyboard(p.getChain())
{
    history.reset(p.getChain().getState());
    rack.onChanged = [this](const juce::String& name) { changed(name); };
    timeline.onChanged = [this] { changed(); };
    header.onChanged = [this] { changed(); };
    header.onUndo = [this] { undo(); };
    header.onRedo = [this] { redo(); };
    header.onAddModule = [this](juce::Component& target) { rack.showAddMenu(target); };
    header.onPanic = [this] { processor.triggerPanic(); keyboard.clear(); monitor.clear(); };
    const auto show = [this] { showPanels(header.timeline.getToggleState(), monitor.rollShown, header.keyboard.getToggleState()); };
    header.timeline.onClick = show;
    header.keyboard.onClick = show;
    monitor.onToggleRoll = show;
    keyboard.onNoteOn = [this](int note, int velocity) { processor.injectVirtualMidi(juce::MidiMessage::noteOn(1, note, (juce::uint8) velocity)); };
    keyboard.onNoteOff = [this](int note) { processor.injectVirtualMidi(juce::MidiMessage::noteOff(1, note)); };
    dragTile.setColours(Col::control, Col::accent);

    addAndMakeVisible(header);
    addChildComponent(timeline);
    addAndMakeVisible(rack);
    addAndMakeVisible(monitor);
    addAndMakeVisible(dragTile);
    addAndMakeVisible(keyboard);
    setWantsKeyboardFocus(true);
    const int panels = p.windowPanels.load();
    showPanels((panels & 1) != 0, (panels & 2) != 0, (panels & 4) != 0);
}

void MidiFluxContent::showPanels(bool t, bool r, bool k)
{
    header.timeline.setToggleState(t, juce::dontSendNotification);
    header.keyboard.setToggleState(k, juce::dontSendNotification);
    monitor.rollShown = r;
    timeline.setVisible(t);
    if (!k)
        keyboard.releaseAll();
    keyboard.setVisible(k);
    processor.windowPanels = (t ? 1 : 0) | (r ? 2 : 0) | (k ? 4 : 0);
    resized();
    repaint();
}

void MidiFluxContent::tick()
{
    events.clear();
    processor.getChain().getPendingActivityEvents(events);
    monitor.add(events);
    keyboard.add(events);
}

void MidiFluxContent::undo()
{
    if (history.undo(processor.getChain()))
        rack.updateCards();
}

void MidiFluxContent::redo()
{
    if (history.redo(processor.getChain()))
        rack.updateCards();
}

bool MidiFluxContent::keyPressed(const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    const auto letter = juce::CharacterFunctions::toUpperCase((juce::juce_wchar) key.getKeyCode());
    if (mods.isCommandDown() && !mods.isAltDown())
    {
        if (letter == 'Z' && !mods.isShiftDown()) { undo(); return true; }
        if (letter == 'Y' || letter == 'Z')       { redo(); return true; }
        return false; // the DAW may want it
    }
    return keyboard.isVisible() && keyboard.typeKey(key);
}

bool MidiFluxContent::keyStateChanged(bool) { return keyboard.releaseKeys(); }

void MidiFluxContent::paint(juce::Graphics& g) { g.fillAll(Col::background); }

void MidiFluxContent::resized()
{
    auto area = getLocalBounds();
    header.setBounds(area.removeFromTop(44));
    if (timeline.isVisible())
        timeline.setBounds(area.removeFromTop(58));
    if (keyboard.isVisible())
        keyboard.setBounds(area.removeFromBottom(68));
    else
        area.removeFromBottom(5);
    auto row = area.removeFromBottom(MidiMonitorComponent::stripHeight + 4 + (monitor.rollShown ? MidiMonitorComponent::rollHeight : 0)).reduced(12, 0).withTrimmedBottom(4);
    if (monitor.rollShown)
        monitor.setBounds(row);
    else
        monitor.setBounds(row.withTrimmedRight(158));
    dragTile.setBounds(row.removeFromBottom(MidiMonitorComponent::stripHeight).removeFromRight(monitor.rollShown ? 0 : 150).reduced(0, 2));
    if (monitor.rollShown)
        dragTile.setBounds(monitor.getBounds().removeFromBottom(MidiMonitorComponent::stripHeight).removeFromRight(150).reduced(0, 2));
    dragTile.toFront(false);
    rack.setBounds(area);
}

// ----------------------------------------------------------------------------------------------------

MidiFluxAudioProcessorEditor::MidiFluxAudioProcessorEditor(MidiFluxAudioProcessor& p) : AudioProcessorEditor(&p), audioProcessor(p), content(p)
{
    setLookAndFeel(&look);
    addAndMakeVisible(content);
    content.sendLookAndFeelChange();
    const int w = p.windowWidth.load(), h = p.windowHeight.load(); // before the limits change the size
    setResizable(true, true);
    setResizeLimits(744, 480, 2560, 1700);
    setSize(w, h);
}

MidiFluxAudioProcessorEditor::~MidiFluxAudioProcessorEditor() { setLookAndFeel(nullptr); }

void MidiFluxAudioProcessorEditor::paint(juce::Graphics& g) { g.fillAll(Col::background); }

void MidiFluxAudioProcessorEditor::resized()
{
    // Everything grows with the window. A window of another shape gives the rack more room, not an empty border
    const float scale = juce::jmin((float) getWidth() / (float) MidiFluxContent::width, (float) getHeight() / (float) MidiFluxContent::height);
    if (scale <= 0.0f)
        return;
    content.setTransform(juce::AffineTransform::scale(scale));
    content.setBounds(0, 0, (int) std::ceil((float) getWidth() / scale), (int) std::ceil((float) getHeight() / scale));
    audioProcessor.windowWidth = getWidth();
    audioProcessor.windowHeight = getHeight();
}

} // namespace MidiFlux
