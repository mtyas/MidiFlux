#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <memory>
#include <vector>
#include <algorithm>

/** The shapes of a drawn or loaded oscillator wave: up to 64 single cycles to morph between */
struct WaveFrames
{
    static constexpr int size = 2048;
    static constexpr int maxFrames = 64;
    using Frame = std::array<float, (size_t) size>;

    std::vector<Frame> frames;

    static WaveFrames getDefault()
    {
        WaveFrames w;
        for (int shape = 0; shape < 4; ++shape)
            w.frames.push_back(makeShape(shape));
        return w;
    }

    /** 0 sine, 1 triangle, 2 saw, 3 square, 4 pulse, 5 organ */
    static Frame makeShape(int shape)
    {
        Frame f;
        for (int i = 0; i < size; ++i)
        {
            const float p = (float) i / (float) size;
            const float angle = p * juce::MathConstants<float>::twoPi;
            f[(size_t) i] = shape == 0 ? std::sin(angle)
                          : shape == 1 ? (p < 0.25f ? 4.0f * p : p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f)
                          : shape == 2 ? 2.0f * p - 1.0f
                          : shape == 3 ? (p < 0.5f ? 1.0f : -1.0f)
                          : shape == 4 ? (p < 0.2f ? 1.0f : -1.0f)
                                       : (std::sin(angle) + 0.7f * std::sin(2.0f * angle) + 0.5f * std::sin(3.0f * angle) + 0.35f * std::sin(4.0f * angle)) / 2.0f;
        }
        return f;
    }

    /** A file of up to 2048 samples is one cycle; a longer one is a wavetable with 2048 samples per frame */
    static WaveFrames fromSamples(const std::vector<float>& samples)
    {
        WaveFrames w;
        const int count = (int) samples.size();
        if (count < 8)
            return w;
        const bool single = count < size * 2;
        const int available = single ? 1 : count / size;
        const int used = juce::jmin(maxFrames, available);
        for (int frame = 0; frame < used; ++frame)
        {
            Frame f;
            if (single)
            {
                for (int i = 0; i < size; ++i)
                {
                    const double x = (double) i * count / size;
                    const int a = (int) x;
                    const float t = (float) (x - a);
                    f[(size_t) i] = samples[(size_t) a] * (1.0f - t) + samples[(size_t) ((a + 1) % count)] * t;
                }
            }
            else
            {
                const int source = used > 1 ? juce::roundToInt((double) frame * (available - 1) / (used - 1)) : 0;
                std::copy_n(samples.begin() + (std::ptrdiff_t) source * size, size, f.begin());
            }
            for (auto& v : f)
                v = std::isfinite(v) ? juce::jlimit(-1.0f, 1.0f, v) : 0.0f;
            w.frames.push_back(f);
        }
        return w;
    }

    static WaveFrames fromFile(const juce::File& file)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        const std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
        if (reader == nullptr || reader->numChannels == 0)
            return {};
        const int length = (int) std::min<juce::int64>(reader->lengthInSamples, (juce::int64) size * 1024);
        juce::AudioBuffer<float> audio((int) reader->numChannels, length);
        reader->read(&audio, 0, length, 0, true, true);
        return fromSamples({ audio.getReadPointer(0), audio.getReadPointer(0) + length });
    }

    juce::String toText() const
    {
        juce::MemoryOutputStream out;
        out.writeByte(1); // version
        out.writeByte((char) frames.size());
        for (const auto& f : frames)
            for (const float v : f)
                out.writeShort((short) juce::roundToInt(juce::jlimit(-1.0f, 1.0f, v) * 32767.0f));
        return out.getMemoryBlock().toBase64Encoding();
    }

    static WaveFrames fromText(const juce::String& text)
    {
        WaveFrames w;
        juce::MemoryBlock block;
        if (!block.fromBase64Encoding(text) || block.getSize() < 2)
            return w;
        juce::MemoryInputStream in(block, false);
        const int version = in.readByte(), count = in.readByte();
        if (version != 1 || count < 1 || count > maxFrames || in.getNumBytesRemaining() < (juce::int64) count * size * 2)
            return w;
        for (int i = 0; i < count; ++i)
        {
            Frame f;
            for (auto& v : f) v = (float) in.readShort() / 32767.0f;
            w.frames.push_back(f);
        }
        return w;
    }
};

