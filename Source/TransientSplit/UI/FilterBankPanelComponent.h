#pragma once

#include "SplitPage.h"

/** Three filters that each make a part of their own */
class FilterBankPanelComponent : public SplitPage
{
public:
    FilterBankPanelComponent(omni::State& s, TransientSplitEngine& e)
        : SplitPage(s, e, "3-band filter", "Three free filters, which may overlap. Drag the dots; the wheel over a dot sets its Q")
    {
        using U = omni::Unit;
        bottomHeight = 236;
        std::array<OmniKnob*, 3> freqs {};
        for (int b = 0; b < 3; ++b)
        {
            auto& band = bands[static_cast<size_t>(b)];
            const juce::Colour colour(FilterGraph::colours[b]);
            const int dest = 5 + b * 4;
            const auto which = " of filter " + juce::String(b + 1);
            band.knobs = { addKnob("Frequency", colour, U::Hz, IDs::getFilterFreq(b), "Frequency" + which, static_cast<ModDest>(dest)),
                           addKnob("Q", colour, U::plain, IDs::getFilterQ(b), "Resonance or width" + which, static_cast<ModDest>(dest + 1)),
                           addKnob("Gain", colour, U::dB, IDs::getFilterGain(b), "Boost or cut" + which + " (peak and shelves only)", static_cast<ModDest>(dest + 2)),
                           addKnob("Drive", colour, U::times, IDs::getFilterDrive(b), "Saturation" + which, static_cast<ModDest>(dest + 3)) };
            freqs[static_cast<size_t>(b)] = band.knobs[0];
            band.output = addOutput(4 + b, "Filter " + juce::String(b + 1), colour);

            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(IDs::getFilterType(b).getParamID())))
                band.type.addItemList(choice->choices, 1);
            band.type.setTooltip("Kind" + which);
            band.type.onChange = [&band] { band.knobs[2]->setEnabled(FilterGraph::hasGain(band.type.getSelectedId() - 1)); };
            addAndMakeVisible(band.type);
            const auto button = [&](juce::ToggleButton& t, const char* property, juce::uint32 c, const juce::String& help)
            {
                t.getProperties().set(property, true);
                t.getProperties().set("accentColor", juce::Colour(c).toString());
                t.setTooltip(help);
                addAndMakeVisible(t);
            };
            button(band.power, "isBypassToggle", FilterGraph::colours[b], "Switches filter " + juce::String(b + 1) + " on or off. Off: the sound passes unchanged");
            button(band.solo, "isSoloMute", 0xffffdd00, "Only filter " + juce::String(b + 1));
            button(band.mute, "isSoloMute", 0xffff3b30, "Silences filter " + juce::String(b + 1));
            band.typeAttachment = std::make_unique<omni::State::ComboBoxAttachment>(s, IDs::getFilterType(b).getParamID(), band.type);
            band.powerAttachment = std::make_unique<omni::State::ButtonAttachment>(s, IDs::getFilterBypass(b).getParamID(), band.power);
            band.soloAttachment = std::make_unique<omni::State::ButtonAttachment>(s, IDs::getFilterSolo(b).getParamID(), band.solo);
            band.muteAttachment = std::make_unique<omni::State::ButtonAttachment>(s, IDs::getFilterMute(b).getParamID(), band.mute);
            band.type.onChange();
        }
        setGraphs(std::make_unique<FilterGraph>(s, e, freqs), nullptr);
        graph->setTooltip("Drag a dot: left and right is the frequency, up and down the gain or the resonance. Wheel: Q. Double-click: reset");
    }

protected:
    void layOutBottom(juce::Rectangle<int> area) override
    {
        cards.clear();
        const int width = (area.getWidth() - 16) / 3;
        for (auto& band : bands)
        {
            auto r = area.removeFromLeft(width);
            area.removeFromLeft(8);
            cards.push_back(r);
            r.reduce(12, 9);
            auto top = r.removeFromTop(25);
            band.power.setBounds(top.removeFromLeft(42));
            top.removeFromLeft(8);
            band.mute.setBounds(top.removeFromRight(28));
            top.removeFromRight(4);
            band.solo.setBounds(top.removeFromRight(28));
            top.removeFromRight(8);
            band.type.setBounds(top);
            band.output->setBounds(r.removeFromBottom(28));
            r.removeFromBottom(4);
            r.removeFromTop(6);
            placeKnobs(r, band.knobs);
        }
    }

private:
    struct Band
    {
        std::array<OmniKnob*, 4> knobs {};
        SplitOutput* output = nullptr;
        juce::ComboBox type;
        juce::ToggleButton power, solo { "S" }, mute { "M" };
        std::unique_ptr<omni::State::ComboBoxAttachment> typeAttachment;
        std::unique_ptr<omni::State::ButtonAttachment> powerAttachment, soloAttachment, muteAttachment;
    };
    std::array<Band, 3> bands;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FilterBankPanelComponent)
};
