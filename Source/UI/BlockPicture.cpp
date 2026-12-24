#include "BlockPicture.h"
#include "../Blocks/EuclideanBlock.h"
#include "../Common/ChordDetector.h"
#include <cmath>
#include <map>

namespace MidiFlux
{

using juce::Colour;
using juce::Graphics;
using juce::Justification;
using juce::Point;

namespace
{
const auto teal = Col::accent;
const auto sand = Col::input;
constexpr float gap = 8.0f;

/** Bell-shaped numbers that are the same every time */
float bell(int i)
{
    const auto uniform = [](juce::uint32 n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return ((float) (n & 0xffffu) + 0.5f) / 65536.0f; };
    const float a = uniform((juce::uint32) i * 2u + 1u), b = uniform((juce::uint32) i * 2u + 2u);
    return std::sqrt(-2.0f * std::log(a)) * std::cos(juce::MathConstants<float>::twoPi * b);
}
}

BlockPicture::BlockPicture(BlockEdit& e) : edit(e), draw(findDraw(e.block->getTypeId()))
{
    setName("Picture");
    setTitle(e.block->getDisplayName() + " picture");
    seenIn = e.block->notesIn.getCount();
    seenOut = e.block->notesOut.getCount();
    events.reserve(64);
    setWantsKeyboardFocus(false);
}

BlockPicture::Draw BlockPicture::findDraw(const juce::String& type)
{
    static const std::map<juce::String, Draw> all = {
        { "probability", &BlockPicture::drawProbability },       { "mutator", &BlockPicture::drawMutator },
        { "arpeggiator", &BlockPicture::drawArpeggiator },       { "ratchet", &BlockPicture::drawRatchet },
        { "euclidean", &BlockPicture::drawEuclidean },           { "chords", &BlockPicture::drawChords },
        { "scale_quantize", &BlockPicture::drawScaleQuantize },  { "harmonizer", &BlockPicture::drawHarmonizer },
        { "transpose", &BlockPicture::drawTranspose },           { "chord_follow", &BlockPicture::drawChordFollow },
        { "voice_leading", &BlockPicture::drawVoiceLeading },    { "time_quantize", &BlockPicture::drawTimeQuantize },
        { "humanizer", &BlockPicture::drawHumanizer },           { "delay", &BlockPicture::drawDelay },
        { "filter", &BlockPicture::drawFilter },                 { "mapper", &BlockPicture::drawMapper },
        { "transform", &BlockPicture::drawTransform },           { "lfo", &BlockPicture::drawLfo },
        { "channel_spread", &BlockPicture::drawChannelSpread } };
    const auto found = all.find(type);
    return found != all.end() ? found->second : nullptr;
}

// Following the notes --------------------------------------------------------------------------------

size_t BlockPicture::signature() const
{
    size_t h = 17;
    const auto add = [&h](size_t v) { h = h * 1000003u ^ v; };
    const auto& b = *edit.block;
    for (int i = 0; i < b.getNumParameters(); ++i)
        add((size_t) juce::roundToInt(b.getParameterValue(i) * 1000.0f) + 77u);
    const auto scale = ActiveScale::of(edit.chain);
    add((size_t) (scale.root * 100 + scale.type));
    add((size_t) (b.isBypassed() ? 2 : 1) + (edit.chain.isDawPlaying() ? 4u : 0u));
    if (b.getTypeId() == "chord_follow")
        add((size_t) b.getStatusDescription().hashCode());
    return h;
}

void BlockPicture::refresh()
{
    const float step = 1.0f / (2.2f * (float) Ticker::rate); // a note is seen for a bit over two seconds
    for (auto& e : events)
        e.age += step;
    events.erase(std::remove_if(events.begin(), events.end(), [](const Event& e) { return e.age >= 1.0f; }), events.end());
    for (auto* glow : { &inGlow, &outGlow })
        for (auto& v : *glow)
            v = v < 0.04f ? 0.0f : v * 0.88f;

    const auto take = [this](bool out)
    {
        auto& trail = out ? edit.block->notesOut : edit.block->notesIn;
        trail.read(out ? seenOut : seenIn, [&](const NoteTrail::Note& n)
        {
            if (events.size() < 64)
                events.push_back({ n.number, n.velocity, n.channel, out, 0.0f });
            (out ? outGlow : inGlow)[(size_t) (n.number & 0x7f)] = 1.0f;
            if (out) lastOutVelocity = n.velocity;
            else { lastIn = n.number; lastInVelocity = n.velocity; }
        });
    };
    take(false);
    take(true);

    bool lively = !events.empty();
    if (draw == &BlockPicture::drawLfo && !edit.block->isBypassed())
    {
        // Moves whenever the audio is running
        const float now = edit.block->getVisualizerValue();
        lively = lively || std::abs(now - history.back()) > 1.0e-5f;
        std::rotate(history.begin(), history.begin() + 1, history.end());
        history.back() = now;
    }
    const auto s = signature();
    if (lively || wasLively || s != lastSignature)
        repaint();
    wasLively = lively;
    lastSignature = s;
}

// Drawing --------------------------------------------------------------------------------------------

void BlockPicture::line(Graphics& g, Point<float> a, Point<float> b, Colour c, float width)
{
    g.setColour(c);
    g.drawLine({ a, b }, width);
}

void BlockPicture::block(Graphics& g, Area a, Colour c)
{
    g.setColour(c);
    g.fillRoundedRectangle(a, juce::jmin(2.0f, a.getHeight() * 0.5f, a.getWidth() * 0.5f));
}

void BlockPicture::text(Graphics& g, const juce::String& t, Area a, Colour c, Justification j, float size)
{
    g.setColour(c);
    g.setFont(Look::plain(size));
    g.drawText(t, a, j, false);
}

void BlockPicture::grip(Point<float> at, Axis x, Axis y)
{
    // Always inside the picture, where it can be reached
    const auto inside = getLocalBounds().toFloat().reduced(6.0f);
    grips.push_back({ { juce::jlimit(inside.getX(), inside.getRight(), at.x), juce::jlimit(inside.getY(), inside.getBottom(), at.y) }, x, y });
}

void BlockPicture::meter(Graphics& g, Area& area, int param, const juce::String& name)
{
    const auto& d = edit.def(param);
    auto column = area.removeFromRight(32.0f);
    const float used = isControlInUse(*edit.block, param) ? 1.0f : 0.4f;
    text(g, name, column.removeFromBottom(13.0f), Col::muted.withMultipliedAlpha(used), Justification::centred, 10.0f);
    const auto well = column.reduced(11.0f, 0.0f).withTrimmedTop(4.0f);
    block(g, well, Col::control);
    const auto yOf = [&](float v) { return juce::jmap(v, d.minValue, d.maxValue, well.getBottom(), well.getY()); };
    const float v = yOf(get(param)), zero = yOf(d.minValue < 0.0f && d.maxValue > 0.0f ? 0.0f : d.minValue);
    block(g, Area::leftTopRightBottom(well.getX(), std::min(v, zero), well.getRight(), std::max(v, zero)), teal.withMultipliedAlpha(0.75f * used));
    if (d.minValue < 0.0f && d.maxValue > 0.0f)
        line(g, { well.getX() - 3.0f, zero }, { well.getRight() + 3.0f, zero }, Col::muted.withAlpha(0.5f));
    grips.push_back({ { well.getCentreX(), juce::jlimit(well.getY() + 2.0f, well.getBottom() - 2.0f, v) }, {}, { param, well.getBottom(), well.getY() }, well.expanded(10.0f, 6.0f) });
}

BlockPicture::Keys BlockPicture::drawKeys(Graphics& g, Area area, int low, int high, const std::function<Mark(int)>& mark)
{
    low = juce::jmax(0, low);
    high = juce::jmin(127, high);
    const Keys keys { area, low, high };
    const float w = keys.width(), blackHeight = area.getHeight() * 0.62f;
    const Colour white(0xff858b92), black(0xff24272b);
    g.setColour(white);
    g.fillRoundedRectangle(area, 2.0f);

    const auto tint = [&](int n, Colour base)
    {
        const auto m = mark(n);
        auto c = m == Mark::In ? sand : m == Mark::Out ? teal : m == Mark::Scale ? base.interpolatedWith(teal, 0.42f) : base;
        c = c.interpolatedWith(sand, inGlow[(size_t) n]);
        return c.interpolatedWith(teal.brighter(0.3f), outGlow[(size_t) n]);
    };
    for (int n = low; n <= high; ++n)
    {
        if (isBlackKey(n))
            continue;
        // A white key reaches under half of the black ones beside it
        const float left = keys.x((float) n) - w * (n > low && isBlackKey(n - 1) ? 1.0f : 0.5f), right = keys.x((float) n) + w * (n < high && isBlackKey(n + 1) ? 1.0f : 0.5f);
        if (const auto c = tint(n, white); c != white)
        {
            g.setColour(c);
            g.fillRect(Area::leftTopRightBottom(left, area.getY(), right, area.getBottom()));
        }
        if (n > low)
            line(g, { left, area.getY() }, { left, area.getBottom() }, Col::well, w > 5.0f ? 1.0f : 0.6f);
        if (n % 12 == 0 && w >= 4.0f && area.getHeight() >= 24.0f && left + 15.0f < area.getRight())
            text(g, "C" + juce::String(n / 12 - 1), { left, area.getBottom() - 12.0f, 24.0f, 11.0f }, Col::well, Justification::centredLeft, 9.5f);
    }
    for (int n = low; n <= high; ++n)
        if (isBlackKey(n))
        {
            g.setColour(tint(n, black));
            g.fillRect(Area(keys.x((float) n) - w * 0.45f, area.getY(), w * 0.9f, blackHeight));
        }
    return keys;
}

void BlockPicture::drawArc(Graphics& g, const Keys& keys, int fromNote, int toNote, Colour c, bool dashed)
{
    const float a = keys.x((float) juce::jlimit(keys.low, keys.high, fromNote)), b = keys.x((float) juce::jlimit(keys.low, keys.high, toNote)), y = keys.area.getY() - 2.0f;
    const float height = juce::jmin(y - 14.0f, 10.0f + std::abs(b - a) * 0.45f);
    juce::Path p;
    p.startNewSubPath(a, y);
    if (std::abs(a - b) < 1.0f) p.lineTo(a, y - 12.0f);
    else p.cubicTo(a, y - height * 1.2f, b, y - height * 1.2f, b, y);
    g.setColour(c);
    if (dashed)
    {
        const float dashes[] { 3.0f, 3.0f };
        juce::Path d;
        juce::PathStrokeType(1.2f).createDashedStroke(d, p, dashes, 2);
        g.fillPath(d);
    }
    else
        g.strokePath(p, juce::PathStrokeType(1.6f));
    if (std::abs(a - b) >= 1.0f)
    {
        juce::Path head;
        head.addTriangle(b - 3.5f, y - 6.0f, b + 3.5f, y - 6.0f, b, y);
        g.fillPath(head);
    }
}

void BlockPicture::drawRising(Graphics& g, const Keys& keys, Area above)
{
    for (const auto& e : events)
    {
        if (e.note < keys.low || e.note > keys.high)
            continue;
        const float y = above.getBottom() - e.age * above.getHeight(), w = juce::jlimit(3.0f, 9.0f, keys.width());
        block(g, Area(w, 5.0f).withCentre({ keys.x((float) e.note), y }), (e.out ? teal : sand).withAlpha((1.0f - e.age) * (e.out ? 0.9f : 0.6f)));
    }
}

void BlockPicture::paint(Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(Col::well);
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(Col::edge);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 4.0f, 1.0f);

