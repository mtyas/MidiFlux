#pragma once

#include "TransientSplitPanelComponent.h"
#include "FilterBankPanelComponent.h"
#include "AdvancedPreProcessorsComponent.h"

/** The six ways to take the sound apart. Each tab shows how loud its parts are, so you can see where the sound is */
class PreProcessorsCombinedComponent : public juce::Component
{
public:
    PreProcessorsCombinedComponent(omni::State& s, TransientSplitEngine& e)
    {
        add("Transient", { { 2, 0xff51c9e1 }, { 3, 0xffe1a751 } }, e, std::make_unique<TransientSplitPanelComponent>(s, e));
        add("3-band filter", { { 4, 0xff51c9e1 }, { 5, 0xffe1a751 }, { 6, 0xffa77ae1 } }, e, std::make_unique<FilterBankPanelComponent>(s, e));
        add("Mid / side", { { 7, 0xff71a2df }, { 8, 0xff7c85de }, { 9, 0xff5fd1a7 }, { 10, 0xffae7de0 } }, e, std::make_unique<MidSidePanelComponent>(s, e));
        add("Dynamic", { { 11, 0xffdfbb5d }, { 12, 0xff71a2df } }, e, std::make_unique<DynamicSplitterPanelComponent>(s, e));
        add("Harmonic", { { 13, 0xffa77ae1 }, { 14, 0xff94a3b8 } }, e, std::make_unique<SpectralHarmonicPanelComponent>(s, e));
        add("Phase & spatial", { { 15, 0xff5fd1a7 }, { 16, 0xffdd77ac } }, e, std::make_unique<PhaseSpatialPanelComponent>(s, e));
        show(0);
    }

    void show(int page)
    {
        for (int i = 0; i < tabs.size(); ++i)
        {
            tabs[i]->setToggleState(i == page, juce::dontSendNotification);
            pages[i]->setVisible(i == page);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto bar = area.removeFromTop(38);
        const int width = bar.getWidth() / tabs.size();
        for (auto* t : tabs)
            t->setBounds(bar.removeFromLeft(width).reduced(2, 0));
        area.removeFromTop(6);
        for (auto* p : pages)
            p->setBounds(area);
    }

private:
    using Part = std::pair<int, juce::uint32>;

    class Tab : public juce::Button, private omni::Moving
    {
    public:
        Tab(const juce::String& name, std::vector<Part> p, TransientSplitEngine& e) : juce::Button(name), parts(std::move(p)), engine(e) {}

        void paintButton(juce::Graphics& g, bool over, bool) override
        {
            const auto r = getLocalBounds().toFloat().reduced(0.5f);
            const bool on = getToggleState();
            g.setColour(on ? juce::Colour(0xff232b3a) : juce::Colour(over ? 0xff1b2130 : 0xff12161f));
            g.fillRoundedRectangle(r, 6.0f);
            g.setColour(on ? TransientLookAndFeel::accentTransient : TransientLookAndFeel::borderCol);
            g.drawRoundedRectangle(r, 6.0f, on ? 1.6f : 1.0f);
            auto area = r.reduced(12.0f, 0.0f);
            auto meters = area.removeFromRight(56.0f).withSizeKeepingCentre(56.0f, static_cast<float>(parts.size()) * 6.0f);
            for (const auto& [split, colour] : parts)
                omni::meter(g, meters.removeFromTop(6.0f).withTrimmedBottom(2.0f), engine.getDisplay().getSplitLevel(split), juce::Colour(colour));
            g.setColour(on || over ? TransientLookAndFeel::textBright : TransientLookAndFeel::textMuted);
            g.setFont(omni::bold(13.0f));
            g.drawFittedText(getName(), area.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        }

    private:
        void tick() override { if (isShowing()) repaint(); }
        std::vector<Part> parts;
        TransientSplitEngine& engine;
    };

    void add(const juce::String& name, std::vector<Part> parts, TransientSplitEngine& e, std::unique_ptr<juce::Component> page)
    {
        const int index = tabs.size();
        auto* tab = tabs.add(new Tab(name, std::move(parts), e));
        tab->onClick = [this, index] { show(index); };
        addAndMakeVisible(tab);
        addChildComponent(pages.add(std::move(page)));
    }

    juce::OwnedArray<Tab> tabs;
    juce::OwnedArray<juce::Component> pages;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PreProcessorsCombinedComponent)
};
