#pragma once

#include "OmniGraph.h"
#include <juce_dsp/juce_dsp.h>

namespace omni
{
/** Smoothed spectrum of the latest sound, on a logarithmic scale from 20 Hz to 20 kHz */
class Spectrum
{
public:
    void update(const DisplayFeed& feed, DisplayFeed::Sound sound, bool addRight = false)
    {
        if (feed.isRunning())
        {
            feed.getSound(sound, samples, size);
            if (addRight)
            {
                feed.getSound(DisplayFeed::Right, other, size);
                for (size_t i = 0; i < samples.size(); ++i)
                    samples[i] = 0.5f * (samples[i] + other[i]);
            }
        }
        else
            samples.assign(size, 0.0f);
        data.assign(size * 2, 0.0f);
        std::copy(samples.begin(), samples.end(), data.begin());
        window.multiplyWithWindowingTable(data.data(), size);
        fft.performFrequencyOnlyForwardTransform(data.data());
        const double rate = feed.getSampleRate();
        for (size_t i = 0; i < levels.size(); ++i)
        {
            const auto bin = [&](double part) { return 20.0 * std::pow(1000.0, part / static_cast<double>(levels.size())) * size / rate; };
            const double low = bin(static_cast<double>(i)), high = bin(static_cast<double>(i) + 1.0);
            float peak = 0.0f;
            if (high < size / 2)
            {
                const int first = static_cast<int>(low);
                const float between = static_cast<float>(low - first);
                peak = data[static_cast<size_t>(first)] * (1.0f - between) + data[static_cast<size_t>(first) + 1] * between;
                for (int b = first + 1; b <= static_cast<int>(high); ++b)
                    peak = std::max(peak, data[static_cast<size_t>(b)]);
            }
            // Sounds have less treble than bass: a gentle tilt shows both
            const double octaves = std::log2(20.0 * std::pow(1000.0, static_cast<double>(i) / static_cast<double>(levels.size())) / 1000.0);
            const float db = juce::jlimit(-90.0f, 6.0f, toDb(peak * 4.0f / size) + static_cast<float>(octaves) * 3.0f);
            levels[i] = db > levels[i] ? levels[i] + (db - levels[i]) * 0.7f : levels[i] + (db - levels[i]) * 0.18f;
        }
    }

    juce::Path path(juce::Rectangle<float> r, bool closed) const
    {
        juce::Path p;
        const auto at = [&](size_t i) { return juce::Point<float>(r.getX() + r.getWidth() * static_cast<float>(i) / static_cast<float>(levels.size() - 1),
                                                                  juce::jmap(juce::jmax(-78.0f, levels[i]), -78.0f, 0.0f, r.getBottom(), r.getY())); };
        p.startNewSubPath(at(0));
        for (size_t i = 1; i < levels.size(); ++i)
            p.lineTo(at(i));
        if (closed)
        {
            p.lineTo(r.getBottomRight());
            p.lineTo(r.getBottomLeft());
            p.closeSubPath();
        }
        return p;
    }

private:
    static constexpr int size = 4096;
    juce::dsp::FFT fft { 12 };
    juce::dsp::WindowingFunction<float> window { size, juce::dsp::WindowingFunction<float>::hann, false };
    std::vector<float> samples, other, data;
    std::array<float, 220> levels = [] { std::array<float, 220> a {}; a.fill(-90.0f); return a; }();
};

inline float xOfHz(juce::Rectangle<float> r, double hz) { return r.getX() + r.getWidth() * static_cast<float>(std::log10(hz / 20.0) / 3.0); }
inline double hzOfX(juce::Rectangle<float> r, float x) { return 20.0 * std::pow(1000.0, (x - r.getX()) / r.getWidth()); }
} // namespace omni

