#pragma once

#include "OmniTools.h"

/** The knob used everywhere in OmniSplit: its name above, its value below, and its modulation around it.

    Drag it (hold Shift for fine steps), turn the mouse wheel, double-click to reset, click the value to type one, right-click
    for modulation. Drop a source from the modulation strip on it to connect the two. The small dots at its top right are its
    connections: drag one up or down to set how much it does. */
class OmniKnob : public juce::Slider, private omni::Moving
{
public:
    OmniKnob(const juce::String& title, juce::Colour c, omni::Unit u = omni::Unit::plain) : juce::Slider(title), colour(c), unit(u)
    {
        setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        setTitle(title);
        value.setJustificationType(juce::Justification::centred);
        value.setEditable(true, true, false);
        value.setColour(juce::Label::textColourId, TransientLookAndFeel::textBright);
        value.setColour(juce::Label::textWhenEditingColourId, juce::Colours::white);
        value.setColour(juce::Label::backgroundWhenEditingColourId, juce::Colour(0xff080a0e));
        value.setColour(juce::Label::outlineWhenEditingColourId, colour);
        value.setBorderSize(juce::BorderSize<int>(0));
        value.setMinimumHorizontalScale(0.7f);
        value.setMouseCursor(juce::MouseCursor::IBeamCursor);
        value.onTextChange = [this]
        {
            if (value.getText() != shownText) // nothing typed: leave the exact value as it is
            {
                const ScopedDragNotification gesture(*this);
                setValue(getValueFromText(value.getText()), juce::sendNotificationSync);
            }
            showValue();
        };
        addAndMakeVisible(value);
    }

    ~OmniKnob() override { attachment.reset(); }

    /** dest: what the modulation matrix calls this control, if it can be modulated */
    void attach(omni::State& s, const juce::String& paramId, TransientSplitEngine* e = nullptr, ModDest d = ModDest::None)
    {
        state = &s;
        engine = e;
        dest = d;
        parameter = s.getParameter(paramId);
        attachment = std::make_unique<omni::State::SliderAttachment>(s, paramId, *this);
        setUnit(unit);
    }

    void setUnit(omni::Unit u)
    {
        unit = u;
        setTextFunctions([u](double v) { return omni::text(v, u); }, [u](const juce::String& t) { return omni::fromText(t, u); });
    }

    void setTextFunctions(std::function<juce::String(double)> toText, std::function<double(const juce::String&)> fromTyped)
    {
        textFromValueFunction = std::move(toText);
        valueFromTextFunction = std::move(fromTyped);
        updateText();
        showValue();
    }

    /** For texts that depend on more than the value */
    void refreshText() { showValue(); }

    void setColour(juce::Colour c) { if (colour != c) { colour = c; repaint(); } }
    using juce::Slider::setColour;

    void setKnobName(const juce::String& n) { setName(n); setTitle(n); repaint(); }
    void setCentred(bool on) { centred = on; repaint(); }
    void setLargest(float diameter) { largest = diameter; resized(); }

    ModDest getDest() const noexcept { return dest; }
    bool canBeModulated() const noexcept { return dest != ModDest::None && state != nullptr && isEnabled(); }

    /** A source was dropped here */
    void connect(int source)
    {
        if (!canBeModulated())
            return;
        const int row = omni::Routes::connect(*state, source, dest);
        message = row < 0 ? "All 8 in use" : omni::sourceName(source);
        messageTicks = 45;
        showValue();
    }

