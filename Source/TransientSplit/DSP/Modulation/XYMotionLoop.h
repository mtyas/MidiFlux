#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

struct XYMotionPoint
{
    float x = 0.0f; // -1.0 to 1.0
    float y = 0.0f; // -1.0 to 1.0
};

/** A recorded XY pad movement that loops on the audio thread, so it runs with the window closed */
class XYMotionLoop
{
public:
    static constexpr int PointsPerSecond = 60;
    static constexpr int MaxPoints = PointsPerSecond * 15;

    /** Any thread except the audio thread */
    void setPoints(const std::vector<XYMotionPoint>& newPoints)
    {
        const int newCount = std::min(MaxPoints, static_cast<int>(newPoints.size()));
        const juce::SpinLock::ScopedLockType lock(pointsLock);
        std::copy_n(newPoints.begin(), newCount, points.begin());
        count = newCount;
    }

    std::vector<XYMotionPoint> getPoints() const
    {
        const juce::SpinLock::ScopedLockType lock(pointsLock);
        return { points.begin(), points.begin() + count };
    }

    /** Audio thread: moves on by the given time and returns true if position now holds the loop's point */
    bool advance(bool playing, double seconds, float speed, XYMotionPoint& position) noexcept
    {
        if (!playing)
        {
            phase = 0.0;
            return false;
        }

        const juce::SpinLock::ScopedTryLockType lock(pointsLock);
        if (!lock.isLocked())
        {
            position = lastPosition;
            return true;
        }
        if (count < 2)
            return false;

        phase = std::fmod(phase + seconds * PointsPerSecond * speed, static_cast<double>(count));
        const int index = std::min(static_cast<int>(phase), count - 1);
        const float fraction = static_cast<float>(phase - index);
        const auto& a = points[static_cast<size_t>(index)];
        const auto& b = points[static_cast<size_t>((index + 1) % count)];
        lastPosition = { a.x + (b.x - a.x) * fraction, a.y + (b.y - a.y) * fraction };
        position = lastPosition;
        return true;
    }

    /** The movement as text, for saving in projects and presets */
    static juce::String toText(const std::vector<XYMotionPoint>& pts)
    {
        juce::MemoryOutputStream out;
        for (const auto& p : pts)
        {
            out.writeShort(static_cast<short>(juce::roundToInt(std::clamp(p.x, -1.0f, 1.0f) * 32767.0f)));
            out.writeShort(static_cast<short>(juce::roundToInt(std::clamp(p.y, -1.0f, 1.0f) * 32767.0f)));
        }
        return juce::Base64::toBase64(out.getData(), out.getDataSize());
    }

    static std::vector<XYMotionPoint> fromText(const juce::String& text)
    {
        juce::MemoryOutputStream decoded;
        std::vector<XYMotionPoint> pts;
        if (text.isEmpty() || !juce::Base64::convertFromBase64(decoded, text))
            return pts;

        juce::MemoryInputStream in(decoded.getData(), decoded.getDataSize(), false);
        while (in.getNumBytesRemaining() >= 4 && static_cast<int>(pts.size()) < MaxPoints)
        {
            const float x = static_cast<float>(in.readShort()) / 32767.0f;
            const float y = static_cast<float>(in.readShort()) / 32767.0f;
            pts.push_back({ std::clamp(x, -1.0f, 1.0f), std::clamp(y, -1.0f, 1.0f) });
        }
        return pts;
    }

private:
    mutable juce::SpinLock pointsLock;
    std::array<XYMotionPoint, MaxPoints> points {};
    int count = 0;
    double phase = 0.0;
    XYMotionPoint lastPosition;
};