/** Three seconds of levels, two parts over each other, with the threshold as a line to drag */
class LevelHistoryGraph : public OmniGraph
{
public:
    LevelHistoryGraph(omni::State& s, TransientSplitEngine& e, DisplayFeed::Lane firstLane, juce::Colour firstColour, const juce::String& firstName,
                      DisplayFeed::Lane secondLane, juce::Colour secondColour, const juce::String& secondName, juce::ParameterID threshold, OmniKnob* thresholdKnob)
        : OmniGraph(s), engine(e), a(firstLane), b(secondLane), colourA(firstColour), colourB(secondColour), nameA(firstName), nameB(secondName),
          thresholdId(std::move(threshold)), knob(thresholdKnob) {}

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().withTrimmedLeft(34.0f).withTrimmedRight(8.0f).withTrimmedTop(8.0f).withTrimmedBottom(20.0f); }
    float yOf(float db) const { return juce::jmap(juce::jlimit(-60.0f, 0.0f, db), -60.0f, 0.0f, plot.getBottom(), plot.getY()); }

    void draw(juce::Graphics& g) override
    {
        for (int db = 0; db >= -60; db -= 12)
        {
            g.setColour(juce::Colour(0xff1b212d));
            g.drawHorizontalLine(juce::roundToInt(yOf(static_cast<float>(db))), plot.getX(), plot.getRight());
            label(g, juce::String(db), plot.getX() - 6.0f, yOf(static_cast<float>(db)), juce::Justification::centredRight);
        }
        for (int second = 0; second <= 3; ++second)
            label(g, second == 0 ? juce::String("now") : "-" + juce::String(second) + " s", plot.getRight() - plot.getWidth() * static_cast<float>(second) / 3.0f + (second == 3 ? 2.0f : 0.0f),
                  plot.getBottom() + 10.0f, second == 3 ? juce::Justification::centredLeft : juce::Justification::centredRight);

        const auto& feed = engine.getDisplay();
        const auto trace = [&](DisplayFeed::Lane lane, juce::Colour c, float alpha)
        {
            juce::Path p;
            p.startNewSubPath(plot.getBottomLeft());
            const int columns = juce::jmax(1, juce::roundToInt(plot.getWidth() / 2.0f));
            for (int i = 0; i <= columns; ++i)
            {
                const float back = static_cast<float>(columns - i) / static_cast<float>(columns) * framesShown;
                const float forward = static_cast<float>(columns - i - 1) / static_cast<float>(columns) * framesShown;
                float level = 0.0f;
                for (int f = juce::jmax(0, static_cast<int>(forward)); f <= static_cast<int>(back); ++f)
                    level = std::max(level, feed.getHistory(lane, f));
                p.lineTo(plot.getX() + static_cast<float>(i) / static_cast<float>(columns) * plot.getWidth(), yOf(omni::toDb(level)));
            }
            p.lineTo(plot.getBottomRight());
            p.closeSubPath();
            g.setColour(c.withAlpha(alpha));
            g.fillPath(p);
            g.setColour(c);
            g.strokePath(p, juce::PathStrokeType(1.3f));
        };
        trace(b, colourB, 0.22f);
        trace(a, colourA, 0.35f);

        float x = plot.getX() + 10.0f;
        for (const auto& [n, c] : { std::pair(nameA, colourA), std::pair(nameB, colourB) })
        {
            g.setColour(c);
            g.fillEllipse(x, plot.getY() + 7.0f, 7.0f, 7.0f);
            label(g, n, x + 12.0f, plot.getY() + 10.5f, juce::Justification::centredLeft, TransientLookAndFeel::textBright);
            x += 22.0f + juce::GlyphArrangement::getStringWidth(omni::plain(10.5f), n) + 8.0f;
        }
    }

    void addHandles(std::vector<Handle>& out) override
    {
        Handle h;
        h.name = "Threshold";
        h.colour = juce::Colour(0xfff4f6fa);
        h.shape = Handle::acrossLine;
        h.position = { plot.getX(), yOf(value(thresholdId)) };
        h.readout = omni::text(value(thresholdId), omni::Unit::dB);
        h.params = { parameter(thresholdId) };
        h.knob = knob;
        h.move = [this](juce::Point<float> p) { omni::set(parameter(thresholdId), juce::jmap(p.y, plot.getBottom(), plot.getY(), -60.0f, 0.0f)); };
        if (knob != nullptr && knob->getDest() != ModDest::None)
        {
            h.hasLive = true;
            h.live = { plot.getX(), yOf(static_cast<float>(omni::modulated(knob->getDest(), value(thresholdId), engine.getModEngine().getOffset(knob->getDest())))) };
        }
        out.push_back(std::move(h));
    }

private:
    static constexpr float framesShown = static_cast<float>(3.0 * DisplayFeed::framesPerSecond);
    TransientSplitEngine& engine;
    DisplayFeed::Lane a, b;
    juce::Colour colourA, colourB;
    juce::String nameA, nameB;
    juce::ParameterID thresholdId;
    OmniKnob* knob;
};