    grips.clear();
    if (draw != nullptr && getWidth() > 60 && getHeight() > 30)
        (this->*draw)(g, bounds.reduced(gap));

    const int marked = taken >= 0 ? taken : hovered;
    for (int i = 0; i < (int) grips.size(); ++i)
    {
        const auto& h = grips[(size_t) i];
        if (h.key >= 0 || (h.ring && i != marked))
            continue;
        const bool used = (h.x.param < 0 || isControlInUse(*edit.block, h.x.param)) && (h.y.param < 0 || isControlInUse(*edit.block, h.y.param));
        const float size = i == marked ? 10.0f : 7.0f;
        const auto dot = Area(size, size).withCentre(h.at);
        g.setColour(i == marked ? teal : Col::well);
        g.fillEllipse(dot);
        g.setColour(Col::text.withMultipliedAlpha(used ? 1.0f : 0.35f));
        g.drawEllipse(dot, 1.4f);
    }

    const bool waiting = edit.block->requiresDawPlayback() && !edit.chain.isDawPlaying();
    const auto label = marked >= 0 && marked < (int) grips.size() ? describe(grips[(size_t) marked]) : waiting ? juce::String("Press play in your DAW") : juce::String();
    if (label.isNotEmpty())
    {
        g.setFont(Look::plain(11.5f));
        const float w = juce::jmin(bounds.getWidth() - 8.0f, juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), label) + 14.0f);
        // On the side away from the hand
        const bool below = marked >= 0 && grips[(size_t) marked].at.y < bounds.getCentreY() && grips[(size_t) marked].at.x < w + 20.0f;
        const auto box = Area(4.0f, below ? bounds.getBottom() - 21.0f : 4.0f, w, 17.0f);
        g.setColour(Col::card.withAlpha(0.93f));
        g.fillRoundedRectangle(box, 3.0f);
        g.setColour(marked >= 0 ? Col::text : Col::muted);
        g.drawFittedText(label, box.toNearestInt(), Justification::centred, 1, 0.8f);
    }
}

// The modules ----------------------------------------------------------------------------------------

void BlockPicture::drawProbability(Graphics& g, Area r)
{
    meter(g, r, 4, "Ghost");
    meter(g, r, 0, "Pass");
    r.removeFromRight(gap);
    const auto yOf = [&](float velocity) { return juce::jmap(velocity, 1.0f, 127.0f, r.getBottom(), r.getY()); };
    const float chance = get(0), low = get(1), high = get(2), random = get(3);
    const int condition = choice(5), counted = (int) (seenIn & 7u);

    // Eight notes, one after the other: how likely each one gets through, and how hard it can be
    const float w = r.getWidth() / 8.0f;
    for (int i = 0; i < 8; ++i)
    {
        const int n = i + 1;
        const bool can = condition == 0 || (condition == 1 && n % 2 == 1) || (condition == 2 && n % 4 == 2) || (condition == 3 && n % 4 == 1) || (condition == 4 && n % 4 == 3);
        const auto slot = Area(r.getX() + (float) i * w + 1.5f, r.getY(), w - 3.0f, r.getHeight());
        const float a = yOf(100.0f * (1.0f - random) + low * random), b = yOf(100.0f * (1.0f - random) + high * random);
        const auto range = Area::leftTopRightBottom(slot.getX(), std::min(a, b) - 1.5f, slot.getRight(), std::max(a, b) + 1.5f);
        if (can)
        {
            block(g, slot.withTop(range.getBottom()), teal.withAlpha(0.10f + 0.22f * chance));
            block(g, range, teal.withAlpha(0.25f + 0.65f * chance));
        }
        else
        {
            g.setColour(Col::controlEdge);
            g.drawRoundedRectangle(range.withBottom(slot.getBottom()).reduced(0.5f), 2.0f, 1.0f);
        }
        if (!events.empty() && counted == (n & 7))
            line(g, { slot.getX(), r.getBottom() }, { slot.getRight(), r.getBottom() }, sand, 2.0f);
    }
    const float used = random > 0.001f ? 0.8f : 0.3f;
    for (const int p : { 1, 2 })
    {
        line(g, { r.getX(), yOf(get(p)) }, { r.getRight(), yOf(get(p)) }, Col::muted.withAlpha(used * 0.6f));
        grip({ r.getX() + r.getWidth() * (p == 1 ? 0.25f : 0.75f), yOf(get(p)) }, {}, { p, yOf(1.0f), yOf(127.0f) });
    }
    for (const auto& e : events)
        if (e.out)
            block(g, Area(8.0f, 3.0f).withCentre({ r.getX() + r.getWidth() * (1.0f - e.age), yOf((float) e.velocity) }), Col::text.withAlpha(1.0f - e.age));
}

