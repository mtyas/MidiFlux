#pragma once

#include "ModGraphs.h"
#include "XYPadComponent.h"

/** Everything that makes movement: LFOs, followers, Turing machines, macros and pads */
class ModulatorsPanelComponent : public juce::Component
{
public:
    ModulatorsPanelComponent(omni::State& s, TransientSplitEngine& e) : state(s), engine(e), pad1(s, e, 1), pad2(s, e, 2)
    {
        using U = omni::Unit;
        const juce::ParameterID lfoIds[3][5] = { { IDs::lfo1Wave, IDs::lfo1Rate, IDs::lfo1Sync, IDs::lfo1Subdiv, IDs::lfo1Smooth },
                                                 { IDs::lfo2Wave, IDs::lfo2Rate, IDs::lfo2Sync, IDs::lfo2Subdiv, IDs::lfo2Smooth },
                                                 { IDs::lfo3Wave, IDs::lfo3Rate, IDs::lfo3Sync, IDs::lfo3Subdiv, IDs::lfo3Smooth } };
        for (int i = 0; i < 3; ++i)
        {
            auto& block = lfos[static_cast<size_t>(i)];
            const auto& id = lfoIds[i];
            const int source = 1 + i;
            block.source = source;
            addChoice(block, id[0], "Shape of LFO " + juce::String(i + 1));
            addSync(block, id[2], id[3]);
            auto* rate = addKnob(block, "Speed", source, U::Hz, id[1], "How fast it turns", static_cast<ModDest>(static_cast<int>(ModDest::LFO1_Rate) + i));
            addKnob(block, "Smooth", source, U::percent, id[4], "Rounds off corners and jumps");
            block.free = rate;
            setGraph(block, std::make_unique<LfoGraph>(s, e, i, rate), "Drag the dot: across is the speed, up is the smoothing");
        }

        const juce::ParameterID envIds[3][4] = { { IDs::env1Source, IDs::env1Attack, IDs::env1Release, IDs::env1Gain },
                                                 { IDs::env2Source, IDs::env2Attack, IDs::env2Release, IDs::env2Gain },
                                                 { IDs::env3Source, IDs::env3Attack, IDs::env3Release, IDs::env3Gain } };
        for (int i = 0; i < 3; ++i)
        {
            auto& block = followers[static_cast<size_t>(i)];
            const auto& id = envIds[i];
            const int source = 4 + i;
            block.source = source;
            addChoice(block, id[0], "The sound that follower " + juce::String(i + 1) + " listens to");
            auto* attack = addKnob(block, "Attack", source, U::ms, id[1], "How fast it rises with the sound");
            auto* release = addKnob(block, "Release", source, U::ms, id[2], "How fast it falls back");
            addKnob(block, "Gain", source, U::times, id[3], "Turn it up if the sound is quiet");
            setGraph(block, std::make_unique<FollowerGraph>(s, e, i, id[1], id[2], attack, release), "Left: drag the dots for attack and release. Right: what the follower does now");
        }

        const juce::ParameterID turingIds[2][6] = { { IDs::turing1Prob, IDs::turing1Length, IDs::turing1Sync, IDs::turing1Subdiv, IDs::turing1Rate, IDs::turing1Glide },
                                                    { IDs::turing2Prob, IDs::turing2Length, IDs::turing2Sync, IDs::turing2Subdiv, IDs::turing2Rate, IDs::turing2Glide } };
        for (int i = 0; i < 2; ++i)
        {
            auto& block = turings[static_cast<size_t>(i)];
            const auto& id = turingIds[i];
            const int source = 7 + i;
            block.source = source;
            addSync(block, id[2], id[3]);
            addKnob(block, "Change", source, U::percent, id[0], "How likely each step is to change. 0%: the loop stays as it is", static_cast<ModDest>(static_cast<int>(ModDest::Turing1_Prob) + i));
            block.free = addKnob(block, "Speed", source, U::Hz, id[4], "Steps per second");
            addKnob(block, "Glide", source, U::percent, id[5], "Slides from step to step");
            setGraph(block, std::make_unique<TuringGraph>(s, e, i, id[1]), "The loop of random bits. Drag the line to make it 4, 8, 16 or 32 steps long");
        }

        const juce::ParameterID macroIds[4] = { IDs::macro1, IDs::macro2, IDs::macro3, IDs::macro4 };
        for (int i = 0; i < 4; ++i)
        {
            auto* knob = macros.add(new OmniKnob("Macro " + juce::String(i + 1), omni::sourceColour(9), U::percent));
            knob->attach(s, macroIds[i].getParamID());
            knob->setTooltip("One knob for many: drag MAC " + juce::String(i + 1) + " from the strip below onto all the knobs it should move");
            addAndMakeVisible(knob);
        }
        addAndMakeVisible(pad1);
        addAndMakeVisible(pad2);
    }

    void paint(juce::Graphics& g) override
    {
        for (const auto* group : { &lfos, &followers })
            for (const auto& block : *group)
                paintBlock(g, block);
        for (const auto& block : turings)
            paintBlock(g, block);
        omni::card(g, macroCard);
        omni::heading(g, macroCard.reduced(12, 8).removeFromTop(22), "Macros", omni::sourceColour(9));
    }