/** What the transient splitter does with one hit. The real splitter runs over a test hit, so the picture is what you hear */
class HitShapeGraph : public OmniGraph
{
public:
    HitShapeGraph(omni::State& s, OmniKnob* attack, OmniKnob* release, OmniKnob* sensitivity) : OmniGraph(s), attackKnob(attack), releaseKnob(release), sensitivityKnob(sensitivity)
    {
        extractor.prepare(rate, length);
    }

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().reduced(12.0f, 8.0f).withTrimmedTop(18.0f).withTrimmedBottom(14.0f); }
    float xOf(float ms) const { return plot.getX() + plot.getWidth() * std::sqrt((ms + before) / (shown + before)); }
    float msOf(float x) const { const float part = (x - plot.getX()) / plot.getWidth(); return part * part * (shown + before) - before; }

    void draw(juce::Graphics& g) override
    {
        const std::array<float, 5> now { value(IDs::splitAttack), value(IDs::splitRelease), value(IDs::splitSensitivity), value(IDs::splitThreshold), value(IDs::splitMode) };
        if (now != last)
        {
            last = now;
            run();
        }
        for (const int ms : { 0, 10, 50, 100, 250, 500 })
        {
            g.setColour(juce::Colour(0xff1b212d));
            g.drawVerticalLine(juce::roundToInt(xOf(static_cast<float>(ms))), plot.getY(), plot.getBottom());
            label(g, ms == 0 ? juce::String("hit") : juce::String(ms) + " ms", xOf(static_cast<float>(ms)), plot.getBottom() + 9.0f, juce::Justification::centred);
        }
        juce::Path whole, attack;
        whole.startNewSubPath(plot.getBottomLeft());
        attack.startNewSubPath(plot.getBottomLeft());
        for (float x = plot.getX(); x <= plot.getRight(); x += 1.5f)
        {
            const auto i = static_cast<size_t>(juce::jlimit(0, length - 1, static_cast<int>((msOf(x) + before) * rate / 1000.0)));
            whole.lineTo(x, plot.getBottom() - input[i] * plot.getHeight());
            attack.lineTo(x, plot.getBottom() - out[0][i] * plot.getHeight());
        }
        whole.lineTo(plot.getBottomRight());
        attack.lineTo(plot.getBottomRight());
        whole.closeSubPath();
        attack.closeSubPath();
        g.setColour(TransientLookAndFeel::accentSustain.withAlpha(0.3f));
        g.fillPath(whole);
        g.setColour(TransientLookAndFeel::accentSustain);
        g.strokePath(whole, juce::PathStrokeType(1.3f));
        g.setColour(TransientLookAndFeel::accentTransient.withAlpha(0.55f));
        g.fillPath(attack);
        g.setColour(TransientLookAndFeel::accentTransient);
        g.strokePath(attack, juce::PathStrokeType(1.3f));
        label(g, "One hit, split", static_cast<float>(getWidth()) * 0.5f, 13.0f, juce::Justification::centred, TransientLookAndFeel::textBright);
    }

    void addHandles(std::vector<Handle>& handles) override
    {
        Handle h;
        h.name = "Attack / Sensitivity";
        h.colour = TransientLookAndFeel::accentTransient;
        h.readout = omni::text(value(IDs::splitAttack), omni::Unit::ms) + "  /  " + omni::text(value(IDs::splitSensitivity), omni::Unit::percent);
        h.position = { xOf(value(IDs::splitAttack)), juce::jmap(value(IDs::splitSensitivity), plot.getBottom(), plot.getY()) };
        h.params = { parameter(IDs::splitAttack), parameter(IDs::splitSensitivity) };
        h.wheel = parameter(IDs::splitSensitivity);
        h.knob = attackKnob;
        h.move = [this](juce::Point<float> p)
        {
            omni::set(parameter(IDs::splitAttack), msOf(p.x));
            omni::set(parameter(IDs::splitSensitivity), juce::jmap(p.y, plot.getBottom(), plot.getY(), 0.0f, 1.0f));
        };
        handles.push_back(h);

        h = {};
        h.name = "Release";
        h.colour = TransientLookAndFeel::accentSustain;
        h.shape = Handle::uprightLine;
        h.readout = omni::text(value(IDs::splitRelease), omni::Unit::ms);
        h.position = { xOf(value(IDs::splitRelease)), plot.getY() };
        h.params = { parameter(IDs::splitRelease) };
        h.knob = releaseKnob;
        h.move = [this](juce::Point<float> p) { omni::set(parameter(IDs::splitRelease), msOf(p.x)); };
        handles.push_back(h);
    }

private:
    void run()
    {
        for (int i = 0; i < length; ++i)
        {
            const float t = static_cast<float>(i / rate * 1000.0) - before;
            input[static_cast<size_t>(i)] = t < 0.0f ? 0.0f : 0.62f * std::exp(-t / 45.0f) + 0.34f * std::exp(-t / 420.0f);
        }
        extractor.reset();
        extractor.setParameters(last[0], last[1], last[2], last[3], static_cast<DetectionMode>(juce::roundToInt(last[4])), 0, 0.0f, 0.0f, 0.0f, 0.0f, SplitSoloMode::Normal);
        extractor.process(input.data(), input.data(), out[0].data(), out[1].data(), out[2].data(), out[3].data(), length);
    }

    static constexpr double rate = 8000.0;
    static constexpr float before = 4.0f, shown = 600.0f;
    static constexpr int length = static_cast<int>((before + shown) * rate / 1000.0);
    TransientExtractor extractor;
    std::array<float, length> input {};
    std::array<std::array<float, length>, 4> out {};
    std::array<float, 5> last { -1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    OmniKnob *attackKnob, *releaseKnob, *sensitivityKnob;
};

/** The three filters over the sound that comes in. Handles: left and right is the frequency; up and down is the gain, or the
    resonance for filters without one */
class FilterGraph : public OmniGraph
{
public:
    static constexpr juce::uint32 colours[3] = { 0xff00d4ff, 0xffff9900, 0xffb57bff };

    FilterGraph(omni::State& s, TransientSplitEngine& e, std::array<OmniKnob*, 3> k) : OmniGraph(s), engine(e), knobs(k) {}

