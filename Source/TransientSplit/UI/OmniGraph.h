#pragma once

#include "OmniKnob.h"

/** A picture with handles in it. What a handle sets, it sets on the parameters, so knobs, picture and DAW always agree.

    Drag a handle (Shift: fine), turn the wheel over it for its second value, double-click to reset it, right-click for the menu
    of the knob it belongs to */
class OmniGraph : public juce::Component, public juce::SettableTooltipClient, private omni::Moving
{
public:
    struct Handle
    {
        enum Shape { dot, acrossLine, uprightLine };
        juce::String name, readout;
        juce::Colour colour;
        juce::Point<float> position;
        Shape shape = dot;
        std::vector<juce::RangedAudioParameter*> params;
        std::function<void(juce::Point<float>)> move;
        juce::RangedAudioParameter* wheel = nullptr;
        OmniKnob* knob = nullptr;
        juce::Point<float> live;   // where modulation has moved it
        bool hasLive = false;
    };

    explicit OmniGraph(omni::State& s) : state(s) {}
    ~OmniGraph() override { endDrag(); }

    void paint(juce::Graphics& g) override
    {
        const auto frame = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(juce::Colour(0xff0a0c11));
        g.fillRoundedRectangle(frame, 6.0f);
        plot = getPlotArea();
        {
            const juce::Graphics::ScopedSaveState saved(g);
            juce::Path clip;
            clip.addRoundedRectangle(frame, 6.0f);
            g.reduceClipRegion(clip);
            draw(g);
        }
        g.setColour(TransientLookAndFeel::borderCol);
        g.drawRoundedRectangle(frame, 6.0f, 1.0f);

        handles.clear();
        addHandles(handles);
        const int focus = dragging >= 0 ? dragging : hovered;
        for (int i = 0; i < static_cast<int>(handles.size()); ++i)
            drawHandle(g, handles[static_cast<size_t>(i)], i == focus);
        if (focus >= 0 && focus < static_cast<int>(handles.size()))
            drawReadout(g, handles[static_cast<size_t>(focus)]);
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const int now = find(e.position);
        if (now != hovered)
        {
            hovered = now;
            const auto* h = now >= 0 ? &handles[static_cast<size_t>(now)] : nullptr;
            setMouseCursor(h == nullptr ? juce::MouseCursor::NormalCursor : h->shape == Handle::acrossLine ? juce::MouseCursor::UpDownResizeCursor
                           : h->shape == Handle::uprightLine ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor);
            repaint();
        }
    }

    /** The read-out of a handle says enough */
    juce::String getTooltip() override { return hovered >= 0 || dragging >= 0 ? juce::String() : juce::SettableTooltipClient::getTooltip(); }

    void mouseExit(const juce::MouseEvent&) override { if (dragging < 0) { hovered = -1; repaint(); } }

    void mouseDown(const juce::MouseEvent& e) override
    {
        hovered = find(e.position);
        if (hovered < 0)
            return;
        const auto handle = handles[static_cast<size_t>(hovered)];
        if (e.mods.isPopupMenu())
        {
            if (handle.knob != nullptr)
                handle.knob->showMenu();
            return;
        }
        dragging = hovered;
        held = handle.params;
        for (auto* p : held)
            p->beginChangeGesture();
        last = e.position;
        spot = handle.position;
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragging < 0 || dragging >= static_cast<int>(handles.size()))
            return;
        spot += (e.position - last) * (e.mods.isShiftDown() ? 0.15f : 1.0f);
        last = e.position;
        if (const auto& move = handles[static_cast<size_t>(dragging)].move)
            move({ juce::jlimit(plot.getX(), plot.getRight(), spot.x), juce::jlimit(plot.getY(), plot.getBottom(), spot.y) });
        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override { endDrag(); repaint(); }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        const int hit = find(e.position);
        if (hit < 0 || e.mods.isPopupMenu())
            return;
        endDrag();
        for (auto* p : handles[static_cast<size_t>(hit)].params)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->getDefaultValue());
            p->endChangeGesture();
        }
        repaint();
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const int hit = dragging >= 0 ? dragging : find(e.position);
        auto* p = hit >= 0 ? handles[static_cast<size_t>(hit)].wheel : nullptr;
        if (p == nullptr)
        {
            juce::Component::mouseWheelMove(e, wheel);
            return;
        }
        const float turn = (std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? -wheel.deltaX : wheel.deltaY) * (wheel.isReversed ? -1.0f : 1.0f);
        p->beginChangeGesture();
        p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->getValue() + turn * (e.mods.isShiftDown() ? 0.08f : 0.35f)));
        p->endChangeGesture();
        repaint();
    }

