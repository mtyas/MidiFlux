#include "MidiMonitorComponent.h"

namespace MidiFlux
{

MidiMonitorComponent::MidiMonitorComponent(MidiChainProcessor& chain)
    : chainProcessor(chain)
{
    inputGlow.fill(0.0f);
    outputGlow.fill(0.0f);
    setTooltip("Notes coming in (blue) and going out (pink). Click for a piano roll");
    startTimerHz(30);
}

MidiMonitorComponent::~MidiMonitorComponent()
{
    stopTimer();
}

void MidiMonitorComponent::timerCallback()
{
    std::vector<MidiActivityEvent> events;
    int count = chainProcessor.getPendingActivityEvents(events);

    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    for (const auto& ev : events)
    {
        addToRoll(ev, now);
        int n = juce::jlimit(0, 127, ev.noteNumber);
        if (ev.isOutput)
        {
            if (ev.isNoteOn) { outputGlow[n] = 1.0f; }
        }
        else
        {
            if (ev.isNoteOn) { inputGlow[n] = 1.0f; }
        }
    }

    // Decay glow
    bool needsRepaint = (count > 0);
    for (int i = 0; i < 128; ++i)
    {
        if (inputGlow[i] > 0.05f) { inputGlow[i] *= 0.85f; needsRepaint = true; }
        else inputGlow[i] = 0.0f;

        if (outputGlow[i] > 0.05f) { outputGlow[i] *= 0.85f; needsRepaint = true; }
        else outputGlow[i] = 0.0f;
    }

    const auto old = std::remove_if(roll.begin(), roll.end(), [now](const RollNote& n) { return n.end >= 0.0 && n.end < now - rollSeconds; });
    needsRepaint |= rollShown && !roll.empty();
    roll.erase(old, roll.end());

    if (needsRepaint)
        repaint();
}

void MidiMonitorComponent::addToRoll(const MidiActivityEvent& ev, double now)
{
    // End the note that is sounding, also when it is struck again
    for (auto& n : roll)
        if (n.end < 0.0 && n.number == ev.noteNumber && n.isOutput == ev.isOutput)
            n.end = now;
    if (ev.isNoteOn && roll.size() < 2000)
        roll.push_back({ ev.noteNumber, ev.isOutput, now, -1.0 });
}

void MidiMonitorComponent::mouseUp(const juce::MouseEvent& e)
{
    if (!e.mouseWasDraggedSinceMouseDown())
        setRollShown(!rollShown);
}

void MidiMonitorComponent::setRollShown(bool shouldBeShown)
{
    rollShown = shouldBeShown;
    if (onToggleRoll)
        onToggleRoll();
    repaint();
}

void MidiMonitorComponent::paintRoll(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().withTrimmedLeft(36.0f).reduced(4.0f);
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
    const float rowHeight = area.getHeight() / static_cast<float>(high - low);

    for (int octave = low; octave < high; octave += 12)
    {
        const float y = area.getBottom() - static_cast<float>(octave - low) * rowHeight;
        g.setColour(juce::Colour(0xff30363d));
        g.drawHorizontalLine(juce::roundToInt(y) - 1, area.getX(), area.getRight());
        g.setColour(juce::Colour(0xff8b949e));
        g.setFont(juce::FontOptions(9.0f));
        g.drawText("C" + juce::String(octave / 12 - 1), juce::Rectangle<float>(6.0f, y - 11.0f, 26.0f, 10.0f), juce::Justification::centredRight);
    }

    g.saveState();
    g.reduceClipRegion(area.toNearestInt());
    for (const bool output : { false, true })
        for (const auto& n : roll)
        {
            if (n.isOutput != output)
                continue;
            const auto xAt = [&](double t) { return area.getRight() - static_cast<float>((now - t) / rollSeconds) * area.getWidth(); };
            const float x = xAt(n.start), right = n.end < 0.0 ? area.getRight() : xAt(n.end);
            auto bar = juce::Rectangle<float>(x, area.getBottom() - static_cast<float>(n.number - low + 1) * rowHeight, juce::jmax(2.0f, right - x), juce::jmax(2.0f, rowHeight));
            g.setColour(output ? juce::Colour(0xffec4899) : juce::Colour(0xff00e5ff).withAlpha(0.8f));
            if (output) bar = bar.reduced(0.0f, bar.getHeight() * 0.15f);
            g.fillRect(bar);
        }
    g.restoreState();
}

void MidiMonitorComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark bar background
    g.setColour(juce::Colour(0xff161b22));
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(juce::Colour(0xff30363d));
    g.drawRoundedRectangle(bounds, 4.0f, 1.0f);

    if (rollShown)
    {
        paintRoll(g);
        return;
    }

    // Labels
    g.setFont(juce::FontOptions("Segoe UI", 10.5f, juce::Font::bold));
    g.setColour(juce::Colour(0xff00e5ff));
    g.drawText("IN", 8, 2, 24, (int)bounds.getHeight() / 2, juce::Justification::centredLeft);

    g.setColour(juce::Colour(0xffa855f7));
    g.drawText("OUT", 8, (int)bounds.getHeight() / 2, 24, (int)bounds.getHeight() / 2, juce::Justification::centredLeft);

    float startX = 36.0f;
    float availW = bounds.getWidth() - startX - 10.0f;
    float slotW = availW / 128.0f;
    float halfH = bounds.getHeight() * 0.5f;

    // Draw input activity line
    for (int n = 0; n < 128; ++n)
    {
        float x = startX + n * slotW;
        if (inputGlow[n] > 0.01f)
        {
            g.setColour(juce::Colour(0xff00e5ff).withAlpha(inputGlow[n]));
            g.fillRect(x, 3.0f, std::max(1.5f, slotW), halfH - 4.0f);
        }

        if (outputGlow[n] > 0.01f)
        {
            g.setColour(juce::Colour(0xffec4899).withAlpha(outputGlow[n]));
            g.fillRect(x, halfH + 1.0f, std::max(1.5f, slotW), halfH - 4.0f);
        }
    }
}

void MidiMonitorComponent::resized()
{
}

} // namespace MidiFlux
