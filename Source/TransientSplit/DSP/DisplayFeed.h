#pragma once

#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <vector>

/** What the audio engine shows to the editor: levels, a few seconds of history and the latest sound.

    The audio thread only writes and the editor only reads, all through atomics, so neither ever waits.
    While no editor is open nothing is written at all. */
class DisplayFeed
{
public:
    enum Lane { Input = 0, Attack, Body, Loud, Quiet, LoudLevel, Correlation, numLanes };
    enum Sound { Left = 0, Right, Harmonic, Noise, numSounds };

    static constexpr int historyLength = 1024;
    static constexpr int soundLength = 4096;
    static constexpr double framesPerSecond = 187.5;
    static constexpr int numSplits = 17; // as in the slots' source menu; 0 is not used
    static constexpr int numSlots = 8;

    void prepare(double sampleRate) noexcept
    {
        rate.store(sampleRate, std::memory_order_relaxed);
        frameSamples = std::max(1, static_cast<int>(std::lround(sampleRate / framesPerSecond)));
        framePos = 0;
        frame.fill(0.0f);
    }

    // Editor -----------------------------------------------------------------------------------------

    void addViewer(int change) noexcept { viewers.fetch_add(change); }
    double getSampleRate() const noexcept { return rate.load(std::memory_order_relaxed); }

    /** Call about 30 times a second: levels fall back to nothing when the host stops calling the plugin */
    void editorTick() noexcept
    {
        const auto now = blocks.load(std::memory_order_relaxed);
        idleTicks = now == lastBlocks ? idleTicks + 1 : 0;
        lastBlocks = now;
    }

    void setBpm(double bpm) noexcept { tempo.store(bpm > 20.0 ? bpm : 120.0, std::memory_order_relaxed); }
    double getBpm() const noexcept { return tempo.load(std::memory_order_relaxed); }

    bool isRunning() const noexcept { return idleTicks < 6; }

    float getSplitLevel(int split) const noexcept { return isRunning() ? splitLevels[static_cast<size_t>(split)].load(std::memory_order_relaxed) : 0.0f; }
    float getSlotIn(int slot) const noexcept { return isRunning() ? slotIn[static_cast<size_t>(slot)].load(std::memory_order_relaxed) : 0.0f; }
    float getSlotOut(int slot) const noexcept { return isRunning() ? slotOut[static_cast<size_t>(slot)].load(std::memory_order_relaxed) : 0.0f; }

    /** age: 0 is the newest value, historyLength - 1 the oldest */
    float getHistory(Lane lane, int age) const noexcept
    {
        const int pos = (historyPos.load(std::memory_order_acquire) - 1 - age + 2 * historyLength) % historyLength;
        return history[static_cast<size_t>(lane)][static_cast<size_t>(pos)].load(std::memory_order_relaxed);
    }

    /** The latest samples, the newest last */
    void getSound(Sound sound, std::vector<float>& out, int length) const
    {
        length = std::min(length, soundLength);
        out.resize(static_cast<size_t>(length));
        const int start = soundPos.load(std::memory_order_acquire) - length + soundLength;
        for (int i = 0; i < length; ++i)
            out[static_cast<size_t>(i)] = sounds[static_cast<size_t>(sound)][static_cast<size_t>((start + i) % soundLength)].load(std::memory_order_relaxed);
    }

    // Audio thread -----------------------------------------------------------------------------------

    bool isWatched() const noexcept { return viewers.load(std::memory_order_relaxed) > 0; }

    void beginBlock(int numSamples) noexcept
    {
        blocks.fetch_add(1, std::memory_order_relaxed);
        fall = static_cast<float>(std::exp(-numSamples / (0.18 * rate.load(std::memory_order_relaxed))));
    }

    static float peak(const float* left, const float* right, int numSamples) noexcept
    {
        float p = 0.0f;
        for (int i = 0; i < numSamples; ++i)
            p = std::max(p, std::max(std::abs(left[i]), std::abs(right[i])));
        return p;
    }

    void setSplit(int split, float level) noexcept { follow(splitLevels[static_cast<size_t>(split)], level); }
    void setSlotIn(int slot, float level) noexcept { follow(slotIn[static_cast<size_t>(slot)], level); }
    void setSlotOut(int slot, float level) noexcept { follow(slotOut[static_cast<size_t>(slot)], level); }

    void addSound(const float* left, const float* right, const float* harmonic, const float* noise, int numSamples) noexcept
    {
        const float* const from[numSounds] = { left, right, harmonic, noise };
        const int start = soundPos.load(std::memory_order_relaxed);
        for (size_t s = 0; s < numSounds; ++s)
            for (int i = 0; i < numSamples; ++i)
                sounds[s][static_cast<size_t>((start + i) % soundLength)].store(from[s][i], std::memory_order_relaxed);
        soundPos.store((start + numSamples) % soundLength, std::memory_order_release);
    }

    /** Loudest value of each lane in this block (for Correlation: the latest one) */
    void addHistory(const std::array<float, numLanes>& values, int numSamples) noexcept
    {
        for (size_t i = 0; i < numLanes; ++i)
            frame[i] = i == Correlation ? values[i] : std::max(frame[i], values[i]);
        framePos += numSamples;
        while (framePos >= frameSamples)
        {
            framePos -= frameSamples;
            const int pos = historyPos.load(std::memory_order_relaxed);
            for (size_t i = 0; i < numLanes; ++i)
                history[i][static_cast<size_t>(pos)].store(frame[i], std::memory_order_relaxed);
            historyPos.store((pos + 1) % historyLength, std::memory_order_release);
            if (framePos < frameSamples)
                frame.fill(0.0f);
        }
    }

private:
    void follow(std::atomic<float>& level, float now) const noexcept
    {
        level.store(std::max(now, level.load(std::memory_order_relaxed) * fall), std::memory_order_relaxed);
    }

    std::atomic<int> viewers { 0 };
    std::atomic<double> rate { 48000.0 }, tempo { 120.0 };
    std::atomic<unsigned> blocks { 0 };
    unsigned lastBlocks = 0;
    int idleTicks = 100;
    float fall = 0.9f;

    std::array<std::atomic<float>, numSplits> splitLevels {};
    std::array<std::atomic<float>, numSlots> slotIn {}, slotOut {};

    int frameSamples = 256, framePos = 0;
    std::array<float, numLanes> frame {};
    std::array<std::array<std::atomic<float>, historyLength>, numLanes> history {};
    std::atomic<int> historyPos { 0 };

    std::array<std::array<std::atomic<float>, soundLength>, numSounds> sounds {};
    std::atomic<int> soundPos { 0 };
};