/** Frames ready to play: each is kept at several bandwidths, so high notes do not alias */
class WaveTable
{
public:
    static constexpr int size = WaveFrames::size;
    static constexpr int levels = 11; // 1024 harmonics down to 1

    explicit WaveTable(const WaveFrames& source) : numFrames(juce::jmax(1, (int) source.frames.size()))
    {
        samples.assign((size_t) (numFrames * levels * stride), 0.0f);
        juce::dsp::FFT fft(11);
        std::vector<float> spectrum((size_t) size * 2), work((size_t) size * 2);
        float peak = 0.0f;
        for (int frame = 0; frame < (int) source.frames.size(); ++frame)
        {
            std::fill(spectrum.begin(), spectrum.end(), 0.0f);
            std::copy(source.frames[(size_t) frame].begin(), source.frames[(size_t) frame].end(), spectrum.begin());
            fft.performRealOnlyForwardTransform(spectrum.data());
            spectrum[0] = spectrum[1] = 0.0f; // no DC
            for (int level = 0; level < levels; ++level)
            {
                work = spectrum;
                const int harmonics = 1024 >> level;
                for (int bin = 0; bin < size; ++bin)
                    if (juce::jmin(bin, size - bin) > juce::jmin(harmonics, 1023))
                        work[(size_t) bin * 2] = work[(size_t) bin * 2 + 1] = 0.0f;
                fft.performRealOnlyInverseTransform(work.data());
                float* out = row(frame, level);
                std::copy_n(work.begin(), size, out);
                out[size] = out[0];
                if (level == 0)
                    for (int i = 0; i < size; ++i)
                        peak = juce::jmax(peak, std::abs(out[i]));
            }
        }
        if (peak > 1.0e-4f)
            for (auto& v : samples)
                v /= peak;
    }

    /** The bandwidth to use at a frequency, given in cycles per sample */
    static int getLevel(float cyclesPerSample) noexcept
    {
        int exponent = 0;
        std::frexp(juce::jmax(1.0e-6f, cyclesPerSample) * 2048.0f, &exponent); // harmonics * cycles must stay below 0.5
        return juce::jlimit(0, levels - 1, exponent);
    }

    /** phase in radians, position 0 to 1 through the frames */
    float read(float phase, float position, int level) const noexcept
    {
        float p = phase * 0.15915494309189535f;
        p -= std::floor(p);
        const float x = p * (float) size;
        const int i = juce::jmin(size - 1, (int) x);
        const float t = x - (float) i;
        const float f = position * (float) (numFrames - 1);
        const int a = juce::jlimit(0, numFrames - 1, (int) f);
        const float* first = row(a, level) + i;
        const float low = first[0] + t * (first[1] - first[0]);
        const float blend = f - (float) a;
        if (blend <= 0.0f || a + 1 >= numFrames)
            return low;
        const float* second = row(a + 1, level) + i;
        return low + blend * (second[0] + t * (second[1] - second[0]) - low);
    }

    int getNumFrames() const noexcept { return numFrames; }

private:
    static constexpr int stride = size + 1;
    float* row(int frame, int level) noexcept { return samples.data() + (size_t) ((frame * levels + level) * stride); }
    const float* row(int frame, int level) const noexcept { return samples.data() + (size_t) ((frame * levels + level) * stride); }

    int numFrames;
    std::vector<float> samples;
};

/** Passes a new table to the audio thread, which never waits or frees memory */
class WaveTableSlot
{
public:
    void set(std::shared_ptr<const WaveTable> table)
    {
        // the previous table is released here, after the lock
        const juce::SpinLock::ScopedLockType lock(mutex);
        std::swap(waiting, table);
        hasNew = true;
    }

    const WaveTable* get() noexcept
    {
        const juce::SpinLock::ScopedTryLockType lock(mutex);
        if (lock.isLocked() && hasNew)
        {
            std::swap(current, waiting);
            hasNew = false;
        }
        return current.get();
    }

private:
    juce::SpinLock mutex;
    std::shared_ptr<const WaveTable> current, waiting;
    bool hasNew = false;
};
