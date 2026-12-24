#pragma once

#include "TransientLookAndFeel.h"
#include "OmniTools.h"
#include "OmniKnob.h"
#include "ModSourceStrip.h"
#include "EffectSlotComponent.h"
#include "AudioRoutingDiagramComponent.h"
#include "PreProcessorsCombinedComponent.h"
#include "ModulatorsPanelComponent.h"
#include "ModMatrixComponent.h"
#include "ABCompare.h"
#include "PresetBox.h"

class TransientSplitProcessor;

/** Sound in and out, with the loudest recent peak in numbers */
class InOutMeter : public juce::Component, public juce::SettableTooltipClient, private omni::Moving
{
public:
    explicit InOutMeter(TransientSplitEngine& e) : engine(e) { setTooltip("Level before and after OmniSplit. Red: too loud. Click to reset the numbers"); }
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent&) override { peaks = {}; }

private:
    void tick() override;
    TransientSplitEngine& engine;
    std::array<float, 2> levels {}, peaks {};
};

/** Everything in the window. Laid out for 1320 x 860 and scaled to the size of the window */
class OmniContent : public omni::Root, private omni::Moving
{
public:
    enum Page { splitPage, rackPage, routingPage, modulatorsPage, matrixPage, numPages };
    static constexpr int width = 1320, height = 860;

    explicit OmniContent(TransientSplitProcessor& p);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void show(int page);

private:
    void tick() override;
    void updatePresetList();
    void stepPreset(int by);
    void savePreset();
    void importPreset();
    void deletePreset();

    TransientSplitProcessor& processor;

    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" };
    ABButton abButton;
    PresetBox presets { "OmniSplit" };
    juce::TextButton previousButton { "<" }, nextButton { ">" }, saveButton { "Save" }, importButton { "Import" }, deleteButton { "Delete" };
    juce::String shownPreset;

    omni::ChoiceBox listen, outputs;
    omni::Switch match { "MATCH" }, difference { "DIFFERENCE" }, limiter { "LIMITER" }, quality { "HQ" };
    InOutMeter meter;
    OmniKnob balance { "Attack / Body", TransientLookAndFeel::accentSplit, omni::Unit::pan };
    OmniKnob dryWet { "Dry / Wet", TransientLookAndFeel::accentTransient, omni::Unit::percent };
    OmniKnob gain { "Output", TransientLookAndFeel::accentSustain, omni::Unit::dB };

    std::array<juce::TextButton, numPages> tabs;
    std::array<std::unique_ptr<juce::Component>, numPages> pages;
    PreProcessorsCombinedComponent* splits = nullptr;
    ModSourceStrip strip;
    ModCable cable;
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OmniContent)
};

class TransientSplitEditor : public juce::AudioProcessorEditor
{
public:
    explicit TransientSplitEditor(TransientSplitProcessor& p);
    ~TransientSplitEditor() override;

    void paint(juce::Graphics& g) override { g.fillAll(TransientLookAndFeel::bgDark); }
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    TransientSplitProcessor& processor;
    TransientLookAndFeel lnf;
    OmniContent content;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransientSplitEditor)
};
