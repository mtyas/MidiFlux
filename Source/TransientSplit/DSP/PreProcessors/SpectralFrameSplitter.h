#pragma once

#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>
#include <vector>

/** Splits sound into its steady tones and the rest, looking at each frequency on its own.

    A tone keeps its frequency over time and stands out from the frequencies next to it, so each bin's median
    over the frames around it is compared to the level of its neighbours. The slower but cleaner alternative to
    SpectralHarmonicSplitter: it needs to see what comes next, so it delays the sound by getLatencySamples().
    Left and right share one decision, which keeps the stereo image in place. */
class SpectralFrameSplitter
{
public:
    void prepare(double sampleRate)
    {
        order = sampleRate > 100000.0 ? 13 : sampleRate > 50000.0 ? 12 : 11; // about 43 ms
        size = 1 << order;
        hop = size / 4;
        bins = size / 2 + 1;
        hopSeconds = hop / std::max(1000.0, sampleRate);
        fft = std::make_unique<juce::dsp::FFT>(order);

        window.resize((size_t) size);
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = std::sqrt(0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * (float) i / (float) size));

        for (auto& c : channels)
        {
            c.input.resize((size_t) size);
            c.output.resize((size_t) size);
            for (auto& s : c.spectra) s.resize((size_t) bins * 2);
        }
        for (auto& l : levels) l.resize((size_t) bins);
        mask.resize((size_t) bins);
        steady.resize((size_t) bins);
        work.resize((size_t) size * 2);
        reset();
    }

    void reset() noexcept
    {
        const auto clear = [](std::vector<float>& v) { std::fill(v.begin(), v.end(), 0.0f); };
        for (auto& c : channels)
        {
            clear(c.input);
            clear(c.output);
            for (auto& s : c.spectra) clear(s);
        }
        for (auto& l : levels) clear(l);
        clear(mask);
        position = frame = 0;
    }

    /** The same three controls as SpectralHarmonicSplitter */
    void setParameters(float sensitivity, float spectralFocus, float smoothingMs) noexcept
    {
        standOut = 3.0f * std::pow(4.0f, 0.5f - std::clamp(sensitivity, 0.0f, 1.0f)); // times louder than its neighbours
        sharpness = 1.5f + 2.5f * std::clamp(spectralFocus, 0.0f, 1.0f);
        smoothing = static_cast<float>(1.0 - std::exp(-hopSeconds / (std::clamp(smoothingMs, 1.0f, 100.0f) * 0.001)));
    }

    int getLatencySamples() const noexcept { return size + (numFrames / 2) * hop; }

    /** The steady tones, getLatencySamples() late. The rest is the input delayed by as much, minus these */
    void process(const float* const* in, float* const* harmonic, int numSamples) noexcept
    {
        for (int done = 0; done < numSamples;)
        {
            const int n = std::min(numSamples - done, hop - position);
            for (size_t c = 0; c < 2; ++c)
            {
                std::copy_n(channels[c].output.data() + position, n, harmonic[c] + done);
                std::copy_n(in[c] + done, n, channels[c].input.data() + size - hop + position);
            }
            done += n;
            position += n;
            if (position == hop)
            {
                processFrame();
                position = 0;
            }
        }
    }

private:
    static constexpr int numFrames = 7;  // that the median over time looks at
    static constexpr int reach = 12;     // bins to either side that count as neighbours

    void processFrame() noexcept
    {
        auto& level = levels[(size_t) frame];
        std::fill(level.begin(), level.end(), 0.0f);
        for (auto& c : channels)
        {
            for (int i = 0; i < size; ++i)
                work[(size_t) i] = c.input[(size_t) i] * window[(size_t) i];
            std::fill(work.begin() + size, work.end(), 0.0f);
            fft->performRealOnlyForwardTransform(work.data(), true);
            auto& spectrum = c.spectra[(size_t) frame];
            std::copy_n(work.begin(), spectrum.size(), spectrum.begin());
            for (int b = 0; b < bins; ++b)
                level[(size_t) b] += std::hypot(spectrum[(size_t) b * 2], spectrum[(size_t) b * 2 + 1]);
            std::copy(c.input.begin() + hop, c.input.end(), c.input.begin());
        }

        const int middle = (frame + numFrames - numFrames / 2) % numFrames;
        frame = (frame + 1) % numFrames;
        updateMask(levels[(size_t) middle]);

        for (auto& c : channels)
        {
            const auto& spectrum = c.spectra[(size_t) middle];
            std::fill(work.begin(), work.end(), 0.0f);
            for (int b = 0; b < bins; ++b)
                for (int part = 0; part < 2; ++part)
                    work[(size_t) (b * 2 + part)] = spectrum[(size_t) (b * 2 + part)] * mask[(size_t) b];
            fft->performRealOnlyInverseTransform(work.data());

            std::copy(c.output.begin() + hop, c.output.end(), c.output.begin());
            std::fill(c.output.end() - hop, c.output.end(), 0.0f);
            for (int i = 0; i < size; ++i)
                c.output[(size_t) i] += 0.5f * work[(size_t) i] * window[(size_t) i]; // four windows overlap to 2
        }
    }

    void updateMask(const std::vector<float>& now) noexcept
    {
        for (int b = 0; b < bins; ++b)
        {
            float around[numFrames];
            for (int f = 0; f < numFrames; ++f)
                around[f] = levels[(size_t) f][(size_t) b];
            std::nth_element(around, around + numFrames / 2, around + numFrames);
            steady[(size_t) b] = around[numFrames / 2];
        }

        // A sorted list of the neighbours slides along the spectrum
        float sorted[2 * reach + 2]; // one is added before one is removed
        int count = 0;
        const auto add = [&](float x) { auto* at = std::upper_bound(sorted, sorted + count, x); std::copy_backward(at, sorted + count, sorted + count + 1); *at = x; ++count; };
        const auto remove = [&](float x) { auto* at = std::lower_bound(sorted, sorted + count, x); std::copy(at + 1, sorted + count, at); --count; };
        for (int b = 0; b < reach; ++b)
            add(now[(size_t) b]);
        for (int b = 0; b < bins; ++b)
        {
            if (b + reach < bins) add(now[(size_t) (b + reach)]);
            if (b - reach - 1 >= 0) remove(now[(size_t) (b - reach - 1)]);
            const float neighbours = sorted[count / 3]; // not the middle, as low notes have harmonics close together
            const float ratio = steady[(size_t) b] / (neighbours * standOut + 1.0e-9f);
            const float tone = 1.0f - 1.0f / (1.0f + std::pow(ratio, 2.0f * sharpness));
            mask[(size_t) b] += smoothing * (tone - mask[(size_t) b]);
        }
    }

    struct Channel
    {
        std::vector<float> input, output, spectra[numFrames];
    };

    std::unique_ptr<juce::dsp::FFT> fft;
    int order = 11, size = 2048, hop = 512, bins = 1025, position = 0, frame = 0;
    double hopSeconds = 0.01;
    float standOut = 3.0f, sharpness = 2.75f, smoothing = 1.0f;
    Channel channels[2];
    std::vector<float> levels[numFrames];
    std::vector<float> window, mask, steady, work;
};
