#pragma once

#include "OmniKnob.h"

/** Everything that can move a knob, always in view. Each source shows what it does right now; drag it onto a knob to connect
    the two, click it to open its settings, right-click to see what it moves */
class ModSourceStrip : public juce::Component
{
public:
    ModSourceStrip(omni::State& s, TransientSplitEngine& e)
    {
        for (int i = 1; i < ModMatrix::NumSources; ++i)
        {
            auto* chip = chips.add(new Chip(s, e, i));
            addAndMakeVisible(chip);
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(TransientLookAndFeel::bgCard);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 7.0f);
        g.setColour(TransientLookAndFeel::textMuted);
        g.setFont(omni::bold(10.5f));
        g.drawFittedText("MODULATION\ndrag onto a knob", getLocalBounds().removeFromLeft(98).withTrimmedLeft(10), juce::Justification::centredLeft, 2, 0.8f);
    }

    void resized() override
    {
        auto area = getLocalBounds().withTrimmedLeft(100).reduced(4, 5).toFloat();
        const float gaps = 5.0f * 7.0f;
        const float width = (area.getWidth() - gaps) / static_cast<float>(chips.size());
        for (int i = 0; i < chips.size(); ++i)
        {
            const int source = i + 1;
            if (source == 4 || source == 7 || source == 9 || source == 13 || source == 17)
                area.removeFromLeft(7.0f);
            chips[i]->setBounds(area.removeFromLeft(width).reduced(1.5f, 0.0f).toNearestInt());
        }
    }

private:
    class Chip : public juce::Component, public juce::SettableTooltipClient, private omni::Moving
    {
    public:
        Chip(omni::State& s, TransientSplitEngine& e, int i) : state(s), engine(e), source(i), colour(omni::sourceColour(i))
        {
            static const char* const shortNames[] = { "", "LFO 1", "LFO 2", "LFO 3", "ENV 1", "ENV 2", "ENV 3", "TUR 1", "TUR 2", "MAC 1", "MAC 2", "MAC 3",
                                                      "MAC 4", "P1 X", "P1 Y", "P2 X", "P2 Y", "ATTACK", "BODY", "FILT 1", "FILT 2", "FILT 3" };
            name = shortNames[i];
            setTooltip(omni::sourceName(i) + ": drag it onto a knob to modulate that knob. Click: open its settings. Right-click: what it moves");
            setTitle("Modulation source " + omni::sourceName(i));
            setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        }

        void paint(juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced(0.5f);
            const bool over = isMouseOverOrDragging();
            const int used = omni::Routes::count(state, source);
            g.setColour(juce::Colour(over ? 0xff232b3a : 0xff11151d));
            g.fillRoundedRectangle(r, 5.0f);
            g.setColour(colour.withAlpha(over ? 1.0f : used > 0 ? 0.75f : 0.25f));
            g.drawRoundedRectangle(r, 5.0f, over ? 1.5f : 1.0f);

            auto area = r.reduced(4.0f, 3.0f);
            const auto top = area.removeFromTop(12.0f);
            g.setColour(used > 0 || over ? colour : TransientLookAndFeel::textMuted);
            g.setFont(omni::bold(9.5f));
            g.drawFittedText(name, top.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            if (used > 0)
                g.drawText(juce::String(used), top, juce::Justification::centredRight);

            const bool both = omni::isBipolar(source);
            const auto yOf = [&](float v) { return both ? area.getCentreY() - v * area.getHeight() * 0.46f : area.getBottom() - 1.0f - juce::jlimit(0.0f, 1.0f, v) * (area.getHeight() - 2.0f); };
            g.setColour(TransientLookAndFeel::borderCol);
            g.drawHorizontalLine(juce::roundToInt(yOf(0.0f)), area.getX(), area.getRight());
            juce::Path line;
            for (size_t i = 0; i < history.size(); ++i)
            {
                const juce::Point<float> p(area.getX() + area.getWidth() * static_cast<float>(i) / static_cast<float>(history.size() - 1),
                                           yOf(history[(newest + 1 + i) % history.size()]));
                if (i == 0)
                    line.startNewSubPath(p);
                else
                    line.lineTo(p);
            }
            g.setColour(colour.withAlpha(0.9f));
            g.strokePath(line, juce::PathStrokeType(1.3f));
        }

        void mouseEnter(const juce::MouseEvent&) override { if (auto* root = omni::Root::of(*this)) root->hoverSource = source; repaint(); }
        void mouseExit(const juce::MouseEvent&) override { if (auto* root = omni::Root::of(*this)) root->hoverSource = 0; repaint(); }

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
                showTargets();
        }

