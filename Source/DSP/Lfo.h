#pragma once

// Low frequency oscillators for the modulation matrix and the "Modulation"
// performance control. Shapes: sine, triangle, saw up, saw down, square,
// sample & hold. Rate can be free running or locked to host tempo.

#include "MkCommon.h"
#include "Params.h"

namespace mkdub
{

class Lfo
{
public:
    void prepare (double sampleRate) noexcept { sr = std::max (1000.0, sampleRate); }

    void reset (double startPhase = 0.0) noexcept
    {
        phase = startPhase;
        sampleHold = rng.nextBipolar();
    }

    void setShape (int shapeIndex) noexcept { shape = clampi (shapeIndex, 0, 5); }

    // tempoBpm <= 0 disables sync and uses the free rate parameter.
    void setRate (float freeHz, bool sync, int divisionIndex, double tempoBpm) noexcept
    {
        double hz = clampd (freeHz, 0.001, 200.0);

        if (sync && tempoBpm > 1.0)
        {
            const double beats = kDivisionBeats[clampi (divisionIndex, 0, 11)];
            const double seconds = beats * 60.0 / tempoBpm;
            hz = 1.0 / std::max (0.01, seconds);
            hz = clampd (hz, 0.001, 60.0);
        }

        phaseInc = hz / sr;
    }

    void advance (int numSamples) noexcept
    {
        phase += phaseInc * (double) numSamples;

        while (phase >= 1.0)
        {
            phase -= 1.0;
            sampleHold = rng.nextBipolar();
            ++cycleCount;
        }
    }

    float getValue() const noexcept
    {
        const float p = (float) phase;

        switch (shape)
        {
            case 0: // sine
                return std::sin (kTwoPiF * p);

            case 1: // triangle
                return p < 0.5f ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);

            case 2: // saw up
                return 2.0f * p - 1.0f;

            case 3: // saw down
                return 1.0f - 2.0f * p;

            case 4: // square
                return p < 0.5f ? 1.0f : -1.0f;

            case 5: // sample & hold
            default:
                return sampleHold;
        }
    }

    double getPhase() const noexcept { return phase; }
    uint32_t getCycleCount() const noexcept { return cycleCount; }
    float getPhaseInc() const noexcept { return (float) phaseInc; }

private:
    double sr = 48000.0;
    double phase = 0.0;
    double phaseInc = 0.0;
    int shape = 0;
    float sampleHold = 0.0f;
    uint32_t cycleCount = 0;
    Rng rng { 0x2545f491u };
};

} // namespace mkdub
