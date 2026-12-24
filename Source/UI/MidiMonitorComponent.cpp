#include "MidiMonitorComponent.h"

namespace MidiFlux
{

MidiMonitorComponent::MidiMonitorComponent()
{
    setName("Notes");
    setTitle("Notes");
    setTooltip("The notes that come in and go out. Click to open or close a piano roll of the last seconds");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void MidiMonitorComponent::add(const std::vector<MidiActivityEvent>& events)
{
    if (events.empty())
        return;
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    for (const auto& e : events)
    {
        // Ends the note that sounds, also when it is struck again
        for (auto& n : roll)
            if (n.end < 0.0 && n.number == e.noteNumber && n.out == e.isOutput)
                n.end = now;
        if (e.isNoteOn && roll.size() < 2000)
            roll.push_back({ e.noteNumber, e.isOutput, now, -1.0 });
        auto& h = held[e.isOutput ? 1 : 0];
        if (e.isNoteOn) h.insert(e.noteNumber);
        else            h.erase(e.noteNumber);
    }
    for (int side = 0; side < 2; ++side)
        if (!held[side].empty())
        {
            juce::StringArray list;
            for (const int n : held[side])
                list.add(ScaleTheory::noteName(n));
            names[side] = list.size() > 12 ? list.joinIntoString("  ", 0, 12) + "  +" + juce::String(list.size() - 12) : list.joinIntoString("  ");
            namesAge[side] = 0;
        }
    repaint();
}

void MidiMonitorComponent::clear()
{
    held[0].clear();
    held[1].clear();
    for (auto& n : roll)
        if (n.end < 0.0)
            n.end = juce::Time::getMillisecondCounterHiRes() * 0.001;
    repaint();
}

void MidiMonitorComponent::tick()
{
    // Names stay for a moment after the keys are let go
    for (int side = 0; side < 2; ++side)
        if (held[side].empty() && names[side].isNotEmpty() && ++namesAge[side] > Ticker::rate)
        {
            names[side] = {};
            repaint();
        }
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const bool any = !roll.empty();
    roll.erase(std::remove_if(roll.begin(), roll.end(), [now](const RollNote& n) { return n.end >= 0.0 && n.end < now - rollSeconds; }), roll.end());
    if (rollShown && any)
        repaint();
}

void MidiMonitorComponent::mouseUp(const juce::MouseEvent& e)
{
    if (!e.mouseWasDraggedSinceMouseDown() && onToggleRoll)
    {
        rollShown = !rollShown;
        onToggleRoll();
    }
}

void MidiMonitorComponent::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    auto strip = area.removeFromBottom((float) stripHeight).reduced(0.0f, 2.0f);
    if (rollShown)
        paintRoll(g, area.withTrimmedBottom(2.0f));

    g.setColour(Col::well);
    g.fillRoundedRectangle(strip, 4.0f);
    g.setColour(Col::edge);
    g.drawRoundedRectangle(strip.reduced(0.5f), 4.0f, 1.0f);
    juce::Path arrow;
    const auto c = juce::Point<float>(strip.getX() + 13.0f, strip.getCentreY());
    const float up = rollShown ? 1.0f : -1.0f;
    arrow.startNewSubPath(c.x - 4.0f, c.y - 2.0f * up);
    arrow.lineTo(c.x, c.y + 2.0f * up);
    arrow.lineTo(c.x + 4.0f, c.y - 2.0f * up);
    g.setColour(isMouseOver() ? Col::text : Col::muted);
    g.strokePath(arrow, juce::PathStrokeType(1.5f));
    strip.removeFromLeft(26.0f);
    for (int side = 0; side < 2; ++side)
    {
        auto half = side == 0 ? strip.removeFromLeft(strip.getWidth() * 0.4f) : strip;
        g.setColour(side == 0 ? Col::input : Col::accent);
        g.setFont(Look::bold(11.0f));
        g.drawText(side == 0 ? "In" : "Out", half.removeFromLeft(side == 0 ? 20.0f : 28.0f), juce::Justification::centredLeft, false);
        g.setColour(held[side].empty() ? Col::muted : Col::text);
        g.setFont(Look::plain(12.0f));
        g.drawFittedText(names[side], half.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }
}

void MidiMonitorComponent::paintRoll(juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour(Col::well);
    g.fillRoundedRectangle(area, 4.0f);
    g.setColour(Col::edge);
    g.drawRoundedRectangle(area.reduced(0.5f), 4.0f, 1.0f);
    area = area.reduced(4.0f).withTrimmedLeft(26.0f);
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;

    int low = 127, high = 0;
    for (const auto& n : roll)
    {
        low = juce::jmin(low, n.number);
        high = juce::jmax(high, n.number);
    }
    if (low > high)
        low = high = 60;
    // Whole octaves, at least two, so the view does not jump about
    low = juce::jmax(0, low / 12 * 12 - (high - low < 12 ? 12 : 0));
    high = juce::jmax(low + 24, (high / 12 + 1) * 12);
    const float row = area.getHeight() / (float) (high - low);
    for (int octave = low; octave < high; octave += 12)
    {
        const float y = area.getBottom() - (float) (octave - low) * row;
        g.setColour(Col::edge);
        g.fillRect(area.getX(), y - 1.0f, area.getWidth(), 1.0f);
        g.setColour(Col::muted);
        g.setFont(Look::plain(10.0f));
        g.drawText("C" + juce::String(octave / 12 - 1), juce::Rectangle<float>(area.getX() - 28.0f, y - 12.0f, 24.0f, 11.0f), juce::Justification::centredRight, false);
    }
    const auto xOf = [&](double time) { return area.getRight() - (float) ((now - time) / rollSeconds) * area.getWidth(); };
    for (const bool out : { false, true })
        for (const auto& n : roll)
        {
            if (n.out != out)
                continue;
            const float from = juce::jmax(area.getX(), xOf(n.start)), to = n.end < 0.0 ? area.getRight() : xOf(n.end);
            if (to < area.getX())
                continue;
            const float h = juce::jlimit(2.5f, 7.0f, row);
            const auto bar = juce::Rectangle<float>(from, area.getBottom() - ((float) (n.number - low) + 0.5f) * row - h * 0.5f, juce::jmax(2.0f, to - from), h);
            g.setColour((out ? Col::accent : Col::input).withAlpha(out ? 0.9f : 0.6f));
            // What comes in is drawn a little larger, so that it can be seen behind what goes out
            g.fillRoundedRectangle(out ? bar : bar.expanded(0.0f, 1.5f), 1.5f);
        }
}

} // namespace MidiFlux
