#pragma once

#include "OmniKnob.h"
#include "../DSP/EffectChain.h"

/** All eight connections in one list: what moves, what it moves, how much, and what it does right now */
class ModMatrixComponent : public juce::Component
{
public:
    ModMatrixComponent(omni::State& s, TransientSplitEngine& e)
    {
        for (int i = 0; i < ModMatrix::NumRoutingSlots; ++i)
            addAndMakeVisible(rows.add(new Row(s, e, i)));
    }

    void paint(juce::Graphics& g) override
    {
        auto top = getLocalBounds().removeFromTop(26).withTrimmedLeft(4);
        g.setColour(TransientLookAndFeel::textBright);
        g.setFont(omni::bold(14.0f));
        g.drawText("Modulation matrix", top.removeFromLeft(150), juce::Justification::centredLeft);
        g.setColour(TransientLookAndFeel::textMuted);
        g.setFont(omni::plain(12.0f));
        g.drawText("Every connection you make by dragging a source onto a knob appears here. You can also fill in a row yourself", top, juce::Justification::centredLeft);
        g.setFont(omni::bold(10.0f));
        const auto cells = Row::cells(getLocalBounds().withTrimmedTop(32).removeFromTop(16));
        g.drawText("SOURCE", cells.source, juce::Justification::centredLeft);
        g.drawText("DESTINATION", cells.destination, juce::Justification::centredLeft);
        g.drawText("AMOUNT", cells.amount, juce::Justification::centredLeft);
        g.drawText("NOW", cells.live, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto area = getLocalBounds().withTrimmedTop(50);
        const int height = juce::jmin(72, area.getHeight() / rows.size());
        for (auto* row : rows)
            row->setBounds(area.removeFromTop(height).withTrimmedBottom(6));
    }

private:
    /** From -100% to +100%, starting in the middle */
    class AmountSlider : public juce::Slider
    {
    public:
        AmountSlider()
        {
            setSliderStyle(juce::Slider::LinearHorizontal);
            setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        }

        void paint(juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced(0.5f);
            g.setColour(juce::Colour(0xff0a0c11));
            g.fillRoundedRectangle(r, 5.0f);
            const float x = r.getX() + r.getWidth() * static_cast<float>(valueToProportionOfLength(getValue()));
            g.setColour(colour.withAlpha(0.45f));
            g.fillRect(juce::Rectangle<float>::leftTopRightBottom(std::min(x, r.getCentreX()), r.getY() + 3.0f, std::max(x, r.getCentreX()), r.getBottom() - 3.0f));
            g.setColour(TransientLookAndFeel::textMuted.withAlpha(0.5f));
            g.drawVerticalLine(juce::roundToInt(r.getCentreX()), r.getY() + 3.0f, r.getBottom() - 3.0f);
            g.setColour(isMouseOverOrDragging() ? juce::Colours::white : colour);
            g.fillRoundedRectangle(juce::jlimit(r.getX() + 1.0f, r.getRight() - 4.0f, x - 1.5f), r.getY() + 2.0f, 3.0f, r.getHeight() - 4.0f, 1.5f);
            g.setColour(isMouseOverOrDragging() ? colour : TransientLookAndFeel::borderCol);
            g.drawRoundedRectangle(r, 5.0f, 1.0f);
        }

        void mouseEnter(const juce::MouseEvent& e) override { juce::Slider::mouseEnter(e); repaint(); }
        void mouseExit(const juce::MouseEvent& e) override { juce::Slider::mouseExit(e); repaint(); }

        juce::Colour colour = TransientLookAndFeel::textMuted;
    };

    class Row : public juce::Component, private omni::Moving
    {
    public:
        struct Cells { juce::Rectangle<int> number, source, destination, amount, text, live, clear; };

        static Cells cells(juce::Rectangle<int> r)
        {
            Cells c;
            r.reduce(10, 0);
            c.number = r.removeFromLeft(26);
            c.source = r.removeFromLeft(190);
            r.removeFromLeft(34);
            c.destination = r.removeFromLeft(350);
            r.removeFromLeft(16);
            c.clear = r.removeFromRight(64);
            r.removeFromRight(14);
            c.live = r.removeFromRight(170);
            r.removeFromRight(14);
            c.text = r.removeFromRight(54);
            r.removeFromRight(6);
            c.amount = r;
            return c;
        }

        Row(omni::State& s, TransientSplitEngine& e, int i) : state(s), engine(e), index(i)
        {
            for (int n = 0; n < ModMatrix::NumSources; ++n)
                source.addItem(n == 0 ? "Choose a source" : omni::sourceName(n), n + 1);
            source.attach(s, IDs::getModSlotSource(i).getParamID(), "What moves");
            addAndMakeVisible(source);

            // Same order as the choices of the parameter, in groups
            auto& menu = *destination.getRootMenu();
            menu.addItem(1, "Choose a destination");
            const auto group = [&](const juce::String& name, int first, int last)
            {
                juce::PopupMenu sub;
                for (int d = first; d <= last; ++d)
                    sub.addItem(d + 1, ModMatrix::getDestName(static_cast<ModDest>(d)));
                menu.addSubMenu(name, sub);
            };
            group("Transient split", 1, 4);
            for (int f = 0; f < 3; ++f)
                group("Filter " + juce::String(f + 1), 5 + f * 4, 8 + f * 4);
            for (int slot = 0; slot < 8; ++slot)
                group("Slot " + juce::String(slot + 1), 17 + slot * 6, 22 + slot * 6);
            group("LFO speeds", 65, 67);
            group("Pad speeds", 68, 69);
            group("Turing machines", 70, 71);
            group("Master", 72, 74);
            destination.attach(s, IDs::getModSlotDest(i).getParamID(), "What it moves");
            addAndMakeVisible(destination);

            amount.setTooltip("How far it moves, up or down. Double-click: 0");
            addAndMakeVisible(amount);
            amountAttachment = std::make_unique<omni::State::SliderAttachment>(s, IDs::getModSlotDepth(i).getParamID(), amount);
            text.setEditable(true, true, false);
            text.setJustificationType(juce::Justification::centredRight);
            text.setFont(omni::bold(13.0f));
            text.onTextChange = [this] { omni::Routes::setDepth(state, index, static_cast<float>(omni::fromText(text.getText(), omni::Unit::signedPercent))); showText(); };
            addAndMakeVisible(text);
            clear.setTooltip("Removes this connection");
            clear.onClick = [this] { omni::Routes::clear(state, index); };
            addAndMakeVisible(clear);
            tick();
        }

        void resized() override
        {
            const auto c = cells(getLocalBounds());
            const auto middle = [](juce::Rectangle<int> r, int height) { return r.withSizeKeepingCentre(r.getWidth(), height); };
            source.setBounds(middle(c.source, 28));
            destination.setBounds(middle(c.destination, 28));
            amount.setBounds(middle(c.amount, 26));
            text.setBounds(middle(c.text, 26));
            clear.setBounds(middle(c.clear, 24));
        }

        void paint(juce::Graphics& g) override
        {
            const auto c = cells(getLocalBounds());
            const int from = omni::Routes::source(state, index);
            const bool used = omni::Routes::isUsed(state, index);
            const auto colour = from == 0 ? TransientLookAndFeel::textMuted : omni::sourceColour(from);
            omni::card(g, getLocalBounds(), used ? colour.withAlpha(0.55f) : TransientLookAndFeel::borderCol);
            g.setColour(used ? colour : TransientLookAndFeel::textMuted);
            g.setFont(omni::bold(13.0f));
            g.drawText(juce::String(index + 1), c.number, juce::Justification::centredLeft);
            const auto middle = static_cast<float>(getHeight()) * 0.5f;
            const auto x = static_cast<float>(c.source.getRight());
            g.drawArrow({ x + 6.0f, middle, x + 28.0f, middle }, 1.6f, 7.0f, 7.0f);

            const auto live = c.live.toFloat().withSizeKeepingCentre(static_cast<float>(c.live.getWidth()), 30.0f);
            g.setColour(juce::Colour(0xff0a0c11));
            g.fillRoundedRectangle(live, 4.0f);
            g.setColour(TransientLookAndFeel::borderCol);
            g.drawHorizontalLine(juce::roundToInt(live.getCentreY()), live.getX(), live.getRight());
            juce::Path line;
            for (size_t i = 0; i < history.size(); ++i)
            {
                const juce::Point<float> at(live.getX() + live.getWidth() * static_cast<float>(i) / static_cast<float>(history.size() - 1),
                                            live.getCentreY() - juce::jlimit(-1.0f, 1.0f, history[(newest + 1 + i) % history.size()]) * live.getHeight() * 0.46f);
                if (i == 0)
                    line.startNewSubPath(at);
                else
                    line.lineTo(at);
            }
            g.setColour(colour.withAlpha(used ? 1.0f : 0.3f));
            g.strokePath(line, juce::PathStrokeType(1.4f));
        }

    private:
        void showText()
        {
            if (!text.isBeingEdited())
                text.setText(omni::text(omni::Routes::depth(state, index), omni::Unit::signedPercent), juce::dontSendNotification);
        }

        void tick() override
        {
            newest = (newest + 1) % history.size();
            history[newest] = omni::Routes::isUsed(state, index) ? engine.getModEngine().getSourceValue(omni::Routes::source(state, index)) * omni::Routes::depth(state, index) : 0.0f;
            if (!isShowing() && ready)
                return;
            ready = true;
            showText();
            const int from = omni::Routes::source(state, index);
            amount.colour = from == 0 ? TransientLookAndFeel::textMuted : omni::sourceColour(from);
            source.setColour(juce::ComboBox::textColourId, from == 0 ? TransientLookAndFeel::textMuted : omni::sourceColour(from));
            const bool any = from != 0 || omni::Routes::dest(state, index) != 0;
            clear.setEnabled(any);
            clear.setAlpha(any ? 1.0f : 0.35f);

            const int chosen = destination.getSelectedId(); // a changed text would lose it
            // The slots' controls are called after the effects in them
            for (int slot = 0; slot < 8; ++slot)
            {
                const int type = juce::roundToInt(omni::get(state, (slot < 4 ? "transSlot" : "sustSlot") + juce::String(slot % 4) + "_type"));
                if (type == types[static_cast<size_t>(slot)])
                    continue;
                types[static_cast<size_t>(slot)] = type;
                const auto effect = static_cast<EffectType>(type);
                const auto prefix = "Slot " + juce::String(slot + 1) + " (" + (type == 0 ? juce::String("no effect") : EffectSlot::getEffectName(effect)) + "): ";
                for (int p = 0; p < 6; ++p)
                    destination.changeItemText(18 + slot * 6 + p, prefix + (p == 5 ? juce::String("Mix") : type == 0 ? "Knob " + juce::String(p + 1) : EffectSlot::getParamInfoForType(effect, p).name));
                destination.setSelectedId(chosen, juce::dontSendNotification);
            }
            repaint();
        }

        omni::State& state;
        TransientSplitEngine& engine;
        const int index;
        omni::ChoiceBox source, destination;
        AmountSlider amount;
        std::unique_ptr<omni::State::SliderAttachment> amountAttachment;
        juce::Label text;
        juce::TextButton clear { "Clear" };
        std::array<int, 8> types { -1, -1, -1, -1, -1, -1, -1, -1 };
        std::array<float, 90> history {};
        size_t newest = 0;
        bool ready = false;
    };

    juce::OwnedArray<Row> rows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModMatrixComponent)
};
