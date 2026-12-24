#pragma once

#include "SplitGraphs.h"
#include "EffectValues.h"

/** What an effect does to the sound, with its main controls as handles.

    The picture is not a drawing of what the effect should do: a copy of the real effect runs over a test sound each time a
    control changes. Filters show their response, compressors their curve, distortions their wave, echoes and reverbs their
    tail, and glitches four beats of a drum */
class EffectGraph : public OmniGraph
{
public:
    EffectGraph(omni::State& s, TransientSplitEngine& e, int slotIndex, const juce::String& idPrefix) : OmniGraph(s), engine(e), slot(slotIndex)
    {
        for (int i = 0; i < 5; ++i)
            settings[static_cast<size_t>(i)] = s.getParameter(idPrefix + "_p" + juce::String(i + 1));
        settings[5] = s.getParameter(idPrefix + "_mix");
        inLevel = s.getRawParameterValue(idPrefix + "_ingain");
    }

    void setEffect(EffectType t, juce::Colour c, std::array<OmniKnob*, 5> k)
    {
        type = t;
        colour = c;
        knobs = k;
        made = {};
        repaint();
    }

protected:
    juce::Rectangle<float> getPlotArea() const override { return getLocalBounds().toFloat().reduced(8.0f, 6.0f); }

    bool wantsRepaint() override
    {
        if (type == EffectType::Bypass)
            return false;
        Key now = key();
        if (getKind() == Kind::curve)
            now.live = engine.getDisplay().getSlotIn(slot);
        for (size_t i = 0; i < 6; ++i)
            now.moved[i] = static_cast<float>(modulated(static_cast<int>(i)));
        const bool changed = !(now == shown);
        shown = now;
        return changed || waiting;
    }