        void mouseDrag(const juce::MouseEvent& e) override
        {
            auto* root = omni::Root::of(*this);
            if (root == nullptr || e.mods.isPopupMenu() || (root->dragSource == 0 && e.getDistanceFromDragStart() < 5))
                return;
            root->dragSource = source;
            root->dragFrom = root->getLocalPoint(this, getLocalBounds().toFloat().getCentre());
            root->dragTo = root->getLocalPoint(this, e.position);
            juce::Component* under = root->getComponentAt(root->dragTo.toInt());
            while (under != nullptr && dynamic_cast<OmniKnob*>(under) == nullptr)
                under = under->getParentComponent();
            auto* knob = dynamic_cast<OmniKnob*>(under);
            root->dragTarget = knob != nullptr && knob->canBeModulated() ? knob : nullptr;
            root->repaint();
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            auto* root = omni::Root::of(*this);
            if (root == nullptr || e.mods.isPopupMenu())
                return;
            if (root->dragSource != 0)
            {
                if (auto* knob = dynamic_cast<OmniKnob*>(root->dragTarget))
                    knob->connect(source);
                root->dragSource = 0;
                root->dragTarget = nullptr;
                root->repaint();
            }
            else if (root->showSource && e.mouseWasClicked())
                root->showSource(source);
        }

    private:
        void showTargets()
        {
            juce::PopupMenu menu;
            menu.addSectionHeader(omni::sourceName(source));
            auto* names = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(IDs::getModSlotDest(0).getParamID()));
            for (int row = 0; row < ModMatrix::NumRoutingSlots; ++row)
                if (omni::Routes::source(state, row) == source && omni::Routes::isUsed(state, row) && names != nullptr)
                    menu.addItem("Disconnect from " + names->choices[omni::Routes::dest(state, row)] + "  (" + omni::text(omni::Routes::depth(state, row), omni::Unit::signedPercent) + ")",
                                 [&s = state, row] { omni::Routes::clear(s, row); });
            if (omni::Routes::count(state, source) == 0)
                menu.addItem("Moves nothing yet: drag it onto a knob", false, false, nullptr);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this));
        }

        void tick() override
        {
            newest = (newest + 1) % history.size();
            history[newest] = engine.getDisplay().isRunning() || (source >= 9 && source <= 16) ? engine.getModEngine().getSourceValue(source) : 0.0f;
            if (isShowing())
                repaint();
        }

        omni::State& state;
        TransientSplitEngine& engine;
        const int source;
        const juce::Colour colour;
        juce::String name;
        std::array<float, 45> history {};
        size_t newest = 0;
    };

    juce::OwnedArray<Chip> chips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModSourceStrip)
};

/** The cable from a source to the mouse, over everything else */
class ModCable : public juce::Component
{
public:
    ModCable() { setInterceptsMouseClicks(false, false); }

    void paint(juce::Graphics& g) override
    {
        const auto* root = omni::Root::of(*this);
        if (root == nullptr || root->dragSource == 0)
            return;
        const auto colour = omni::sourceColour(root->dragSource);
        juce::Path cable;
        cable.startNewSubPath(root->dragFrom);
        const float bend = juce::jmax(40.0f, std::abs(root->dragFrom.y - root->dragTo.y) * 0.4f);
        cable.cubicTo(root->dragFrom.translated(0.0f, -bend), root->dragTo.translated(0.0f, bend), root->dragTo);
        g.setColour(colour.withAlpha(0.25f));
        g.strokePath(cable, juce::PathStrokeType(6.0f));
        g.setColour(colour);
        g.strokePath(cable, juce::PathStrokeType(2.0f));
        g.fillEllipse(juce::Rectangle<float>(10.0f, 10.0f).withCentre(root->dragTo));

        const auto t = root->dragTarget != nullptr ? omni::sourceName(root->dragSource) + "  >  " + root->dragTarget->getName() : omni::sourceName(root->dragSource);
        const auto font = omni::bold(12.0f);
        auto box = juce::Rectangle<float>(juce::GlyphArrangement::getStringWidth(font, t) + 18.0f, 22.0f).withPosition(root->dragTo.translated(12.0f, -28.0f));
        box = box.constrainedWithin(getLocalBounds().toFloat().reduced(4.0f));
        g.setColour(juce::Colour(0xf0202736));
        g.fillRoundedRectangle(box, 5.0f);
        g.setColour(colour);
        g.drawRoundedRectangle(box, 5.0f, 1.0f);
        g.setColour(TransientLookAndFeel::textBright);
        g.setFont(font);
        g.drawText(t, box, juce::Justification::centred);
    }
};
