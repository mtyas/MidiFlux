#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

/** Turns the loudness of the plugin's audio input into a modulation source, 0 to 1, sample by sample */
class InputFollower
{
public:
    void prepare(double newSampleRate, int maxBlock)
    {
        sampleRate = newSampleRate;
        values.assign((size_t) std::max(maxBlock, 1), 0.0f);
        level = 0.0f;
        used = 0;
    }

    void configure(float sensitivityDb, float attackMs, float releaseMs) noexcept
    {
        gain = std::pow(10.0f, sensitivityDb / 20.0f);
        const auto coefficient = [this](float ms) { return 1.0f - std::exp(-1000.0f / (std::max(0.1f, ms) * (float) sampleRate)); };
        attack = coefficient(attackMs);
        release = coefficient(releaseMs);
    }

    /** Either channel may be missing. Call before the block is overwritten with the output. */
    void process(const float* left, const float* right, int numSamples) noexcept
    {
        if (right == nullptr) right = left;
        used = std::min(numSamples, (int) values.size());
        for (int i = 0; i < used; ++i)
        {
            float in = left != nullptr ? gain * std::max(std::abs(left[i]), std::abs(right[i])) : 0.0f;
            if (!(in < 1.0f)) in = in >= 1.0f ? 1.0f : 0.0f; // too loud, or not a number
            level += (in > level ? attack : release) * (in - level);
            values[(size_t) i] = level;
        }
        if (level < 1.0e-6f) level = 0.0f;
    }

    float at(int sample) const noexcept { return sample < used ? values[(size_t) std::max(0, sample)] : level; }
    float getLevel() const noexcept { return level; }

private:
    double sampleRate = 44100.0;
    std::vector<float> values;
    float gain = 1.0f, attack = 1.0f, release = 1.0f, level = 0.0f;
    int used = 0;
};