void BlockPicture::drawMutator(Graphics& g, Area r)
{
    meter(g, r, 3, "Slip");
    meter(g, r, 2, "Oct");
    meter(g, r, 0, "Pitch");
    r.removeFromRight(gap);
    const float centre = r.getCentreY(), semitone = r.getHeight() / 28.0f;
    const auto yOf = [&](float s) { return centre - s * semitone; };
    const float start = r.getX() + 26.0f;
    const auto xOf = [&](float ms) { return start + ms * 0.01f * (r.getRight() - start - 8.0f); };
    const float range = get(1), slip = get(4);

    // Where a changed note can end up: up or down by the range, and late by the slip
    block(g, Area::leftTopRightBottom(start, yOf(range), xOf(slip), yOf(-range)), teal.withAlpha(0.10f + 0.45f * get(0)));
    for (const float s : { 12.0f, -12.0f })
    {
        line(g, { start, yOf(s) }, { r.getRight(), yOf(s) }, teal.withAlpha(0.15f + 0.8f * get(2)), 1.0f + 2.0f * get(2));
        text(g, s > 0 ? "+12" : "-12", Area(r.getX(), yOf(s) - 6.0f, 22.0f, 12.0f), Col::muted, Justification::centredRight, 10.0f);
    }
    line(g, { r.getX() + 10.0f, centre }, { r.getRight(), centre }, Col::controlEdge);
    block(g, Area(r.getX(), centre - 3.0f, 22.0f, 6.0f), sand);
    for (const auto& e : events)
        if (e.out)
            block(g, Area(10.0f, 4.0f).withCentre({ start + 8.0f + e.age * 0.7f * (r.getRight() - start), yOf((float) juce::jlimit(-13, 13, e.note - lastIn)) }), Col::text.withAlpha(1.0f - e.age));
    grip({ xOf(slip), yOf(range) }, { 4, xOf(0.0f), xOf(100.0f) }, { 1, yOf(1.0f), yOf(12.0f) });
}

void BlockPicture::drawArpeggiator(Graphics& g, Area r)
{
    meter(g, r, 8, "Mutate");
    meter(g, r, 7, "Skip");
    meter(g, r, 5, "Hits");
    r.removeFromRight(gap);
    const int mode = choice(0), octaves = choice(2), hits = choice(5), steps = choice(6), pool = 3 * octaves;
    const float gate = get(3), swing = get(4);
    const int now = events.empty() ? -1 : edit.block->getVisualizerStep();
    auto cells = r.removeFromBottom(9.0f);
    r.removeFromBottom(5.0f);
    const float w = r.getWidth() / 16.0f, row = r.getHeight() / (float) pool;
    const auto isHit = [&](int step) { return hits >= steps || ((step % steps) * hits) % steps < hits; };

    for (int octave = 1; octave < octaves; ++octave)
        line(g, { r.getX(), r.getBottom() - (float) (octave * 3) * row }, { r.getRight(), r.getBottom() - (float) (octave * 3) * row }, Col::edge);

    // Three held keys as an example, in the order of the mode
    int walk = 0;
    for (int i = 0; i < 16; ++i)
    {
        const bool inRhythm = i < steps, playing = now >= 0 && now % steps == i % steps;
        block(g, Area(cells.getX() + (float) i * w + 1.0f, cells.getY(), w - 2.0f, cells.getHeight()), !inRhythm ? Col::control.withAlpha(0.5f) : playing ? Col::text : isHit(i) ? teal.withAlpha(0.8f) : Col::controlEdge);
        walk = juce::jlimit(0, pool - 1, walk + (int) (std::abs(bell(i + 40)) * 1.4f) % 2 * (bell(i) > 0.0f ? 1 : -1));
        if (!isHit(i))
            continue;
        int index = i % pool;
        if (mode == 1) index = pool - 1 - index;
        else if (mode == 2) { const int cycle = juce::jmax(1, pool * 2 - 2), at = i % cycle; index = at < pool ? at : cycle - at; }
        else if (mode == 3) { const int half = (i / 2) % pool; index = i % 2 == 0 ? half : pool - 1 - half; }
        else if (mode == 4) { const int offset = (i / 2) % (pool / 2 + 1); index = juce::jlimit(0, pool - 1, i % 2 == 0 ? pool / 2 + offset : pool / 2 - offset); }
        else if (mode == 5) index = juce::jlimit(0, pool - 1, (int) ((bell(i + 9) * 0.35f + 0.5f) * (float) pool));
        else if (mode == 6) index = walk;
        const float x = r.getX() + ((float) i + (i % 2 == 1 ? swing * 0.5f : 0.0f)) * w;
        const auto colour = (playing && now % 16 == i ? Col::text : teal).withMultipliedAlpha((i < steps ? 0.95f : 0.45f) * (1.0f - 0.6f * get(7)));
        for (int n = mode == 7 ? 0 : index; n <= (mode == 7 ? pool - 1 : index); ++n)
            block(g, Area(x + 0.5f, r.getBottom() - (float) (n + 1) * row + 1.0f, juce::jmin(r.getRight() - x, juce::jmax(2.0f, w * gate - 1.0f)), juce::jlimit(2.0f, 9.0f, row - 2.0f)), colour);
    }
    // The right end of the first note, the start of the second, the end of the rhythm, and the height of the pattern
    const float y = r.getBottom() - 5.0f;
    grip({ r.getX() + w * gate, y }, { 3, r.getX() + w * 0.1f, r.getX() + w * 1.5f }, {});
    grip({ r.getX() + (1.0f + swing * 0.5f) * w, r.getY() + 4.0f }, { 4, r.getX() + w, r.getX() + w * 1.375f }, {});
    grip({ cells.getX() + (float) steps * w, cells.getCentreY() }, { 6, cells.getX() + w, cells.getX() + 16.0f * w }, {});
    grip({ r.getRight() - 4.0f, juce::jmap((float) octaves, 1.0f, 4.0f, r.getBottom() - 10.0f, r.getY() + 6.0f) }, {}, { 2, r.getBottom() - 10.0f, r.getY() + 6.0f });
}

void BlockPicture::drawRatchet(Graphics& g, Area r)
{
    meter(g, r, 0, "Chance");
    r.removeFromRight(gap);
    static constexpr int counts[] { 2, 3, 4, 6, 8, 4 };
    const int count = counts[juce::jlimit(0, 5, choice(1))];
    const bool random = choice(1) == 5;
    const float interval = choice(2) == 0 ? 0.25f : choice(2) == 1 ? 0.125f : 0.0625f;
    // One or two beats, whichever the roll needs
    const float beats = (float) count * interval > 1.0f ? 2.0f : 1.0f;
    const auto xOf = [&](float beat) { return r.getX() + beat / beats * r.getWidth(); };
    const float base = r.getBottom() - 13.0f;
    const auto yOf = [&](float velocity) { return juce::jmap(velocity, 0.0f, 150.0f, base, r.getY() + 2.0f); };
    for (int i = 0; i <= (int) beats * 4; ++i)
    {
        const float x = juce::jmin(r.getRight() - 1.0f, xOf((float) i * 0.25f));
        line(g, { x, r.getY() }, { x, base }, i % 4 == 0 ? Col::controlEdge : Col::edge);
    }
    text(g, beats > 1.0f ? "2 beats" : "1 beat", { r.getX(), base + 1.0f, r.getWidth(), 12.0f }, Col::muted, Justification::centredRight, 10.0f);
    const float w = juce::jmax(3.0f, xOf(interval) - xOf(0.0f)) * 0.55f;
    const bool rolling = std::count_if(events.begin(), events.end(), [](const Event& e) { return e.out && e.age < 0.25f; }) > 1;
    for (int i = 0; i < count; ++i)
    {
        const float velocity = 100.0f * (1.0f + get(3) * (float) i / (float) (count - 1));
        const auto bar = Area::leftTopRightBottom(xOf((float) i * interval) + 1.0f, yOf(velocity), xOf((float) i * interval) + 1.0f + w, base);
        block(g, bar, i == 0 ? sand : (rolling ? teal.brighter(0.4f) : teal).withAlpha((random && i > 1 ? 0.5f : 1.0f) * (0.25f + 0.75f * get(0))));
    }
    const Point<float> end(xOf((float) (count - 1) * interval) + 1.0f + w * 0.5f, yOf(100.0f * (1.0f + get(3))));
    const float each = 22.0f, first = end.x - (float) choice(1) * each;
    grip(end, { 1, first, first + 5.0f * each }, { 3, yOf(50.0f), yOf(150.0f) });
}

