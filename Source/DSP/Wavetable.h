#pragma once

// Band-limited wavetable bank for the oscillator section.
//
// Five classic shapes are stored as a mip-map of additive tables. Each mip level
// holds a progressively smaller harmonic count, and the oscillator picks the
// level whose highest harmonic still sits below Nyquist, which keeps the
// oscillators alias free at every pitch without oversampling.
//
// iPad budget: the table length of each mip is matched to its harmonic content
// (a one-harmonic table needs 64 samples, not 4096). That keeps the whole bank
// near 86 KB instead of ~820 KB, and - more importantly for an A10X - it keeps
// the two tables an oscillator actually reads inside L1/L2 cache.
//
// The "pulse" shape is not stored: it is derived from two saw lookups with a
// phase offset, giving a band-limited pulse of any width from one table pair.

#include "MkCommon.h"

#include <vector>

namespace mkdub
{

class WaveBank
{
public:
    static constexpr int kTables = 5; // 0 sine, 1 triangle, 2 saw, 3 pulse, 4 organ
    static constexpr int kMips = 10;
    static constexpr int kMaxSize = 2048;

    enum Table { sine = 0, triangle = 1, saw = 2, pulse = 3, organ = 4 };

    void initialise();

    bool isInitialised() const noexcept { return ! data.empty(); }
    int memoryBytes() const noexcept { return (int) (data.size() * sizeof (float)); }

    static int harmonicsForMip (int mip) noexcept { return kHarmonics[clampi (mip, 0, kMips - 1)]; }
    static int sizeForMip (int mip) noexcept { return kSize[clampi (mip, 0, kMips - 1)]; }

    const float* table (int tableIndex, int mip) const noexcept
    {
        return data.data() + offsets[clampi (tableIndex, 0, kTables - 1)][clampi (mip, 0, kMips - 1)];
    }

    // Mip level for a phase increment expressed in cycles per sample.
    int mipFor (float phaseIncrement) const noexcept
    {
        const float inc = std::abs (phaseIncrement);

        if (inc <= 1.0e-7f)
            return 0;

        const int maxHarmonic = (int) std::floor (0.5f / inc);

        for (int mip = 0; mip < kMips; ++mip)
            if (kHarmonics[mip] <= maxHarmonic)
                return mip;

        return kMips - 1;
    }

    // Everything the oscillator needs for one block, resolved once per chunk.
    struct Morph
    {
        const float* a = nullptr;
        const float* b = nullptr;
        const float* saw = nullptr;
        float frac = 0.0f;
        int size = 0;
        int tableA = 0;
        int tableB = 0;
    };

    Morph morph (float wavePosition, int mip) const noexcept
    {
        Morph m;
        const float t = clampf (wavePosition, 0.0f, 1.0f) * (float) (kTables - 1);
        int index = (int) t;

        if (index >= kTables - 1)
            index = kTables - 2;

        m.tableA = index;
        m.tableB = index + 1;
        m.frac = t - (float) index;
        m.size = sizeForMip (mip);
        m.a = table (m.tableA, mip);
        m.b = table (m.tableB, mip);
        m.saw = table (saw, mip);
        return m;
    }

    // Linear interpolation within a table; phase in [0, 1). The index is clamped
    // defensively so a caller that ever feeds an out-of-range phase reads a valid
    // sample instead of walking off the table.
    static float sample (const float* tbl, int size, double phase) noexcept
    {
        const double pos = phase * (double) size;
        int i0 = (int) pos;

        if (i0 < 0)
            i0 = 0;
        else if (i0 >= size)
            i0 = size - 1;

        const float frac = (float) (pos - (double) i0);
        const float a = tbl[i0];
        const float b = tbl[i0 + 1];
        return a + (b - a) * frac;
    }

    static float sampleMorph (const Morph& m, double phase, float pulseWidth) noexcept
    {
        const float va = m.tableA == pulse ? pulseSample (m, phase, pulseWidth)
                                           : sample (m.a, m.size, phase);
        const float vb = m.tableB == pulse ? pulseSample (m, phase, pulseWidth)
                                           : sample (m.b, m.size, phase);
        return va + (vb - va) * m.frac;
    }

    static float pulseSample (const Morph& m, double phase, float pulseWidth) noexcept
    {
        double second = phase - (double) pulseWidth;

        if (second < 0.0)
            second += 1.0;

        return 0.5f * (sample (m.saw, m.size, phase) - sample (m.saw, m.size, second));
    }

    static const int kHarmonics[kMips];
    static const int kSize[kMips];

private:
    std::vector<float> data;
    int offsets[kTables][kMips] {};
};

} // namespace mkdub