    void resized() override
    {
        auto area = getLocalBounds();
        const int row = (area.getHeight() - 16) * 30 / 100;
        for (auto* group : { &lfos, &followers })
        {
            auto r = area.removeFromTop(row);
            area.removeFromTop(8);
            const int width = (r.getWidth() - 16) / 3;
            for (auto& block : *group)
            {
                layOut(block, r.removeFromLeft(width), false);
                r.removeFromLeft(8);
            }
        }
        for (auto& block : turings)
        {
            layOut(block, area.removeFromLeft(262), true);
            area.removeFromLeft(8);
        }
        macroCard = area.removeFromLeft(196);
        area.removeFromLeft(8);
        auto m = macroCard.reduced(10, 8).withTrimmedTop(24);
        auto upper = m.removeFromTop(m.getHeight() / 2);
        macros[0]->setBounds(upper.removeFromLeft(upper.getWidth() / 2));
        macros[1]->setBounds(upper);
        macros[2]->setBounds(m.removeFromLeft(m.getWidth() / 2));
        macros[3]->setBounds(m);
        pad1.setBounds(area.removeFromLeft((area.getWidth() - 8) / 2));
        area.removeFromLeft(8);
        pad2.setBounds(area);
    }

private:
    struct Block
    {
        int source = 0;
        juce::Rectangle<int> card;
        std::unique_ptr<omni::ChoiceBox> choice, division;
        std::unique_ptr<omni::Switch> sync;
        std::unique_ptr<OmniGraph> graph;
        std::vector<std::unique_ptr<OmniKnob>> knobs;
        OmniKnob* free = nullptr; // rests while the block follows the tempo
    };

    OmniKnob* addKnob(Block& block, const juce::String& name, int source, omni::Unit unit, const juce::ParameterID& id, const juce::String& help, ModDest dest = ModDest::None)
    {
        auto knob = std::make_unique<OmniKnob>(name, omni::sourceColour(source), unit);
        knob->attach(state, id.getParamID(), &engine, dest);
        knob->setTooltip(help);
        addAndMakeVisible(*knob);
        block.knobs.push_back(std::move(knob));
        return block.knobs.back().get();
    }

    void addChoice(Block& block, const juce::ParameterID& id, const juce::String& help)
    {
        block.choice = std::make_unique<omni::ChoiceBox>();
        block.choice->attach(state, id.getParamID(), help);
        addAndMakeVisible(*block.choice);
    }

    void addSync(Block& block, const juce::ParameterID& syncId, const juce::ParameterID& divisionId)
    {
        block.division = std::make_unique<omni::ChoiceBox>();
        block.division->attach(state, divisionId.getParamID(), "Note length, while it follows the tempo of your DAW");
        addAndMakeVisible(*block.division);
        block.sync = std::make_unique<omni::Switch>();
        block.sync->onStateChange = [&block]
        {
            const bool on = block.sync->getToggleState();
            block.division->setEnabled(on);
            block.division->setAlpha(on ? 1.0f : 0.4f);
            if (block.free != nullptr)
                block.free->setEnabled(!on);
        };
        block.sync->attach(state, syncId.getParamID(), omni::sourceColour(block.source), "SYNC: follows the tempo of your DAW. FREE: runs at its own speed", "isSyncToggle");
        addAndMakeVisible(*block.sync);
    }

    void setGraph(Block& block, std::unique_ptr<OmniGraph> graph, const juce::String& help)
    {
        block.graph = std::move(graph);
        block.graph->setTooltip(help);
        addAndMakeVisible(*block.graph);
        if (block.sync != nullptr)
            block.sync->onStateChange();
    }

    void paintBlock(juce::Graphics& g, const Block& block) const
    {
        omni::card(g, block.card);
        omni::heading(g, block.card.reduced(12, 8).removeFromTop(24), omni::sourceName(block.source), omni::sourceColour(block.source));
    }

    static void layOut(Block& block, juce::Rectangle<int> r, bool tall)
    {
        block.card = r;
        r.reduce(12, 8);
        auto top = r.removeFromTop(24);
        top.removeFromLeft(78);
        if (block.division != nullptr)
            block.division->setBounds(top.removeFromRight(tall ? 74 : 78));
        if (block.sync != nullptr)
        {
            top.removeFromRight(6);
            block.sync->setBounds(top.removeFromRight(48));
            top.removeFromRight(6);
        }
        if (block.choice != nullptr)
            block.choice->setBounds(top);
        r.removeFromTop(7);
        const int count = static_cast<int>(block.knobs.size());
        auto k = tall ? r.removeFromBottom(92) : r.removeFromRight(count * 68);
        tall ? r.removeFromBottom(4) : r.removeFromRight(6);
        block.graph->setBounds(r);
        for (auto& knob : block.knobs)
            knob->setBounds(k.removeFromLeft(tall ? r.getWidth() / count : 68));
    }

    omni::State& state;
    TransientSplitEngine& engine;
    std::array<Block, 3> lfos, followers;
    std::array<Block, 2> turings;
    juce::OwnedArray<OmniKnob> macros;
    juce::Rectangle<int> macroCard;
    XYPadComponent pad1, pad2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModulatorsPanelComponent)
};
