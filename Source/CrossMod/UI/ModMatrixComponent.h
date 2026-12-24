#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include "../Parameters/ParameterIDs.h"

class ModMatrixComponent : public juce::Component
{
public:
    ModMatrixComponent(juce::AudioProcessorValueTreeState& apvts);
    ~ModMatrixComponent() override = default;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    /** Drag it onto a knob to modulate that knob */
    struct SourceChip : public juce::Component, public juce::SettableTooltipClient
    {
        SourceChip(ModSource s, juce::String t) : source(s), text(std::move(t))
        {
            setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        }

        void paint(juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced(1.0f);
            g.setColour(juce::Colour(isMouseOver() ? 0xff3a4250 : 0xff282d36));
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(juce::Colour(0xfff39c12));
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawText(text, getLocalBounds(), juce::Justification::centred);
        }

        void mouseEnter(const juce::MouseEvent&) override { repaint(); }
        void mouseExit(const juce::MouseEvent&) override { repaint(); }
        void mouseDrag(const juce::MouseEvent& e) override
        {
            auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this);
            if (container != nullptr && e.getDistanceFromDragStart() > 4 && !container->isDragAndDropActive())
                container->startDragging("modSource:" + juce::String((int) source), this);
        }

        const ModSource source;
        const juce::String text;
    };

    static constexpr int slotsPerPage = 8;
    void showPage(int newPage);
    int page = 0;
    juce::TextButton page1Button { "1-8" }, page2Button { "9-16" };
    std::vector<std::unique_ptr<SourceChip>> chips;

    struct SlotUI
    {
        std::unique_ptr<juce::Label> titleLabel;
        std::unique_ptr<juce::ComboBox> sourceBox;
        std::unique_ptr<juce::ComboBox> destBox;
        std::unique_ptr<juce::Slider> amountSlider;
        std::unique_ptr<juce::TextButton> zeroBtn;
        std::unique_ptr<juce::ComboBox> curveBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> curveAttachment;

        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> sourceAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> destAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAttachment;
    };

    std::array<SlotUI, CrossModIDs::NUM_MOD_SLOTS> slots;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModMatrixComponent)
};
