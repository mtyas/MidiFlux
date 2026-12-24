#pragma once

#include "EffectGraph.h"

/** One slot of the rack: which effect, where its sound comes from and goes to, a picture to edit it on, and its knobs */
class EffectSlotComponent : public juce::Component, private omni::Moving
{
public:
    EffectSlotComponent(omni::State& state, TransientSplitEngine& engineToUse, int slotIndex);

    void paint(juce::Graphics& g) override;
    void resized() override;

    /** Opens the menu with effects, under this button or the one of the slot */
    void chooseEffect(juce::Component* button = nullptr);

    static juce::Colour getCategoryColour(EffectType type);

private:
    void tick() override;
    void showEffect();
    void showConnections();
    void setEffect(EffectType newType);
    juce::RangedAudioParameter* parameter(const char* what) const { return state.getParameter(prefix + what); }
    float value(const char* what) const { return omni::get(state, prefix + what); }
    bool isOn() const { return value("_bypass") < 0.5f; }

    omni::State& state;
    TransientSplitEngine& engine;
    const int slot; // 0 to 7
    const juce::String prefix;

    juce::TextButton effectButton, addButton { "+  Add effect" };
    omni::Switch power;
    omni::ChoiceBox source, destination;
    EffectGraph graph;
    juce::OwnedArray<OmniKnob> knobs; // the five of the effect, mix, in, out

    EffectType type = EffectType::Bypass;
    std::array<std::array<float, 6>, 36> remembered; // each effect's last settings, for when it is chosen again
    std::array<int, 16> lastConnections {};
    bool hasInput = false, hasOutput = false, lastOn = false;
    juce::Rectangle<int> inMeter, outMeter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectSlotComponent)
};
