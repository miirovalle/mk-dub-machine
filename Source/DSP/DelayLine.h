#pragma once

// Power-of-two circular delay line with Catmull-Rom interpolation.
// Every recursive effect (tape echo, BBD, ping-pong, reverbs, chorus) is built
// on top of this, so the interpolation quality and the denormal handling only
// have to be right once.

#include "MkCommon.h"

#include <vector>

namespace mkdub
{

class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        int capacity = 8;

        while (capacity < maxDelaySamples + 8)
            capacity <<= 1;

        buffer.assign ((size_t) capacity, 0.0f);
        mask = capacity - 1;
        writePos = 0;
    }

    void reset() noexcept
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

    int getMaxDelaySamples() const noexcept { return mask - 4; }

    void write (float x) noexcept
    {
        buffer[(size_t) writePos] = sanitise (x);
        writePos = (writePos + 1) & mask;
    }

    float readAt (int delaySamples) const noexcept
    {
        return buffer[(size_t) ((writePos - delaySamples) & mask)];
    }

    // delaySamples is measured in samples; 1 = the most recently written sample.
    float readLinear (double delaySamples) const noexcept
    {
        const double d = clampd (delaySamples, 0.0, (double) getMaxDelaySamples());
        const int base = (int) d;
        const float frac = (float) (d - (double) base);
        const float a = readAt (base);
        const float b = readAt (base + 1);
        return a + (b - a) * frac;
    }

    float readCubic (double delaySamples) const noexcept
    {
        const double d = clampd (delaySamples, 1.0, (double) getMaxDelaySamples() - 2.0);
        const int base = (int) d;
        const float t = (float) (d - (double) base);

        const float ym1 = readAt (base - 1);
        const float y0  = readAt (base);
        const float y1  = readAt (base + 1);
        const float y2  = readAt (base + 2);

        const float c0 = y0;
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);

        return sanitise (c0 + t * (c1 + t * (c2 + t * c3)));
    }

    // All-pass interpolated read: flat magnitude, no comb filtering when the
    // delay is modulated. Used for the chorus/flanger taps.
    float readAllpass (double delaySamples, float& state) const noexcept
    {
        const double d = clampd (delaySamples, 1.0, (double) getMaxDelaySamples() - 1.0);
        const int base = (int) d;
        const float frac = (float) (d - (double) base);
        const float coeff = (1.0f - frac) / (1.0f + frac);
        const float delayed = readAt (base + 1);
        const float y = delayed + coeff * state;
        state = sanitise (readAt (base) - coeff * y);
        return y;
    }

    int getWritePosition() const noexcept { return writePos; }

private:
    std::vector<float> buffer;
    int mask = 7;
    int writePos = 0;
};

} // namespace mkdub
