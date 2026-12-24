#pragma once

#include <algorithm>
#include <array>
#include <cmath>

/** Up to 16 drawn values, played in time with the host */
class StepModulator
{
public:
    static constexpr int maxSteps = 16;

    void configure(int newLength, float newGlide, const std::array<float, (size_t) maxSteps>& newValues) noexcept
    {
        length = std::clamp(newLength, 1, maxSteps);
        glide = std::clamp(newGlide, 0.0f, 1.0f);
        values = newValues;
    }

    /** Call at the start of each block */
    void setClock(double samplesPerStep, bool hostPlaying, double stepsSinceStart) noexcept
    {
        increment = 1.0 / std::max(16.0, samplesPerStep);
        if (hostPlaying)
            position = stepsSinceStart;
    }

    void restart() noexcept { position = 0.0; }

    float next() noexcept
    {
        const double floored = std::floor(position);
        const int step = (int) (((long long) floored % length + length) % length);
        const float into = (float) (position - floored);
        const float value = values[(size_t) step];
        const float before = values[(size_t) ((step + length - 1) % length)];
        position += increment;
        // Always a short ramp, so that a step never clicks
        const float ramp = std::max(glide, (float) std::min(0.5, increment * 64.0));
        current = into >= ramp ? value : before + (value - before) * into / ramp;
        return current;
    }

    float getCurrent() const noexcept { return current; }

private:
    std::array<float, (size_t) maxSteps> values {};
    int length = maxSteps;
    float glide = 0.0f, current = 0.0f;
    double position = 0.0, increment = 1.0 / 6000.0;
};