void BlockPicture::drawEuclidean(Graphics& g, Area r)
{
    meter(g, r, 4, "Gate");
    meter(g, r, 1, "Steps");
    meter(g, r, 0, "Hits");
    r.removeFromRight(gap);
    const auto* euclid = static_cast<const EuclideanBlock*>(edit.block.get());
    const int hits = juce::jmin(choice(0), choice(1)), steps = choice(1);
    const float size = juce::jmin(r.getWidth(), r.getHeight()), radius = size * 0.5f - 8.0f;
    const auto centre = r.getCentre();
    const auto at = [&](float step, float distance) { const float a = juce::MathConstants<float>::twoPi * step / (float) steps; return centre + Point<float>(std::sin(a), -std::cos(a)) * distance; };
    g.setColour(Col::edge);
    g.drawEllipse(Area(radius * 2.0f, radius * 2.0f).withCentre(centre), 1.0f);

    juce::Path shape;
    bool started = false;
    for (int i = 0; i < steps; ++i)
        if (euclid->isStepHit(i))
        {
            if (!started) shape.startNewSubPath(at((float) i, radius));
            else shape.lineTo(at((float) i, radius));
            started = true;
        }
    shape.closeSubPath();
    g.setColour(teal.withAlpha(0.13f));
    g.fillPath(shape);
    g.setColour(teal.withAlpha(0.6f));
    g.strokePath(shape, juce::PathStrokeType(1.2f));

    const bool playing = edit.chain.isDawPlaying() && !events.empty();
    const int now = playing ? edit.block->getVisualizerStep() % steps : -1;
    const float dot = juce::jlimit(5.0f, 12.0f, radius * 0.22f);
    for (int i = 0; i < steps; ++i)
    {
        const bool hit = euclid->isStepHit(i);
        const auto spot = Area(dot, dot).withCentre(at((float) i, radius));
        g.setColour(i == now ? Col::text : hit ? teal : Col::control);
        g.fillEllipse(i == now ? spot.expanded(1.5f) : spot);
        g.setColour(hit ? teal : Col::controlEdge.brighter(0.2f));
        g.drawEllipse(spot, 1.2f);
    }
    // The first step
    line(g, at(0.0f, radius + dot * 0.5f + 1.0f), at(0.0f, radius + dot * 0.5f + 5.0f), Col::muted, 1.5f);
    if (radius > 24.0f)
        text(g, juce::String(hits) + " / " + juce::String(steps), Area(radius * 1.4f, 20.0f).withCentre(centre), Col::text, Justification::centred, juce::jlimit(12.0f, 18.0f, radius * 0.4f));
    Grip turn;
    turn.at = at((float) choice(2), radius);
    turn.x = { 2, 0.0f, 0.0f };
    turn.area = Area(size, size).withCentre(centre);
    turn.ring = true;
    grips.push_back(turn);
}

void BlockPicture::drawChords(Graphics& g, Area r)
{
    meter(g, r, 6, "Drop");
    meter(g, r, 5, "Ramp");
    r.removeFromRight(gap);
    static constexpr ChordType types[] { Chord_DiatonicAuto, Chord_Major, Chord_Minor, Chord_Dominant7, Chord_Major7, Chord_Minor7, Chord_Sus2, Chord_Sus4, Chord_Diminished, Chord_Ninth, Chord_PowerChord };
    const auto scale = ActiveScale::of(edit.chain);
    const auto plain = ScaleTheory::getChordIntervals(lastIn, types[juce::jlimit(0, 10, choice(0))], scale.root, scale.type);
    auto notes = ScaleTheory::applyInversion(plain, choice(1) == 4 ? 0 : choice(1), choice(2));

    uint16_t pitches = 0;
    int lowest = 127, highest = 0;
    for (const int n : notes)
    {
        pitches = (uint16_t) (pitches | (1 << (((lastIn + n) % 12 + 12) % 12)));
        lowest = juce::jmin(lowest, lastIn + n);
        highest = juce::jmax(highest, lastIn + n);
    }
    // The keys, one or two octaves more than the chord needs
    const int low = juce::jlimit(0, 103, juce::jmin(lowest, lastIn) / 12 * 12);
    const int high = juce::jmin(127, juce::jmax(low + 24, (highest / 12 + 1) * 12));
    const auto keyArea = r.removeFromBottom(juce::jlimit(16.0f, 46.0f, r.getHeight() * 0.3f));
    r.removeFromBottom(4.0f);
    drawKeys(g, keyArea, low, high, [&](int n) { for (const int i : notes) if (lastIn + i == n) return Mark::Out; return Mark::None; });

    // The strum: each note starts a little after the one before
    const int count = (int) notes.size(), direction = choice(4);
    const float perMs = (r.getWidth() - 40.0f) / 400.0f, row = juce::jmin(20.0f, (r.getHeight() - 20.0f) / (float) juce::jmax(1, count));
    const float top = r.getBottom() - row * (float) count;
    for (int i = 0; i < count; ++i)
    {
        const int order = direction == 1 ? count - 1 - i : i;
        const float x = r.getX() + (float) order * get(3) * perMs, y = top + (float) (count - 1 - i) * row;
        const float velocity = 1.0f + get(5) * ((float) order / (float) juce::jmax(1, count - 1) * 2.0f - 1.0f);
        const float missing = order > 0 ? get(6) : 0.0f;
        block(g, Area::leftTopRightBottom(x, y + 1.0f, r.getRight(), y + row - 1.0f), teal.withAlpha(juce::jlimit(0.08f, 1.0f, 0.62f * velocity * (1.0f - missing))));
        if (row >= 10.0f)
            text(g, ScaleTheory::noteName(lastIn + notes[(size_t) i]), { x + 5.0f, y, 34.0f, row }, Col::text, Justification::centredLeft, 10.0f);
    }
    if (r.getHeight() - row * (float) count > 18.0f)
        text(g, DetectedChord::find(pitches, lastIn % 12).getName(), r.withHeight(18.0f), Col::text, Justification::centredLeft, 15.0f);
    const float lastX = r.getX() + (float) (count - 1) * get(3) * perMs;
    grip({ lastX, direction == 1 ? r.getBottom() - row * 0.5f : top + row * 0.5f }, { 3, r.getX(), r.getX() + (float) (count - 1) * 100.0f * perMs }, {});
}

void BlockPicture::drawScaleQuantize(Graphics& g, Area r)
{
    meter(g, r, 5, "Shift");
    meter(g, r, 0, "Snap");
    r.removeFromRight(gap);
    const auto active = ActiveScale::of(edit.chain);
    const ActiveScale scale = choice(1) == 1 ? active : ActiveScale { choice(2), choice(3) };
    const auto keyArea = r.removeFromBottom(juce::jlimit(22.0f, 78.0f, r.getHeight() * 0.42f));
    const int low = juce::jlimit(0, 103, lastIn / 12 * 12 - (lastIn % 12 < 6 && lastIn >= 12 ? 0 : 0));
    const auto keys = drawKeys(g, keyArea, low, low + 23, [&](int n) { return scale.has(n) ? Mark::Scale : Mark::None; });
    const auto direction = static_cast<ScaleTheory::SnapDirection>(choice(4));
    for (int n = keys.low; n <= keys.high; ++n)
    {
        int to = get(0) > 0.001f ? ScaleTheory::quantizeToScale(n, scale.root, scale.type, direction) : n;
        if (choice(5) != 0 && n == lastIn)
            drawArc(g, keys, n, ScaleTheory::transposeDiatonic(to, choice(5), scale.root, scale.type), sand);
        else if (!scale.has(n) && to != n && to >= keys.low && to <= keys.high)
            drawArc(g, keys, n, to, teal.withAlpha(0.2f + 0.7f * get(0)));
    }
    drawRising(g, keys, r);
    text(g, juce::String(ScaleTheory::getNoteName(scale.root)) + " " + ScaleTheory::getScaleDef(scale.type).name, r.withHeight(14.0f), Col::text, Justification::centredLeft, 12.0f);
    if (choice(1) == 0) // a click on a key makes it the root
        for (int n = keys.low; n <= keys.high; ++n)
        {
            Grip key;
            key.at = { keys.x((float) n), keyArea.getY() + keyArea.getHeight() * (isBlackKey(n) ? 0.3f : 0.8f) };
            key.x.param = 2;
            key.key = n % 12;
            key.area = Area(keys.width(), keyArea.getHeight()).withCentre({ keys.x((float) n), keyArea.getCentreY() });
            grips.push_back(key);
        }
}