    static bool hasGain(int type) { return type == 5 || type >= 7; }

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().withTrimmedLeft(34.0f).withTrimmedRight(10.0f).withTrimmedTop(8.0f).withTrimmedBottom(20.0f); }
    float yOf(double db) const { return juce::jmap(static_cast<float>(juce::jlimit(-30.0, 24.0, db)), -30.0f, 24.0f, plot.getBottom(), plot.getY()); }
    float dbOf(float y) const { return juce::jmap(y, plot.getBottom(), plot.getY(), -30.0f, 24.0f); }

    void draw(juce::Graphics& g) override
    {
        for (const int hz : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 })
        {
            g.setColour(juce::Colour(0xff1b212d));
            g.drawVerticalLine(juce::roundToInt(omni::xOfHz(plot, hz)), plot.getY(), plot.getBottom());
            label(g, hz >= 1000 ? juce::String(hz / 1000) + "k" : juce::String(hz), omni::xOfHz(plot, hz), plot.getBottom() + 10.0f, juce::Justification::centred);
        }
        for (int db = 24; db >= -24; db -= 12)
        {
            g.setColour(juce::Colour(db == 0 ? 0xff2f3a4e : 0xff1b212d));
            g.drawHorizontalLine(juce::roundToInt(yOf(db)), plot.getX(), plot.getRight());
            label(g, (db > 0 ? "+" : "") + juce::String(db), plot.getX() - 6.0f, yOf(db), juce::Justification::centredRight);
        }

        spectrum.update(engine.getDisplay(), DisplayFeed::Left, true);
        g.setColour(juce::Colour(0xff8fa3c0).withAlpha(0.16f));
        g.fillPath(spectrum.path(plot, true));
        g.setColour(juce::Colour(0xff8fa3c0).withAlpha(0.45f));
        g.strokePath(spectrum.path(plot, false), juce::PathStrokeType(1.0f));

        still.prepare(engine.getDisplay().getSampleRate(), 512);
        const auto& live = engine.getFilterBank();
        for (int band = 0; band < 3; ++band)
        {
            const bool off = value(IDs::getFilterBypass(band)) > 0.5f || value(IDs::getFilterMute(band)) > 0.5f;
            const juce::Colour c(colours[band]);
            still.setFilterParameters(band, static_cast<FilterBankType>(juce::roundToInt(value(IDs::getFilterType(band)))), value(IDs::getFilterFreq(band)),
                                      value(IDs::getFilterQ(band)), value(IDs::getFilterGain(band)), 1.0f, false, false, false);
            const auto curve = [&](const FilterBank3& bank)
            {
                juce::Path p;
                for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
                {
                    const float y = yOf(omni::toDb(juce::jmax(1.0e-5f, bank.getMagnitudeForFrequency(band, omni::hzOfX(plot, x)))));
                    if (juce::exactlyEqual(x, plot.getX())) // not isEmpty(): that stays true until there is a line
                        p.startNewSubPath(x, y);
                    else
                        p.lineTo(x, y);
                }
                return p;
            };
            auto p = curve(still);
            g.setColour(c.withAlpha(off ? 0.25f : 0.95f));
            g.strokePath(p, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved));
            if (!off)
            {
                p.lineTo(plot.getBottomRight());
                p.lineTo(plot.getBottomLeft());
                p.closeSubPath();
                g.setColour(c.withAlpha(0.09f));
                g.fillPath(p);
                bool moving = false;
                for (int i = 0; i < 4; ++i)
                    moving = moving || !omni::Routes::to(state, static_cast<ModDest>(5 + band * 4 + i)).empty();
                if (moving)
                {
                    g.setColour(juce::Colours::white.withAlpha(0.6f));
                    g.strokePath(curve(live), juce::PathStrokeType(1.0f));
                }
            }
        }
    }

    void addHandles(std::vector<Handle>& handles) override
    {
        for (int band = 0; band < 3; ++band)
        {
            const bool gain = hasGain(juce::roundToInt(value(IDs::getFilterType(band))));
            const auto heightId = gain ? IDs::getFilterGain(band) : IDs::getFilterQ(band);
            const auto heightOf = [gain](double v) { return gain ? v : 20.0 * std::log10(juce::jmax(0.05, v)); };
            const float freq = value(IDs::getFilterFreq(band)), height = value(heightId), q = value(IDs::getFilterQ(band));
            const auto freqDest = static_cast<ModDest>(5 + band * 4), heightDest = static_cast<ModDest>(5 + band * 4 + (gain ? 2 : 1));

            Handle h;
            h.name = "Filter " + juce::String(band + 1);
            h.colour = juce::Colour(colours[band]);
            h.readout = omni::text(freq, omni::Unit::Hz) + "   " + (gain ? omni::text(height, omni::Unit::dB) + "   " : juce::String()) + "Q " + omni::num(q, 2);
            h.position = { omni::xOfHz(plot, freq), yOf(heightOf(height)) };
            h.params = { parameter(IDs::getFilterFreq(band)), parameter(heightId) };
            h.wheel = parameter(IDs::getFilterQ(band));
            h.knob = knobs[static_cast<size_t>(band)];
            h.move = [this, band, gain, heightId](juce::Point<float> p)
            {
                omni::set(parameter(IDs::getFilterFreq(band)), omni::hzOfX(plot, p.x));
                omni::set(parameter(heightId), gain ? static_cast<double>(dbOf(p.y)) : std::pow(10.0, dbOf(p.y) / 20.0));
            };
            auto& mod = engine.getModEngine();
            h.hasLive = true;
            h.live = { omni::xOfHz(plot, omni::modulated(freqDest, freq, mod.getOffset(freqDest))), yOf(heightOf(omni::modulated(heightDest, height, mod.getOffset(heightDest)))) };
            handles.push_back(std::move(h));
        }
    }

private:
    TransientSplitEngine& engine;
    std::array<OmniKnob*, 3> knobs;
    omni::Spectrum spectrum;
    FilterBank3 still;
};

