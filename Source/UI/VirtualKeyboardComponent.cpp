#include "VirtualKeyboardComponent.h"

namespace MidiFlux
{

namespace
{
const juce::String typed("AWSEDFTGYHUJKOL"); // C to D, an octave higher
}

VirtualKeyboardComponent::VirtualKeyboardComponent(MidiChainProcessor& c) : chain(c)
{
    setName("Keyboard");
    setTitle("Keyboard");
    setTooltip("Click further down on a key to play it louder. The computer's keys A to L play as well");
    hold.setClickingTogglesState(true);
    hold.setTitle("Hold");
    hold.setTooltip("Keys keep sounding until you click them again, so that you can build a chord");
    hold.onClick = [this] { if (!hold.getToggleState()) releaseAll(); };
    release.setTitle("Release");
    release.setTooltip("Lets go of all held keys");
    release.onClick = [this] { releaseAll(); };
    down.onClick = [this] { releaseAll(); base = juce::jmax(24, base - 12); repaint(); };
    up.onClick = [this] { releaseAll(); base = juce::jmin(96 - 12, base + 12); repaint(); };
    for (auto* b : std::initializer_list<juce::Button*> { &hold, &release, &down, &up })
    {
        b->setWantsKeyboardFocus(false);
        addAndMakeVisible(b);
    }
}

VirtualKeyboardComponent::~VirtualKeyboardComponent() { releaseAll(); }

void VirtualKeyboardComponent::resized()
{
    auto area = getLocalBounds().withTrimmedLeft(12).withTrimmedRight(12).withTrimmedBottom(8);
    auto left = area.removeFromLeft(112);
    auto top = left.removeFromTop(left.getHeight() / 2 - 2);
    left.removeFromTop(4);
    hold.setBounds(top.removeFromLeft(52));
    top.removeFromLeft(4);
    release.setBounds(top);
    down.setBounds(left.removeFromLeft(24));
    up.setBounds(left.removeFromRight(24));
    octaveArea = left.toFloat();
    area.removeFromLeft(10);
    keys = area.toFloat();
    white = keys.getWidth() / 52.0f;
}

juce::Rectangle<float> VirtualKeyboardComponent::getKeyArea(int note) const
{
    static constexpr int whitesBefore[] { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 };
    const auto whiteIndex = [](int n) { return n / 12 * 7 + whitesBefore[n % 12]; };
    const float x = keys.getX() + (float) (whiteIndex(note) - whiteIndex(lowest)) * white;
    if (!isBlackKey(note))
        return { x, keys.getY(), white, keys.getHeight() };
    const float w = white * 0.62f;
    return { x - w * 0.5f, keys.getY(), w, keys.getHeight() * 0.62f };
}

int VirtualKeyboardComponent::findKey(juce::Point<float> p) const
{
    for (const bool black : { true, false })
        for (int n = lowest; n <= highest; ++n)
            if (isBlackKey(n) == black && getKeyArea(n).contains(p))
                return n;
    return -1;
}

void VirtualKeyboardComponent::paint(juce::Graphics& g)
{
    const auto scale = ActiveScale::of(chain);
    const juce::Colour whiteKey(0xffb4b9be), blackKey(0xff1d2023);
    g.setColour(Col::muted);
    g.setFont(Look::plain(11.5f));
    g.drawText(ScaleTheory::noteName(base) + " to " + ScaleTheory::noteName(base + 14), octaveArea, juce::Justification::centred, false);

    const auto tint = [&](int n, juce::Colour c)
    {
        const auto i = (size_t) n;
        const float in = sounding[0].count(n) || playing.count(n) ? 1.0f : glow[0][i], out = sounding[1].count(n) ? 1.0f : glow[1][i];
        // A note that comes in and goes out shows both
        return c.interpolatedWith(Col::input, in * 0.9f).interpolatedWith(Col::accent, out * (in > 0.5f ? 0.5f : 0.95f));
    };
    for (int n = lowest; n <= highest; ++n)
    {
        if (isBlackKey(n))
            continue;
        const auto a = getKeyArea(n);
        g.setColour(tint(n, whiteKey));
        g.fillRoundedRectangle(a.reduced(0.6f, 0.0f), 2.0f);
        if (n % 12 == 0)
        {
            g.setColour(Col::background.withAlpha(0.75f));
            g.setFont(Look::plain(10.0f));
            g.drawText("C" + juce::String(n / 12 - 1), a.withTop(a.getBottom() - 13.0f), juce::Justification::centred, false);
        }
        else if (scale.has(n) && scale.type != Scale_Chromatic)
        {
            g.setColour(Col::background.withAlpha(0.4f));
            g.fillEllipse(juce::Rectangle<float>(3.5f, 3.5f).withCentre({ a.getCentreX(), a.getBottom() - 6.0f }));
        }
        // Where the computer's keys are
        if (n >= base && n <= base + 14)
        {
            g.setColour(Col::input.withAlpha(0.8f));
            g.fillRect(a.getX(), a.getBottom() - 1.5f, a.getWidth(), 1.5f);
        }
    }
    for (int n = lowest; n <= highest; ++n)
        if (isBlackKey(n))
        {
            const auto a = getKeyArea(n);
            g.setColour(Col::background);
            g.fillRoundedRectangle(a.expanded(0.8f, 0.0f), 1.5f);
            g.setColour(tint(n, blackKey));
            g.fillRoundedRectangle(a.withTrimmedBottom(1.0f), 1.5f);
            if (scale.has(n) && scale.type != Scale_Chromatic)
            {
                g.setColour(whiteKey.withAlpha(0.5f));
                g.fillEllipse(juce::Rectangle<float>(3.5f, 3.5f).withCentre({ a.getCentreX(), a.getBottom() - 6.0f }));
            }
        }
}

void VirtualKeyboardComponent::add(const std::vector<MidiActivityEvent>& events)
{
    for (const auto& e : events)
    {
        const int side = e.isOutput ? 1 : 0;
        if (e.isNoteOn)
        {
            sounding[side].insert(e.noteNumber);
            glow[side][(size_t) (e.noteNumber & 0x7f)] = 1.0f;
        }
        else
            sounding[side].erase(e.noteNumber);
    }
    if (!events.empty())
        repaint();
}

void VirtualKeyboardComponent::tick()
{
    bool lit = false;
    for (auto& side : glow)
        for (auto& v : side)
        {
            v = v < 0.05f ? 0.0f : v * 0.8f;
            lit = lit || v > 0.0f;
        }
    const auto scale = ActiveScale::of(chain);
    if (const int now = scale.root * 100 + scale.type; lit || wasLit || now != shownScale)
    {
        shownScale = now;
        repaint();
    }
    wasLit = lit;
}

void VirtualKeyboardComponent::play(int note, int velocity)
{
    if (juce::isPositiveAndBelow(note, 128) && playing.insert(note).second)
    {
        if (onNoteOn) onNoteOn(note, velocity);
        repaint();
    }
}

void VirtualKeyboardComponent::stop(int note)
{
    if (playing.erase(note) > 0)
    {
        if (onNoteOff) onNoteOff(note);
        repaint();
    }
}

void VirtualKeyboardComponent::releaseAll()
{
    const auto all = playing;
    for (const int n : all)
        stop(n);
    underMouse = -1;
}

void VirtualKeyboardComponent::clear()
{
    releaseAll();
    sounding[0].clear();
    sounding[1].clear();
    repaint();
}

void VirtualKeyboardComponent::press(juce::Point<float> p)
{
    const int note = findKey(p);
    if (note == underMouse)
        return;
    if (!hold.getToggleState() && underMouse >= 0)
        stop(underMouse);
    underMouse = note;
    if (note < 0)
        return;
    const auto a = getKeyArea(note);
    const int velocity = juce::jlimit(1, 127, juce::roundToInt(juce::jmap((p.y - a.getY()) / a.getHeight(), 0.15f, 0.9f, 45.0f, 122.0f)));
    if (hold.getToggleState() && playing.count(note))
        stop(note);
    else
        play(note, velocity);
}

void VirtualKeyboardComponent::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    underMouse = -1;
    press(e.position);
}
void VirtualKeyboardComponent::mouseDrag(const juce::MouseEvent& e) { if (!e.mods.isPopupMenu()) press(e.position); }
void VirtualKeyboardComponent::mouseUp(const juce::MouseEvent&)
{
    if (!hold.getToggleState() && underMouse >= 0)
        stop(underMouse);
    underMouse = -1;
}

bool VirtualKeyboardComponent::typeKey(const juce::KeyPress& key)
{
    if (key.getModifiers().isAnyModifierKeyDown() && !key.getModifiers().isShiftDown())
        return false;
    const int i = typed.indexOfChar(juce::CharacterFunctions::toUpperCase((juce::juce_wchar) key.getKeyCode()));
    if (i < 0)
        return false;
    if (hold.getToggleState() && playing.count(base + i))
        return true; // the key repeats while it is held down
    play(base + i, 100);
    return true;
}

bool VirtualKeyboardComponent::releaseKeys()
{
    if (hold.getToggleState())
        return false;
    bool any = false;
    for (int i = 0; i < typed.length(); ++i)
        if (playing.count(base + i) && base + i != underMouse && !juce::KeyPress::isKeyCurrentlyDown((int) typed[i]) && !juce::KeyPress::isKeyCurrentlyDown((int) juce::CharacterFunctions::toLowerCase(typed[i])))
        {
            stop(base + i);
            any = true;
        }
    return any;
}

} // namespace MidiFlux