void BlockPicture::drawHarmonizer(Graphics& g, Area r)
{
    meter(g, r, 4, "Chance");
    meter(g, r, 3, "V2");
    meter(g, r, 2, "V1");
    r.removeFromRight(gap);
    const auto scale = ActiveScale::of(edit.chain);
    const auto voice = [&](int mode) -> int
    {
        switch (mode)
        {
            case 1: case 2: case 3: case 4:
            {
                static constexpr int steps[] { 0, 2, -2, 4, 5 };
                return ScaleTheory::transposeDiatonic(lastIn, steps[mode], scale.root, scale.type);
            }
            case 5: return lastIn + 12;
            case 6: return lastIn - 12;
            case 7: return lastIn + 7;
            default: return -1;
        }
    };
    const int first = voice(choice(0)), second = voice(choice(1));
    const auto keyArea = r.removeFromBottom(juce::jlimit(22.0f, 78.0f, r.getHeight() * 0.42f));
    const int low = juce::jlimit(0, 91, (lastIn - 12) / 12 * 12);
    const auto keys = drawKeys(g, keyArea, low, low + 36, [&](int n) { return n == lastIn ? Mark::In : n == first || n == second ? Mark::Out : Mark::None; });
    drawRising(g, keys, r);
    const float shown = 0.3f + 0.7f * get(4);
    if (second >= 0) drawArc(g, keys, lastIn, second, teal.withAlpha(shown * juce::jmin(1.0f, 0.3f + 0.7f * get(3))), true);
    if (first >= 0)  drawArc(g, keys, lastIn, first, teal.withAlpha(shown * juce::jmin(1.0f, 0.3f + 0.7f * get(2))));
}

void BlockPicture::drawTranspose(Graphics& g, Area r)
{
    meter(g, r, 3, "Jump");
    meter(g, r, 2, "Oct");
    meter(g, r, 1, "Steps");
    r.removeFromRight(gap);
    const auto scale = ActiveScale::of(edit.chain);
    const int moved = choice(1) != 0 ? ScaleTheory::transposeDiatonic(lastIn, choice(1), scale.root, scale.type) : lastIn;
    const int out = juce::jlimit(0, 127, moved + choice(0) + 12 * choice(2));
    const auto keyArea = r.removeFromBottom(juce::jlimit(22.0f, 78.0f, r.getHeight() * 0.42f));
    const int low = juce::jlimit(0, 67, lastIn / 12 * 12 - 24);
    const auto keys = drawKeys(g, keyArea, low, low + 60, [&](int n) { return n == out ? Mark::Out : n == lastIn ? Mark::In : Mark::None; });
    drawRising(g, keys, r);
    if (get(3) > 0.001f)
        for (const int way : { -1, 1 })
            drawArc(g, keys, out, juce::jlimit(0, 127, out + way * (choice(4) == 1 ? 7 : choice(4) == 2 ? 4 : 12)), teal.withAlpha(0.2f + get(3)), true);
    drawArc(g, keys, lastIn, out, teal);
    const int by = out - lastIn;
    text(g, by == 0 ? juce::String("No change") : (by > 0 ? "+" : "") + juce::String(by) + " semitones", r.withHeight(14.0f), Col::text, Justification::centredLeft, 12.0f);
    const float without = (float) (out - choice(0));
    grip({ keys.x((float) juce::jlimit(keys.low, keys.high, out)), keyArea.getY() - 4.0f }, { 0, keys.x(without - 36.0f), keys.x(without + 36.0f) }, {});
}

void BlockPicture::drawChordFollow(Graphics& g, Area r)
{
    const auto name = edit.block->getStatusDescription();
    const bool byChannel = choice(0) == 1;
    const auto keyArea = r.removeFromBottom(juce::jlimit(22.0f, 78.0f, r.getHeight() * 0.4f));
    const int split = choice(1);
    const auto keys = drawKeys(g, keyArea, 24, 96, [&](int n) { return !byChannel && n < split ? Mark::Scale : Mark::None; });
    drawRising(g, keys, r);
    const bool found = name != "No chord";
    text(g, found ? name : juce::String("Play a chord"), r.withTrimmedBottom(r.getHeight() * 0.35f), found ? Col::text : Col::muted, Justification::centred, found ? juce::jlimit(16.0f, 34.0f, r.getHeight() * 0.5f) : 13.0f);
    if (byChannel)
    {
        text(g, "Chords: channel " + juce::String(choice(2)), r.removeFromBottom(14.0f), Col::muted, Justification::centredLeft);
        return;
    }
    const float x = juce::jlimit(keyArea.getX(), keyArea.getRight(), keys.x((float) split) - keys.width() * 0.5f);
    line(g, { x, r.getBottom() - 16.0f }, { x, keyArea.getBottom() }, Col::text, 1.5f);
    text(g, "Chords", Area::leftTopRightBottom(r.getX(), r.getBottom() - 15.0f, x - 8.0f, r.getBottom() - 1.0f), Col::muted, Justification::centredRight);
    text(g, "Melody", Area::leftTopRightBottom(x + 8.0f, r.getBottom() - 15.0f, r.getRight(), r.getBottom() - 1.0f), Col::muted, Justification::centredLeft);
    grip({ x, r.getBottom() - 16.0f }, keys.axis(1, edit.def(1)), {});
}

void BlockPicture::drawVoiceLeading(Graphics& g, Area r)
{
    const int low = choice(0), high = juce::jmax(low + 12, choice(1)), below = choice(2);
    const auto keyArea = r.removeFromBottom(juce::jlimit(22.0f, 78.0f, r.getHeight() * 0.36f));
    const auto keys = drawKeys(g, keyArea, 12, 119, [&](int n) { return n >= low && n <= high && n >= below ? Mark::Scale : Mark::None; });
    const float a = keys.x((float) low) - keys.width() * 0.5f, b = keys.x((float) high) + keys.width() * 0.5f;
    block(g, Area::leftTopRightBottom(juce::jmax(r.getX(), a), r.getY(), juce::jmin(r.getRight(), b), r.getBottom() - 2.0f), teal.withAlpha(0.10f));
    drawRising(g, keys, r);
    if (below > 0)
    {
        const float x = juce::jmax(r.getX(), keys.x((float) below) - keys.width() * 0.5f);
        line(g, { x, r.getY() }, { x, r.getBottom() }, sand.withAlpha(0.7f), 1.2f);
        text(g, "as played", Area::leftTopRightBottom(r.getX(), r.getBottom() - 15.0f, x - 7.0f, r.getBottom()), sand.withAlpha(0.8f), Justification::centredRight);
    }
    text(g, ScaleTheory::noteName(low) + " to " + ScaleTheory::noteName(high), Area::leftTopRightBottom(juce::jmax(r.getX(), a), r.getY(), juce::jmin(r.getRight(), b), r.getY() + 14.0f), Col::text, Justification::centred, 12.0f);
    const float y = r.getY() + r.getHeight() * 0.5f;
    grip({ a, y }, keys.axis(0, edit.def(0)), {});
    grip({ b, y }, keys.axis(1, edit.def(1)), {});
    grip({ keys.x((float) below) - keys.width() * 0.5f, r.getBottom() - 6.0f }, keys.axis(2, edit.def(2)), {});
}

void BlockPicture::drawTimeQuantize(Graphics& g, Area r)
{
    meter(g, r, 1, "Snap");
    r.removeFromRight(gap);
    static constexpr float base[] { 1.0f, 0.5f, 0.25f, 0.125f, 0.0625f };
    const int grid = choice(0);
    const float beats = base[juce::jlimit(0, 4, grid / 3)] * (grid % 3 == 1 ? 2.0f / 3.0f : grid % 3 == 2 ? 1.5f : 1.0f);
    const float cellMs = beats * 500.0f; // at 120 bpm
    const int window = choice(3);
    const float reach = window == 0 ? 0.5f : juce::jmin(0.5f, (window == 1 ? 25.0f : window == 2 ? 50.0f : 100.0f) / cellMs);
    const float w = r.getWidth() / 4.3f, x0 = r.getX() + 6.0f, swing = get(2) * 0.5f, strength = get(1);
    const auto lineAt = [&](int i) { return x0 + ((float) i + (i % 2 == 1 ? swing : 0.0f)) * w; };
    for (int i = 0; i <= 4; ++i)
    {
        const float x = lineAt(i);
        block(g, Area::leftTopRightBottom(juce::jmax(r.getX(), x - reach * w), r.getY(), juce::jmin(r.getRight(), x + reach * w), r.getBottom()), teal.withAlpha(0.07f + 0.02f * (float) (i % 2)));
        line(g, { x, r.getY() }, { x, r.getBottom() }, i % 2 == 0 ? Col::muted : Col::muted.withAlpha(0.6f), i % 2 == 0 ? 1.4f : 1.0f);
    }
    // Four notes that are played a little early. They go to the next line if it is near enough
    static constexpr float early[] { 0.34f, 0.12f, 0.44f, 0.05f };
    const float row = r.getHeight() / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        const float target = lineAt(i + 1), raw = target - early[i] * w, y = r.getY() + ((float) i + 0.5f) * row;
        const bool moves = early[i] <= reach;
        const float x = moves ? raw + (target - raw) * strength : raw;
        block(g, Area(raw, y - 3.0f, 9.0f, 6.0f), sand.withAlpha(moves ? 0.55f : 1.0f));
        if (moves && x - raw > 2.0f)
        {
            line(g, { raw + 9.0f, y }, { juce::jmax(raw + 9.0f, x), y }, teal.withAlpha(0.6f), 1.2f);
            block(g, Area(x, y - 3.5f, 11.0f, 7.0f), teal);
        }
    }
    grip({ lineAt(1), r.getY() + 5.0f }, { 2, x0 + w, x0 + w * 1.375f }, {});
}