/** The sound as a stereo picture: up is the middle, across is the sides */
class StereoFieldGraph : public OmniGraph
{
public:
    /** editable: with handles for the width and the balance of the mid/side splitter */
    StereoFieldGraph(omni::State& s, TransientSplitEngine& e, bool editable, OmniKnob* width = nullptr, OmniKnob* balance = nullptr)
        : OmniGraph(s), engine(e), edit(editable), widthKnob(width), balanceKnob(balance) {}

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().reduced(42.0f, 18.0f).withTrimmedTop(16.0f); }
    juce::Point<float> middle() const { return plot.getCentre(); }
    float radius() const { return juce::jmin(plot.getWidth(), plot.getHeight()) * 0.5f; }

    void draw(juce::Graphics& g) override
    {
        const auto c = middle();
        const float r = radius();
        g.setColour(juce::Colour(0xff1b212d));
        for (const float part : { 0.5f, 1.0f })
            g.drawEllipse(juce::Rectangle<float>(r * part * 2.0f, r * part * 2.0f).withCentre(c), 1.0f);
        g.drawVerticalLine(juce::roundToInt(c.x), c.y - r, c.y + r);
        g.drawHorizontalLine(juce::roundToInt(c.y), c.x - r, c.x + r);
        const float d = r * 0.7071f;
        g.drawLine(c.x - d, c.y - d, c.x + d, c.y + d, 1.0f);
        g.drawLine(c.x + d, c.y - d, c.x - d, c.y + d, 1.0f);
        label(g, "MID", c.x, c.y - r - 17.0f, juce::Justification::centred);
        label(g, "L", c.x - d - 7.0f, c.y - d - 7.0f, juce::Justification::centredRight);
        label(g, "R", c.x + d + 7.0f, c.y - d - 7.0f);
        label(g, "SIDE", c.x + r + 6.0f, c.y);

        const float width = edit ? value(IDs::midSideWidth) : 1.0f, balance = edit ? value(IDs::midSideBalance) : 0.0f;
        const float gainL = balance <= 0.0f ? 1.0f : 1.0f - balance, gainR = balance >= 0.0f ? 1.0f : 1.0f + balance;
        const auto& feed = engine.getDisplay();
        if (feed.isRunning())
        {
            feed.getSound(DisplayFeed::Left, left, 1400);
            feed.getSound(DisplayFeed::Right, right, 1400);
            float loudest = 0.05f;
            for (size_t i = 0; i < left.size(); ++i)
                loudest = std::max(loudest, std::max(std::abs(left[i]), std::abs(right[i])));
            zoom += (0.75f / loudest - zoom) * 0.12f;
            juce::Path dots;
            for (size_t i = 0; i < left.size(); ++i)
            {
                const float l = left[i] * gainL, rr = right[i] * gainR;
                const float x = (rr - l) * 0.7071f * width * zoom, y = (l + rr) * 0.7071f * zoom;
                const float size = std::hypot(x, y), fit = size > 1.0f ? 1.0f / size : 1.0f;
                dots.addRectangle(c.x + x * fit * r - 0.8f, c.y - y * fit * r - 0.8f, 1.6f, 1.6f);
            }
            g.setColour(juce::Colour(0xff38bdf8).withAlpha(0.65f));
            g.fillPath(dots);
        }
        if (edit)
        {
            g.setColour(juce::Colour(0xff38bdf8).withAlpha(0.10f));
            g.fillEllipse(c.x - r * width * 0.5f, c.y - r, r * width, r * 2.0f);
            g.setColour(juce::Colour(0xff38bdf8).withAlpha(0.7f));
            g.drawEllipse(c.x - r * width * 0.5f, c.y - r, r * width, r * 2.0f, 1.3f);
            const float a = balance * juce::MathConstants<float>::pi * 0.25f;
            g.setColour(juce::Colour(0xff818cf8).withAlpha(0.8f));
            g.drawLine({ c, { c.x + std::sin(a) * r, c.y - std::cos(a) * r } }, 1.5f);
        }
    }

    void addHandles(std::vector<Handle>& handles) override
    {
        if (!edit)
            return;
        const auto c = middle();
        const float r = radius(), width = value(IDs::midSideWidth), a = value(IDs::midSideBalance) * juce::MathConstants<float>::pi * 0.25f;
        Handle h;
        h.name = "Side width";
        h.colour = juce::Colour(0xff38bdf8);
        h.readout = omni::text(width, omni::Unit::percent);
        h.position = { c.x + r * width * 0.5f, c.y };
        h.params = { parameter(IDs::midSideWidth) };
        h.knob = widthKnob;
        h.move = [this](juce::Point<float> p) { omni::set(parameter(IDs::midSideWidth), juce::jlimit(0.0f, 2.0f, (p.x - middle().x) / radius() * 2.0f)); };
        handles.push_back(h);
        h.name = "Balance";
        h.colour = juce::Colour(0xff818cf8);
        h.readout = omni::text(value(IDs::midSideBalance), omni::Unit::pan);
        h.position = { c.x + std::sin(a) * r, c.y - std::cos(a) * r };
        h.params = { parameter(IDs::midSideBalance) };
        h.knob = balanceKnob;
        h.move = [this](juce::Point<float> p)
        {
            const float angle = std::atan2(p.x - middle().x, juce::jmax(1.0f, middle().y - p.y));
            const float amount = juce::jlimit(-1.0f, 1.0f, angle / (juce::MathConstants<float>::pi * 0.25f));
            omni::set(parameter(IDs::midSideBalance), std::abs(amount) < 0.03f ? 0.0f : amount);
        };
        handles.push_back(h);
    }