    void draw(juce::Graphics& g) override
    {
        run();
        grid(g);
        const auto stroke = [&](const std::vector<float>& ys, juce::Colour c, float width, bool fill)
        {
            if (ys.size() < 2)
                return;
            juce::Path p;
            for (size_t i = 0; i < ys.size(); ++i)
            {
                const juce::Point<float> at(plot.getX() + plot.getWidth() * static_cast<float>(i) / static_cast<float>(ys.size() - 1),
                                            juce::jlimit(plot.getY() - 4.0f, plot.getBottom() + 4.0f, plot.getBottom() - ys[i] * plot.getHeight()));
                if (i == 0)
                    p.startNewSubPath(at);
                else
                    p.lineTo(at);
            }
            if (fill)
            {
                auto area = p;
                area.lineTo(plot.getBottomRight().translated(0.0f, 8.0f));
                area.lineTo(plot.getBottomLeft().translated(0.0f, 8.0f));
                area.closeSubPath();
                g.setColour(c.withAlpha(0.16f));
                g.fillPath(area);
            }
            g.setColour(c);
            g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::curved));
        };
        const auto kind = getKind();
        stroke(before, juce::Colour(0xff64748b), 1.0f, kind == Kind::beats);
        stroke(second, colour.withAlpha(0.45f), 1.4f, false);
        stroke(after, colour, 1.8f, kind != Kind::wave && kind != Kind::sweep);

        if (kind == Kind::pitch)
        {
            const float x = plot.getX() + plot.getWidth() * setting(0);
            g.setColour(juce::Colour(0xff64748b));
            g.fillRoundedRectangle(plot.getCentreX() - 2.0f, plot.getY() + 14.0f, 4.0f, plot.getHeight() - 22.0f, 2.0f);
            g.setColour(colour.withAlpha(0.8f));
            g.fillRoundedRectangle(x - 2.0f, plot.getY() + 14.0f, 4.0f, plot.getHeight() - 22.0f, 2.0f);
            label(g, "in", plot.getCentreX(), plot.getY() + 6.0f, juce::Justification::centred);
        }
        if (kind == Kind::curve && !after.empty())
        {
            const float level = engine.getDisplay().getSlotIn(slot) * juce::Decibels::decibelsToGain(inLevel != nullptr ? inLevel->load() : 0.0f);
            if (level > 0.001f)
            {
                const float part = juce::jlimit(0.0f, 1.0f, (omni::toDb(level) + 60.0f) / 60.0f);
                const auto i = static_cast<size_t>(juce::roundToInt(part * static_cast<float>(after.size() - 1)));
                const juce::Point<float> at(plot.getX() + part * plot.getWidth(), plot.getBottom() - juce::jlimit(0.0f, 1.0f, after[i]) * plot.getHeight());
                g.setColour(juce::Colours::white);
                g.fillEllipse(juce::Rectangle<float>(6.0f, 6.0f).withCentre(at));
            }
        }
    }

    void addHandles(std::vector<Handle>& out) override
    {
        using T = EffectType;
        const int synced = isSynced() ? 4 : 0;
        const auto flat = [](float v) { return v; };
        const auto steep = [](float v) { return 1.0f - v; };
        switch (type)
        {
            case T::CompressorVCA:       line(out, 0, -40.0f, 0.0f); dot(out, -1, 1, 4, steep, 0.93f); break;
            case T::CompressorOpto:      line(out, 0, -10.0f, -50.0f); dot(out, -1, 1, 2, flat, 0.93f); break;
            case T::CompressorFET:       line(out, 0, -18.0f, -48.0f); dot(out, -1, 1, 4, steep, 0.93f); break;
            case T::Gate:                line(out, 0, -60.0f, 0.0f); dot(out, -1, 3, 4, flat, 0.05f); break;
            case T::EqualizerParametric: band(out, -1, 100.0, 0); band(out, 1, 0.0, 2, 3); band(out, -1, 8500.0, 4); break;
            case T::EqualizerGraphic:
            {
                static constexpr double hz[] = { 100.0, 350.0, 1200.0, 4000.0, 10000.0 };
                for (int i = 0; i < 5; ++i)
                    band(out, -1, hz[i], i);
                break;
            }
            case T::EqualizerTilt:       band(out, 1, 0.0, 4); band(out, -1, 9000.0, 0, 2); break;
            case T::FilterDualHPLP:      band(out, 2, 0.0, 3); band(out, 0, 0.0, 1); break;
            case T::FilterBandpass:      band(out, 0, 0.0, 1, 2); break;
            case T::DistortionHardClip:
            case T::DistortionWavefolder:
            case T::Overdrive:           dot(out, 1, 0, 2, flat); break;
            case T::DistortionTube:      dot(out, 3, 0, 1, flat); break;
            case T::FuzzGermanium:
            case T::FuzzOctave:          dot(out, 2, 0, 1, flat); break;
            case T::TapeSat:             dot(out, 1, 0, 4, flat); break;
            case T::Bitcrush:            dot(out, 1, 0, 3, flat); break;
            case T::PitchShifter:
            case T::FrequencyShifter:    dot(out, 0, 3, 1, flat); break;
            case T::GlitchReverse:       dot(out, synced, 3, 2, flat); break;
            case T::DelayStereo:
            case T::DelayPingPong:
            case T::DelayTapeEcho:
                if (synced == 0)
                    echo(out);
                else
                    dot(out, 4, 1, 3, flat);
                break;
            case T::ReverbShimmer:       dot(out, 0, 2, 3, flat); break;
            case T::ReverbSpring:        dot(out, 0, 1, 3, flat); break;
            case T::ReverbRoom:
            case T::ReverbHall:
            case T::ReverbPlate:         dot(out, 0, 1, 2, flat); break;
            case T::Bypass: break;
            case T::GlitchStutter:
            case T::GlitchTapeStop:
            case T::GlitchGranular:
            case T::ModulationTremolo:   dot(out, synced, 1, 2, flat); break;
            case T::ModulationChorus:
            case T::ModulationFlanger:
            case T::ModulationPhaser:    dot(out, synced, 1, 3, flat); break;
        }
    }

