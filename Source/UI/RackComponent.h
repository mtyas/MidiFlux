#pragma once

#include "BlockCardComponent.h"
#include "../Common/MidiBlockFactory.h"

namespace MidiFlux
{

/** All modules by name, ready to click or to drag into place */
class ModulePalette : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModulePalette();
    std::function<void(const juce::String& typeId)> onChoose;
    juce::String message;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { hover(-1); }
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    juce::Rectangle<int> getAreaOf(const juce::String& typeId) const;

private:
    struct Entry { juce::String text, typeId, category; juce::Rectangle<int> area; };
    std::vector<Entry> entries;
    int hovered = -1;
    void hover(int);
    int find(juce::Point<int>) const;
};

/** The modules, in the order in which notes pass through them */
class RackComponent : public juce::Component, public juce::DragAndDropTarget, private juce::AsyncUpdater, private Moving
{
public:
    explicit RackComponent(MidiChainProcessor& chain);
    ~RackComponent() override;

    void resized() override;
    /** Matches the cards to the modules. Cards of modules that stay are kept */
    void updateCards();
    void showAddMenu(juce::Component& target);

    bool isInterestedInDragSource(const SourceDetails&) override;
    void itemDragMove(const SourceDetails&) override;
    void itemDragExit(const SourceDetails&) override;
    void itemDropped(const SourceDetails&) override;

    std::function<void(const juce::String& name)> onChanged;

    const std::vector<std::unique_ptr<BlockCardComponent>>& getCards() const { return cards; }
    ModulePalette& getPalette() { return palette; }

private:
    struct Content : juce::Component
    {
        explicit Content(RackComponent& r) : rack(r) {}
        void paint(juce::Graphics&) override;
        void paintOverChildren(juce::Graphics&) override;
        RackComponent& rack;
    };

    void handleAsyncUpdate() override { updateCards(); }
    void tick() override;
    void place();
    void add(const juce::String& typeId, int index);
    void act(int index, BlockCardComponent::Action);
    int findDropIndex(juce::Point<int>) const;
    void changed(const juce::String& name = {}) { if (onChanged) onChanged(name); }

    MidiChainProcessor& chain;
    juce::Viewport viewport;
    Content content { *this };
    std::vector<std::unique_ptr<BlockCardComponent>> cards;
    ModulePalette palette;
    int dropIndex = -1;
};

} // namespace MidiFlux