private:
    TransientSplitEngine& engine;
    const bool edit;
    OmniKnob *widthKnob, *balanceKnob;
    std::vector<float> left, right;
    float zoom = 1.0f;
};

/** How much of a sound counts as loud, by its level */
class LoudCurveGraph : public OmniGraph
{
public:
    LoudCurveGraph(omni::State& s, TransientSplitEngine& e, OmniKnob* threshold, OmniKnob* knee) : OmniGraph(s), engine(e), thresholdKnob(threshold), kneeKnob(knee) {}

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().withTrimmedLeft(40.0f).withTrimmedRight(14.0f).withTrimmedTop(26.0f).withTrimmedBottom(20.0f); }
    float xOf(float db) const { return juce::jmap(juce::jlimit(-60.0f, 0.0f, db), -60.0f, 0.0f, plot.getX(), plot.getRight()); }

    float share(float db) const
    {
        const float knee = juce::jmax(0.1f, value(IDs::dynSplitKnee));
        const float t = juce::jlimit(0.0f, 1.0f, (db - value(IDs::dynSplitThreshold)) / knee + 0.5f);
        return t * t * (3.0f - 2.0f * t);
    }

    void draw(juce::Graphics& g) override
    {
        for (int db = -60; db <= 0; db += 12)
        {
            g.setColour(juce::Colour(0xff1b212d));
            g.drawVerticalLine(juce::roundToInt(xOf(static_cast<float>(db))), plot.getY(), plot.getBottom());
            label(g, juce::String(db), xOf(static_cast<float>(db)), plot.getBottom() + 10.0f, juce::Justification::centred);
        }
        label(g, "High", plot.getX() - 6.0f, plot.getY(), juce::Justification::centredRight);
        label(g, "Low", plot.getX() - 6.0f, plot.getBottom(), juce::Justification::centredRight);
        label(g, "Where each level goes", static_cast<float>(getWidth()) * 0.5f, 13.0f, juce::Justification::centred, TransientLookAndFeel::textBright);
        juce::Path p;
        for (float x = plot.getX(); x <= plot.getRight(); x += 1.5f)
        {
            const float y = juce::jmap(share(juce::jmap(x, plot.getX(), plot.getRight(), -60.0f, 0.0f)), plot.getBottom(), plot.getY());
            if (juce::exactlyEqual(x, plot.getX())) // not isEmpty(): that stays true until there is a line
                p.startNewSubPath(x, y);
            else
                p.lineTo(x, y);
        }
        g.setColour(juce::Colour(0xfffbbf24));
        g.strokePath(p, juce::PathStrokeType(2.0f));
        p.lineTo(plot.getBottomRight());
        p.lineTo(plot.getBottomLeft());
        p.closeSubPath();
        g.setColour(juce::Colour(0xfffbbf24).withAlpha(0.14f));
        g.fillPath(p);

        const auto& feed = engine.getDisplay();
        if (feed.isRunning())
        {
            const float level = omni::toDb(feed.getHistory(DisplayFeed::LoudLevel, 0));
            const juce::Point<float> now(xOf(level), juce::jmap(share(level), plot.getBottom(), plot.getY()));
            g.setColour(juce::Colours::white.withAlpha(0.3f));
            g.drawVerticalLine(juce::roundToInt(now.x), now.y, plot.getBottom());
            g.setColour(juce::Colours::white);
            g.fillEllipse(juce::Rectangle<float>(7.0f, 7.0f).withCentre(now));
        }
    }

    void addHandles(std::vector<Handle>& handles) override
    {
        const float threshold = value(IDs::dynSplitThreshold), knee = value(IDs::dynSplitKnee);
        Handle h;
        h.name = "Threshold";
        h.colour = juce::Colour(0xfff4f6fa);
        h.readout = omni::text(threshold, omni::Unit::dB);
        h.position = { xOf(threshold), plot.getCentreY() };
        h.params = { parameter(IDs::dynSplitThreshold) };
        h.wheel = parameter(IDs::dynSplitKnee);
        h.knob = thresholdKnob;
        h.move = [this](juce::Point<float> p) { omni::set(parameter(IDs::dynSplitThreshold), juce::jmap(p.x, plot.getX(), plot.getRight(), -60.0f, 0.0f)); };
        handles.push_back(h);
        h.name = "Knee";
        h.colour = juce::Colour(0xfffbbf24);
        h.readout = omni::text(knee, omni::Unit::dB);
        h.position = { xOf(threshold + knee * 0.5f), plot.getY() };
        h.params = { parameter(IDs::dynSplitKnee) };
        h.wheel = nullptr;
        h.knob = kneeKnob;
        h.move = [this](juce::Point<float> p)
        {
            omni::set(parameter(IDs::dynSplitKnee), 2.0f * (juce::jmap(p.x, plot.getX(), plot.getRight(), -60.0f, 0.0f) - value(IDs::dynSplitThreshold)));
        };
        handles.push_back(h);
    }

