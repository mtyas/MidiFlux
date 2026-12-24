#pragma once

#include "SplitPage.h"

/** Left, right, middle and sides */
class MidSidePanelComponent : public SplitPage
{
public:
    MidSidePanelComponent(omni::State& s, TransientSplitEngine& e)
        : SplitPage(s, e, "Mid / side", "Takes the stereo picture apart: left and right, or what is in the middle and what is at the sides")
    {
        auto* width = addKnob("Side width", juce::Colour(0xff38bdf8), omni::Unit::percent, IDs::midSideWidth, "How strong the Side part is. 100%: as it comes in");
        auto* balance = addKnob("L / R balance", juce::Colour(0xff818cf8), omni::Unit::pan, IDs::midSideBalance, "Turns the left or the right down before they are split");
        addOutput(7, "Left", juce::Colour(0xff60a5fa));
        addOutput(8, "Right", juce::Colour(0xff818cf8));
        addOutput(9, "Mid", juce::Colour(0xff34d399));
        addOutput(10, "Side", juce::Colour(0xffc084fc));
        setGraphs(std::make_unique<StereoFieldGraph>(s, e, true, width, balance), nullptr);
        graph->setTooltip("The sound as a stereo picture. Drag the right dot to make the sides wider, the top dot to turn the balance");
    }
};

/** Loud and quiet */
class DynamicSplitterPanelComponent : public SplitPage
{
public:
    DynamicSplitterPanelComponent(omni::State& s, TransientSplitEngine& e)
        : SplitPage(s, e, "Dynamic split", "Loud sounds, above the threshold, become Dyn High; quiet ones, below it, Dyn Low")
    {
        using U = omni::Unit;
        const juce::Colour loud(0xfffbbf24), quiet(0xff60a5fa);
        auto* threshold = addKnob("Threshold", TransientLookAndFeel::textBright, U::dB, IDs::dynSplitThreshold, "The level between Dyn Low and Dyn High");
        addKnob("Attack", loud, U::ms, IDs::dynSplitAttack, "How fast a sound that gets louder moves to Dyn High");
        addKnob("Release", loud, U::ms, IDs::dynSplitRelease, "How fast a sound that gets quieter moves back to Dyn Low");
        auto* knee = addKnob("Knee", loud, U::dB, IDs::dynSplitKnee, "How wide the change from Dyn Low to Dyn High is. Small: a hard switch");
        knee->setTextFunctions([](double v) { return omni::num(v, 1) + " dB"; }, [](const juce::String& t) { return omni::fromText(t, omni::Unit::dB); });
        addOutput(11, "Dyn High", loud);
        addOutput(12, "Dyn Low", quiet);
        setGraphs(std::make_unique<LevelHistoryGraph>(s, e, DisplayFeed::Loud, loud, "Dyn High", DisplayFeed::Quiet, quiet, "Dyn Low", IDs::dynSplitThreshold, threshold),
                  std::make_unique<LoudCurveGraph>(s, e, threshold, knee));
        graph->setTooltip("The last three seconds. Drag the line to set the threshold");
        side->setTooltip("The white dot is the level now. Drag the middle dot for the threshold, the top one for the knee");
    }
};

/** Tones and noise */
class SpectralHarmonicPanelComponent : public SplitPage
{
public:
    SpectralHarmonicPanelComponent(omni::State& s, TransientSplitEngine& e)
        : SplitPage(s, e, "Harmonic split", "Tones and notes become Harmonic; breath, hiss and scratches become Noise")
    {
        const juce::Colour purple(0xffb57bff);
        auto* sensitivity = addKnob("Sensitivity", TransientLookAndFeel::textBright, omni::Unit::percent, IDs::spectralHarmonicSens, "Higher: more of the sound counts as Harmonic");
        auto* focus = addKnob("Focus", purple, omni::Unit::percent, IDs::spectralFocus, "Lower: only clear tones reach Harmonic");
        addKnob("Smoothing", purple, omni::Unit::ms, IDs::spectralSmoothing, "Slower changes between the two, with fewer artefacts");
        addOutput(13, "Harmonic", purple);
        addOutput(14, "Noise", juce::Colour(0xff94a3b8));
        setGraphs(std::make_unique<HarmonicSpectrumGraph>(s, e), std::make_unique<TonalCurveGraph>(s, sensitivity, focus));
        side->setTooltip("Drag the lower dot for the sensitivity, the upper one for the focus");
        hq.getProperties().set("accentColor", purple.toString());
        hq.setTooltip("Split each frequency on its own: much cleaner, but it delays the sound by about 75 ms. Your DAW makes up for that when it plays back; leave it off to play live");
        hq.setSize(110, 24);
        addAndMakeVisible(hq);
        hqAttachment = std::make_unique<omni::State::ButtonAttachment>(s, IDs::spectralHq.getParamID(), hq);
        extras = { &hq };
    }

private:
    juce::ToggleButton hq { "HIGH QUALITY" };
    std::unique_ptr<omni::State::ButtonAttachment> hqAttachment;
};

/** What left and right share, and what only one of them has */
class PhaseSpatialPanelComponent : public SplitPage
{
public:
    PhaseSpatialPanelComponent(omni::State& s, TransientSplitEngine& e)
        : SplitPage(s, e, "Phase & spatial split", "What left and right have in common becomes In-Phase; rooms, reverb and wide effects become Spatial")
    {
        const juce::Colour green(0xff34d399), pink(0xfff472b6);
        auto* threshold = addKnob("Threshold", TransientLookAndFeel::textBright, omni::Unit::percent, IDs::phaseSpatialThresh, "How alike left and right must be to count as In-Phase");
        addKnob("Window", green, omni::Unit::ms, IDs::phaseSpatialWindow, "How long a piece of sound is compared at a time. Longer: calmer");
        addKnob("Spread", pink, omni::Unit::percent, IDs::phaseSpatialSpread, "Level of the Spatial part");
        addOutput(15, "In-Phase", green);
        addOutput(16, "Spatial", pink);
        setGraphs(std::make_unique<CorrelationGraph>(s, e, threshold), std::make_unique<StereoFieldGraph>(s, e, false), 0.3f);
        graph->setTooltip("How alike left and right were in the last three seconds. Drag the line to set the threshold");
        side->setTooltip("The sound as a stereo picture: up is the middle, across is the sides");
    }
};