void BlockPicture::drawHumanizer(Graphics& g, Area r)
{
    meter(g, r, 3, "Length");
    r.removeFromRight(gap);
    const float jitter = get(0), push = get(1), velocity = get(2);
    const int feel = choice(4);
    const auto xOf = [&](float ms) { return juce::jmap(ms, -60.0f, 160.0f, r.getX(), r.getRight()); };
    const auto yOf = [&](float v) { return juce::jmap(v, -75.0f, 75.0f, r.getBottom() - 12.0f, r.getY()); };
    // Notes cannot be earlier than they are played
    block(g, r.withRight(xOf(0.0f)), Col::control.withAlpha(0.35f));
    line(g, { xOf(0.0f), r.getY() }, { xOf(0.0f), r.getBottom() - 13.0f }, sand);
    line(g, { r.getX(), yOf(0.0f) }, { r.getRight(), yOf(0.0f) }, Col::edge);
    for (const int ms : { 0, 50, 100, 150 })
        text(g, ms == 0 ? juce::String("played") : juce::String(ms) + (ms == 150 ? "" : " ms"), Area(50.0f, 11.0f).withCentre({ juce::jmin(r.getRight() - 12.0f, xOf((float) ms)), r.getBottom() - 5.0f }), Col::muted, Justification::centred, 10.0f);

    const float middle = push + (feel == 1 ? 10.0f : feel == 2 ? 18.0f : feel == 3 ? -12.0f : 0.0f);
    const float spread = feel == 1 ? (jitter + 15.0f) * 0.7f : feel == 3 ? jitter * 0.4f : jitter * 0.5f;
    for (int i = 0; i < 70; ++i)
    {
        const float offset = feel == 2 ? std::abs(bell(i)) : bell(i);
        const float x = xOf(juce::jlimit(0.0f, 158.0f, middle + offset * spread)), y = yOf(juce::jlimit(-73.0f, 73.0f, bell(i + 200) * velocity * 0.6f));
        g.setColour(teal.withAlpha(0.55f));
        g.fillEllipse(Area(3.4f, 3.4f).withCentre({ x, y }));
    }
    const auto velocityOf = [&](const Event& e) { return (float) (e.velocity - lastInVelocity); };
    for (const auto& e : events)
        if (e.out)
        {
            g.setColour(Col::text.withAlpha(1.0f - e.age));
            g.fillEllipse(Area(6.0f, 6.0f).withCentre({ xOf(juce::jmax(0.0f, middle)), yOf(juce::jlimit(-73.0f, 73.0f, velocityOf(e))) }));
        }
    grip({ xOf(push), yOf(0.0f) }, { 1, xOf(-50.0f), xOf(50.0f) }, {});
    grip({ xOf(juce::jmax(0.0f, push) + jitter), yOf(velocity * 0.9f) }, { 0, xOf(juce::jmax(0.0f, push)), xOf(juce::jmax(0.0f, push) + 100.0f) }, { 2, yOf(0.0f), yOf(54.0f) });
}

void BlockPicture::drawDelay(Graphics& g, Area r)
{
    meter(g, r, 3, "Shift");
    r.removeFromRight(gap);
    const int repeats = choice(1), shift = choice(3);
    const auto scale = ActiveScale::of(edit.chain);
    const float w = r.getWidth() / 9.0f, base = r.getBottom() - 13.0f;
    const auto yOf = [&](float velocity) { return juce::jmap(velocity, 0.0f, 127.0f, base, r.getY() + 3.0f); };
    line(g, { r.getX(), base }, { r.getRight(), base }, Col::edge);
    float velocity = (float) lastInVelocity;
    int pitch = lastIn;
    for (int i = 0; i <= 8; ++i)
    {
        const auto slot = Area(r.getX() + (float) i * w, base + 1.0f, w, 12.0f);
        if (i > 0)
        {
            velocity = juce::jmin(127.0f, velocity * get(2));
            pitch += shift;
        }
        const bool heard = i <= repeats && (i == 0 || get(2) > 1.0f || velocity >= 5.0f);
        const auto bar = Area::leftTopRightBottom(slot.getX() + 2.0f, heard ? yOf(velocity) : base - 1.5f, slot.getRight() - 3.0f, base);
        // Bars light up as their echo comes
        const bool lit = i > 0 && std::any_of(events.begin(), events.end(), [&](const Event& e) { return e.out && e.age < 0.12f && std::abs(e.velocity - juce::roundToInt(velocity)) <= 1; });
        block(g, bar, i == 0 ? sand : !heard ? Col::controlEdge : lit ? teal.brighter(0.55f) : teal.withAlpha(0.85f));
        if (heard)
        {
            const int note = juce::jlimit(0, 127, i > 0 && choice(4) == 1 ? ScaleTheory::quantizeToScale(pitch, scale.root, scale.type) : pitch);
            text(g, ScaleTheory::noteName(note), slot, Col::muted, Justification::centred, 9.5f);
        }
    }
    const float unit = (yOf(0.0f) - yOf((float) lastInVelocity));
    grip({ r.getX() + 1.5f * w - 0.5f, yOf(juce::jmin(127.0f, (float) lastInVelocity * get(2))) }, {}, { 2, base - 0.1f * unit, base - 2.0f * unit });
    grip({ r.getX() + ((float) repeats + 1.0f) * w - 2.0f, base }, { 1, r.getX() + 2.0f * w, r.getX() + 9.0f * w }, {});
}

void BlockPicture::drawFilter(Graphics& g, Area r)
{
    const auto labels = r.removeFromBottom(12.0f);
    const auto xOf = [&](float note) { return juce::jmap(note, 0.0f, 127.0f, r.getX(), r.getRight()); };
    const auto yOf = [&](float velocity) { return juce::jmap(velocity, 1.0f, 127.0f, r.getBottom(), r.getY()); };
    for (int n = 12; n < 128; n += 12)
    {
        line(g, { xOf((float) n), r.getY() }, { xOf((float) n), r.getBottom() }, Col::edge);
        if (n % 24 == 0)
            text(g, "C" + juce::String(n / 12 - 1), Area(24.0f, 11.0f).withCentre({ xOf((float) n), labels.getCentreY() + 1.0f }), Col::muted, Justification::centred, 10.0f);
    }
    const float low = get(1), high = get(2), soft = get(3), hard = get(4);
    const bool any = low <= high && soft <= hard;
    if (any)
    {
        const auto window = Area::leftTopRightBottom(xOf(low), yOf(hard), xOf(high), yOf(soft));
        g.setColour(teal.withAlpha(0.16f));
        g.fillRect(window);
        g.setColour(teal.withAlpha(0.8f));
        g.drawRect(window.expanded(0.5f), 1.2f);
    }
    else
        text(g, "Nothing gets through", r, Col::red, Justification::centred, 12.0f);
    const int channel = choice(0);
    for (const auto& e : events)
    {
        if (e.out)
            continue;
        const bool passes = (float) e.note >= low && (float) e.note <= high && (float) e.velocity >= soft && (float) e.velocity <= hard && (channel == 0 || channel == e.channel);
        g.setColour((passes ? teal.brighter(0.4f) : Col::red).withAlpha(1.0f - e.age));
        g.fillEllipse(Area(7.0f, 7.0f).withCentre({ xOf((float) e.note), yOf((float) e.velocity) }));
    }
    grip({ xOf(low), yOf(soft) }, { 1, xOf(0.0f), xOf(127.0f) }, { 3, yOf(1.0f), yOf(127.0f) });
    grip({ xOf(high), yOf(hard) }, { 2, xOf(0.0f), xOf(127.0f) }, { 4, yOf(1.0f), yOf(127.0f) });
}