private:
    TransientSplitEngine& engine;
    OmniKnob *thresholdKnob, *kneeKnob;
};

/** Spectra of the two halves of the harmonic splitter */
class HarmonicSpectrumGraph : public OmniGraph
{
public:
    HarmonicSpectrumGraph(omni::State& s, TransientSplitEngine& e) : OmniGraph(s), engine(e) {}

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().reduced(10.0f, 8.0f).withTrimmedBottom(12.0f); }

    void draw(juce::Graphics& g) override
    {
        for (const int hz : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 })
        {
            g.setColour(juce::Colour(0xff1b212d));
            g.drawVerticalLine(juce::roundToInt(omni::xOfHz(plot, hz)), plot.getY(), plot.getBottom());
            label(g, hz >= 1000 ? juce::String(hz / 1000) + "k" : juce::String(hz), omni::xOfHz(plot, hz), plot.getBottom() + 10.0f, juce::Justification::centred);
        }
        harmonic.update(engine.getDisplay(), DisplayFeed::Harmonic);
        noise.update(engine.getDisplay(), DisplayFeed::Noise);
        const juce::Colour h(0xffb57bff), n(0xff94a3b8);
        for (const auto& [s, c] : { std::pair(&noise, n), std::pair(&harmonic, h) })
        {
            g.setColour(c.withAlpha(0.22f));
            g.fillPath(s->path(plot, true));
            g.setColour(c);
            g.strokePath(s->path(plot, false), juce::PathStrokeType(1.4f));
        }
        g.setColour(h);
        g.fillEllipse(plot.getX() + 10.0f, plot.getY() + 7.0f, 7.0f, 7.0f);
        label(g, "Harmonic", plot.getX() + 22.0f, plot.getY() + 10.5f, juce::Justification::centredLeft, TransientLookAndFeel::textBright);
        g.setColour(n);
        g.fillEllipse(plot.getX() + 88.0f, plot.getY() + 7.0f, 7.0f, 7.0f);
        label(g, "Noise", plot.getX() + 100.0f, plot.getY() + 10.5f, juce::Justification::centredLeft, TransientLookAndFeel::textBright);
    }

private:
    TransientSplitEngine& engine;
    omni::Spectrum harmonic, noise;
};

/** How tonal a sound must be to count as harmonic */
class TonalCurveGraph : public OmniGraph
{
public:
    TonalCurveGraph(omni::State& s, OmniKnob* sensitivity, OmniKnob* focus) : OmniGraph(s), sensitivityKnob(sensitivity), focusKnob(focus) {}

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().withTrimmedLeft(58.0f).withTrimmedRight(14.0f).withTrimmedTop(26.0f).withTrimmedBottom(20.0f); }
    float start() const { return (1.0f - value(IDs::spectralHarmonicSens)) * 0.45f; }
    float power() const { return 1.0f + (1.0f - value(IDs::spectralFocus)) * 1.5f; }

    void draw(juce::Graphics& g) override
    {
        label(g, "How tones and noise part", static_cast<float>(getWidth()) * 0.5f, 13.0f, juce::Justification::centred, TransientLookAndFeel::textBright);
        label(g, "harmonic", plot.getX() - 6.0f, plot.getY(), juce::Justification::centredRight);
        label(g, "noise", plot.getX() - 6.0f, plot.getBottom(), juce::Justification::centredRight);
        label(g, "hiss, breath", plot.getX(), plot.getBottom() + 10.0f);
        label(g, "pure tone", plot.getRight(), plot.getBottom() + 10.0f, juce::Justification::centredRight);
        g.setColour(juce::Colour(0xff1b212d));
        for (int i = 0; i <= 4; ++i)
        {
            g.drawVerticalLine(juce::roundToInt(plot.getX() + plot.getWidth() * static_cast<float>(i) * 0.25f), plot.getY(), plot.getBottom());
            g.drawHorizontalLine(juce::roundToInt(plot.getY() + plot.getHeight() * static_cast<float>(i) * 0.25f), plot.getX(), plot.getRight());
        }
        juce::Path p;
        for (float x = plot.getX(); x <= plot.getRight(); x += 1.5f)
        {
            const float t = juce::jlimit(0.0f, 1.0f, ((x - plot.getX()) / plot.getWidth() - start()) / (1.0f - start()));
            const float y = plot.getBottom() - plot.getHeight() * std::pow(t * t * (3.0f - 2.0f * t), power());
            if (juce::exactlyEqual(x, plot.getX())) // not isEmpty(): that stays true until there is a line
                p.startNewSubPath(x, y);
            else
                p.lineTo(x, y);
        }
        g.setColour(juce::Colour(0xffb57bff));
        g.strokePath(p, juce::PathStrokeType(2.0f));
        p.lineTo(plot.getBottomRight());
        p.lineTo(plot.getBottomLeft());
        p.closeSubPath();
        g.setColour(juce::Colour(0xffb57bff).withAlpha(0.14f));
        g.fillPath(p);
    }

    void addHandles(std::vector<Handle>& handles) override
    {
        Handle h;
        h.name = "Sensitivity";
        h.colour = juce::Colour(0xfff4f6fa);
        h.readout = omni::text(value(IDs::spectralHarmonicSens), omni::Unit::percent);
        h.position = { plot.getX() + start() * plot.getWidth(), plot.getBottom() };
        h.params = { parameter(IDs::spectralHarmonicSens) };
        h.knob = sensitivityKnob;
        h.move = [this](juce::Point<float> p) { omni::set(parameter(IDs::spectralHarmonicSens), juce::jlimit(0.0f, 1.0f, 1.0f - (p.x - plot.getX()) / plot.getWidth() / 0.45f)); };
        handles.push_back(h);
        h.name = "Focus";
        h.colour = juce::Colour(0xffb57bff);
        h.readout = omni::text(value(IDs::spectralFocus), omni::Unit::percent);
        h.position = { plot.getX() + (start() + 0.5f * (1.0f - start())) * plot.getWidth(), plot.getBottom() - plot.getHeight() * std::pow(0.5f, power()) };
        h.params = { parameter(IDs::spectralFocus) };
        h.knob = focusKnob;
        h.move = [this](juce::Point<float> p)
        {
            const float height = juce::jlimit(0.01f, 0.99f, (plot.getBottom() - p.y) / plot.getHeight());
            omni::set(parameter(IDs::spectralFocus), juce::jlimit(0.0f, 1.0f, 1.0f - (std::log(height) / std::log(0.5f) - 1.0f) / 1.5f));
        };
        handles.push_back(h);
    }