    void showMenu()
    {
        juce::PopupMenu menu;
        menu.addSectionHeader(getName());
        const juce::Component::SafePointer<OmniKnob> safe(this);
        menu.addItem(juce::String::fromUTF8("Type a value\xe2\x80\xa6"), [safe] { if (safe != nullptr) safe->value.showEditor(); });
        menu.addItem("Reset to " + getTextFromValue(getDoubleClickReturnValue()), [safe] { if (safe != nullptr) safe->reset(); });
        if (canBeModulated())
        {
            const auto rows = omni::Routes::to(*state, dest);
            menu.addSeparator();
            for (const int row : rows)
            {
                juce::PopupMenu amounts;
                const float now = omni::Routes::depth(*state, row);
                for (const int percent : { 100, 75, 50, 25, 10, -10, -25, -50, -75, -100 })
                    amounts.addItem((percent > 0 ? "+" : "") + juce::String(percent) + "%", true, juce::roundToInt(now * 100.0f) == percent,
                                    [safe, row, percent] { if (safe != nullptr) omni::Routes::setDepth(*safe->state, row, percent * 0.01f); });
                amounts.addSeparator();
                amounts.addItem("Remove", [safe, row] { if (safe != nullptr) omni::Routes::clear(*safe->state, row); });
                menu.addSubMenu(omni::sourceName(omni::Routes::source(*state, row)) + "  " + omni::text(now, omni::Unit::signedPercent), amounts);
            }
            juce::PopupMenu sources;
            for (int i = 1; i < ModMatrix::NumSources; ++i)
            {
                if (i == 4 || i == 7 || i == 9 || i == 13 || i == 17)
                    sources.addSeparator();
                sources.addColouredItem(i, omni::sourceName(i), omni::sourceColour(i), true, false);
            }
            const bool full = omni::Routes::firstFree(*state) < 0;
            menu.addSubMenu(full ? "Modulate with (all 8 connections are in use)" : "Modulate with", sources, !full);
        }
        if (auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>())
            if (auto* host = editor->getHostContext())
                if (const auto hostMenu = host->getContextMenuForParameter(parameter))
                {
                    menu.addSeparator();
                    menu.addSubMenu("DAW", hostMenu->getEquivalentPopupMenu());
                }
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [safe](int chosen)
        {
            if (safe != nullptr && chosen > 0 && chosen < ModMatrix::NumSources)
                safe->connect(chosen);
        });
    }

    void reset()
    {
        const ScopedDragNotification gesture(*this);
        setValue(getDoubleClickReturnValue(), juce::sendNotificationSync);
    }

    // ------------------------------------------------------------------------------------------------

    void resized() override
    {
        juce::Slider::resized();
        auto area = getLocalBounds();
        const int textHeight = area.getHeight() < 66 ? 12 : 14;
        nameArea = area.removeFromTop(textHeight);
        auto valueArea = area.removeFromBottom(textHeight + 1);
        const float diameter = std::min({ static_cast<float>(area.getWidth()) - 6.0f, static_cast<float>(area.getHeight()) - 2.0f, largest });
        dial = juce::Rectangle<float>(diameter, diameter).withCentre(area.toFloat().getCentre());
        // Keep the texts close to a dial that is smaller than its space
        const int gap = juce::jmax(0, juce::roundToInt((static_cast<float>(area.getHeight()) - diameter) * 0.5f) - 2);
        nameArea = nameArea.translated(0, gap);
        value.setBounds(valueArea.translated(0, -gap));
        value.setFont(omni::plain(textHeight < 14 ? 11.0f : 12.0f));
    }

    void paint(juce::Graphics& g) override
    {
        using LnF = TransientLookAndFeel;
        const auto* root = omni::Root::of(*this);
        const bool over = isMouseOverOrDragging(true) && isEnabled();
        const float alpha = isEnabled() ? 1.0f : 0.35f;

        g.setColour((over ? LnF::textBright : LnF::textMuted).withMultipliedAlpha(alpha));
        g.setFont(omni::bold(nameArea.getHeight() < 14 ? 9.5f : 10.5f));
        g.drawFittedText(getName(), nameArea, juce::Justification::centred, 1, 0.75f);

        const auto centre = dial.getCentre();
        const float radius = dial.getWidth() * 0.5f;
        const float ring = radius - 2.0f, arc = radius - 7.0f, face = arc - 4.0f;
        const auto angleOf = [](double proportion) { return from + static_cast<float>(proportion) * (to - from); };
        const auto stroke = [&](float r, float a, float b, float width, juce::Colour c)
        {
            juce::Path p;
            p.addCentredArc(centre.x, centre.y, r, r, 0.0f, std::min(a, b), std::max(a, b), true);
            g.setColour(c.withMultipliedAlpha(alpha));
            g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        const auto at = [&](float r, float angle) { return juce::Point<float>(centre.x + std::sin(angle) * r, centre.y - std::cos(angle) * r); };

        const float angle = angleOf(valueToProportionOfLength(getValue()));
        const float zero = angleOf(centred ? 0.5 : getMinimum() < 0.0 && getMaximum() > 0.0 ? valueToProportionOfLength(0.0) : 0.0);
        stroke(arc, from, to, 3.0f, LnF::knobTrack);
        if (std::abs(angle - zero) > 0.02f)
            stroke(arc, zero, angle, 3.0f, colour);

        g.setGradientFill(juce::ColourGradient(juce::Colour(over ? 0xff343c4d : 0xff2a303d), centre.x, centre.y - face,
                                               juce::Colour(0xff171b23), centre.x, centre.y + face, false));
        g.fillEllipse(juce::Rectangle<float>(face * 2.0f, face * 2.0f).withCentre(centre));
        g.setColour(juce::Colour(0xff3a4356));
        g.drawEllipse(juce::Rectangle<float>(face * 2.0f, face * 2.0f).withCentre(centre).reduced(0.5f), 1.0f);
        g.setColour(colour.withMultipliedAlpha(alpha));
        g.drawLine({ at(face * 0.35f, angle), at(face * 0.88f, angle) }, 2.4f);

        // Modulation: how far it can go, and where it is now
        if (!routes.empty())
        {
            const auto first = omni::sourceColour(omni::Routes::source(*state, routes.front()));
            stroke(ring, angleOf(low), angleOf(high), 2.0f, first.withAlpha(0.45f));
            const auto dot = at(ring, angleOf(live));
            g.setColour(first.withMultipliedAlpha(0.35f));
            g.fillEllipse(juce::Rectangle<float>(9.0f, 9.0f).withCentre(dot));
            g.setColour(juce::Colours::white);
            g.fillEllipse(juce::Rectangle<float>(5.0f, 5.0f).withCentre(dot));
            for (size_t i = 0; i < routes.size() && i < maxBadges; ++i)
            {
                const auto spot = badge(i);
                g.setColour(TransientLookAndFeel::bgDark);
                g.fillEllipse(spot.expanded(1.5f));
                g.setColour(omni::sourceColour(omni::Routes::source(*state, routes[i])));
                g.fillEllipse(static_cast<int>(i) == activeBadge ? spot.expanded(1.5f) : spot);
            }
        }

        if (root != nullptr && canBeModulated())
        {
            if (root->dragSource != 0)
            {
                const bool target = root->dragTarget == this;
                const auto c = omni::sourceColour(root->dragSource);
                g.setColour(c.withAlpha(target ? 0.28f : 0.08f));
                g.fillEllipse(dial.expanded(1.0f));
                g.setColour(c.withAlpha(target ? 1.0f : 0.5f));
                g.drawEllipse(dial.expanded(1.0f), target ? 2.5f : 1.0f);
            }
            else if (root->hoverSource != 0)
                for (const int row : routes)
                    if (omni::Routes::source(*state, row) == root->hoverSource)
                    {
                        g.setColour(omni::sourceColour(root->hoverSource));
                        g.drawEllipse(dial.expanded(1.0f), 2.0f);
                    }
        }
    }

    // ------------------------------------------------------------------------------------------------

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!isEnabled())
            return;
        if (e.mods.isPopupMenu())
        {
            showMenu();
            return;
        }
        last = e.position;
        activeBadge = badgeAt(e.position);
        if (activeBadge >= 0)
        {
            badgeRow = routes[static_cast<size_t>(activeBadge)];
            depth = omni::Routes::depth(*state, badgeRow);
            omni::param(*state, IDs::getModSlotDepth(badgeRow).getParamID())->beginChangeGesture();
            showValue();
            repaint();
            return;
        }
        position = valueToProportionOfLength(getValue());
        gesture = std::make_unique<ScopedDragNotification>(*this);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (gesture == nullptr && activeBadge < 0)
            return;
        const auto moved = e.position - last;
        last = e.position;
        const double step = (moved.x - moved.y) / (e.mods.isShiftDown() ? 1800.0 : 220.0);
        if (activeBadge >= 0)
        {
            depth = juce::jlimit(-1.0f, 1.0f, depth + static_cast<float>(step * 2.0));
            omni::set(omni::param(*state, IDs::getModSlotDepth(badgeRow).getParamID()), depth);
            showValue();
            return;
        }
        position = juce::jlimit(0.0, 1.0, position + step);
        setValue(proportionOfLengthToValue(position), juce::sendNotificationSync);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (activeBadge >= 0)
        {
            omni::param(*state, IDs::getModSlotDepth(badgeRow).getParamID())->endChangeGesture();
            activeBadge = -1;
            showValue();
            repaint();
        }
        gesture.reset();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (!isEnabled() || e.mods.isPopupMenu())
            return;
        const int hit = badgeAt(e.position);
        if (hit >= 0)
            omni::Routes::setDepth(*state, routes[static_cast<size_t>(hit)], 0.25f);
        else
            reset();
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        setMouseCursor(badgeAt(e.position) >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void valueChanged() override { showValue(); }

private:
    static constexpr float from = juce::MathConstants<float>::pi * 1.25f, to = juce::MathConstants<float>::pi * 2.75f;
    static constexpr size_t maxBadges = 4;

    juce::Rectangle<float> badge(size_t i) const
    {
        return juce::Rectangle<float>(7.0f, 7.0f).withCentre({ juce::jmin(static_cast<float>(getWidth()) - 5.0f, dial.getRight() + 2.0f),
                                                               dial.getY() + 3.0f + static_cast<float>(i) * 11.0f });
    }

    int badgeAt(juce::Point<float> p) const
    {
        for (size_t i = 0; i < routes.size() && i < maxBadges; ++i)
            if (badge(i).expanded(3.0f, 2.0f).contains(p))
                return static_cast<int>(i);
        return -1;
    }

    void showValue()
    {
        if (value.isBeingEdited())
            return;
        juce::String t = getTextFromValue(getValue());
        if (activeBadge >= 0)
            t = omni::text(depth, omni::Unit::signedPercent);
        else if (messageTicks > 0)
            t = message;
        value.setColour(juce::Label::textColourId, activeBadge >= 0 ? omni::sourceColour(omni::Routes::source(*state, badgeRow))
                                                                    : TransientLookAndFeel::textBright.withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f));
        if (t == shownText && t == value.getText())
            return;
        shownText = t;
        value.setText(t, juce::dontSendNotification);
    }

    void enablementChanged() override
    {
        juce::Slider::enablementChanged();
        showValue();
    }

    void tick() override
    {
        if (messageTicks > 0 && --messageTicks == 0)
            showValue();
        if (!isShowing() || state == nullptr || dest == ModDest::None)
            return;
        const auto* root = omni::Root::of(*this);
        const int mark = root == nullptr ? 0 : root->dragSource * 1000 + root->hoverSource * 10 + (root->dragTarget == this ? 1 : 0);
        auto rows = omni::Routes::to(*state, dest);
        double nowLow = 0.0, nowHigh = 0.0, now = 0.0;
        if (!rows.empty())
        {
            double least = 0.0, most = 0.0, offset = 0.0;
            for (const int row : rows)
            {
                const int source = omni::Routes::source(*state, row);
                const float amount = omni::Routes::depth(*state, row);
                const double atTop = amount, atBottom = omni::isBipolar(source) ? -amount : 0.0;
                least += std::min(atTop, atBottom);
                most += std::max(atTop, atBottom);
                offset += engine != nullptr ? amount * engine->getModEngine().getSourceValue(source) : 0.0;
            }
            const auto place = [this](double o) { return valueToProportionOfLength(juce::jlimit(getMinimum(), getMaximum(), omni::modulated(dest, getValue(), o))); };
            nowLow = place(least);
            nowHigh = place(most);
            now = place(offset);
        }
        if (rows != routes || mark != lastMark || std::abs(now - live) > 0.002 || std::abs(nowLow - low) > 0.0005 || std::abs(nowHigh - high) > 0.0005)
        {
            routes = std::move(rows);
            lastMark = mark;
            low = nowLow;
            high = nowHigh;
            live = now;
            repaint();
        }
    }

    juce::Colour colour;
    omni::Unit unit;
    omni::State* state = nullptr;
    TransientSplitEngine* engine = nullptr;
    juce::RangedAudioParameter* parameter = nullptr;
    ModDest dest = ModDest::None;
    std::unique_ptr<omni::State::SliderAttachment> attachment;
    juce::Label value;
    juce::String shownText, message;
    int messageTicks = 0;
    bool centred = false;

    juce::Rectangle<int> nameArea;
    juce::Rectangle<float> dial;
    float largest = 78.0f;

    std::unique_ptr<ScopedDragNotification> gesture;
    juce::Point<float> last;
    double position = 0.0;

    std::vector<int> routes;
    double low = 0.0, high = 0.0, live = 0.0;
    int lastMark = 0, activeBadge = -1, badgeRow = 0;
    float depth = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OmniKnob)
};
