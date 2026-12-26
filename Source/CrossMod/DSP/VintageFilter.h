#pragma once

#include <cmath>
#include <complex>
#include <algorithm>
#include <vector>
#include "../Parameters/ParameterIDs.h"

class VintageFilter
{
public:
    VintageFilter() = default;

    static inline float fast_tanh(float x) noexcept
    {
        if (x < -3.0f) return -1.0f;
        if (x > 3.0f) return 1.0f;
        float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    static inline float fast_tan(float x) noexcept
    {
        // 6th order Horner polynomial for tan(x) on [0, 0.85] (error < 0.03%)
        float x2 = x * x;
        return x * (1.0f + x2 * (0.3333333f + x2 * (0.1333333f + 0.0539683f * x2)));
    }

    static inline float soft_saturate_state(float s, float limit = 3.0f) noexcept
    {
        float invLimit = 1.0f / limit;
        return fast_tanh(s * invLimit) * limit;
    }

    void setSampleRate(double newSampleRate)
    {
        sampleRate = std::max(1.0, newSampleRate);
        coefficientsValid = false;
        combBuffer.assign((size_t) (sampleRate / lowestComb) + 4, 0.0f);
        reset();
    }

    void reset()
    {
        s1 = 0.0f;
        s2 = 0.0f;
        s3 = 0.0f;
        s4 = 0.0f;
        lastU = 0.0f;
        combWrite = 0;
        combDamping = 0.0f;
        std::fill(combBuffer.begin(), combBuffer.end(), 0.0f);
        for (auto& formant : formants)
            formant.s1 = formant.s2 = 0.0f;
    }

    void setModel(FilterModel newModel)
    {
        if (newModel != model)
        {
            model = newModel;
            coefficientsValid = false;
            reset();
        }
    }

    void excite() noexcept
    {
        if (std::abs(s1) < 1e-6f && std::abs(s2) < 1e-6f)
            s1 = 1e-4f;
    }

    static constexpr int numModels = 9;
    /** The models that whistle by themselves, from this resonance on */
    static bool sings(FilterModel m) noexcept { return m >= FilterModel::Transistor; }
    static constexpr float singsFrom = 0.88f;

    void setParameters(float cutoffHz, float resonance, FilterType type, float drive)
    {
        float maxCutoff = std::min(18500.0f, (float)(sampleRate * 0.42));
        const float newCutoff = std::clamp(cutoffHz, 15.0f, maxCutoff);
        const float newResonance = std::clamp(resonance, 0.0f, 0.995f);
        if (newCutoff != currentCutoff || newResonance != currentResonance)
        {
            currentCutoff = newCutoff;
            currentResonance = newResonance;
            coefficientsValid = false;
        }
        currentType = type;
        currentDrive = std::clamp(drive, 0.0f, 1.0f);
        if (currentResonance > (sings(model) ? 0.8f : 0.95f) && std::abs(s1) < 1e-6f && std::abs(s2) < 1e-6f)
        {
            s1 = 1e-4f;
        }
    }


    inline float processSample(float input)
    {
        if (!std::isfinite(input))
            input = 0.0f;

        // Auto-heal if states ever corrupt
        if (!std::isfinite(s1) || !std::isfinite(s2) || !std::isfinite(s3) || !std::isfinite(s4))
        {
            reset();
        }

        // 1. Analog Input Saturation / Drive (silky fast_tanh)
        float driveGain = 1.0f + currentDrive * 2.5f;
        float drivenInput = fast_tanh(input * driveGain);

        if (!coefficientsValid)
            updateCoefficients();

        switch (model)
        {
            case FilterModel::Ladder: return processLadder(drivenInput);
            case FilterModel::Comb:   return processComb(drivenInput);
            case FilterModel::Vowel:  return processVowel(drivenInput);
            case FilterModel::Transistor: return processTransistor(input * driveGain);
            case FilterModel::Diode:      return processDiode(input * driveGain);
            case FilterModel::Cascade:    return processCascade(input * driveGain);
            case FilterModel::Screamer:   return processScreamer(input * driveGain);
            case FilterModel::Classic:
            case FilterModel::Notch:  break;
        }

        float stage1Output = 0.0f;
        float stage2Output = 0.0f;

        // Run 2 sub-steps of SVF integration
        for (int step = 0; step < 2; ++step)
        {
            // Stage 1 (2-pole SVF)
            float hp1 = (drivenInput - (k + g) * s1 - s2) / denom1;
            float bp1 = g * hp1 + s1;
            float lp1 = g * bp1 + s2;
            s1 = g * hp1 + bp1;
            s2 = g * bp1 + lp1;

            // Smooth C2 continuous saturation inside integrator loop (no click / pop)
            s1 = soft_saturate_state(s1, 3.0f);
            s2 = soft_saturate_state(s2, 3.0f);
            bp1 = fast_tanh(bp1);
            lp1 = fast_tanh(lp1);

            switch (currentType)
            {
                case FilterType::Lowpass12:  stage1Output = lp1; break;
                case FilterType::Bandpass12: stage1Output = bp1; break;
                case FilterType::Highpass12: stage1Output = hp1; break;
                case FilterType::Lowpass24:  stage1Output = lp1; break;
            }
            if (model == FilterModel::Notch)
                stage1Output = hp1 + lp1;

            else if (currentType == FilterType::Lowpass24)
            {
                // Stage 2 (Second 2-pole stage for 24dB cascade)
                float hp2 = (stage1Output - (k2 + g) * s3 - s4) / denom2;
                float bp2 = g * hp2 + s3;
                float lp2 = g * bp2 + s4;
                s3 = g * hp2 + bp2;
                s4 = g * bp2 + lp2;

                s3 = soft_saturate_state(s3, 3.0f);
                s4 = soft_saturate_state(s4, 3.0f);
                bp2 = fast_tanh(bp2);
                lp2 = fast_tanh(lp2);

                stage2Output = lp2;
            }
        }

        float finalOut = (currentType == FilterType::Lowpass24 && model == FilterModel::Classic) ? stage2Output : stage1Output;
        return std::isfinite(finalOut) ? finalOut : 0.0f;
    }

    /** How loud a quiet tone of this pitch leaves the filter, 1 = unchanged. For the picture of the filter */
    static float getResponse(FilterModel model, FilterType type, float cutoff, float resonance, double sampleRate, float hz)
    {
        using Complex = std::complex<double>;
        constexpr double pi = 3.141592653589793;
        const double c = std::clamp(cutoff, 15.0f, std::min(18500.0f, (float) (sampleRate * 0.42)));
        const double r = std::clamp(resonance, 0.0f, 0.995f);
        if (model == FilterModel::Comb)
        {
            const Complex z = std::polar(1.0, -2.0 * pi * hz / sampleRate);
            const double damping = type == FilterType::Lowpass24 ? 0.45 : type == FilterType::Lowpass12 ? 0.75 : 1.0;
            const double amount = 0.3 + 0.68 * r;
            const Complex echo = (type == FilterType::Highpass12 ? -damping : damping) * std::polar(1.0, -2.0 * pi * hz / std::max(c, (double) lowestComb))
                                 / (1.0 - (1.0 - damping) * z);
            return (float) std::abs((1.0 - 0.45 * amount) / (1.0 - amount * echo));
        }
        if (model == FilterModel::Vowel)
        {
            Formant tones[3];
            setVowel(tones, (float) c, (float) r, (float) sampleRate);
            Complex sum = 0.0;
            for (const auto& f : tones)
            {
                const Complex s(0.0, std::tan(pi * std::min(hz / sampleRate, 0.49)) / f.g);
                sum += s * (double) (f.k * f.level) / (s * s + (double) f.k * s + 1.0);
            }
            return (float) (1.6 * std::abs(sum));
        }
        const Complex s(0.0, std::tan(pi * hz / (2.0 * sampleRate)) / std::tan(std::clamp(pi * c / (2.0 * sampleRate), 0.0001, 0.85)));
        if (model == FilterModel::Ladder)
        {
            const Complex p = 1.0 + s;
            const double feedback = 4.2 * r;
            const Complex all = (1.0 + 0.35 * feedback) / (p * p * p * p + feedback);
            switch (type)
            {
                case FilterType::Lowpass24:  return (float) std::abs(all);
                case FilterType::Lowpass12:  return (float) std::abs(all * p * p);
                case FilterType::Bandpass12: return (float) std::abs(2.0 * all * p * p * s);
                case FilterType::Highpass12: return (float) std::abs(all * p * p * s * s);
            }
        }
        if (model == FilterModel::Transistor || model == FilterModel::Cascade)
        {
            // Just over the edge of whistling a linear filter has no level to show: the picture stops short of it
            const double feedback = std::min(3.9, 4.0 * r / singsFrom);
            const Complex p = 1.0 + s, all = (model == FilterModel::Cascade ? 1.0 + 0.6 * feedback : (double) makeUp(model, type, (float) feedback)) / (p * p * p * p + feedback);
            switch (type)
            {
                case FilterType::Lowpass24:  return (float) std::abs(all);
                case FilterType::Lowpass12:  return (float) std::abs(all * p * p);
                case FilterType::Bandpass12: return (float) std::abs(2.0 * all * p * p * s);
                case FilterType::Highpass12: return (float) std::abs(all * p * p * s * s);
            }
        }
        if (model == FilterModel::Diode)
        {
            const Complex w = s * (double) diodeTune;
            const Complex b4 = 0.5 / (w + 1.0), b3 = 0.5 / (w + 1.0 - 0.5 * b4), b2 = 0.5 / (w + 1.0 - 0.5 * b3), y1 = 1.0 / (w + 1.0 - b2);
            const Complex y2 = b2 * y1, y3 = b3 * y2, y4 = b4 * y3;
            const double feedback = diodeEdge * std::min(0.975, r / singsFrom);
            const Complex u = (double) makeUp(model, type, (float) feedback) / (1.0 + feedback * y4);
            return (float) std::abs(u * diodeOutput(type, Complex(1.0), y1, y2, y3, y4));
        }
        if (model == FilterModel::Screamer)
        {
            const Complex all = 1.0 / (s * s + 2.0 * (1.0 - std::min(0.975, r / singsFrom)) * s + 1.0);
            switch (type)
            {
                case FilterType::Lowpass24:  return (float) std::abs(all / (s * s + (double) k2 * s + 1.0));
                case FilterType::Lowpass12:  return (float) std::abs(all);
                case FilterType::Bandpass12: return (float) std::abs(s * all);
                case FilterType::Highpass12: return (float) std::abs(s * s * all);
            }
        }
        const Complex below = 1.0 / (s * s + 2.0 * (1.0 - r) * s + 1.0);
        if (model == FilterModel::Notch)
            return (float) std::abs((s * s + 1.0) * below);
        switch (type)
        {
            case FilterType::Lowpass24:  return (float) std::abs(below / (s * s + (double) k2 * s + 1.0));
            case FilterType::Lowpass12:  return (float) std::abs(below);
            case FilterType::Bandpass12: return (float) std::abs(s * below);
            case FilterType::Highpass12: return (float) std::abs(s * s * below);
        }
        return 1.0f;
    }

private:
    struct Formant { float g = 0.0f, k = 1.0f, scale = 1.0f, level = 0.0f, s1 = 0.0f, s2 = 0.0f; };

    /** Four poles in a row with feedback around all of them */
    float processLadder(float input) noexcept
    {
        const float G = g / (1.0f + g);
        const float feedback = 4.2f * currentResonance;
        const float scale = 1.0f / (1.0f + feedback * G * G * G * G);
        // Part of the bass that feedback takes away is given back
        const float x = input * (1.0f + 0.35f * feedback);
        float out = 0.0f;
        for (int step = 0; step < 2; ++step)
        {
            const float inv = 1.0f / (1.0f + g);
            const float held = ((s1 * G + s2) * G + s3) * G * inv + s4 * inv;
            const float u = fast_tanh((x - feedback * held) * scale);
            const auto pole = [G](float in, float& state)
            {
                const float v = (in - state) * G;
                const float y = v + state;
                state = y + v;
                return y;
            };
            const float y1 = pole(u, s1), y2 = pole(y1, s2), y3 = pole(y2, s3), y4 = pole(y3, s4);
            switch (currentType)
            {
                case FilterType::Lowpass24:  out = y4; break;
                case FilterType::Lowpass12:  out = y2; break;
                case FilterType::Bandpass12: out = 2.0f * (y1 - y2); break;
                case FilterType::Highpass12: out = u - 2.0f * y1 + y2; break;
            }
        }
        return std::isfinite(out) ? out : 0.0f;
    }

    /** tanh(x) / x: how much a saturating stage still passes at this level */
    static float saturation(float x) noexcept
    {
        const float a = std::min(x * x, 40.0f);
        return ((a + 105.0f) * a + 945.0f) / ((15.0f * a + 420.0f) * a + 945.0f);
    }

    static float finiteOr0(float x) noexcept { return std::isfinite(x) ? x : 0.0f; }

    // The three below solve their feedback without a delay, so that they whistle at the cutoff wherever it is. How far
    // each stage saturates is taken from the sample before, which keeps the equations linear.

    /** The transistor ladder: every stage saturates on its way in and on its way out */
    float processTransistor(float input) noexcept
    {
        const float feedback = 4.0f * currentResonance / singsFrom;
        const float x = input * 0.7f, f = g;
        float out = 0.0f;
        for (int step = 0; step < 2; ++step)
        {
            const float t0 = saturation(x - feedback * s4), t1 = saturation(s1), t2 = saturation(s2), t3 = saturation(s3), t4 = saturation(s4);
            const float g0 = 1.0f / (1.0f + f * t1), g1 = 1.0f / (1.0f + f * t2), g2 = 1.0f / (1.0f + f * t3), g3 = 1.0f / (1.0f + f * t4);
            const float f3 = f * t3 * g3, f2 = f * t2 * g2 * f3, f1 = f * t1 * g1 * f2, f0 = f * t0 * g0 * f1;
            const float y4 = (g3 * s4 + f3 * g2 * s3 + f2 * g1 * s2 + f1 * g0 * s1 + f0 * x) / (1.0f + feedback * f0);
            const float u = t0 * (x - feedback * y4);
            const float y1 = t1 * g0 * (s1 + f * u), y2 = t2 * g1 * (s2 + f * y1), y3 = t3 * g2 * (s3 + f * y2), last = t4 * y4;
            s1 += 2.0f * f * (u - y1);
            s2 += 2.0f * f * (y1 - y2);
            s3 += 2.0f * f * (y2 - y3);
            s4 += 2.0f * f * (y3 - last);
            switch (currentType)
            {
                case FilterType::Lowpass24:  out = last; break;
                case FilterType::Lowpass12:  out = y2; break;
                case FilterType::Bandpass12: out = 2.0f * (y1 - y2); break;
                case FilterType::Highpass12: out = u - 2.0f * y1 + y2; break;
            }
        }
        return finiteOr0(fast_tanh(out * makeUp(FilterModel::Transistor, currentType, feedback) * 0.6f) * 2.4f);
    }

    /** What each type takes from the diode ladder. The current through each diode is the voltage between its ends */
    template <typename T>
    static T diodeOutput(FilterType type, T u, T y1, T y2, T y3, T y4) noexcept
    {
        const T i1 = y1 - y2, i2 = y2 - y3, i3 = y3 - y4;
        switch (type)
        {
            case FilterType::Lowpass24:  return y4;
            case FilterType::Lowpass12:  return i2;
            case FilterType::Bandpass12: return (i1 - i3) * T(1.5f);
            case FilterType::Highpass12: return u - i1 - (i1 - i2) * T(2.0f / 3.0f);
        }
        return y4;
    }

    /** The diode ladder: its stages load each other, so the slope is gentle at first and the resonance sharp and nasal */
    float processDiode(float input) noexcept
    {
        const float feedback = (float) diodeEdge * currentResonance / singsFrom;
        const float x = input * 0.7f, f = g / diodeTune, h = 0.5f * f;
        float out = 0.0f;
        for (int step = 0; step < 2; ++step)
        {
            const float t0 = saturation(x - feedback * s4), t1 = saturation(s1 - s2), t2 = saturation(s2 - s3), t3 = saturation(s3 - s4), t4 = saturation(s4);
            const float d4 = 1.0f / (1.0f + h * (t3 + t4)), b4 = h * t3 * d4, a4 = s4 * d4;
            const float d3 = 1.0f / (1.0f + h * (t2 + t3 - t3 * b4)), b3 = h * t2 * d3, a3 = (s3 + h * t3 * a4) * d3;
            const float d2 = 1.0f / (1.0f + h * (t1 + t2 - t2 * b3)), b2 = h * t1 * d2, a2 = (s2 + h * t2 * a3) * d2;
            const float d1 = 1.0f / (1.0f + f * t1 * (1.0f - b2)), b1 = f * t0 * d1, a1 = (s1 + f * t1 * a2) * d1;
            const float rest = a4 + b4 * (a3 + b3 * (a2 + b2 * a1));
            const float u = (x - feedback * rest) / (1.0f + feedback * b4 * b3 * b2 * b1);
            const float y1 = a1 + b1 * u, y2 = a2 + b2 * y1, y3 = a3 + b3 * y2, y4 = a4 + b4 * y3;
            s1 = 2.0f * y1 - s1;
            s2 = 2.0f * y2 - s2;
            s3 = 2.0f * y3 - s3;
            s4 = 2.0f * y4 - s4;
            out = diodeOutput(currentType, t0 * u, y1, y2, y3, y4);
        }
        return finiteOr0(fast_tanh(out * makeUp(FilterModel::Diode, currentType, feedback) * 0.6f) * 2.4f);
    }

    /** Four transconductance stages: each saturates only on how fast it has to move, so the sound stays clean */
    float processCascade(float input) noexcept
    {
        const float feedback = 4.0f * currentResonance / singsFrom;
        const float x = input * 0.6f * (1.0f + 0.6f * feedback), f = g;
        float out = 0.0f;
        for (int step = 0; step < 2; ++step)
        {
            // Only the feedback path is limited, which holds the whistle at one level
            const float held = feedback * saturation(s4 * 2.0f);
            const float f1 = f * saturation(0.5f * (lastU - s1)), f2 = f * saturation(0.5f * (s1 - s2)), f3 = f * saturation(0.5f * (s2 - s3)), f4 = f * saturation(0.5f * (s3 - s4));
            const float d1 = 1.0f / (1.0f + f1), d2 = 1.0f / (1.0f + f2), d3 = 1.0f / (1.0f + f3), d4 = 1.0f / (1.0f + f4);
            const float rest = d4 * (s4 + f4 * d3 * (s3 + f3 * d2 * (s2 + f2 * d1 * s1)));
            const float u = (x - held * rest) / (1.0f + held * f1 * f2 * f3 * f4 * d1 * d2 * d3 * d4);
            const float y1 = d1 * (s1 + f1 * u), y2 = d2 * (s2 + f2 * y1), y3 = d3 * (s3 + f3 * y2), y4 = d4 * (s4 + f4 * y3);
            lastU = u;
            s1 = 2.0f * y1 - s1;
            s2 = 2.0f * y2 - s2;
            s3 = 2.0f * y3 - s3;
            s4 = 2.0f * y4 - s4;
            switch (currentType)
            {
                case FilterType::Lowpass24:  out = y4; break;
                case FilterType::Lowpass12:  out = y2; break;
                case FilterType::Bandpass12: out = 2.0f * (y1 - y2); break;
                case FilterType::Highpass12: out = u - 2.0f * y1 + y2; break;
            }
        }
        return finiteOr0(fast_tanh(out * 0.6f) * 2.78f);
    }

    /** Two stages whose positive feedback runs through a pair of diodes: past the edge it does not settle, it growls */
    float processScreamer(float input) noexcept
    {
        const float push = 2.0f * currentResonance / singsFrom;
        const float x = fast_tanh(input * 0.8f) * 1.1f, f = g;
        float out = 0.0f;
        for (int step = 0; step < 2; ++step)
        {
            const float level = s1 > 0.0f ? s1 * 1.5f : s1 * 1.9f; // the two diodes are never quite alike
            const float damping = 2.0f - push * saturation(level);
            const float hp = (x - (damping + f) * s1 - s2) / (1.0f + f * (damping + f));
            const float bp = f * hp + s1, lp = f * bp + s2;
            s1 = std::clamp(f * hp + bp, -8.0f, 8.0f);
            s2 = std::clamp(f * bp + lp, -8.0f, 8.0f);
            switch (currentType)
            {
                case FilterType::Lowpass12:  out = lp; break;
                case FilterType::Bandpass12: out = bp; break;
                case FilterType::Highpass12: out = hp; break;
                case FilterType::Lowpass24:
                {
                    const float hp2 = (lp - (k2 + f) * s3 - s4) / (1.0f + f * (k2 + f));
                    const float bp2 = f * hp2 + s3, lp2 = f * bp2 + s4;
                    s3 = f * hp2 + bp2;
                    s4 = f * bp2 + lp2;
                    out = lp2;
                    break;
                }
            }
        }
        return finiteOr0(fast_tanh(out * 0.7f) * 1.62f);
    }

    static constexpr float diodeTune = 0.70710678f; // where the diode ladder whistles, against one of its stages
    static constexpr double diodeEdge = 17.0; // the feedback it needs for that
    /** Resonance takes away bass, most of all behind the last stage. This gives back a part of it */
    static float makeUp(FilterModel m, FilterType type, float feedback) noexcept
    {
        const bool diode = m == FilterModel::Diode;
        const float part = type == FilterType::Lowpass24 ? (diode ? 0.25f : 0.2f) : type == FilterType::Lowpass12 ? (diode ? 0.05f : 0.08f) : 0.0f;
        return 1.0f + part * feedback;
    }
    float lastU = 0.0f;

    /** A tuned echo: CUTOFF is its pitch, RESONANCE how long it rings. The high-pass type inverts it,
        which leaves only odd harmonics; the low-pass types damp it like a string. */
    float processComb(float input) noexcept
    {
        const int size = (int) combBuffer.size();
        if (size < 8) return input;
        const float delay = std::clamp((float) sampleRate / std::max(currentCutoff, lowestComb), 1.0f, (float) (size - 3));
        const int whole = (int) delay;
        const float part = delay - (float) whole;
        const auto at = [&](int back) { const int i = combWrite - back; return combBuffer[(size_t) (i < 0 ? i + size : i)]; };
        float echo = at(whole) + (at(whole + 1) - at(whole)) * part;
        const float damping = currentType == FilterType::Lowpass24 ? 0.45f : currentType == FilterType::Lowpass12 ? 0.75f : 1.0f;
        combDamping += (echo - combDamping) * damping;
        echo = currentType == FilterType::Highpass12 ? -combDamping : combDamping;
        const float amount = 0.3f + 0.68f * currentResonance;
        const float out = input + echo * amount;
        combBuffer[(size_t) combWrite] = std::isfinite(out) ? fast_tanh(out * 0.5f) * 2.0f : 0.0f;
        combWrite = (combWrite + 1) % size;
        return std::isfinite(out) ? out * (1.0f - 0.45f * amount) : 0.0f;
    }

    /** Three resonances of the mouth. CUTOFF moves through U O A E I, RESONANCE makes them sharper */
    float processVowel(float input) noexcept
    {
        float out = 0.0f;
        for (auto& f : formants)
        {
            const float hp = (input - (f.k + f.g) * f.s1 - f.s2) * f.scale;
            const float bp = f.g * hp + f.s1;
            const float lp = f.g * bp + f.s2;
            f.s1 = f.g * hp + bp;
            f.s2 = f.g * bp + lp;
            out += bp * f.k * f.level;
        }
        return std::isfinite(out) ? 1.6f * out : 0.0f;
    }

    static void setVowel(Formant (&formants)[3], float cutoff, float resonance, float sampleRate) noexcept
    {
        static constexpr float tones[5][3] = { { 325, 700, 2530 }, { 450, 800, 2830 }, { 800, 1150, 2900 }, { 400, 1700, 2600 }, { 290, 2100, 3000 } };
        static constexpr float levels[5][3] = { { 1.0f, 0.4f, 0.10f }, { 1.0f, 0.5f, 0.12f }, { 1.0f, 0.6f, 0.2f }, { 1.0f, 0.5f, 0.35f }, { 1.0f, 0.45f, 0.4f } };
        const float place = std::clamp(std::log2(cutoff / 100.0f) / std::log2(80.0f), 0.0f, 1.0f) * 3.9999f;
        const int vowel = (int) place;
        const float part = place - (float) vowel;
        for (int i = 0; i < 3; ++i)
        {
            auto& f = formants[i];
            const float hz = tones[vowel][i] * std::pow(tones[vowel + 1][i] / tones[vowel][i], part);
            f.g = std::tan(3.14159265f * std::min(hz / sampleRate, 0.4f));
            f.k = 1.0f / (4.0f + 14.0f * resonance);
            f.scale = 1.0f / (1.0f + f.g * (f.k + f.g));
            f.level = levels[vowel][i] + (levels[vowel + 1][i] - levels[vowel][i]) * part;
        }
    }

    // Only recomputed when cutoff or resonance move, instead of on every sample
    void updateCoefficients() noexcept
    {
        // 2x internal oversampling for perfect stability under audio-rate modulation:
        // With 2x oversampling, effective sample rate is 2 * sampleRate
        // wd is always <= 0.85!
        float wd = 3.141592653589793f * currentCutoff / (float)(sampleRate * 2.0);
        wd = std::clamp(wd, 0.0001f, 0.85f);
        g = fast_tan(wd);

        // A whistling filter saturates its own stages, which slows them down. This puts the pitch back on the cutoff
        if (sings(model) && currentResonance > singsFrom)
        {
            const float over = (currentResonance - singsFrom) / (1.0f - singsFrom);
            float cents = 0.0f;
            switch (model)
            {
                case FilterModel::Transistor: cents = 43.0f * over * (1.2f - 0.2f * over) * std::max(0.0f, 1.0f - 2.7f * g); break;
                case FilterModel::Diode:      cents = 26.0f * over * (1.15f - 0.15f * over) * (1.0f - 4.6f * g); break;
                case FilterModel::Cascade:    cents = 54.0f * over * std::max(0.0f, 1.0f - 3.4f * g); break;
                case FilterModel::Screamer:   cents = over * (7.0f - 142.0f * g); break;
                default: break;
            }
            g *= 1.0f + cents * (5.7762e-4f + 1.668e-7f * cents);
        }

        // Resonance parameter (q factor / damping factor)
        // At resonance = 1.0, k -> 0.01 (clean self-oscillation with soft saturation)
        k = 2.0f * (1.0f - currentResonance);

        if (model == FilterModel::Vowel)
            setVowel(formants, currentCutoff, currentResonance, (float) sampleRate);

        denom1 = 1.0f + g * (k + g);
        denom2 = 1.0f + g * (k2 + g);
        coefficientsValid = true;
    }

    static constexpr float k2 = 1.41421356f;
    static constexpr float lowestComb = 24.0f; // Hz
    FilterModel model = FilterModel::Classic;
    std::vector<float> combBuffer;
    int combWrite = 0;
    float combDamping = 0.0f;
    Formant formants[3];

    bool coefficientsValid = false;
    float g = 0.0f;
    float k = 0.0f;
    float denom1 = 1.0f;
    float denom2 = 1.0f;

    double sampleRate = 44100.0;
    float currentCutoff = 1000.0f;
    float currentResonance = 0.1f;
    float currentDrive = 0.0f;
    FilterType currentType = FilterType::Lowpass24;

    float s1 = 0.0f;
    float s2 = 0.0f;
    float s3 = 0.0f;
    float s4 = 0.0f;
};

