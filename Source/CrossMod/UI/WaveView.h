#pragma once

#include "CrossModKnob.h"

/** The wave of an oscillator (0, 1, or 2 for the sub). Click it to draw one of your own */
class WaveView : public juce::Component, public juce::SettableTooltipClient, private cm::Moving
{
public:
    WaveView(CrossModProcessor& p, int oscillatorToShow) : processor(p), oscillator(oscillatorToShow)
    {
        setTitle(isSub() ? "Sub oscillator wave" : "Wave of oscillator " + juce::String(oscillator + 1));
        if (isSub())
            return;
        setTooltip("Click to draw this oscillator's wave, or to load a wavetable");
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    std::function<void()> onClick;

    void paint(juce::Graphics& g) override
    {
        cm::Look::drawWell(g, getLocalBounds().toFloat());
        const auto area = getLocalBounds().toFloat().reduced(7.0f, 7.0f);
        g.setColour(cm::Col::edge);
        g.fillRect(area.getX(), area.getCentreY(), area.getWidth(), 1.0f);
        juce::Path line;
        constexpr float cycles = 1.5f;
        const float phase = drawn || shape != 2 ? 0.0f : 0.5f; // the saw starts in its middle, like the others
        for (float x = 0.0f; x <= area.getWidth(); x += 0.5f)
        {
            float p = x / area.getWidth() * cycles + phase;
            p -= std::floor(p);
            const juce::Point<float> point(area.getX() + x, area.getCentreY() - valueAt(p) * area.getHeight() * 0.5f);
            if (x == 0.0f) line.startNewSubPath(point); else line.lineTo(point);
        }
        g.setColour(cm::Col::amber.withMultipliedAlpha(silent ? 0.35f : 1.0f));
        g.strokePath(line, juce::PathStrokeType(1.6f));
        if (!isSub() && isMouseOver())
        {
            g.setColour(cm::Col::well.withAlpha(0.75f));
            g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 4.0f);
            g.setColour(cm::Col::text);
            g.setFont(cm::Look::bold(11.0f));
            g.drawText("DRAW A WAVE", getLocalBounds(), juce::Justification::centred);
        }
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (onClick != nullptr && getLocalBounds().contains(e.getPosition()))
            onClick();
    }

private:
    bool isSub() const { return oscillator == 2; }

    float valueAt(float p) const
    {
        if (drawn && !frames.frames.empty())
        {
            const float at = position * (float) (frames.frames.size() - 1);
            const auto a = (size_t) at, b = std::min(a + 1, frames.frames.size() - 1);
            const auto i = (size_t) (p * (float) WaveFrames::size) % (size_t) WaveFrames::size;
            const float t = at - (float) a;
            return frames.frames[a][i] * (1.0f - t) + frames.frames[b][i] * t;
        }
        switch (shape)
        {
            case 1:  return p < 0.25f ? 4.0f * p : p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f;
            case 2:  return 2.0f * p - 1.0f;
            case 3:  return p < 0.5f ? 1.0f : -1.0f;
            default: return std::sin(p * juce::MathConstants<float>::twoPi);
        }
    }

    void tick() override
    {
        if (!isShowing())
            return;
        auto& s = processor.getAPVTS();
        const int nowShape = (int) cm::get(s, isSub() ? CrossModIDs::subOscWaveform : oscillator == 0 ? CrossModIDs::osc1Waveform : CrossModIDs::osc2Waveform);
        const auto level = isSub() ? CrossModIDs::subOscLevel : oscillator == 0 ? CrossModIDs::osc1Level : CrossModIDs::osc2Level;
        const bool nowSilent = isSub() && cm::get(s, level) < 0.001f && cm::Routes::to(s, ModDestination::SubOscLevel).empty();
        const bool nowDrawn = !isSub() && cm::isOn(s, oscillator == 0 ? CrossModIDs::osc1Drawn : CrossModIDs::osc2Drawn);
        float nowPosition = 0.0f;
        bool changed = nowShape != shape || nowSilent != silent || nowDrawn != drawn;
        if (nowDrawn)
        {
            nowPosition = juce::jlimit(0.0f, 1.0f, cm::get(s, oscillator == 0 ? CrossModIDs::osc1WavePos : CrossModIDs::osc2WavePos)
                                                       + processor.getEngine().getShownOffset(oscillator == 0 ? ModDestination::Osc1Wave : ModDestination::Osc2Wave));
            if (const auto now = processor.getDrawnWaveText(oscillator); now != text || frames.frames.empty())
            {
                text = now;
                frames = processor.getDrawnWave(oscillator);
                changed = true;
            }
            changed = changed || std::abs(nowPosition - position) > 0.002f;
        }
        if (!changed)
            return;
        shape = nowShape;
        silent = nowSilent;
        drawn = nowDrawn;
        position = nowPosition;
        repaint();
    }

    CrossModProcessor& processor;
    const int oscillator;
    int shape = 0;
    bool drawn = false, silent = false;
    float position = 0.0f;
    juce::String text;
    WaveFrames frames;
};