void BlockPicture::drawMapper(Graphics& g, Area r)
{
    const auto labels = r.removeFromBottom(13.0f);
    const bool remaps = choice(3) == 1;
    text(g, "velocity in", labels, Col::muted, Justification::centredRight, 10.0f);
    text(g, remaps ? "CC " + juce::String(choice(4)) + "  >  CC " + juce::String(choice(5)) + "  x " + edit.def(6).toText(get(6)) : juce::String("Controllers unchanged"), labels, remaps ? Col::text : Col::muted, Justification::centredLeft, 10.5f);
    const auto xOf = [&](float velocity) { return juce::jmap(velocity, 0.0f, 127.0f, r.getX(), r.getRight()); };
    const auto yOf = [&](float velocity) { return juce::jmap(velocity, 0.0f, 127.0f, r.getBottom(), r.getY()); };
    for (const float v : { 32.0f, 64.0f, 96.0f })
    {
        line(g, { xOf(v), r.getY() }, { xOf(v), r.getBottom() }, Col::edge);
        line(g, { r.getX(), yOf(v) }, { r.getRight(), yOf(v) }, Col::edge);
    }
    line(g, r.getBottomLeft(), r.getTopRight(), Col::controlEdge);
    const float low = get(1), high = get(2);
    const int curve = choice(0);
    const auto shape = [curve](float v) -> float
    {
        switch (curve)
        {
            case 1: return std::sqrt(v);
            case 2: return v * v;
            case 3: return std::log(1.0f + 9.0f * v) / std::log(10.0f);
            case 4: return (std::exp(2.0f * v) - 1.0f) / (std::exp(2.0f) - 1.0f);
            case 5: return 1.0f - v;
            default: return v;
        }
    };
    if (curve == 6) // anything between the two
    {
        g.setColour(teal.withAlpha(0.25f));
        g.fillRect(Area::leftTopRightBottom(r.getX(), std::min(yOf(low), yOf(high)), r.getRight(), std::max(yOf(low), yOf(high)) + 1.0f));
    }
    else
    {
        juce::Path p;
        for (int i = 0; i <= 48; ++i)
        {
            const float v = (float) i / 48.0f;
            const Point<float> at(xOf(v * 127.0f), yOf(juce::jlimit(1.0f, 127.0f, low + shape(v) * (high - low))));
            if (i == 0) p.startNewSubPath(at); else p.lineTo(at);
        }
        g.setColour(teal);
        g.strokePath(p, juce::PathStrokeType(2.0f));
    }
    for (const auto& e : events)
        if (e.out)
        {
            const Point<float> at(xOf((float) lastInVelocity), yOf((float) e.velocity));
            line(g, { at.x, r.getBottom() }, at, sand.withAlpha(0.5f * (1.0f - e.age)));
            g.setColour(Col::text.withAlpha(1.0f - e.age));
            g.fillEllipse(Area(7.0f, 7.0f).withCentre(at));
        }
    const bool falls = curve == 5;
    grip({ falls ? r.getRight() : r.getX(), yOf(low) }, {}, { 1, yOf(1.0f), yOf(127.0f) });
    grip({ falls ? r.getX() : r.getRight(), yOf(high) }, {}, { 2, yOf(1.0f), yOf(127.0f) });
}

void BlockPicture::drawTransform(Graphics& g, Area r)
{
    meter(g, r, 5, "Gate");
    r.removeFromRight(gap);
    const auto scale = ActiveScale::of(edit.chain);
    const int pivot = choice(1), wrap = choice(4), span = wrap == 0 ? 127 : wrap * 12;
    const auto mirrored = [&](int note)
    {
        int n = choice(0) == 1 ? 2 * pivot - note : note;
        if (wrap > 0)
        {
            while (n < pivot - span) n += 12;
            while (n > pivot + span) n -= 12;
        }
        return juce::jlimit(0, 127, choice(2) == 1 ? ScaleTheory::quantizeToScale(n, scale.root, scale.type) : n);
    };
    const auto keyArea = r.removeFromBottom(juce::jlimit(22.0f, 78.0f, r.getHeight() * 0.4f));
    const int out = mirrored(lastIn);
    const auto keys = drawKeys(g, keyArea, 24, 96, [&](int n) { return n == out ? Mark::Out : n == lastIn ? Mark::In : Mark::None; });
    if (wrap > 0)
        block(g, Area::leftTopRightBottom(juce::jmax(r.getX(), keys.x((float) (pivot - span))), r.getY(), juce::jmin(r.getRight(), keys.x((float) (pivot + span))), r.getBottom() - 2.0f), teal.withAlpha(0.08f));
    drawRising(g, keys, r);
    drawArc(g, keys, lastIn, out, teal);
    const float x = keys.x((float) pivot);
    const float dashes[] { 4.0f, 3.0f };
    g.setColour(Col::text.withAlpha(isControlInUse(*edit.block, 1) ? 0.8f : 0.3f));
    g.drawDashedLine({ { x, r.getY() }, { x, keyArea.getBottom() } }, dashes, 2, 1.3f);
    text(g, ScaleTheory::noteName(lastIn) + " becomes " + ScaleTheory::noteName(out) + (choice(3) == 1 ? ", soft becomes loud" : ""), r.withHeight(14.0f), Col::text, Justification::centredLeft, 11.5f);
    grip({ x, r.getY() + r.getHeight() * 0.55f }, keys.axis(1, edit.def(1)), {});
}

void BlockPicture::drawLfo(Graphics& g, Area r)
{
    static const char* targets[] { "CC 1", "CC 11", "CC 74", "CC 71", "CC 10", "CC 7", "Pitch bend" };
    const float depth = get(5), centre = get(6);
    const int wave = choice(4);
    const auto yOf = [&](float value) { return juce::jmap(value, 0.0f, 127.0f, r.getBottom(), r.getY()); };
    const auto valueOf = [&](float raw) { return juce::jlimit(0.0f, 127.0f, centre + (raw * 2.0f - 1.0f) * 63.5f * depth); };
    for (const float v : { 0.0f, 63.5f, 127.0f })
        line(g, { r.getX(), yOf(v) }, { r.getRight(), yOf(v) }, Col::edge);
    line(g, { r.getX(), yOf(centre) }, { r.getRight(), yOf(centre) }, Col::controlEdge.brighter(0.2f));

    const auto shape = [wave](float p) -> float
    {
        switch (wave)
        {
            case 1: return 1.0f - std::abs(2.0f * p - 1.0f);
            case 2: return p;
            case 3: return 1.0f - p;
            case 4: return p < 0.5f ? 1.0f : 0.0f;
            default: return 0.5f + 0.5f * std::sin(p * juce::MathConstants<float>::twoPi);
        }
    };
    juce::Path p;
    float dotX = r.getRight(), now = edit.block->getVisualizerValue();
    if (wave >= 5)
    {
        // Nobody knows what comes next: show where it has been
        for (int i = 0; i < (int) history.size(); ++i)
        {
            const Point<float> at(juce::jmap((float) i, 0.0f, (float) history.size() - 1.0f, r.getX(), r.getRight() - 6.0f), yOf(valueOf(history[(size_t) i])));
            if (i == 0) p.startNewSubPath(at);
            else
            {
                if (wave == 5) p.lineTo(at.x, p.getCurrentPosition().y);
                p.lineTo(at);
            }
        }
        dotX = r.getRight() - 6.0f;
    }
    else
    {
        for (int i = 0; i <= 160; ++i)
        {
            const float t = (float) i / 160.0f, phase = i == 160 ? 0.9999f : std::fmod(t * 2.0f, 1.0f);
            const Point<float> at(r.getX() + t * r.getWidth(), yOf(valueOf(shape(phase))));
            if (i == 0) p.startNewSubPath(at); else p.lineTo(at);
        }
        dotX = r.getX() + edit.block->getVisualizerPhase() * 0.5f * r.getWidth();
        now = shape(edit.block->getVisualizerPhase());
    }
    auto fill = p;
    fill.lineTo(p.getCurrentPosition().x, yOf(centre));
    fill.lineTo(r.getX(), yOf(centre));
    fill.closeSubPath();
    g.setColour(teal.withAlpha(0.14f));
    g.fillPath(fill);
    g.setColour(teal);
    g.strokePath(p, juce::PathStrokeType(1.8f, juce::PathStrokeType::mitered));
    const float value = valueOf(now);
    g.setColour(Col::text);
    g.fillEllipse(Area(7.0f, 7.0f).withCentre({ dotX, yOf(value) }));
    text(g, juce::String(targets[juce::jlimit(0, 6, choice(0))]) + ": " + juce::String(juce::roundToInt(value)), r.withHeight(13.0f), Col::text, Justification::centredRight, 11.0f);

    grip({ r.getX() + 4.0f, yOf(centre) }, {}, { 6, yOf(0.0f), yOf(127.0f) });
    grip({ r.getX() + r.getWidth() * (wave == 0 || wave == 5 || wave == 6 ? 0.125f : wave == 1 ? 0.25f : wave == 2 ? 0.49f : 0.02f) + (wave == 3 || wave == 4 ? 12.0f : 0.0f), yOf(juce::jmin(127.0f, centre + 63.5f * depth)) }, {}, { 5, yOf(centre), yOf(centre + 63.5f) });
}

