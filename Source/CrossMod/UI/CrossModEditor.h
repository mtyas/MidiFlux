#pragma once

#include "CrossModKnob.h"
#include "CrossModVisualizer.h"
#include "ModMatrixComponent.h"
#include "FxSectionComponent.h"
#include "PatternComponent.h"
#include "TuningButton.h"
#include "PresetBox.h"
#include "WaveView.h"
#include "FilterGraph.h"
#include "LfoGraph.h"
#include "EnvelopeGraph.h"

/** Everything in the window, laid out for one size. The editor scales it */
class CrossModContent : public cm::Root, private cm::Moving
{
public:
    static constexpr int width = 1240, height = 800;

    explicit CrossModContent(CrossModProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;

    /** 0: the matrix, 1: arpeggiator, steps and audio input */
    void showPage(int page);

private:
    struct Oscillator
    {
        Oscillator(CrossModProcessor& p, int i) : view(p, i) {}
        cm::ChoiceBox wave;
        WaveView view;
        CrossModKnob coarse, fine, level, position;
    };
    struct Lfo
    {
        Lfo(CrossModProcessor& p, int i) : graph(p, i, rate) {}
        CrossModKnob rate;
        LfoGraph graph;
        cm::ChoiceBox shape;
        cm::Switch sync { "SYNC" }, restart { "RESTART" };
        bool synced = false;
    };
    struct Env
    {
        Env(CrossModProcessor& p, int i) : graph(p, i) {}
        EnvelopeGraph graph;
        CrossModKnob knobs[4];
    };

    void tick() override;
    void setUpHeader();
    void setUpOscillator(Oscillator&, int);
    void setUpLfo(Lfo&, int);
    void attachRate(int lfo);
    void updatePresetList();
    void showPresetMenu();
    void showMidiMenu();
    void paintMeters(juce::Graphics&);

    CrossModProcessor& processor;
    cm::State& state;

    // Header
    PresetBox presetBox { "CrossMod" };
    juce::TextButton previousButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, moreButton { "..." }, undoButton { "UNDO" }, redoButton { "REDO" }, midiButton { "MIDI" };
    ABButton abButton;
    TuningButton tuneButton;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> voicesArea, meterArea;

    // Sound
    Oscillator osc1, osc2;
    WaveView subView;
    cm::ChoiceBox subWave, subOctave, crossMode, filterModel, filterType;
    CrossModKnob subLevel, depth12, depth21, cutoff, resonance, drive, track, envAmount, volume, pan, stereoWidth, warmth;
    CrossModVisualizer scope;
    FilterGraph filterGraph;

    // Voices and movement
    cm::ChoiceBox voiceMode;
    CrossModKnob glide1, glide2, between, unison, detune, spread;
    Lfo lfo1, lfo2;
    Env amp, filter, mod;

    // Below
    juce::TextButton matrixTab { "MATRIX" }, patternTab { "ARP + STEPS" };
    SourceStrip sources;
    ModMatrixComponent matrix;
    PatternComponent pattern;
    FxSectionComponent effects;
    DragLine dragLine;

    juce::uint32 voices = 0;
    float levels[2] {};
    int holds[2] {};
    juce::String shownPreset;
    int shownPresetIndex = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossModContent)
};

class CrossModEditor : public juce::AudioProcessorEditor
{
public:
    explicit CrossModEditor(CrossModProcessor&);
    ~CrossModEditor() override;
    void paint(juce::Graphics& g) override { g.fillAll(VintageLookAndFeel::Colours::background); }
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    CrossModContent& getContent() { return content; }

private:
    CrossModProcessor& processor;
    VintageLookAndFeel look;
    CrossModContent content;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossModEditor)
};