protected:
    virtual void draw(juce::Graphics&) = 0;
    virtual void addHandles(std::vector<Handle>&) {}
    virtual juce::Rectangle<float> getPlotArea() const { return getLocalBounds().toFloat().reduced(10.0f); }
    virtual bool wantsRepaint() { return true; }

    float value(const juce::ParameterID& id) const { return omni::get(state, id.getParamID()); }
    juce::RangedAudioParameter* parameter(const juce::ParameterID& id) const { return omni::param(state, id.getParamID()); }

    static void label(juce::Graphics& g, const juce::String& t, float x, float y, juce::Justification j = juce::Justification::centredLeft,
                      juce::Colour c = TransientLookAndFeel::textMuted)
    {
        const float width = 120.0f;
        const auto left = j.testFlags(juce::Justification::right) ? x - width : j.testFlags(juce::Justification::horizontallyCentred) ? x - width * 0.5f : x;
        g.setColour(c);
        g.setFont(omni::plain(10.5f));
        g.drawText(t, juce::Rectangle<float>(left, y - 7.0f, width, 14.0f), j);
    }

    omni::State& state;
    juce::Rectangle<float> plot;

private:
    void tick() override { if (isShowing() && wantsRepaint()) repaint(); }

    void endDrag()
    {
        for (auto* p : held)
            p->endChangeGesture();
        held.clear();
        dragging = -1;
    }

    int find(juce::Point<float> p) const
    {
        int best = -1;
        float nearest = 15.0f;
        for (int i = 0; i < static_cast<int>(handles.size()); ++i)
        {
            const auto& h = handles[static_cast<size_t>(i)];
            const bool line = h.shape != Handle::dot;
            const float distance = h.shape == Handle::acrossLine ? std::abs(p.y - h.position.y) + 3.0f
                                 : h.shape == Handle::uprightLine ? std::abs(p.x - h.position.x) + 3.0f : p.getDistanceFrom(h.position);
            if (distance < (line ? 11.0f : nearest) && distance < nearest)
            {
                best = i;
                nearest = distance;
            }
        }
        return best;
    }

    void drawHandle(juce::Graphics& g, const Handle& h, bool lit) const
    {
        const auto line = [&](juce::Point<float> p, float width, juce::Colour c)
        {
            g.setColour(c);
            if (h.shape == Handle::acrossLine)
                g.drawLine(plot.getX(), p.y, plot.getRight(), p.y, width);
            else
                g.drawLine(p.x, plot.getY(), p.x, plot.getBottom(), width);
        };
        if (h.shape == Handle::dot)
        {
            if (h.hasLive && h.live.getDistanceFrom(h.position) > 1.5f)
            {
                g.setColour(h.colour.withAlpha(0.5f));
                g.drawLine({ h.position, h.live }, 1.0f);
                g.setColour(juce::Colours::white);
                g.fillEllipse(juce::Rectangle<float>(6.0f, 6.0f).withCentre(h.live));
            }
            g.setColour(h.colour.withAlpha(lit ? 0.4f : 0.2f));
            g.fillEllipse(juce::Rectangle<float>(1.0f, 1.0f).withCentre(h.position).expanded(lit ? 12.0f : 9.0f));
            g.setColour(TransientLookAndFeel::bgDark);
            g.fillEllipse(juce::Rectangle<float>(13.0f, 13.0f).withCentre(h.position));
            g.setColour(lit ? juce::Colours::white : h.colour);
            g.fillEllipse(juce::Rectangle<float>(10.0f, 10.0f).withCentre(h.position));
            return;
        }
        if (h.hasLive && h.live.getDistanceFrom(h.position) > 1.5f)
            line(h.live, 1.0f, juce::Colours::white.withAlpha(0.6f));
        line(h.position, lit ? 2.2f : 1.4f, h.colour.withAlpha(lit ? 1.0f : 0.85f));
        const auto grip = h.shape == Handle::acrossLine ? juce::Rectangle<float>(26.0f, 9.0f).withCentre({ plot.getRight() - 22.0f, h.position.y })
                                                        : juce::Rectangle<float>(9.0f, 26.0f).withCentre({ h.position.x, plot.getY() + 16.0f });
        g.setColour(lit ? juce::Colours::white : h.colour);
        g.fillRoundedRectangle(grip, 4.0f);
    }

    void drawReadout(juce::Graphics& g, const Handle& h) const
    {
        const auto t = h.name + "   " + h.readout;
        const auto font = omni::bold(11.5f);
        const float width = juce::GlyphArrangement::getStringWidth(font, t) + 18.0f;
        auto box = juce::Rectangle<float>(width, 21.0f);
        auto anchor = h.position;
        if (h.shape == Handle::acrossLine)
            anchor.x = plot.getCentreX();
        else if (h.shape == Handle::uprightLine)
            anchor.y = plot.getY() + 40.0f;
        box.setCentre({ anchor.x, anchor.y - 24.0f });
        if (box.getY() < 3.0f)
            box.setY(anchor.y + 14.0f);
        box.setX(juce::jlimit(4.0f, juce::jmax(4.0f, static_cast<float>(getWidth()) - width - 4.0f), box.getX()));
        g.setColour(juce::Colour(0xf0202736));
        g.fillRoundedRectangle(box, 5.0f);
        g.setColour(h.colour);
        g.drawRoundedRectangle(box, 5.0f, 1.0f);
        g.setColour(TransientLookAndFeel::textBright);
        g.setFont(font);
        g.drawText(t, box, juce::Justification::centred);
    }

    std::vector<Handle> handles;
    std::vector<juce::RangedAudioParameter*> held;
    int hovered = -1, dragging = -1;
    juce::Point<float> last, spot;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OmniGraph)
};