void BlockPicture::drawChannelSpread(Graphics& g, Area r)
{
    const int first = choice(1), count = juce::jmin(choice(2), 17 - first), mode = choice(0);
    const float w = r.getWidth() / 16.0f;
    const auto labels = r.removeFromBottom(13.0f);
    std::array<float, 17> glow {};
    for (const auto& e : events)
        if (e.out && e.channel >= 1 && e.channel <= 16)
            glow[(size_t) e.channel] = juce::jmax(glow[(size_t) e.channel], 1.0f - e.age);
    for (int c = 1; c <= 16; ++c)
    {
        const bool used = c >= first && c < first + count;
        const auto lane = Area(r.getX() + (float) (c - 1) * w + 1.0f, r.getY(), w - 2.0f, r.getHeight());
        block(g, lane, used ? teal.withAlpha(0.18f + 0.8f * glow[(size_t) c]) : Col::control.withAlpha(0.6f));
        text(g, juce::String(c), Area(w + 4.0f, 12.0f).withCentre({ lane.getCentreX(), labels.getCentreY() + 1.0f }), used ? Col::text : Col::muted.withAlpha(0.6f), Justification::centred, 10.0f);
        // Which notes or velocities a channel gets
        if (used && (mode == 1 || mode == 3))
        {
            const float step = r.getHeight() / (float) count;
            block(g, Area(lane.getX(), r.getBottom() - (float) (c - first + 1) * step, lane.getWidth(), juce::jmax(2.0f, step - 1.0f)), teal.withAlpha(0.55f));
        }
    }
    if (mode == 1 || mode == 3)
    {
        text(g, mode == 1 ? "high" : "loud", r.withHeight(12.0f).withTrimmedLeft(3.0f), Col::muted, Justification::centredLeft, 10.0f);
        text(g, mode == 1 ? "low" : "soft", r.withTrimmedTop(r.getHeight() - 12.0f).withTrimmedRight(3.0f), Col::muted, Justification::centredRight, 10.0f);
    }
    const float y = r.getCentreY(), left = r.getX() + (float) (first - 1) * w;
    grip({ left + 2.0f, y - 8.0f }, { 1, r.getX() + 2.0f, r.getX() + 15.0f * w + 2.0f }, {});
    grip({ left + (float) count * w - 2.0f, y + 8.0f }, { 2, left + w - 2.0f, left + 16.0f * w - 2.0f }, {});
}

// Taking hold of it ----------------------------------------------------------------------------------

int BlockPicture::findGrip(Point<float> p) const
{
    // The nearest point first; then larger areas, the last drawn on top
    int best = -1;
    float nearest = 13.0f;
    for (int i = 0; i < (int) grips.size(); ++i)
        if (const auto& h = grips[(size_t) i]; h.key < 0 && !h.ring)
            if (const float d = h.at.getDistanceFrom(p); d < nearest)
            {
                best = i;
                nearest = d;
            }
    if (best >= 0)
        return best;
    for (int i = (int) grips.size(); --i >= 0;)
        if (!grips[(size_t) i].area.isEmpty() && grips[(size_t) i].area.contains(p))
            return i;
    return -1;
}

juce::String BlockPicture::describe(const Grip& h) const
{
    juce::StringArray parts;
    if (h.key >= 0)
        return "Key: " + juce::String(ScaleTheory::getNoteName(h.key));
    for (const int p : { h.x.param, h.y.param })
        if (p >= 0)
            parts.add(edit.def(p).name + " " + edit.block->getParameterText(p));
    return parts.joinIntoString("   ");
}

void BlockPicture::setHovered(int now)
{
    if (now == hovered)
        return;
    hovered = now;
    if (now < 0)
    {
        setMouseCursor(juce::MouseCursor::NormalCursor);
        setTooltip({});
    }
    else
    {
        const auto& h = grips[(size_t) now];
        const bool x = h.x.param >= 0, y = h.y.param >= 0;
        setMouseCursor(h.ring || h.key >= 0 ? juce::MouseCursor::PointingHandCursor : x && y ? juce::MouseCursor::UpDownLeftRightResizeCursor : x ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor);
        setTooltip(getControlHelp(edit.block->getTypeId(), x ? h.x.param : h.y.param));
    }
    repaint();
}

void BlockPicture::mouseMove(const juce::MouseEvent& e) { setHovered(findGrip(e.position)); }
void BlockPicture::mouseExit(const juce::MouseEvent&) { if (taken < 0) setHovered(-1); }

void BlockPicture::mouseDown(const juce::MouseEvent& e)
{
    setHovered(findGrip(e.position));
    if (hovered < 0)
        return;
    held = grips[(size_t) hovered];
    if (e.mods.isPopupMenu())
    {
        edit.showMenu(held.y.param >= 0 && held.x.param < 0 ? held.y.param : held.x.param, *this);
        return;
    }
    if (held.key >= 0)
    {
        edit.setOnce(held.x.param, (float) held.key);
        return;
    }
    taken = hovered;
    last = e.position;
    if (held.x.param >= 0) { edit.begin(held.x.param); valueX = get(held.x.param); }
    if (held.y.param >= 0) { edit.begin(held.y.param); valueY = get(held.y.param); }
    repaint();
}

void BlockPicture::mouseDrag(const juce::MouseEvent& e)
{
    if (taken < 0)
        return;
    const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
    const auto move = [&](const Axis& a, float& value, float by)
    {
        if (a.param < 0 || std::abs(a.atMax - a.atMin) < 1.0f)
            return;
        const auto& d = edit.def(a.param);
        // May run on past the ends, so that the grip stays under the pointer on the way back
        value += fine * by * (d.maxValue - d.minValue) / (a.atMax - a.atMin);
        edit.set(a.param, value);
    };
    if (held.ring)
    {
        const auto centre = held.area.getCentre();
        const int steps = juce::jmax(1, choice(1));
        float turned = centre.getAngleToPoint(e.position) - centre.getAngleToPoint(last);
        if (turned > juce::MathConstants<float>::pi) turned -= juce::MathConstants<float>::twoPi;
        if (turned < -juce::MathConstants<float>::pi) turned += juce::MathConstants<float>::twoPi;
        valueX += fine * turned * (float) steps / juce::MathConstants<float>::twoPi;
        const int whole = juce::roundToInt(valueX);
        edit.set(held.x.param, (float) (((whole % steps) + steps) % steps));
    }
    else
    {
        move(held.x, valueX, e.position.x - last.x);
        move(held.y, valueY, e.position.y - last.y);
    }
    last = e.position;
    repaint();
}

void BlockPicture::mouseUp(const juce::MouseEvent& e)
{
    if (taken < 0)
        return;
    taken = -1;
    edit.end();
    setHovered(findGrip(e.position));
    repaint();
}

void BlockPicture::mouseDoubleClick(const juce::MouseEvent& e)
{
    const int i = findGrip(e.position);
    if (i < 0 || e.mods.isPopupMenu() || grips[(size_t) i].key >= 0)
        return;
    const auto h = grips[(size_t) i];
    for (const int p : { h.x.param, h.y.param })
        if (p >= 0)
        {
            edit.begin(p);
            edit.set(p, edit.def(p).defaultValue);
        }
    edit.end();
    repaint();
}

void BlockPicture::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = findGrip(e.position);
    if (i < 0 || taken >= 0 || grips[(size_t) i].key >= 0)
    {
        juce::Component::mouseWheelMove(e, w); // the rack may scroll
        return;
    }
    const auto& h = grips[(size_t) i];
    const int p = h.y.param >= 0 ? h.y.param : h.x.param;
    const auto& d = edit.def(p);
    wheel += w.deltaY * (w.isReversed ? -1.0f : 1.0f);
    const float perStep = juce::jmin(0.1f, 2.0f * d.step / (d.maxValue - d.minValue)), steps = std::trunc(wheel / perStep);
    if (steps == 0.0f)
        return;
    wheel -= steps * perStep;
    edit.setOnce(p, get(p) + steps * d.step);
    repaint();
}

} // namespace MidiFlux