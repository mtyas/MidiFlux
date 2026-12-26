#pragma once

#include "SplitPage.h"

/** Attack and Body: the start of each note, and the rest of it */
class TransientSplitPanelComponent : public SplitPage
{
public:
    TransientSplitPanelComponent(omni::State& s, TransientSplitEngine& e)
        : SplitPage(s, e, "Transient split", "The start of every hit becomes Attack, what rings after it becomes Body")
    {
        using U = omni::Unit;
        const auto cyan = TransientLookAndFeel::accentTransient, amber = TransientLookAndFeel::accentSustain;
        auto* attack = addKnob("Attack", cyan, U::ms, IDs::splitAttack, "How long a hit counts as Attack", ModDest::SplitAttack);
        auto* release = addKnob("Release", amber, U::ms, IDs::splitRelease, "How fast the splitter is ready for the next hit", ModDest::SplitRelease);
        auto* sensitivity = addKnob("Sensitivity", cyan, U::percent, IDs::splitSensitivity, "How small a jump in level already counts as a hit", ModDest::SplitSensitivity);
        auto* threshold = addKnob("Threshold", TransientLookAndFeel::textBright, U::dB, IDs::splitThreshold, "Sounds quieter than this are always Body", ModDest::SplitThreshold);
        addKnob("Lookahead", cyan, U::ms, IDs::splitLookahead, "Sees hits this much earlier, for cleaner starts. Delays the sound by the same time; your DAW makes up for that");
        auto* balance = addKnob("Attack / Body", TransientLookAndFeel::accentSplit, U::pan, IDs::masterBalance, "", ModDest::Master_Balance);
        balance->setTextFunctions([](double v)
        {
            const int amount = juce::roundToInt(std::abs(v) * 100.0);
            return amount == 0 ? juce::String("Even") : (v < 0.0 ? "Attack " : "Body ") + juce::String(amount);
        }, [](const juce::String& t)
        {
            const double v = std::abs(t.retainCharacters("0123456789.").getDoubleValue()) * 0.01;
            return t.trim().startsWithIgnoreCase("a") || t.trim().startsWithChar('-') ? -v : v;
        });
        balance->setTooltip("Turns the Attack or the Body down");

        setGraphs(std::make_unique<LevelHistoryGraph>(s, e, DisplayFeed::Attack, cyan, "Attack", DisplayFeed::Body, amber, "Body", IDs::splitThreshold, threshold),
                  std::make_unique<HitShapeGraph>(s, attack, release, sensitivity), 0.36f);
        graph->setTooltip("The last three seconds. Drag the line to set the threshold");
        side->setTooltip("One test hit through the splitter. Drag the dot: left and right is the attack, up and down the sensitivity. Drag the upright line for the release");

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(IDs::splitMode.getParamID())))
            mode.addItemList(choice->choices, 1);
        mode.setTooltip("How the splitter looks for hits");
        mode.setSize(170, 24);
        addAndMakeVisible(mode);
        modeAttachment = std::make_unique<omni::State::ComboBoxAttachment>(s, IDs::splitMode.getParamID(), mode);

        sidechain.getProperties().set("accentColor", juce::Colour(0xffa76dde).toString());
        sidechain.setTooltip("The Transient and the Dynamic splitter follow the plugin's sidechain input instead of the sound itself. Send a track to it in your DAW");
        sidechain.setSize(104, 24);
        addAndMakeVisible(sidechain);
        sidechainAttachment = std::make_unique<omni::State::ButtonAttachment>(s, IDs::splitSidechain.getParamID(), sidechain);
        extras = { &sidechain, &mode };

        setUpStream(streams[0], 2, "Attack", cyan, IDs::transientGain, IDs::transientPan, IDs::transientSolo, IDs::transientMute);
        setUpStream(streams[1], 3, "Body", amber, IDs::sustainGain, IDs::sustainPan, IDs::sustainSolo, IDs::sustainMute);
    }

protected:
    void layOutBottom(juce::Rectangle<int> area) override
    {
        const int streamWidth = 292;
        auto right = area.removeFromRight(streamWidth * 2 + 8);
        area.removeFromRight(8);
        cards = { area };
        placeKnobs(area.reduced(8, 14), knobs, 130);
        for (auto& stream : streams)
        {
            auto r = right.removeFromLeft(streamWidth);
            right.removeFromLeft(8);
            cards.push_back(r);
            r.reduce(12, 8);
            stream.output->setBounds(r.removeFromTop(28));
            auto buttons = r.removeFromLeft(62).withSizeKeepingCentre(58, 60);
            stream.solo.setBounds(buttons.removeFromTop(27));
            buttons.removeFromTop(6);
            stream.mute.setBounds(buttons.removeFromTop(27));
            r.removeFromTop(4);
            stream.level->setBounds(r.removeFromLeft(r.getWidth() / 2));
            stream.pan->setBounds(r);
        }
    }

private:
    struct Stream
    {
        SplitOutput* output = nullptr;
        std::unique_ptr<OmniKnob> level, pan;
        juce::ToggleButton solo { "SOLO" }, mute { "MUTE" };
        std::unique_ptr<omni::State::ButtonAttachment> soloAttachment, muteAttachment;
    };

    void setUpStream(Stream& stream, int split, const juce::String& name, juce::Colour colour, const juce::ParameterID& level, const juce::ParameterID& pan,
                     const juce::ParameterID& solo, const juce::ParameterID& mute)
    {
        stream.output = addOutput(split, name, colour);
        stream.level = std::make_unique<OmniKnob>("Level", colour, omni::Unit::dB);
        stream.level->attach(state, level.getParamID(), &engine);
        stream.level->setTextFunctions([](double v) { return v <= -59.5 ? juce::String("Off") : omni::text(v, omni::Unit::dB); },
                                       [](const juce::String& t) { return t.containsIgnoreCase("off") ? -60.0 : omni::fromText(t, omni::Unit::dB); });
        stream.level->setTooltip("Level of " + name + " into the effects");
        stream.pan = std::make_unique<OmniKnob>("Pan", colour, omni::Unit::pan);
        stream.pan->attach(state, pan.getParamID(), &engine);
        stream.pan->setTooltip("Places " + name + " left or right");
        addAndMakeVisible(*stream.level);
        addAndMakeVisible(*stream.pan);
        for (auto* b : { &stream.solo, &stream.mute })
        {
            b->getProperties().set("isSoloMute", true);
            b->getProperties().set("accentColor", juce::Colour(b == &stream.solo ? 0xffe1ce51 : 0xffe16861).toString());
            b->setTooltip((b == &stream.solo ? "Only " : "Without ") + name);
            addAndMakeVisible(*b);
        }
        stream.soloAttachment = std::make_unique<omni::State::ButtonAttachment>(state, solo.getParamID(), stream.solo);
        stream.muteAttachment = std::make_unique<omni::State::ButtonAttachment>(state, mute.getParamID(), stream.mute);
    }

    juce::ComboBox mode;
    std::unique_ptr<omni::State::ComboBoxAttachment> modeAttachment;
    juce::ToggleButton sidechain { "SIDECHAIN" };
    std::unique_ptr<omni::State::ButtonAttachment> sidechainAttachment;
    std::array<Stream, 2> streams;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransientSplitPanelComponent)
};
