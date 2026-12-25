#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Engine/UndoHistoryManager.h"
#include "UI/CustomLookAndFeel.h"
#include "UI/HeaderComponent.h"
#include "UI/RackComponent.h"
#include "UI/MidiMonitorComponent.h"
#include "UI/ScaleSequencerComponent.h"
#include "UI/VirtualKeyboardComponent.h"

namespace MidiFlux
{

/** Everything in the window. It is laid out for at least 1240 x 800 points and scaled to the size of the window */
class MidiFluxContent : public juce::Component, public juce::DragAndDropContainer, private Moving
{
public:
    static constexpr int width = 1240, height = 800;

    explicit MidiFluxContent(MidiFluxAudioProcessor&);

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    bool keyStateChanged(bool isKeyDown) override;

    void undo();
    void redo();
    void showPanels(bool timeline, bool roll, bool keyboard);

    HeaderComponent& getHeader() { return header; }
    RackComponent& getRack() { return rack; }
    VirtualKeyboardComponent& getKeyboard() { return keyboard; }
    UndoHistoryManager& getHistory() { return history; }

private:
    void tick() override;
    void changed(const juce::String& name = {}) { history.pushState(processor.getChain().getState(), name); }

    MidiFluxAudioProcessor& processor;
    UndoHistoryManager history;
    HeaderComponent header;
    ScaleSequencerComponent timeline;
    RackComponent rack;
    MidiMonitorComponent monitor;
    MidiDragTile dragTile;
    VirtualKeyboardComponent keyboard;
    std::vector<MidiActivityEvent> events;
};

class MidiFluxAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit MidiFluxAudioProcessorEditor(MidiFluxAudioProcessor&);
    ~MidiFluxAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    MidiFluxContent& getContent() { return content; }

private:
    MidiFluxAudioProcessor& audioProcessor;
    CustomLookAndFeel look;
    MidiFluxContent content;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiFluxAudioProcessorEditor)
};

} // namespace MidiFlux
