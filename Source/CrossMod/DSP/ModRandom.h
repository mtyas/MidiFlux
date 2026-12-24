#pragma once

#include <cstdint>

/** Small seeded random source: no shared global state, so instances never affect each other and
    renders are repeatable. */
struct ModRandom
{
    void seed(uint32_t s) noexcept { state = s != 0 ? s : 1u; }

    /** Next value, -1 to 1 */
    float nextBipolar() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state) * (2.0f / 4294967296.0f) - 1.0f;
    }

private:
    uint32_t state = 0x9e3779b9u;
};
