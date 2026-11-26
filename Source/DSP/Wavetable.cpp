#include "Wavetable.h"

namespace mkdub
{

const int WaveBank::kHarmonics[WaveBank::kMips] = { 512, 256, 128, 64, 32, 16, 8, 4, 2, 1 };

// Four samples per stored harmonic keeps linear interpolation inaudible while
// never wasting memory on content a mip cannot contain.
const int WaveBank::kSize[WaveBank::kMips] = { 2048, 1024, 512, 256, 128, 64, 64, 64, 64, 64 };

namespace
{
    // Amplitude of harmonic k for each stored shape.
    double harmonicAmplitude (int table, int k) noexcept
    {
        switch (table)
        {
            case WaveBank::sine:
                return k == 1 ? 1.0 : 0.0;

            case WaveBank::triangle:
                if ((k & 1) == 0)
                    return 0.0;
                return ((k - 1) & 2) == 0 ? 1.0 / ((double) k * (double) k)
                                          : -1.0 / ((double) k * (double) k);

            case WaveBank::saw:
                return 1.0 / (double) k;

            case WaveBank::pulse:
                return (k & 1) != 0 ? 1.0 / (double) k : 0.0;

            case WaveBank::organ:
            {
                static const double amps[8] = { 1.0, 0.62, 0.14, 0.34, 0.06, 0.16, 0.03, 0.09 };
                return k <= 8 ? amps[k - 1] : 0.0;
            }

            default:
                return 0.0;
        }
    }
} // namespace

void WaveBank::initialise()
{
    if (isInitialised())
        return;

    int total = 0;

    for (int t = 0; t < kTables; ++t)
    {
        for (int m = 0; m < kMips; ++m)
        {
            offsets[t][m] = total;
            total += kSize[m] + 1; // guard sample for interpolation
        }
    }

    data.assign ((size_t) total, 0.0f);

    // One period of a sine at the largest table size; every harmonic is read
    // from it with a phase step, so the build needs no per-harmonic sin().
    std::vector<double> sineTable ((size_t) kMaxSize, 0.0);

    for (int i = 0; i < kMaxSize; ++i)
        sineTable[(size_t) i] = std::sin (kTwoPi * (double) i / (double) kMaxSize);

    std::vector<double> acc ((size_t) kMaxSize, 0.0);

    for (int tableIndex = 0; tableIndex < kTables; ++tableIndex)
    {
        double scale = 1.0;

        for (int mip = 0; mip < kMips; ++mip)
        {
            const int size = kSize[mip];
            const int harmonics = std::min (kHarmonics[mip], kMaxSize / 2);
            const int step = kMaxSize / size; // sine-table stride for this length

            std::fill (acc.begin(), acc.begin() + size, 0.0);

            for (int k = 1; k <= harmonics; ++k)
            {
                const double amp = harmonicAmplitude (tableIndex, k);

                if (amp == 0.0)
                    continue;

                int index = 0;

                for (int i = 0; i < size; ++i)
                {
                    acc[(size_t) i] += amp * sineTable[(size_t) index];
                    index = (index + k * step) & (kMaxSize - 1);
                }
            }

            if (mip == 0)
            {
                double sumSquares = 0.0;

                for (int i = 0; i < size; ++i)
                    sumSquares += acc[(size_t) i] * acc[(size_t) i];

                const double rms = std::sqrt (sumSquares / (double) size);
                scale = rms > 1.0e-9 ? 0.34 / rms : 1.0;
            }

            float* dest = data.data() + offsets[tableIndex][mip];
            float peak = 0.0f;

            for (int i = 0; i < size; ++i)
            {
                const float value = (float) (acc[(size_t) i] * scale);
                dest[i] = value;
                peak = std::max (peak, std::abs (value));
            }

            if (peak > 1.0f)
            {
                const float trim = 1.0f / peak;

                for (int i = 0; i < size; ++i)
                    dest[i] *= trim;
            }

            dest[size] = dest[0];
        }
    }
}

} // namespace mkdub
