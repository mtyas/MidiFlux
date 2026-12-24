#include "CrossModVisualizer.h"
#include <cmath>

using namespace cm;

CrossModVisualizer::CrossModVisualizer(CrossModProcessor& p, CrossModKnob& depth1to2, CrossModKnob& depth2to1)
    : processor(p), knob12(depth1to2), knob21(depth2to1)
{
    setTitle("Scope");
    setMode(model);
}

juce::Rectangle<int> CrossModVisualizer::getTab(int i) const
{
    const int w = getWidth() / 3;
    return { i * w, getHeight() - tabHeight, i == 2 ? getWidth() - 2 * w : w, tabHeight };
}

void CrossModVisualizer::setMode(Mode m)
{
    mode = m;
    setTooltip(mode == model ? "How the two oscillators bend each other. Drag sideways for 1 > 2, up or down for 2 > 1 (Shift: fine)"
                             : juce::String(mode == dry ? "The sound before the effects" : "The sound after the effects") + ": left across, right upwards");
    repaint();
}

void CrossModVisualizer::tick()
{
    if (!isShowing())
        return;
    auto& state = processor.getAPVTS();
    auto& engine = processor.getEngine();
    const bool sounding = engine.getActiveVoiceMask() != 0;
    if (mode == model)
    {
        const auto live = [&](const juce::ParameterID& id, ModDestination d) { return juce::jlimit(0.0f, 1.0f, get(state, id) + engine.getShownOffset(d)); };
        const float a = live(CrossModIDs::crossMod1to2, ModDestination::CrossMod1to2), b = live(CrossModIDs::crossMod2to1, ModDestination::CrossMod2to1);
        const float c = get(state, CrossModIDs::voiceMode) >= (float) VoiceMode::CyclicRing ? live(CrossModIDs::voiceCrossMod, ModDestination::VoiceCrossModDepth) : 0.0f;
        const float semitones = get(state, CrossModIDs::osc2Coarse) - get(state, CrossModIDs::osc1Coarse) + 0.01f * (get(state, CrossModIDs::osc2Fine) - get(state, CrossModIDs::osc1Fine));
        const float r = std::exp2(semitones / 12.0f);
        if (sounding)
            phase = std::fmod(phase + 0.04f, juce::MathConstants<float>::twoPi);
        if (sounding || a != depth12 || b != depth21 || c != between || r != ratio)
            repaint();
        depth12 = a;
        depth21 = b;
        between = c;
        ratio = r;
    }
    else
    {
        if (mode == dry) engine.copyPreFxScope(left.data(), right.data(), points);
        else             engine.copyPostFxScope(left.data(), right.data(), points);
        float loudest = 0.0f;
        for (size_t i = 0; i < left.size(); ++i)
            loudest = std::max({ loudest, std::abs(left[i]), std::abs(right[i]) });
        const bool now = loudest > 1.0e-4f;
        if (now || wasSounding)
            repaint();
        wasSounding = now;
    }
}

void CrossModVisualizer::mouseDown(const juce::MouseEvent& e)
{
    for (int i = 0; i < 3; ++i)
        if (getTab(i).contains(e.getPosition()))
        {
            setMode((Mode) i);
            return;
        }
    if (mode != model)
        return;
    dragging = true;
    last = e.position;
    knob12.beginTurn();
    knob21.beginTurn();
}

void CrossModVisualizer::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging)
        return;
    const auto moved = (e.position - last) * (e.mods.isShiftDown() ? 0.12f : 1.0f);
    last = e.position;
    knob12.turn(moved.x / 180.0);
    knob21.turn(-moved.y / 180.0);
}

void CrossModVisualizer::mouseUp(const juce::MouseEvent&)
{
    dragging = false;
    knob12.endTurn();
    knob21.endTurn();
}

void CrossModVisualizer::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (mode == model && e.y < getHeight() - tabHeight)
    {
        knob12.reset();
        knob21.reset();
    }
}

void CrossModVisualizer::paint(juce::Graphics& g)
{
    Look::drawWell(g, getLocalBounds().toFloat());
    const auto area = getLocalBounds().withTrimmedBottom(tabHeight).toFloat().reduced(6.0f);
    const auto centre = area.getCentre();
    const float across = area.getWidth() * 0.48f, up = area.getHeight() * 0.48f;
    g.setColour(Col::edge);
    g.drawEllipse(juce::Rectangle<float>(across * 2.0f, up * 2.0f).withCentre(centre), 1.0f);
    g.fillRect(area.getX(), centre.y, area.getWidth(), 1.0f);
    g.fillRect(centre.x, area.getY(), 1.0f, area.getHeight());

    juce::Path p;
    for (int i = 0; i < points; ++i)
    {
        float x, y;
        if (mode == model)
        {
            const float t = (float) i / (float) (points - 1) * juce::MathConstants<float>::twoPi;
            const float two = t * juce::jlimit(0.125f, 8.0f, ratio) + phase * 1.5f;
            x = std::sin(t + phase + depth21 * 4.0f * std::sin(two) + between * 2.0f * std::sin(t * 3.0f));
            y = std::sin(two + depth12 * 4.0f * x);
        }
        else
        {
            x = std::tanh(left[(size_t) i] * 2.8f);
            y = std::tanh(right[(size_t) i] * 2.8f);
        }
        const juce::Point<float> point(centre.x + x * across * 0.96f, centre.y - y * up * 0.96f);
        if (i == 0) p.startNewSubPath(point); else p.lineTo(point);
    }
    const auto colour = mode == model ? Col::amber : Col::blue;
    g.setColour(colour.withAlpha(0.18f));
    g.strokePath(p, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved));
    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType(1.3f, juce::PathStrokeType::curved));

    const char* const names[] = { "MODEL", "DRY", "WET" };
    g.setFont(Look::bold(10.0f));
    for (int i = 0; i < 3; ++i)
    {
        const auto tab = getTab(i);
        g.setColour(i == mode ? Col::text : Col::muted.withAlpha(0.7f));
        g.drawText(names[i], tab, juce::Justification::centred);
        if (i == mode)
        {
            g.setColour(Col::amber);
            g.fillRect(tab.getCentreX() - 12, tab.getBottom() - 3, 24, 1);
        }
    }
}