private:
    OmniKnob *sensitivityKnob, *focusKnob;
};

/** How alike left and right have been, with the line where In-Phase ends */
class CorrelationGraph : public OmniGraph
{
public:
    CorrelationGraph(omni::State& s, TransientSplitEngine& e, OmniKnob* threshold) : OmniGraph(s), engine(e), knob(threshold) {}

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().withTrimmedLeft(62.0f).withTrimmedRight(8.0f).withTrimmedTop(10.0f).withTrimmedBottom(20.0f); }
    float yOf(float c) const { return juce::jmap(c, -1.0f, 1.0f, plot.getBottom(), plot.getY()); }

    void draw(juce::Graphics& g) override
    {
        const juce::Colour inPhase(0xff34d399), spatial(0xfff472b6);
        const float line = yOf(value(IDs::phaseSpatialThresh) * 2.0f - 1.0f);
        g.setColour(inPhase.withAlpha(0.07f));
        g.fillRect(plot.withBottom(line));
        g.setColour(spatial.withAlpha(0.07f));
        g.fillRect(plot.withTop(line));
        for (const auto& [v, n] : { std::pair(1.0f, "same"), std::pair(0.0f, "unrelated"), std::pair(-1.0f, "opposite") })
        {
            g.setColour(juce::Colour(0xff232b39));
            g.drawHorizontalLine(juce::roundToInt(yOf(v)), plot.getX(), plot.getRight());
            label(g, n, plot.getX() - 6.0f, yOf(v), juce::Justification::centredRight);
        }
        for (int second = 0; second <= 3; ++second)
            label(g, second == 0 ? juce::String("now") : "-" + juce::String(second) + " s", plot.getRight() - plot.getWidth() * static_cast<float>(second) / 3.0f + (second == 3 ? 2.0f : 0.0f),
                  plot.getBottom() + 10.0f, second == 3 ? juce::Justification::centredLeft : juce::Justification::centredRight);
        const auto& feed = engine.getDisplay();
        juce::Path p;
        const int columns = juce::jmax(1, juce::roundToInt(plot.getWidth() / 2.0f));
        for (int i = 0; i <= columns; ++i)
        {
            const int age = static_cast<int>(static_cast<float>(columns - i) / static_cast<float>(columns) * static_cast<float>(3.0 * DisplayFeed::framesPerSecond));
            const juce::Point<float> at(plot.getX() + static_cast<float>(i) / static_cast<float>(columns) * plot.getWidth(), yOf(feed.getHistory(DisplayFeed::Correlation, age)));
            if (i == 0)
                p.startNewSubPath(at);
            else
                p.lineTo(at);
        }
        g.setColour(juce::Colours::white.withAlpha(0.9f));
        g.strokePath(p, juce::PathStrokeType(1.6f));
        label(g, "In-Phase", plot.getX() + 10.0f, juce::jmax(plot.getY() + 9.0f, line - 12.0f), juce::Justification::centredLeft, inPhase);
        label(g, "Spatial", plot.getX() + 10.0f, juce::jmin(plot.getBottom() - 9.0f, line + 12.0f), juce::Justification::centredLeft, spatial);
    }

    void addHandles(std::vector<Handle>& handles) override
    {
        Handle h;
        h.name = "Threshold";
        h.colour = juce::Colour(0xfff4f6fa);
        h.shape = Handle::acrossLine;
        h.readout = omni::text(value(IDs::phaseSpatialThresh), omni::Unit::percent);
        h.position = { plot.getX(), yOf(value(IDs::phaseSpatialThresh) * 2.0f - 1.0f) };
        h.params = { parameter(IDs::phaseSpatialThresh) };
        h.knob = knob;
        h.move = [this](juce::Point<float> p) { omni::set(parameter(IDs::phaseSpatialThresh), juce::jmap(p.y, plot.getBottom(), plot.getY(), 0.0f, 1.0f)); };
        handles.push_back(h);
    }

private:
    TransientSplitEngine& engine;
    OmniKnob* knob;
};