private:
    enum class Kind { none, response, curve, wave, tail, beats, sweep, pitch };

    struct Key
    {
        EffectType type = EffectType::Bypass;
        std::array<float, 6> values {}, moved {};
        double bpm = 0.0;
        float live = 0.0f;
        bool operator==(const Key& o) const { return type == o.type && values == o.values && moved == o.moved && bpm == o.bpm && std::abs(live - o.live) < 0.0005f; }
    };

    /** One copy of the effects for all pictures */
    struct Bench
    {
        Bench() { slot.prepare(rate, block); }
        EffectSlot slot;
    };

    Kind getKind() const
    {
        using T = EffectType;
        if (type == T::Bypass)                                                    return Kind::none;
        if (type <= T::Gate)                                                      return Kind::curve;
        if (type <= T::FilterBandpass)                                            return Kind::response;
        if (type <= T::Bitcrush)                                                  return Kind::wave;
        if (type <= T::GlitchGranular)                                            return Kind::beats;
        if (type == T::PitchShifter || type == T::FrequencyShifter)               return Kind::pitch;
        if (type <= T::ModulationTremolo)                                         return Kind::sweep;
        return Kind::tail;
    }

    float setting(int i) const { return settings[static_cast<size_t>(i)] != nullptr ? settings[static_cast<size_t>(i)]->getValue() : 0.0f; }
    bool isSynced() const { return omni::hasTempoSync(type) && setting(4) > 0.04f; }
    double seconds() const { return type >= EffectType::ReverbRoom ? 4.0 : 2.5; }

    double modulated(int i) const
    {
        const auto dest = static_cast<ModDest>(17 + slot * 6 + i);
        return omni::modulated(dest, setting(i), engine.getModEngine().getOffset(dest));
    }

    Key key() const
    {
        Key k;
        k.type = type;
        for (int i = 0; i < 6; ++i)
            k.values[static_cast<size_t>(i)] = setting(i);
        k.bpm = isSynced() ? engine.getDisplay().getBpm() : 120.0;
        return k;
    }

    // Handles ----------------------------------------------------------------------------------------

    Handle start(int x, int y, int wheel) const
    {
        Handle h;
        h.colour = colour;
        juce::StringArray names, values;
        for (const int i : { x, y })
            if (i >= 0)
            {
                names.add(EffectSlot::getParamInfoForType(type, i).name);
                values.add(omni::effectText(type, i, setting(i), setting(4)));
                h.params.push_back(settings[static_cast<size_t>(i)]);
            }
        h.name = names.joinIntoString(" / ");
        h.readout = values.joinIntoString("  /  ");
        if (wheel >= 0)
            h.wheel = settings[static_cast<size_t>(wheel)];
        h.knob = knobs[static_cast<size_t>(x >= 0 ? x : y)];
        h.hasLive = true;
        return h;
    }

    void put(int i, float v) const { if (i >= 0) settings[static_cast<size_t>(i)]->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v)); }

    /** Two settings, straight over the picture */
    void dot(std::vector<Handle>& out, int x, int y, int wheel, float (*turn)(float), float fixedX = 0.5f) const
    {
        auto h = start(x, y, wheel);
        const auto at = [&](double vx, double vy) { return juce::Point<float>(plot.getX() + plot.getWidth() * (x < 0 ? fixedX : static_cast<float>(vx)),
                                                                              plot.getBottom() - plot.getHeight() * turn(static_cast<float>(vy))); };
        h.position = at(x < 0 ? 0.0f : setting(x), setting(y));
        h.live = at(x < 0 ? 0.0 : modulated(x), modulated(y));
        h.move = [this, x, y, turn](juce::Point<float> p)
        {
            put(x, (p.x - plot.getX()) / plot.getWidth());
            put(y, turn((plot.getBottom() - p.y) / plot.getHeight()));
        };
        out.push_back(std::move(h));
    }

    /** A level on the curve pictures, which go from -60 to 0 dB */
    void line(std::vector<Handle>& out, int i, float low, float high) const
    {
        auto h = start(i, -1, -1);
        h.shape = Handle::uprightLine;
        h.colour = juce::Colour(0xfff4f6fa);
        const auto at = [&](double v) { return juce::Point<float>(plot.getX() + plot.getWidth() * (low + (high - low) * static_cast<float>(v) + 60.0f) / 60.0f, plot.getY()); };
        h.position = at(setting(i));
        h.live = at(modulated(i));
        h.move = [this, i, low, high](juce::Point<float> p) { put(i, ((p.x - plot.getX()) / plot.getWidth() * 60.0f - 60.0f - low) / (high - low)); };
        out.push_back(std::move(h));
    }

    /** A band on the response pictures: x is a frequency, y a gain in decibels or a resonance */
    void band(std::vector<Handle>& out, int x, double fixedHz, int y, int wheel = -1) const
    {
        auto h = start(x, y, wheel);
        const bool gain = omni::effectValue(type, y, 0.5).unit == omni::Unit::dB;
        const auto at = [&](double vx, double vy)
        {
            const double db = gain ? omni::effectValue(type, y, vy).value : vy * 20.0;
            return juce::Point<float>(omni::xOfHz(plot, x < 0 ? fixedHz : omni::effectValue(type, x, vx).value), plot.getCentreY() - static_cast<float>(db / 48.0) * plot.getHeight());
        };
        h.position = at(x < 0 ? 0.0f : setting(x), setting(y));
        h.live = at(x < 0 ? 0.0 : modulated(x), modulated(y));
        h.move = [this, x, y, gain](juce::Point<float> p)
        {
            if (x >= 0)
                put(x, static_cast<float>(omni::effectSetting(type, x, omni::hzOfX(plot, p.x))));
            const double db = (plot.getCentreY() - p.y) / plot.getHeight() * 48.0;
            put(y, static_cast<float>(gain ? omni::effectSetting(type, y, db) : db / 20.0));
        };
        out.push_back(std::move(h));
    }

    /** The first repeat of a delay: its time and how much comes back */
    void echo(std::vector<Handle>& out) const
    {
        auto h = start(0, 1, 3);
        const auto at = [&](double vx, double vy) { return juce::Point<float>(plot.getX() + plot.getWidth() * static_cast<float>(omni::effectValue(type, 0, vx).value / 1000.0 / seconds()),
                                                                              plot.getBottom() - plot.getHeight() * static_cast<float>(vy)); };
        h.position = at(setting(0), setting(1));
        h.live = at(modulated(0), modulated(1));
        h.move = [this](juce::Point<float> p)
        {
            put(0, static_cast<float>(omni::effectSetting(type, 0, (p.x - plot.getX()) / plot.getWidth() * seconds() * 1000.0)));
            put(1, (plot.getBottom() - p.y) / plot.getHeight());
        };
        out.push_back(std::move(h));
    }

    // The test sounds --------------------------------------------------------------------------------

    void run()
    {
        const auto wanted = key();
        const auto now = juce::Time::getMillisecondCounterHiRes();
        waiting = !(wanted == made) && now < nextRun;
        if (wanted == made || waiting)
            return;
        made = wanted;
        before.clear();
        after.clear();
        second.clear();

        auto& fx = bench->slot;
        fx.setHighQuality(false);
        fx.setType(type);
        fx.setBypassed(false);
        fx.setLevels(0.0f, 0.0f);
        fx.setBpm(wanted.bpm);
        fx.reset();
        if (auto* effect = fx.getActiveEffect())
            effect->reset();
        fx.setParameters(wanted.values[0], wanted.values[1], wanted.values[2], wanted.values[3], wanted.values[4], wanted.values[5]);
        switch (getKind())
        {
            case Kind::response: response(); break;
            case Kind::curve:    curve(); break;
            case Kind::wave:     wave(); break;
            case Kind::tail:     tail(); break;
            case Kind::beats:    beats(); break;
            case Kind::sweep:    sweep(); break;
            case Kind::pitch:
            case Kind::none:     break;
        }
        const auto took = juce::Time::getMillisecondCounterHiRes() - now;
        nextRun = now + took * 4.0; // never more than a quarter of the time
    }

    void process()
    {
        for (size_t i = 0; i < left.size(); i += static_cast<size_t>(block))
            bench->slot.process(left.data() + i, right.data() + i, static_cast<int>(std::min(left.size() - i, static_cast<size_t>(block))));
    }

    void clear(double length)
    {
        left.assign(static_cast<size_t>(length * rate), 0.0f);
        right = left;
    }

    static float loudest(const std::vector<float>& v, size_t from, size_t to)
    {
        float peak = 0.0f;
        for (size_t i = from; i < std::min(to, v.size()); ++i)
            peak = std::max(peak, std::abs(v[i]));
        return peak;
    }

    void response()
    {
        constexpr int size = 8192;
        left.assign(size, 0.0f);
        right = left;
        left[0] = right[0] = 0.01f; // quiet, so that drive stays out of the picture
        process();
        std::vector<float> bins(size * 2, 0.0f);
        std::copy(left.begin(), left.end(), bins.begin());
        fft.performFrequencyOnlyForwardTransform(bins.data());
        for (int i = 0; i <= 160; ++i)
        {
            const double bin = 20.0 * std::pow(1000.0, i / 160.0) * size / rate;
            const auto first = static_cast<size_t>(bin);
            const float part = static_cast<float>(bin - static_cast<double>(first));
            const float level = bins[first] * (1.0f - part) + bins[first + 1] * part;
            after.push_back(0.5f + omni::toDb(level * 100.0f) / 48.0f);
        }
    }

    void curve()
    {
        for (int step = 0; step <= 30; ++step)
        {
            const float level = juce::Decibels::decibelsToGain(-60.0f + static_cast<float>(step) * 2.0f, -100.0f);
            clear(0.13);
            for (size_t i = 0; i < left.size(); ++i)
                left[i] = right[i] = level * static_cast<float>(std::sin(static_cast<double>(i) * juce::MathConstants<double>::twoPi * 1000.0 / rate));
            if (auto* effect = bench->slot.getActiveEffect())
                effect->reset();
            process();
            before.push_back(static_cast<float>(step) / 30.0f);
            after.push_back((omni::toDb(loudest(left, left.size() - 480, left.size())) + 60.0f) / 60.0f);
        }
    }

    void wave()
    {
        clear(0.215);
        for (size_t i = 0; i < left.size(); ++i)
            left[i] = right[i] = 0.5f * static_cast<float>(std::sin(static_cast<double>(i) * juce::MathConstants<double>::twoPi * 200.0 / rate));
        const auto dry = left;
        process();
        const size_t from = left.size() - 480;
        const float size = std::max(0.6f, loudest(left, from, left.size())) * 2.2f;
        for (size_t i = from; i < left.size(); i += 2)
        {
            before.push_back(0.5f + dry[i] / size);
            after.push_back(0.5f + left[i] / size);
        }
    }

    void tail()
    {
        clear(seconds());
        for (size_t i = 0; i < 48; ++i)
            left[i] = right[i] = 0.7f * static_cast<float>(std::sin(static_cast<double>(i + 1) * juce::MathConstants<double>::twoPi * 1000.0 / rate));
        process();
        levels(left, 0, after, true);
        if (type == EffectType::DelayStereo || type == EffectType::DelayPingPong)
            levels(right, 0, second, true);
    }

    void beats()
    {
        const double bar = 240.0 / made.bpm;
        clear(bar * 2.0);
        const auto eighth = static_cast<size_t>(bar * rate / 8.0);
        for (size_t i = 0; i < left.size(); ++i)
        {
            const double t = static_cast<double>(i % eighth) / rate;
            left[i] = right[i] = static_cast<float>(((i / eighth) % 2 == 0 ? 0.8 : 0.4) * std::exp(-t / 0.06) * std::sin(t * 2600.0));
        }
        const auto dry = left;
        process();
        levels(dry, dry.size() / 2, before, false);
        levels(left, left.size() / 2, after, false);
    }

    void sweep()
    {
        const double beat = omni::syncBeats(made.values[4]);
        const double hz = beat > 0.0 ? made.bpm / 60.0 / beat : omni::effectValue(type, 0, made.values[0]).value;
        const bool tremolo = type == EffectType::ModulationTremolo;
        const double apart = type == EffectType::ModulationChorus ? made.values[2] * 0.5 : 0.25;
        if (tremolo)
        {
            clear(2.0);
            for (size_t i = 0; i < left.size(); ++i)
                left[i] = right[i] = 0.9f * static_cast<float>(std::sin(static_cast<double>(i) * juce::MathConstants<double>::twoPi * 1000.0 / rate));
            process();
            levels(left, 0, after, false);
            levels(right, 0, second, false);
            return;
        }
        for (int i = 0; i <= 240; ++i)
        {
            const double t = i / 240.0 * 2.0 * hz;
            const float depth = made.values[1] * 0.42f;
            after.push_back(0.5f + depth * static_cast<float>(std::sin(t * juce::MathConstants<double>::twoPi)));
            second.push_back(0.5f + depth * static_cast<float>(std::sin((t + apart) * juce::MathConstants<double>::twoPi)));
        }
    }

    void levels(const std::vector<float>& from, size_t first, std::vector<float>& to, bool decibels) const
    {
        constexpr size_t columns = 150;
        const size_t length = (from.size() - first) / columns;
        for (size_t c = 0; c < columns; ++c)
        {
            const float peak = loudest(from, first + c * length, first + (c + 1) * length);
            to.push_back(decibels ? juce::jlimit(0.0f, 1.0f, (omni::toDb(peak) + 60.0f) / 60.0f) : juce::jlimit(0.0f, 1.0f, peak));
        }
    }

    // ------------------------------------------------------------------------------------------------

    void grid(juce::Graphics& g) const
    {
        const auto upright = [&](float part) { g.drawVerticalLine(juce::roundToInt(plot.getX() + plot.getWidth() * part), plot.getY(), plot.getBottom()); };
        const auto across = [&](float part) { g.drawHorizontalLine(juce::roundToInt(plot.getBottom() - plot.getHeight() * part), plot.getX(), plot.getRight()); };
        g.setColour(juce::Colour(0xff1b212d));
        switch (getKind())
        {
            case Kind::response:
                for (const int hz : { 100, 1000, 10000 })
                    upright((omni::xOfHz(plot, hz) - plot.getX()) / plot.getWidth());
                for (const float y : { 0.25f, 0.5f, 0.75f })
                    across(y);
                label(g, "100", omni::xOfHz(plot, 100.0) + 3.0f, plot.getBottom() - 5.0f);
                label(g, "1k", omni::xOfHz(plot, 1000.0) + 3.0f, plot.getBottom() - 5.0f);
                label(g, "10k", omni::xOfHz(plot, 10000.0) + 3.0f, plot.getBottom() - 5.0f);
                break;
            case Kind::curve:
                for (int i = 1; i < 5; ++i)
                {
                    upright(static_cast<float>(i) * 0.2f);
                    across(static_cast<float>(i) * 0.2f);
                }
                label(g, "-60 dB in", plot.getX() + 2.0f, plot.getBottom() - 5.0f);
                break;
            case Kind::tail:
            {
                const int count = static_cast<int>(seconds());
                for (int i = 1; i <= count; ++i)
                {
                    g.setColour(juce::Colour(0xff1b212d));
                    upright(static_cast<float>(i / seconds()));
                    if (i < seconds())
                        label(g, juce::String(i) + " s", plot.getX() + plot.getWidth() * static_cast<float>(i / seconds()) + 3.0f, plot.getY() + 6.0f);
                }
                break;
            }
            case Kind::beats:
                for (int i = 1; i < 4; ++i)
                    upright(static_cast<float>(i) * 0.25f);
                break;
            case Kind::sweep:
                upright(0.5f);
                across(0.5f);
                g.setColour(juce::Colour(0xff1b212d));
                label(g, "1 s", plot.getCentreX() + 3.0f, plot.getBottom() - 5.0f);
                break;
            case Kind::pitch:
                for (int i = 0; i <= 4; ++i)
                    upright(static_cast<float>(i) * 0.25f);
                label(g, omni::effectText(type, 0, 0.0), plot.getX() + 2.0f, plot.getBottom() - 5.0f);
                label(g, omni::effectText(type, 0, 1.0), plot.getRight() - 2.0f, plot.getBottom() - 5.0f, juce::Justification::centredRight);
                break;
            case Kind::wave:
                across(0.5f);
                break;
            case Kind::none: break;
        }
    }

    static constexpr double rate = 48000.0;
    static constexpr int block = 512;

    TransientSplitEngine& engine;
    const int slot;
    EffectType type = EffectType::Bypass;
    juce::Colour colour;
    std::array<juce::RangedAudioParameter*, 6> settings {};
    std::atomic<float>* inLevel = nullptr;
    std::array<OmniKnob*, 5> knobs {};

    juce::SharedResourcePointer<Bench> bench;
    juce::dsp::FFT fft { 13 };
    Key made, shown;
    bool waiting = false;
    double nextRun = 0.0;
    std::vector<float> left, right, before, after, second;
};
