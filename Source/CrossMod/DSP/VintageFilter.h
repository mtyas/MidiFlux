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
        if (currentResonance > 0.95f && std::abs(s1) < 1e-6f && std::abs(s2) < 1e-6f)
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

